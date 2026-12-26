#!/usr/bin/env python
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Tank Director contributors

"""Compare all SMX sections, permitting only compiler date/time and container compression."""
import json
import sys
import zlib
from pathlib import Path
from smx_sections import digest, parse, normalized


def load(path):
    raw = Path(path).read_bytes()
    parts = parse(raw)
    return dict(path=path, file_size=len(raw), sha256=digest(raw), version=0x102, table_offset=24,
                compression="zlib" if raw[6] else "none", image_size=sum(map(len, parts.values())),
                normalized=normalized(parts),
                sections=[dict(name=k, size=len(v), data=v, sha256=digest(v)) for k, v in parts.items()])


def print_sections(info):
    print('%s' % info['path'])
    print('  file %d bytes, sha256 %s' % (info['file_size'], info['sha256']))
    print('  version 0x%04X, section table 0x%X, payload %s, image %d bytes'
          % (info['version'], info['table_offset'], info['compression'], info['image_size']))
    w = max(len(s['name']) for s in info['sections'])
    print('  %-*s  %10s  %s' % (w, 'section', 'bytes', 'sha256'))
    for s in info['sections']:
        print('  %-*s  %10d  %s' % (w, s['name'], s['size'], s['sha256']))


def main(argv):
    if len(argv) == 3 and argv[1] == '--sections':
        print_sections(load(argv[2]))
        return 0
    as_json = len(argv) == 4 and argv[3] == '--json'
    if (len(argv) != 3 and not as_json) or argv[1].startswith('--') or argv[2].startswith('--'):
        print("compare-smx.py --sections FILE | A B [--json]", file=sys.stderr)
        return 2
    a = load(argv[1])
    b = load(argv[2])

    print('A: %s' % a['path'])
    print('   file %d, sha256 %s' % (a['file_size'], a['sha256']))
    print('B: %s' % b['path'])
    print('   file %d, sha256 %s' % (b['file_size'], b['sha256']))
    print('   payload: A=%s B=%s' % (a['compression'], b['compression']))
    print('')

    by_a = {s['name']: s for s in a['sections']}
    by_b = {s['name']: s for s in b['sections']}
    order = [s['name'] for s in a['sections']]
    order += [n for n in by_b if n not in order]

    rows = []
    all_equal = True
    for name in order:
        sa, sb = by_a.get(name), by_b.get(name)
        if sa is None or sb is None:
            all_equal = False
            rows.append((name, sa['size'] if sa else 0, sb['size'] if sb else 0,
                         sa['sha256'] if sa else '-', sb['sha256'] if sb else '-', False))
            continue
        equal = sa['data'] == sb['data']
        if not equal:
            all_equal = False
        rows.append((name, sa['size'], sb['size'], sa['sha256'], sb['sha256'], equal))

    w = max(len(r[0]) for r in rows)
    print('%-*s  %10s  %10s  %5s  %s' % (w, 'section', 'A bytes', 'B bytes', 'same', 'sha256(A)'))
    print('-' * (w + 2 + 10 + 2 + 10 + 2 + 5 + 2 + 64))
    for name, sa, sb, ha, hb, equal in rows:
        print('%-*s  %10d  %10d  %5s  %s' % (w, name, sa, sb, 'YES' if equal else 'no', ha))

    payload_equal = all(
        by_a[n]['data'] == by_b[n]['data']
        for n in ('.code', '.data')
        if n in by_a and n in by_b
    )

    print('')
    print('all sections identical  : %s' % ('YES' if all_equal else 'NO'))
    print('.code + .data identical : %s' % ('YES' if payload_equal else 'NO'))
    for name, sa, sb, ha, hb, equal in rows:
        if not equal and ha != '-' and hb != '-':
            print('  differing %s: %s vs %s' % (name, ha[:16], hb[:16]))

    equivalent = a["normalized"] == b["normalized"]
    if as_json:
        print('')
        print(json.dumps({
            'a': {'path': a['path'], 'size': a['file_size'], 'sha256': a['sha256']},
            'b': {'path': b['path'], 'size': b['file_size'], 'sha256': b['sha256']},
            'sections': [
                {'name': n, 'a_size': x, 'b_size': y, 'a_sha256': p, 'b_sha256': q, 'equal': e}
                for n, x, y, p, q, e in rows
            ],
            'all_sections_equal': all_equal,
            'code_and_data_equal': payload_equal,
            'normalized_sections_equal': equivalent,
        }, indent=2))

    print("all normalized sections identical (PlVers date/time excluded):", equivalent)
    return 0 if equivalent else 1


if __name__ == '__main__':
    try:
        sys.exit(main(sys.argv))
    except (ValueError, OSError, zlib.error) as exc:
        print('error: %s' % exc, file=sys.stderr)
        sys.exit(3)
