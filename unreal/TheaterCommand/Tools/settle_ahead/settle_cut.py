"""The pieces of the game's own files that settle_test.cpp plays: how a land battle's torn ground settles, cut from
Battle/LandBattle.cpp and Battle/LandBattleState.h as they stand (what the pieces stand on is quick_field's laid_cut.py's).
    python3 -I settle_cut.py <Source/TheaterCommand> <out folder>"""
import sys

src, out = sys.argv[1:3]
battle = open(f'{src}/Battle/LandBattle.cpp', encoding='utf8').read()
state = open(f'{src}/Battle/LandBattleState.h', encoding='utf8').read()


def body(text, start, close):
    """From start (its own line's text) to the line that closes it."""
    assert text.count('\n' + start) == 1, (start, text.count('\n' + start))
    at = text.index('\n' + start) + 1
    return text[at:text.index(f'\n{close}\n', at) + len(close) + 2]


with open(f'{out}/cut/cut_ahead.inl', 'w', encoding='utf8') as f:
    f.write(body(state, 'struct FLandTornAhead\n', '};'))
with open(f'{out}/cut/cut_settle.inl', 'w', encoding='utf8') as f:
    f.write('\n'.join(body(battle, start, '}') for start in ('const LandField::ThinPaint* ALandBattle::ThinOf(', 'void ALandBattle::TornChanged(',
        'TSharedPtr<FLandTornAhead, ESPMode::ThreadSafe> ALandBattle::TornMadeAhead(', 'void ALandBattle::SettleTorn()')))
