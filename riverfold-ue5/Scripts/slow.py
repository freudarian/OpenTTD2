"""Lists the slowest frames of a test: slow.py TEST.csv [count]"""
import csv, sys
rows = list(csv.DictReader(open(sys.argv[1])))
print(len(rows), "frames")
for r in sorted(rows, key=lambda r: -float(r["frame_ms"]))[:int(sys.argv[2]) if len(sys.argv) > 2 else 16]: print("  ".join(f"{k} {v}" for k, v in r.items()))
