#!/usr/bin/env python3
"""Cuts out of the game's own sources the pieces Tools/rules_ahead/session_proof.cpp is built on, so that the proof
runs the game's text and no copy of it:

  cut.py <Source/TheaterCommand> <folder to write into>            today's sources
  cut.py --self <CampaignSession.cpp of today> <folder>             Prepare as it was before tc.Speed.RulesAhead:
                                                                    today's PrepareWith with its three lines put back
  cut.py --before <CampaignSession.cpp as it was> <folder>          the same, out of a file from before the switch

Today's: FChartChoice (CampaignMapData.h), FCampaignMapData::ChartForeseen (CampaignMapData.cpp), and out of
CampaignSession.cpp the switch with what it keeps, and BeginRulesAhead, DropRulesAhead, Prepare and PrepareWith whole.
It stops, saying which, where a piece is not found exactly once: the sources have changed and the proof with them.

PrepareWith is Prepare as it was but for three lines (its name, the host it starts on, the map it is told). --self puts
those three back and stops where the two things PrepareWith is handed are used anywhere else in it: then it is no
longer the old start on another host, and the proof has to be thought through again."""
import re
import sys

# (today's line, and the line it was)
THREE = (
    ('bool FCampaignSession::PrepareWith(TUniquePtr<FRulesHost>&& Begun, const FChartChoice& Chart, FString& OutError)',
     'bool FCampaignSession::Prepare(FString& OutError)'),
    ('\tHost = Begun.IsValid() ? MoveTemp(Begun) : MakeUnique<FRulesHost>(); // (tc.Speed.RulesAhead: the one told ahead, where there is one)',
     '\tHost = MakeUnique<FRulesHost>();'),
    ('\tconst FChartChoice& Laid = Chart; // (FCampaignMapData::ChartChoice; told before the table, tc.Speed.RulesAhead, the map it is about to lay)',
     '\tconst FChartChoice& Laid = FCampaignMapData::ChartChoice();'),
)


def between(text, first, last, what, keep_last=False):
    """The lines from the one that is `first` up to the one that is `last` (left out unless keep_last)."""
    lines = text.split('\n')
    starts = [i for i, line in enumerate(lines) if line == first]
    if len(starts) != 1:
        sys.exit('cut.py: %s: the line "%s" stands %d times, not once' % (what, first, len(starts)))
    for j in range(starts[0] + 1, len(lines)):
        if lines[j] == last:
            return '\n'.join(lines[starts[0]:j + (1 if keep_last else 0)]) + '\n'
    sys.exit('cut.py: %s: no line "%s" after "%s"' % (what, last, first))


def main():
    if len(sys.argv) == 4 and sys.argv[1] == '--self':
        session = open(sys.argv[2], encoding='utf-8').read()
        lines = between(session, THREE[0][0], 'TArray<FStartGroup> FCampaignSession::Starts()', 'PrepareWith').split('\n')
        for now, was in THREE:
            if lines.count(now) != 1:
                sys.exit('cut.py: PrepareWith has the line "%s" %d times, not once' % (now, lines.count(now)))
            lines[lines.index(now)] = was
        for at, line in enumerate(lines):
            if re.search(r'\b(Begun|Chart)\b', line):
                sys.exit('cut.py: PrepareWith uses what it is handed in a fourth place (line %d of it: %s)' % (at + 1, line.strip()))
        open(sys.argv[3] + '/cut_before_start.inc', 'w', encoding='utf-8').write('\n'.join(lines))
        return
    if len(sys.argv) == 4 and sys.argv[1] == '--before':
        session = open(sys.argv[2], encoding='utf-8').read()
        if 'PrepareWith' in session or 'RulesAhead' in session:
            sys.exit('cut.py: %s already has tc.Speed.RulesAhead in it: it is not the session as it was before' % sys.argv[2])
        cut = between(session, 'bool FCampaignSession::Prepare(FString& OutError)', 'TArray<FStartGroup> FCampaignSession::Starts()', 'Prepare as it was')
        open(sys.argv[3] + '/cut_before_start.inc', 'w', encoding='utf-8').write(cut)
        return
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    source, out = sys.argv[1], sys.argv[2]
    header = open(source + '/Campaign/CampaignMapData.h', encoding='utf-8').read()
    data = open(source + '/Campaign/CampaignMapData.cpp', encoding='utf-8').read()
    session = open(source + '/Campaign/CampaignSession.cpp', encoding='utf-8').read()
    pieces = {
        'cut_chart_choice.inc': between(header, 'struct FChartChoice', '};', 'FChartChoice', keep_last=True),
        'cut_chart_foreseen.inc': between(data, 'FChartChoice FCampaignMapData::ChartForeseen()', '}', 'ChartForeseen', keep_last=True),
        'cut_session_names.inc': between(session, '\t/** (Loading, 25 December 2026: see FCampaignSession::BeginRulesAhead.) */', '\tdouble RulesBegunAt = 0.0;', 'the switch and what it keeps', keep_last=True),
        'cut_session_start.inc': between(session, 'void FCampaignSession::BeginRulesAhead()', 'TArray<FStartGroup> FCampaignSession::Starts()', 'the start of the rules'),
    }
    start = pieces['cut_session_start.inc']
    for name in ('void FCampaignSession::DropRulesAhead()', 'bool FCampaignSession::Prepare(FString& OutError)',
                 'bool FCampaignSession::PrepareWith(TUniquePtr<FRulesHost>&& Begun, const FChartChoice& Chart, FString& OutError)'):
        if start.count('\n' + name + '\n') != 1:
            sys.exit('cut.py: "%s" does not stand once between BeginRulesAhead and Starts' % name)
    for name, text in pieces.items():
        open(out + '/' + name, 'w', encoding='utf-8').write(text)


main()
