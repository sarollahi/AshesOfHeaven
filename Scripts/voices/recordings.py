"""Tells whether the sound assets were made from the recordings that lie next to them.

  recordings.py            prints "stale" when the recordings changed after the last import
  recordings.py --stored   writes down that the assets in the repository belong to these recordings
"""
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "Docs/DialogueVoices.json"

manifest = json.loads(MANIFEST.read_text())
total = hashlib.sha256()
for name in sorted(line["asset_name"] for line in manifest["lines"]):
    total.update((ROOT / "Content/Ashes/Audio/Dialogue" / (name + ".wav")).read_bytes())
if "--stored" in sys.argv:
    manifest["imported"] = total.hexdigest()
    MANIFEST.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n")
elif manifest.get("imported") != total.hexdigest():
    print("stale")
