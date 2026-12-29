"""Recover original GT3 and GT4 boundaries without modifying the VAR1 meshes."""
import csv
from variants import models, parts, sections, out

def export():
    variants = {kind: (data, offsets, bones)
                for kind, data, _, offsets, bones in models()}
    rows = []
    with (out / 'variant-index.tsv').open(encoding='ascii') as table:
        for record in csv.DictReader(table, delimiter='\t'):
            token, kind, v = map(int,(record['token'], record['type'], record['variant']))
            data, offsets, n = variants[kind]
            binding = parts(kind, v, n)
            assert int(record['bones']) == n and token == 0x10000 + kind*256 + v
            assert record['segments'] == ' '.join(f'{a}/{b}' for a,b in binding)
            for i, (_, _, _, _, _, _, counts) in enumerate(sections(data, offsets, binding)):
                rows.append((token, i, counts & 65535, counts >> 16))
    with (out / 'primitive-counts.tsv').open('w', encoding='ascii', newline='') as dest:
        csv.writer(dest, delimiter='\t', lineterminator='\n').writerows(rows)
    print(len(rows), 'bone layouts')

if __name__ == '__main__':
    export()
