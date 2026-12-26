#!/usr/bin/env python3
"""Cuts out of the game's own sources the pieces Tools/continue_ahead/proof.cpp is built on, so that the proof runs
the game's text and no copy of it:

  cut.py <Source/TheaterCommand> <folder to write into>             today's sources
  cut.py --before <Source/TheaterCommand as it was> <folder>        the same pieces out of sources from before
                                                                    tc.Speed.ContinueAhead (the ones that were there)

Today's, out of Campaign/CampaignSession.cpp: JsonQuote, ShipWarSwitches, the switch, ReadSaveChart, PeekChart and
Load whole, the first lines of SettleOrder (what it waits for before it looks at an order), and everything the saved
war told ahead is made of (FSaveAhead to DropSaveAhead). Out of CampaignSession.h: what the session declares for it.
Out of CampaignView.h: FSaveChart. Out of CampaignGameMode.cpp and .h: FitsTable, FitsPeeked, ContinueCampaign,
ReadSavedCampaign and ContinueAhead whole, with what the game mode declares for them. Out of
CampaignPlayerController.cpp: the lines of its tick that ask for it.

It stops, saying which, where a piece is not found exactly once: the sources have changed and the proof with them.
And it stops where one of the things the proof takes on trust has gone from the text: a new war dropping what is kept
(Begin), and the destructor waiting for the thread."""
import sys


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


def follows(text, first, then, within, what):
    """Stops unless a line with `then` in it comes within `within` lines after the one line that is `first`."""
    lines = text.split('\n')
    starts = [i for i, line in enumerate(lines) if line == first]
    if len(starts) != 1:
        sys.exit('cut.py: %s: the line "%s" stands %d times, not once' % (what, first, len(starts)))
    if not any(then in line for line in lines[starts[0] + 1:starts[0] + 1 + within]):
        sys.exit('cut.py: %s: "%s" no longer comes within %d lines of "%s"' % (what, then, within, first))


def read(path):
    return open(path, encoding='utf-8').read()


def main():
    before = len(sys.argv) == 4 and sys.argv[1] == '--before'
    if not before and len(sys.argv) != 3:
        sys.exit(__doc__)
    source, out = sys.argv[-2], sys.argv[-1]
    session = read(source + '/Campaign/CampaignSession.cpp')
    mode = read(source + '/Campaign/CampaignGameMode.cpp')
    view = read(source + '/Campaign/CampaignView.h')
    pieces = {
        'cut_save_chart.inc': between(view, 'struct FSaveChart', '};', 'FSaveChart', keep_last=True),
        'cut_json_quote.inc': between(session, '\t/** Text as a JSON string, quotes and all, for handing to the rules as an argument. */', '\t}', 'JsonQuote', keep_last=True),
        'cut_ship_switches.inc': between(session, '\tvoid ShipWarSwitches(FRulesHost& Host, FString& Json)', '\t}', 'ShipWarSwitches', keep_last=True),
    }
    if before:
        if 'ContinueAhead' in session or 'ContinueAhead' in mode:
            sys.exit('cut.py: %s already has tc.Speed.ContinueAhead in it: it is not the game as it was before' % source)
        pieces['cut_peek_load.inc'] = (between(session, 'FSaveChart FCampaignSession::PeekChart(const FString& SaveText)', '}', 'PeekChart as it was', keep_last=True)
                                       + '\n' + between(session, 'bool FCampaignSession::Load(const FString& SaveText)', '}', 'Load as it was', keep_last=True))
        pieces['cut_mode_fits.inc'] = between(mode, 'bool ACampaignGameMode::FitsTable(const FString& Text, FString& Why, FString* OutChart)', 'void ACampaignGameMode::SaveCampaign(bool bAside)', 'FitsTable as it was')
        pieces['cut_mode_continue.inc'] = between(mode, 'bool ACampaignGameMode::ContinueCampaign(FString& Why)', 'void ACampaignGameMode::FitSavedWars(TArray<FSavedWar>& Wars)', 'ContinueCampaign as it was')
    else:
        header = read(source + '/Campaign/CampaignSession.h')
        mode_header = read(source + '/Campaign/CampaignGameMode.h')
        controller = read(source + '/Campaign/CampaignPlayerController.cpp')
        pieces.update({
            'cut_switch.inc': between(session, '\t/** (Loading, 25 December 2026: see FCampaignSession::BeginSaveAhead.) */', '\t\tECVF_Default);', 'the switch', keep_last=True),
            'cut_read_chart.inc': between(session, "\t/** What TC.peekChart answered, read: PeekChart's, and the one kept ahead (tc.Speed.ContinueAhead, SaveAheadPeeked). */", '\t}', 'ReadSaveChart', keep_last=True),
            'cut_peek_load.inc': between(session, 'FSaveChart FCampaignSession::PeekChart(const FString& SaveText)', '}', 'PeekChart', keep_last=True)
                                 + '\n' + between(session, 'bool FCampaignSession::Load(const FString& SaveText)', '}', 'Load', keep_last=True),
            'cut_settle_order.inc': between(session, 'void FCampaignSession::SettleOrder()', '\tif (!Aside.IsValid())', 'what SettleOrder waits for first'),
            'cut_save_ahead.inc': between(session, '// ---- (Loading, 25 December 2026: tc.Speed.ContinueAhead) The saved war told to the rules from the opening screen ----', 'void FCampaignSession::WaitSceneAsk()', 'the saved war told ahead'),
            'cut_session_public.inc': between(header, '\tstatic int32 ContinueAheadWish();', '\tbool HasSaveAhead() const { return SaveAhead.IsValid(); }', "the session's declarations", keep_last=True),
            'cut_session_private.inc': between(header, '\tstruct FSaveAhead;', '\tvoid DropSaveAhead(const TCHAR* Why);', "the session's own declarations", keep_last=True),
            'cut_mode_fits.inc': between(mode, 'bool ACampaignGameMode::FitsTable(const FString& Text, FString& Why, FString* OutChart)', 'void ACampaignGameMode::SaveCampaign(bool bAside)', 'FitsTable and FitsPeeked'),
            'cut_mode_continue.inc': between(mode, 'bool ACampaignGameMode::ContinueCampaign(FString& Why)', 'void ACampaignGameMode::FitSavedWars(TArray<FSavedWar>& Wars)', 'ContinueCampaign, ReadSavedCampaign and ContinueAhead'),
            'cut_mode_private.inc': between(mode_header, '\tbool FitsTable(const FString& Text, FString& Why, FString* OutChart = nullptr);', '\tint32 ContinueAheadStep = 0;', "the game mode's declarations", keep_last=True),
            'cut_tick.inc': between(controller, '\t// (tc.Speed.ContinueAhead, 0 as it comes.) While the opening screen stands with a saved campaign on offer, its own', '\t}', "the controller's tick", keep_last=True),
        })
        for name in ('bool ACampaignGameMode::ReadSavedCampaign(FString& Why)', 'void ACampaignGameMode::ContinueAhead(bool bRunOfSteps)'):
            if pieces['cut_mode_continue.inc'].count('\n' + name + '\n') != 1:
                sys.exit('cut.py: "%s" does not stand once between ContinueCampaign and FitSavedWars' % name)
        if pieces['cut_mode_fits.inc'].count('\nbool ACampaignGameMode::FitsPeeked(const FSaveChart& Peeked, const FString& Text, FString& Why, FString* OutChart) const\n') != 1:
            sys.exit('cut.py: FitsPeeked does not stand once between FitsTable and SaveCampaign')
        # What the proof takes on trust, since it has stand-ins for them: still in the text.
        follows(session, 'bool FCampaignSession::Begin(const FString& Human, int32 From, const FString& ViewMode, int32 Seed, FString& OutError, const FString& Level, const FString& Depth, int32 History, bool bFirstCommand)',
                'DropSaveAhead(', 24, 'a new war drops what was told ahead')
        follows(session, 'FCampaignSession::~FCampaignSession()', 'SaveAheadRun.Wait();', 24, 'the session waits for the thread before it goes')
        follows(mode_header, '\tbool ContinueCampaign(FString& Why);', '\tvoid ContinueAhead(bool bRunOfSteps);', 10, "the game mode's ContinueAhead")
    for name, text in pieces.items():
        open(out + '/' + name, 'w', encoding='utf-8').write(text)


main()
