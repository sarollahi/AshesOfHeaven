#!/usr/bin/env python3
"""fetch-unreal-image.py against a small fake registry. No network, no engine."""

import hashlib
import http.server
import importlib.util
import io
import json
import os
import pathlib
import subprocess
import sys
import tarfile
import tempfile
import threading
import unittest

SCRIPT = pathlib.Path(__file__).resolve().parents[1] / "ci" / "fetch-unreal-image.py"
spec = importlib.util.spec_from_file_location("fetch_unreal_image", SCRIPT)
fetch = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fetch)


def layer(files):
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w:gz") as archive:
        for name, data in files.items():
            info = tarfile.TarInfo(name)
            info.size, info.mode = len(data), 0o755
            archive.addfile(info, io.BytesIO(data))
    return raw.getvalue()


ENGINE = fetch.ENGINE_PATH
LAYERS = [
    layer({"etc/os-release": b"base image, no engine here"}),
    layer({f"{ENGINE}/Engine/Build/BatchFiles/RunUAT.sh": b"#!/bin/sh\n",
           f"{ENGINE}/Engine/big.bin": os.urandom(300_000),
           f"{ENGINE}/Engine/Binaries/Linux/UnrealEditor.debug": b"symbols",
           f"{ENGINE}/Engine/uba_filemap/uba_02": b"huge",
           f"{ENGINE}/Templates/TP_Blank/a.txt": b"template"}),
]
DIGESTS = ["sha256:" + hashlib.sha256(data).hexdigest() for data in LAYERS]


class Handler(http.server.BaseHTTPRequestHandler):
    leaked, dropped = [], []

    def log_message(self, *args):
        pass

    def reply(self, status, body=b"", **headers):
        self.send_response(status)
        for name, value in headers.items():
            self.send_header(name.replace("_", "-"), value)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = self.path.split("?")[0]
        authorised = self.headers.get("Authorization", "")
        if path == "/token":
            # base64("someone:good")
            good = authorised == "Basic c29tZW9uZTpnb29k"
            return self.reply(200 if good else 403, json.dumps({"token": "bearer"}).encode() if good else b"")
        if path.startswith("/storage/"):
            if authorised:
                Handler.leaked.append(path)
            data = LAYERS[DIGESTS.index(path.rsplit("/", 1)[1])]
            start = int(self.headers["Range"][6:-1]) if self.headers.get("Range") else 0
            if len(data) > 100_000 and not start:
                # Promise the whole layer, then hang up part way through.
                Handler.dropped.append(path)
                self.send_response(200)
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data[:100_000])
                self.close_connection = True
                return None
            return self.reply(206 if start else 200, data[start:])
        if authorised != "Bearer bearer":
            return self.reply(401)
        leaf = path.rsplit("/", 1)[1]
        if path.endswith("/tags/list"):
            return self.reply(200, json.dumps({"tags": ["dev-5.8.3", "dev-slim-5.8", "dev-slim-5.8.1",
                                                        "dev-slim-5.8.3", "dev-slim-5.7.9"]}).encode())
        if leaf == "dev-slim-5.8.3":
            return self.reply(200, json.dumps({"manifests": [
                {"digest": "arm", "platform": {"os": "linux", "architecture": "arm64"}},
                {"digest": "amd", "platform": {"os": "linux", "architecture": "amd64"}}]}).encode())
        if leaf == "amd":
            return self.reply(200, json.dumps({"layers": [
                {"digest": digest, "size": len(data), "mediaType": "application/vnd.oci.image.layer.v1.tar+gzip"}
                for digest, data in zip(DIGESTS, LAYERS)]}).encode())
        if "/blobs/" in path:
            port = self.server.server_address[1]
            return self.reply(307, Location=f"http://localhost:{port}/storage/{leaf}")
        return self.reply(404)


class FetchTest(unittest.TestCase):
    def setUp(self):
        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)

    def run_script(self, root, token="good", *extra):
        environment = dict(os.environ, EPIC_GHCR_TOKEN=token, EPIC_GHCR_USER="someone", AH_FETCH_BACKOFF="0")
        return subprocess.run([sys.executable, str(SCRIPT), "--registry", f"http://127.0.0.1:{self.server.server_address[1]}",
                               "--root", str(root), *extra], env=environment, capture_output=True, text=True)

    def test_unpacks_only_the_engine_and_survives_a_dropped_connection(self):
        with tempfile.TemporaryDirectory() as folder:
            result = self.run_script(folder)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            found = sorted(str(p.relative_to(folder)) for p in pathlib.Path(folder).rglob("*") if p.is_file())
            self.assertEqual(found, [f"{ENGINE}/Engine/Build/BatchFiles/RunUAT.sh", f"{ENGINE}/Engine/big.bin"])
            self.assertTrue(os.access(pathlib.Path(folder, found[0]), os.X_OK))
        self.assertTrue(Handler.dropped, "the resume path was not exercised")
        self.assertEqual(Handler.leaked, [], "the token was sent to the storage host")

    def test_refused_token_explains_itself(self):
        with tempfile.TemporaryDirectory() as folder:
            result = self.run_script(folder, "bad", "--check")
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("read:packages", result.stderr)
            self.assertNotIn("Traceback", result.stderr)

    def test_skips_images_with_the_oversized_file(self):
        self.assertEqual(fetch.pick_tag(["dev-slim-5.8.3", "dev-slim-5.8.12"], "5.8", 3), "dev-slim-5.8.12")
        with self.assertRaises(fetch.FetchError):
            fetch.pick_tag(["dev-slim-5.8", "dev-slim-5.8.1"], "5.8", 3)


if __name__ == "__main__":
    unittest.main()
