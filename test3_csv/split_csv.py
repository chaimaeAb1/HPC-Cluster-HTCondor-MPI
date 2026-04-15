#!/usr/bin/env python3
import csv
from itertools import islice

# Choisis le bon fichier source
INPUT = "cybersecurity_attacks.csv"          # ou "cybersecurity_attacks_40000.csv"
TOTAL_RECORDS = 40000                        # mets None pour tout le fichier
CHUNKS = 8
PER_CHUNK = 5000

def main():
    with open(INPUT, newline="", encoding="utf-8", errors="replace") as f:
        reader = csv.DictReader(f)
        fieldnames = reader.fieldnames
        if not fieldnames:
            raise SystemExit("ERROR: header introuvable")

        rows = reader
        if TOTAL_RECORDS is not None:
            rows = islice(rows, TOTAL_RECORDS)

        outs = []
        writers = []
        for i in range(CHUNKS):
            fo = open(f"chunk_{i}.csv", "w", newline="", encoding="utf-8")
            w = csv.DictWriter(
                fo,
                fieldnames=fieldnames,
                quoting=csv.QUOTE_MINIMAL,
                lineterminator="\n"
            )
            w.writeheader()
            outs.append(fo)
            writers.append(w)

        n = 0
        for row in rows:
            cid = n // PER_CHUNK
            if cid >= CHUNKS:
                break
            writers[cid].writerow(row)
            n += 1

        for fo in outs:
            fo.close()

        print(f"OK: {n} records écrits en {CHUNKS} chunks ({PER_CHUNK} chacun)")
        if n != CHUNKS * PER_CHUNK:
            print("WARN: pas exactement 40000 records — vérifie le fichier source.")

if __name__ == "__main__":
    main()
