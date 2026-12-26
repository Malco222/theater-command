#!/usr/bin/env python3
"""Cuts the way the campaign map's ground is laid in tiles out of the game's own CampaignMapActor.h and .cpp, for
land_tiles_test.cpp to build and run without the engine: cut.py <CampaignMapActor.h> <CampaignMapActor.cpp> <out folder>.
A line that is not found is a fault."""
import sys

header, source, out = open(sys.argv[1]).read(), open(sys.argv[2]).read(), sys.argv[3]


def between(text, start, end):
    if text.count(start) != 1:
        sys.exit(f'cut.py: {text.count(start)} times, not once: {start}')
    a = text.index(start)
    return text[a:text.index(end, a + len(start)) + len(end)]


def write(name, *parts):
    open(f'{out}/{name}', 'w').write('\n'.join(parts) + '\n')


write('land_sheet.inc', between(header, '\tstruct FLandSheet\n', '\n\t};\n'))
write('land_tiles.inc',
      between(source, '\tconstexpr int32 TileQuads = ', ';\n').strip(),
      between(source, '\tuint64 LandKey(', '\n\t}\n') if '\tuint64 LandKey(' in source else '',
      *[between(source, start, '\n}\n') for start in (
          'FVector ACampaignMapActor::MapToWorld(double X, double Y, double Height) const\n',
          'FVector2D ACampaignMapActor::WorldToMap(',
          'int32 ACampaignMapActor::TurnFor(',
          'void ACampaignMapActor::LevelLand(',
          'bool ACampaignMapActor::LandTileHasLand(',
          'bool ACampaignMapActor::UpdateLand(')])
