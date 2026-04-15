#!/usr/bin/env python3
import csv
import sys

# Lire le fichier original
with open('cybersecurity_attacks.csv', 'r', encoding='utf-8', errors='replace') as f_in:
    reader = csv.DictReader(f_in)
    rows = list(reader)

print(f"Total de lignes lues : {len(rows)}")

# Diviser en 8 chunks de 5000 lignes
chunk_size = 5000
for i in range(8):
    start = i * chunk_size
    end = start + chunk_size
    chunk_rows = rows[start:end]
    
    filename = f'chunk_{i}.csv'
    with open(filename, 'w', newline='', encoding='utf-8') as f_out:
        if chunk_rows:
            writer = csv.DictWriter(f_out, fieldnames=reader.fieldnames)
            writer.writeheader()
            writer.writerows(chunk_rows)
    
    print(f"Créé {filename} avec {len(chunk_rows)} lignes")

print("\nVérification des types d'attaques:")
from collections import Counter
attack_types = Counter()
for row in rows:
    attack_type = (row.get('Attack Type') or '').strip()
    attack_types[attack_type] += 1

for atype, count in attack_types.most_common():
    print(f"  {atype or '(vide)'}: {count}")
