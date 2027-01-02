"""Prints the people made in Scripts/people/made who have no asset in the game yet."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
for path in sorted((ROOT / "Scripts/people/made").glob("**/*.json.gz")):
    name = path.name[:-len(".json.gz")]
    if not (ROOT / f"Content/Ashes/Characters/People/{name}/SKM_{name}.uasset").exists():
        print(name)
