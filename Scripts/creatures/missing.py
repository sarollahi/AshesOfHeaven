"""Prints our own creatures that have no asset in the game yet. A bought body may have had the same name, but never our materials."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
for path in sorted((ROOT / "Scripts/creatures/made").glob("*/*.json")):
    about = json.loads(path.read_text())
    name = about["name"]
    wanted = [f"SKM_{name}", *(f"MI_{name}_{slot}" for slot in about["slots"])]
    if not all((ROOT / f"Content/Ashes/Enemies/{name}/{asset}.uasset").exists() for asset in wanted):
        print(name)
