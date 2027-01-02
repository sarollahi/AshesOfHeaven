"""Fails when the packaged game lacks an asset that the code loads by path and the repository has.

Usage: check-packaged-assets.py <folder> [<folder> ...]

Unreal writes the list of packaged files, Manifest_UFSFiles_<system>.txt, into the staging folder. On
Linux and Windows that is copied whole and the package has the list too. A Mac app never does, because
Unreal leaves it out of the bundle. With several folders the first one that has a list counts.

The cooker follows references between assets. A path written in C++ is invisible to it, so such an
asset has to be listed in Config/DefaultGame.ini. When it is not, the editor and every test still find
it and only the installed game goes without: that is how two finished levels and the soldiers'
animation were left out of every package.
"""
import glob
import os
import re
import subprocess
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
ASSET = re.compile(r'"/Game/([A-Za-z0-9_/\-]+)(?:\.[A-Za-z0-9_]+)?"')


def packaged(folders):
    lists = []
    for folder in folders:
        manifests = sorted(glob.glob(os.path.join(glob.escape(folder), "Manifest_UFSFiles_*.txt")))
        if not manifests:
            print("%s: %s" % (folder, "no list" if os.path.isdir(folder) else "no such folder"))
            continue
        found = set()
        for manifest in manifests:
            with open(manifest, encoding="utf-8", errors="replace") as handle:
                found.update(m.group(1).lower() for m in re.finditer(r"AshesOfHeaven/Content/(\S+)\.(?:uasset|umap)\b", handle.read()))
        print("%s: %s, %d assets of the game" % (folder, ", ".join(map(os.path.basename, manifests)), len(found)))
        lists.append(found)
    if not lists:
        sys.exit("ERROR: no Manifest_UFSFiles_*.txt in " + (" or ".join(folders) or "any folder, none was given"))
    return lists[0]


def named_in_code():
    used = {}
    for folder, folders, files in os.walk(os.path.join(ROOT, "Source")):
        folders[:] = [name for name in folders if name != "Tests"]
        for name in files:
            if name.endswith((".cpp", ".h")):
                with open(os.path.join(folder, name), encoding="utf-8", errors="replace") as handle:
                    for number, line in enumerate(handle, 1):
                        for match in ASSET.finditer(line):
                            used.setdefault(match.group(1), "%s:%d" % (name, number))
    return used


def in_repository():
    listed = subprocess.run(["git", "-C", ROOT, "ls-files", "-z", "Content"], check=True, stdout=subprocess.PIPE).stdout
    return {os.path.splitext(p)[0][len("Content/"):] for p in listed.decode().split("\0") if p.endswith((".uasset", ".umap"))}


def main():
    present = packaged(sys.argv[1:])
    used = named_in_code()
    expected = sorted(in_repository() & set(used))
    # Not in the repository, see fetch-teuthisan.sh. The game finds it through the definition of the enemy.
    alien = "Characters/Teuthisan/Rig/SKM_Teuthisan_rig_v001"
    if os.path.exists(os.path.join(ROOT, "Content", alien + ".uasset")):
        used[alien] = "DA_Enemy_Teuthisan"
        expected.append(alien)
    missing = [p for p in expected if p.lower() not in present]
    for path in missing:
        print("::error::Not in the packaged game: /Game/%s (%s). List it in Config/DefaultGame.ini." % (path, used[path]))
    print("%d of the %d assets the code names are packaged." % (len(expected) - len(missing), len(expected)))
    if not expected or missing:
        sys.exit(1)


main()
