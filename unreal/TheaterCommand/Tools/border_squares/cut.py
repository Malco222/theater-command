#!/usr/bin/env python3
"""Cuts the campaign map's border lines out of the game's own sources for border_test.cpp, so that what is tried is what
the game runs: the functions as they stand in CampaignMapActor.cpp, the members they use as they stand in the header, and
the two records of the chart from CampaignMapData.h. Two numbers are made the test's to set: how many points a square
holds, and how far from the seam the twin goes. Anything that is no longer found ends it.
Usage: cut.py <Source/TheaterCommand> <folder for the pieces>"""
import re
import sys
from pathlib import Path

source, out = Path(sys.argv[1]), Path(sys.argv[2])
actor = (source / 'Campaign/CampaignMapActor.cpp').read_text(encoding='utf-8')
header = (source / 'Campaign/CampaignMapActor.h').read_text(encoding='utf-8')
chart = (source / 'Campaign/CampaignMapData.h').read_text(encoding='utf-8')


def one(text: str, start: str, end: str, whole: bool = True) -> str:
    """From the one place that reads `start` to the first `end` after it, `end` with it."""
    if text.count(start) != 1:
        sys.exit(f'cut.py: {text.count(start)} places, not one, read: {start}')
    at = text.index(start)
    to = text.index(end, at + len(start) - (1 if whole else 0)) + len(end)
    return text[at:to]


def function(name: str) -> str:
    found = re.findall(r'^(?:[\w:<>*&]+ )+ACampaignMapActor::' + name + r'\(', actor, re.M)
    if len(found) != 1:
        sys.exit(f'cut.py: {len(found)} functions, not one, are called {name}')
    return one(actor, found[0], '\n}\n')


def switch(name: str) -> str:
    return 'namespace\n{\n\t' + one(actor, f'TAutoConsoleVariable<int32> {name}(', ');\n') + '}\n'


def number(line: str, now: str) -> str:
    if actor.count(line) != 1:
        sys.exit(f'cut.py: no line reads: {line}')
    return now + '\n'


seam = function('KeepSeamTwins')
pieces = [
    one(actor, 'struct FCampaignMeshBuffers\n', '\n};\n'),
    switch('CVarOverSeam'), switch('CVarBordersSquares'),
    'double KeptSquare = ' + re.search(r'const double KeptSquare = ([\d.]+);', actor).group(1) + ';\n',
    number('\tconst double SeamSight = 1700.0;\n', 'double SeamSight = 1700.0;'),
    number('\tconst int32 BorderSquareMost = 32768;\n', 'int32 BorderSquareMost = 32768;'),
]
for name in ['WrapX', 'OverSeam', 'MapToWorld', 'SurfacePointOver', 'SurfacePointKept', 'ForgetKeptPoints', 'LayOverSeam', 'SeamLaidAgain']:
    pieces.append(function(name))
pieces.append(seam)
for name in ['BuildBorders', 'LearnBorderEdges', 'BuildBordersKept', 'KeepBorderScale', 'AddBorderEdge', 'SetBordersInSquares', 'SquareBorderEdges',
             'BuildBordersInSquares', 'ForgetBorderEdges']:
    pieces.append(function(name))
out.mkdir(parents=True, exist_ok=True)
(out / 'map_cut.inl').write_text('\n'.join(pieces), encoding='utf-8')

# (every model that the seam's keeper looks at besides the borders: none of them is there)
others = sorted(set(re.findall(r'\b(\w+Mesh)\.Get\(\)', seam)) - {'BorderMesh'})
members = [
    one(header, '\tmutable TMap<FIntPoint, TMap<FVector, FVector>> KeptPoints;\n', '\tvoid ForgetKeptPoints(const FBox2D& Box);\n'),
    one(header, '\tTArray<int32> BorderAcross; ', '\tvoid BuildBordersInSquares();\n'),
    one(header, '\tvoid LayOverSeam(UProceduralMeshComponent* Of);\n', '\tvoid KeepSeamTwins();\n'),
    one(header, '\tTArray<TObjectPtr<UProceduralMeshComponent>> SeamLaid; ', '\n'),
    one(header, '\tTArray<TObjectPtr<UProceduralMeshComponent>> SeamTwins; ', '\n'),
    one(header, '\tTArray<uint32> SeamStamps; ', '\n'),
    one(header, '\tTArray<uint32> SeamCounts; ', '\n'),
    ''.join(f'\tTObjectPtr<UProceduralMeshComponent> {name};\n' for name in others),
]
(out / 'map_members.inl').write_text('\n'.join(members), encoding='utf-8')
(out / 'chart_records.inl').write_text(one(chart, 'struct FCampaignNation\n', '\n};\n') + '\n' + one(chart, 'struct FCampaignRegion\n', '\n};\n'), encoding='utf-8')
