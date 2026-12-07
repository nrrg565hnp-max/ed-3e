"""Dump the (listfile) of every Diablo II MPQ in a folder to plain text files.

The text files land in %TEMP%\\d2_lists\\<archive>.txt so they can be searched with grep/Select-String.
Skips archives whose listfile cannot be read and says why.
"""

import os
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import d2_mpq_probe as probe  # noqa: E402  (reuses read_listfile)


def main():
    directory = sys.argv[1]
    out_dir = os.path.join(tempfile.gettempdir(), "d2_lists")
    os.makedirs(out_dir, exist_ok=True)
    cache = {}
    for name in sorted(os.listdir(directory)):
        if not name.lower().endswith(".mpq"):
            continue
        path = os.path.join(directory, name)
        try:
            listfile = probe.read_listfile(path, cache)
        except Exception as error:  # noqa: BLE001
            print("%-24s ERROR %s" % (name, error))
            continue
        if listfile is None:
            print("%-24s no listfile" % name)
            continue
        target = os.path.join(out_dir, name + ".txt")
        with open(target, "w", encoding="utf-8", newline="\n") as handle:
            handle.write("\n".join(listfile) + "\n")
        print("%-24s %5d entries -> %s" % (name, len(listfile), target))


main()
