"""Require paired samples, higher exact matches and no CER regression."""
import csv
import sys
from pathlib import Path


def read(path):
    result = {}
    with Path(path).open(encoding="utf-8-sig") as stream:
        for row in csv.DictReader(stream):
            if row["mode"] != "adaptive":
                continue
            key = row["sample"]
            if key in result:
                raise ValueError("duplicate sample")
            result[key] = row
    if not result:
        raise ValueError("missing adaptive results")
    return result


def gate(before, after):
    if not before or before.keys() != after.keys():
        raise ValueError("different image sets")
    for key in before:
        if before[key]["expected"] != after[key]["expected"]:
            raise ValueError("different annotations")
    def metrics(rows):
        return (sum(r["predicted"] == r["expected"] for r in rows.values()),
                sum(int(r["edits"]) for r in rows.values()),
                sum(int(r["located"]) for r in rows.values()))
    a, b = metrics(before), metrics(after)
    print("sample count", len(before), "exact, edits, located", a, "->", b)
    return b[0] > a[0] and b[1] <= a[1] and b[2] >= a[2]


if __name__ == "__main__":
    sys.exit(0 if gate(read(sys.argv[1]), read(sys.argv[2])) else 1)

