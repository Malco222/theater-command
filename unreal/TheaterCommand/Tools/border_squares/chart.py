#!/usr/bin/env python3
"""Writes the campaign's chart for border_test.cpp as plain numbers, province by province in the order the game reads them
(FCampaignMapData::LoadMap): its number, who holds it in 1939, its neighbours, its outlines.
Usage: chart.py <the repository> <world or europe> <file to write>"""
import json
import sys
from pathlib import Path

root, which, out = Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3])
home = json.loads((root / 'src/generated/campaign-map.json').read_text(encoding='utf-8'))
regions, west, east = home['regions'], 0.0, float(home['width'])
if which == 'world':
    whole = json.loads((root / 'src/generated/world-whole.json').read_text(encoding='utf-8'))
    regions = regions + whole['regions']
    west, east = float(whole['frame']['x0']), float(whole['frame']['x1'])
lines = [f'{len(regions)} {home["width"]} {home["height"]} {west!r} {east!r}']
for region in regions:
    rings = [polygon[0] for polygon in region['polys'] if polygon and len(polygon[0]) >= 3]
    near = region['nb']
    lines.append(f'{region["id"]} {region["owner"]} {len(near)} ' + ' '.join(map(str, near)) + f' {len(rings)}')
    for ring in rings:
        lines.append(f'{len(ring)} ' + ' '.join(f'{x!r} {y!r}' for x, y in (point[:2] for point in ring)))
out.write_text('\n'.join(lines) + '\n', encoding='utf-8')
