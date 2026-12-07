"""Probe a list of candidate file names against every Diablo II MPQ in a folder.

Works even when the archive's (listfile) is missing or partial: the name is hashed and looked up
in the archive's hash table, so only the exact stored name can match.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpqpack  # noqa: E402

CANDIDATES = [
    # item graphics: does D2 name the file after the item code?
    r"data\global\items\rin.dc6",
    r"data\global\items\amu.dc6",
    r"data\global\items\hp1.dc6",
    r"data\global\items\mp1.dc6",
    # gem candidates
    r"data\global\items\gcv.dc6",
    r"data\global\items\gzv.dc6",
    r"data\global\items\gsv.dc6",
    r"data\global\items\gbv.dc6",
    r"data\global\items\gyv.dc6",
    r"data\global\items\glv.dc6",
    r"data\global\items\gsk.dc6",
    r"data\global\items\flpgcv.dc6",
    r"data\global\items\gem1.dc6",
    r"data\global\items\gem_ruby.dc6",
    r"data\global\items\ruby.dc6",
    # rune candidates
    r"data\global\items\r01.dc6",
    r"data\global\items\r33.dc6",
    r"data\global\items\rune01.dc6",
    r"data\global\items\rune33.dc6",
    r"data\global\items\rune1.dc6",
    # cow monster graphics
    r"data\global\monsters\cw\CWNUHTH.dcc",
    r"data\global\monsters\cw\CWWLHTH.dcc",
    r"data\global\monsters\cw\CWS1HTH.dcc",
    r"data\global\monsters\cw\HTH\CWNUHTH.dcc",
    r"data\global\monsters\cw\CWNUHTH.DCC",
    # cow level map candidates
    r"data\global\levels\act1\cow\cow.ds1",
    r"data\global\levels\act1\cow\cowlevel.ds1",
    r"data\global\levels\act1\cow\moo.ds1",
    r"data\global\levels\act1\cow\cow1.ds1",
    r"data\global\levels\act1\cow\cows.ds1",
    r"data\global\levels\act1\cow\cowlvl.ds1",
    # cow sounds
    r"data\global\sfx\monster\cow\cow_attack1.wav",
    r"data\global\sfx\monster\cow\cow_hit1.wav",
    r"data\global\sfx\monster\cow\cow_death1.wav",
    r"data\global\sfx\monster\cow\cow_moo.wav",
]


def main():
    directory = sys.argv[1]
    candidates = sys.argv[2:] or CANDIDATES
    archives = {}
    for name in sorted(os.listdir(directory)):
        if name.lower().endswith(".mpq"):
            archives[name] = mpqpack.read_archive(os.path.join(directory, name))
    for candidate in candidates:
        found = []
        for name, (data, entries, blocks, sector) in archives.items():
            if mpqpack.find_block(entries, candidate, len(entries)) is not None:
                found.append(name)
        print("%-60s %s" % (candidate, ", ".join(found) if found else "-"))


if __name__ == "__main__":
    main()
