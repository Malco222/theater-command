"""The pieces of the game's own files that laid_test.cpp plays: LayField and LayThings with the meshes they make, cut from
Battle/LandBattle.cpp as it stands, and the class they are of. Every header of the engine's they ask for is laid_stub.h.
    python3 -I laid_cut.py <Source/TheaterCommand> <out folder> [another LandBattle.cpp]"""
import os
import re
import sys

src, out = sys.argv[1:3]
text = open(sys.argv[3] if len(sys.argv) > 3 else f'{src}/Battle/LandBattle.cpp', encoding='utf8').read()


def body(start):
    """From start (its own line's text) to the brace that closes it."""
    assert text.count('\n' + start) == 1, (start, text.count('\n' + start))
    at = text.index('\n' + start) + 1
    end = text.index('\n' + re.match(r'\t*', start).group() + '}', at)
    return text[at:text.index('\n', end + 1) + 1]


def between(start, stop):
    at = text.index(start)
    return text[at:text.index(stop, at)]


parts = [body('\tstatic FString Wide('), body('\tstatic double Seconds()'), body('\tstatic FColor ThinColour('), body('\tstatic void FromField('),
         between('\t/** A thing\'s level of detail past its near one', '\t/** A footprint shade (LandShade'),
         between('\t/** A point of the ground\'s mesh as Unreal takes it', '\t/**\n\t * Which of a battle model\'s triangle corners'),
         body('\tstatic FTransform PlacedAt('), body('\tstatic bool IsClutter('), body('\tstatic UProceduralMeshComponent* NewMesh(')]
os.makedirs(f'{out}/cut/Battle', exist_ok=True)
with open(f'{out}/cut/cut_parts.inl', 'w', encoding='utf8') as f:
    f.write('\n'.join(parts))
with open(f'{out}/cut/cut_lay.inl', 'w', encoding='utf8') as f:
    f.write('\n'.join(body(b) for b in ('void ALandBattle::LayField()', 'int32 ALandBattle::ShadeOf(', 'void ALandBattle::LayThings()')))
# (nothing here is called through the class's table, so it has none)
head = open(f'{src}/Battle/LandBattle.h', encoding='utf8').read()
with open(f'{out}/cut/Battle/LandBattle.h', 'w', encoding='utf8') as f:
    f.write(re.sub(r'\bvirtual ', '', head).replace(' override;', ';').replace('\nprivate:', '\npublic:'))
for name in ('Battle/LandBattle.h', 'Battle/StraightMesh.h', 'Battle/StraightMesh.cpp'):
    for asked in re.findall(r'#include "([^"]+)"', open(f'{src}/{name}', encoding='utf8').read()):
        if not asked.startswith('Battle/'):
            os.makedirs(os.path.dirname(f'{out}/engine/{asked}') or f'{out}/engine', exist_ok=True)
            with open(f'{out}/engine/{asked}', 'w') as f:
                f.write('#pragma once\n#include "laid_stub.h"\n')
