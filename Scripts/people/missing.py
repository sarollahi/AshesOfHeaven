"""Prints the people of people.json who have no asset in the game yet."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
for name in json.loads((ROOT / "Scripts/people/people.json").read_text())["people"]:
    if not (ROOT / f"Content/Ashes/Characters/People/{name}/SKM_{name}.uasset").exists():
        print(name)
