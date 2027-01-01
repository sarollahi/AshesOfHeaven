"""Fails when the enemies of an attack stay where they arrived.

Usage: check-enemies-move.py <log of the game>

The log holds the answer of "getall CapsuleComponent RelativeLocation" from at least two moments.
An enemy that came is not yet an enemy that attacks: the whole first attack once stood still because
each of them had lost sight of its orders.
"""
import re
import sys

PLACE = re.compile(r"\.(AHVeilPilgrimCharacter_\d+)\.\w+\.RelativeLocation = \(X=([-\d.]+),Y=([-\d.]+)")
FAR_ENOUGH = 200.0  # two metres; standing and turning stays well below


def main():
    places = {}
    with open(sys.argv[1], encoding="utf-8", errors="replace") as handle:
        for line in handle:
            match = PLACE.search(line)
            if match:
                places.setdefault(match.group(1), []).append((float(match.group(2)), float(match.group(3))))
    measured = {name: spots for name, spots in places.items() if len(spots) > 1}
    if not measured:
        print("::warning::Nobody of the attack was seen twice, so it is not known whether they move.")
        return 1
    moved = sum(1 for spots in measured.values()
                if max((x - spots[0][0]) ** 2 + (y - spots[0][1]) ** 2 for x, y in spots) ** 0.5 > FAR_ENOUGH)
    print("%d of %d enemies left the place where they arrived." % (moved, len(measured)))
    # Not all of them: some wait their turn, and one may be held up by the scenery.
    if moved * 3 < len(measured):
        print("::warning::The enemies of the first attack stand still. See the log.")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
