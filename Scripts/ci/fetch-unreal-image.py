#!/usr/bin/env python3
"""Unpack Unreal Engine from Epic's Linux development image, without Docker.

Pulling the image normally keeps every compressed layer and its unpacked copy on disk at the
same time, plus an operating system the runner already has. A hosted runner has no room for
that. This streams each layer straight into tar and keeps only the engine directory.

Needs a GitHub token with read:packages, from an account linked to an Epic Games account, in
EPIC_GHCR_TOKEN. The engine is licensed: never cache or upload what this writes.
"""

import argparse
import base64
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

ENGINE_PATH = "home/ue4/UnrealEngine"
# Not needed to compile, cook or test. uba_filemap is the 1 TB sparse file some 5.8 images carry.
EXCLUDES = ("*.debug", "*.sym", "*.psym", "*uba_filemap*", ".wh.*",
            f"{ENGINE_PATH}/Templates", f"{ENGINE_PATH}/Samples", f"{ENGINE_PATH}/FeaturePacks")
MANIFEST_TYPES = ", ".join((
    "application/vnd.oci.image.index.v1+json", "application/vnd.docker.distribution.manifest.list.v2+json",
    "application/vnd.oci.image.manifest.v1+json", "application/vnd.docker.distribution.manifest.v2+json"))
CHUNK = 1024 * 1024
ATTEMPTS = 6


class FetchError(Exception):
    pass


def pick_tag(tags, version, minimum_patch):
    """Newest dev-slim-<version>.<patch>. Images before minimum_patch can fill the disk."""
    pattern = re.compile(r"^dev-slim-" + re.escape(version) + r"\.(\d+)$")
    patches = sorted(int(m.group(1)) for m in map(pattern.match, tags) if m)
    usable = [p for p in patches if p >= minimum_patch]
    if not usable:
        raise FetchError(f"no dev-slim-{version}.x image at or above {version}.{minimum_patch}; found patches {patches}")
    return f"dev-slim-{version}.{usable[-1]}"


class Registry:
    def __init__(self, base, repository, user, token):
        self.base, self.repository, self.user, self.token = base.rstrip("/"), repository, user, token

    def _bearer(self):
        # Registry tokens are short lived and layers are large, so ask again for every request.
        query = urllib.parse.urlencode({"service": urllib.parse.urlparse(self.base).netloc,
                                        "scope": f"repository:{self.repository}:pull"})
        request = urllib.request.Request(f"{self.base}/token?{query}")
        basic = base64.b64encode(f"{self.user}:{self.token}".encode()).decode()
        request.add_unredirected_header("Authorization", f"Basic {basic}")
        try:
            with urllib.request.urlopen(request, timeout=60) as response:
                return json.load(response)["token"]
        except urllib.error.HTTPError as error:
            raise FetchError(
                f"the registry refused the token (HTTP {error.code}). It must be a classic token with "
                "read:packages, from a GitHub account that has joined the EpicGames organisation.") from error

    def open(self, path, headers=None):
        request = urllib.request.Request(f"{self.base}/v2/{self.repository}/{path}", headers=headers or {})
        # Layers redirect to another host. Unredirected, so the token never follows them there.
        request.add_unredirected_header("Authorization", f"Bearer {self._bearer()}")
        return urllib.request.urlopen(request, timeout=120)

    def tags(self):
        found, last = [], ""
        while True:
            query = "tags/list?n=1000" + (f"&last={urllib.parse.quote(last)}" if last else "")
            try:
                with self.open(query) as response:
                    page = json.load(response).get("tags") or []
            except urllib.error.HTTPError as error:
                raise FetchError(f"cannot list engine images (HTTP {error.code}). Has the EpicGames "
                                 "organisation invitation been accepted?") from error
            found += page
            if len(page) < 1000:
                return found
            last = page[-1]

    def manifest(self, reference):
        with self.open(f"manifests/{reference}", {"Accept": MANIFEST_TYPES}) as response:
            document = json.load(response)
        if "manifests" in document:
            for entry in document["manifests"]:
                if entry.get("platform", {}).get("os") == "linux" and entry["platform"].get("architecture") == "amd64":
                    return self.manifest(entry["digest"])
            raise FetchError(f"{reference} has no linux/amd64 image")
        return document

    def blob(self, digest, size):
        """Yields a layer's bytes, resuming where it stopped if the connection drops."""
        offset, failures, checksum = 0, 0, hashlib.sha256()
        while offset < size:
            try:
                with self.open(f"blobs/{digest}", {"Range": f"bytes={offset}-"} if offset else None) as response:
                    if offset and response.status != 206:
                        raise FetchError(f"{digest}: the registry will not resume a download")
                    while chunk := response.read(CHUNK):
                        offset += len(chunk)
                        checksum.update(chunk)
                        yield chunk
                if offset < size:
                    raise ConnectionError(f"stopped at {offset} of {size} bytes")
            except (OSError, urllib.error.URLError) as error:
                failures += 1
                if failures >= ATTEMPTS:
                    raise FetchError(f"{digest}: gave up after {failures} attempts: {error}") from error
                print(f"  {error}; resuming", flush=True)
                time.sleep(min(2 ** failures, 30) * float(os.environ.get("AH_FETCH_BACKOFF", "1")))
        if f"sha256:{checksum.hexdigest()}" != digest:
            raise FetchError(f"{digest}: checksum does not match")


def unpack(chunks, media_type, root):
    compression = "--zstd" if media_type.endswith("zstd") else "--gzip" if media_type.endswith("gzip") else None
    command = ["tar", "--extract", "--file=-", f"--directory={root}", "--no-same-owner"]
    command += [compression] if compression else []
    command += [f"--exclude={pattern}" for pattern in EXCLUDES] + [ENGINE_PATH]
    process = subprocess.Popen(command, stdin=subprocess.PIPE, stderr=subprocess.PIPE, text=False)
    try:
        for chunk in chunks:
            process.stdin.write(chunk)
        process.stdin.close()
    except BrokenPipeError:
        pass
    errors = process.stderr.read().decode(errors="replace").strip().splitlines()
    # A layer that holds none of the engine is normal; tar calls it an error.
    real = [line for line in errors if "Not found in archive" not in line and "Exiting with failure" not in line]
    if process.wait() != 0 and (real or not errors):
        raise FetchError("tar failed: " + "; ".join(real[:5] or ["no message"]))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--registry", default="https://ghcr.io")
    parser.add_argument("--repository", default="epicgames/unreal-engine")
    parser.add_argument("--version", default="5.8")
    parser.add_argument("--minimum-patch", type=int, default=3)
    parser.add_argument("--root", default="/", help="the engine lands in <root>/" + ENGINE_PATH)
    parser.add_argument("--check", action="store_true", help="only confirm access and print the size")
    options = parser.parse_args()

    token = os.environ.get("EPIC_GHCR_TOKEN", "")
    if not token:
        raise FetchError("EPIC_GHCR_TOKEN is not set")
    registry = Registry(options.registry, options.repository, os.environ.get("EPIC_GHCR_USER") or "token", token)
    tag = pick_tag(registry.tags(), options.version, options.minimum_patch)
    layers = registry.manifest(tag)["layers"]
    total = sum(layer["size"] for layer in layers)
    print(f"{tag}: {len(layers)} layers, {total / 1e9:.1f} GB compressed", flush=True)
    if options.check:
        return
    if platform.machine() != "x86_64":
        raise FetchError("the engine image is x86_64 only")
    for number, layer in enumerate(layers, 1):
        started = time.monotonic()
        unpack(registry.blob(layer["digest"], layer["size"]), layer["mediaType"], options.root)
        free = shutil.disk_usage(options.root).free
        print(f"layer {number}/{len(layers)}: {layer['size'] / 1e9:.2f} GB in "
              f"{time.monotonic() - started:.0f}s, {free / 1e9:.0f} GB free", flush=True)
    engine = os.path.join(options.root, ENGINE_PATH)
    if not os.path.isfile(os.path.join(engine, "Engine/Build/BatchFiles/RunUAT.sh")):
        raise FetchError(f"no engine found at {engine} after unpacking {tag}")
    print(f"engine ready: {engine}")


if __name__ == "__main__":
    try:
        main()
    except FetchError as error:
        sys.exit(f"ERROR: {error}")
