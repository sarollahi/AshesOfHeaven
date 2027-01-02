"""Prints our own creatures that have no asset in the game yet."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
for path in sorted((ROOT / "Scripts/creatures/made").glob("*/*.json")):
    name = json.loads(path.read_text())["name"]
    if not (ROOT / f"Content/Ashes/Enemies/{name}/SKM_{name}.uasset").exists():
        print(name)
