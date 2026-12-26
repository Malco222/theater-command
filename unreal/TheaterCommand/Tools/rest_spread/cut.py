#!/usr/bin/env python3
"""Cuts out of the game's own sources the functions Tools/rest_spread/proof.cpp is built on, so that the proof runs the
game's text and no copy of it:

  cut.py <Source/TheaterCommand> <folder to write into>

Out of Campaign/CampaignPlayerController.cpp: the switch, ShowWar and everything from ShowWarRest to TellMonthLaid whole,
Later and FinishAnswer whole, the lines of PlayerTick that run a step of the list and those that see to the map, the lines
of LayWatchedStep that lay a stop of the tour, and the lines of FinishMonth that lay the month. Out of its header: what the
controller declares for them. Out of Campaign/CampaignMapActor.cpp: RecolourRiversOrOwe, LayInParts, LayRiverInksOwed
and DrawsBordersNow whole, the two places of UpdateForCamera that wait for the parts, and the one that draws the borders.
It stops, saying which, where a piece is not found exactly once: the sources have changed and the proof with them."""
import os
import sys


def once(text, first, last, what):
    """From the one place that reads `first` to the end of the first `last` after it."""
    if text.count(first) != 1:
        sys.exit('cut.py: %s: "%s" stands %d times, not once' % (what, first.strip()[:90], text.count(first)))
    start = text.index(first)
    end = text.find(last, start + len(first))
    if end < 0:
        sys.exit('cut.py: %s: no "%s" after it' % (what, last.strip()))
    return text[start:end + len(last)]


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    source, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    read = lambda name: open(source + '/Campaign/' + name, encoding='utf-8').read()
    controller, header, table = read('CampaignPlayerController.cpp'), read('CampaignPlayerController.h'), read('CampaignMapActor.cpp')
    of = 'void ACampaignPlayerController::'
    pieces = {
        'switch.inc': once(controller, '\tTAutoConsoleVariable<int32> CVarRestSpread(', 'constexpr double RestFrame = 0.008;\n', 'the switch'),
        'declared.inc': once(header, '\tstatic constexpr int32 RestParts = ', '\tvoid TellMonthLaid();\n', 'what the controller declares'),
        'show_war.inc': once(controller, of + 'ShowWar(const FCampaignView& View', '\n}\n', 'ShowWar'),
        'rest.inc': once(controller, of + 'ShowWarRest(const FCampaignView& View)', 'FrameBegan = Now;\n}\n', 'ShowWarRest to TellMonthLaid'),
        'later.inc': once(controller, of + 'Later(TFunction<void()>&& Step)', '\n}\n', 'Later'),
        'finish.inc': once(controller, of + 'FinishAnswer()', '\n}\n', 'FinishAnswer'),
        'tell.inc': once(controller, '\tTellMonthLaid(); //', '\n', 'PlayerTick telling the month'),
        'step.inc': once(controller, '\tif (Afterwards.Num() > 0)\n\t{\n\t\tTHEATER_SPEED_SCOPE(AnswerStep);', '\n\t}\n', 'PlayerTick running a step'),
        'stop.inc': once(controller, '\tconst bool bRestLater = SpreadsRest()', '\tRestStop = bRestLater ? WatchIndex - 1 : INDEX_NONE;\n', 'LayWatchedStep laying a stop'),
        'camera.inc': once(controller, '\tconst bool bBordersNow = ', '\n\t}\n', 'PlayerTick drawing the borders'),
        'tick_borders.inc': once(table, '\tif (BordersDue != 0 && GFrameCounter >= BordersDue)\n', '\n\t}\n', 'UpdateForCamera drawing the borders'),
        'month.inc': once(controller, '\tMonthLaid = FMonthLaid();\n\tMonthLaid.bOn = !bScripted;\n\tShowWar(', 'TheaterSpeed::MonthSpread());\n', 'FinishMonth laying the month'),
        'map.inc': '\n'.join([
            once(table, 'bool ACampaignMapActor::RecolourRiversOrOwe()', '\n}\n', 'RecolourRiversOrOwe'),
            once(table, 'bool ACampaignMapActor::DrawsBordersNow() const', '\n}\n', 'DrawsBordersNow'),
            once(table, 'void ACampaignMapActor::LayInParts(bool bParts)', '\n}\n', 'LayInParts'),
            once(table, 'void ACampaignMapActor::LayRiverInksOwed()', '\n}\n', 'LayRiverInksOwed')]),
        'tick_rivers.inc': once(table, '\tif (bRiverInksOwed && GFrameCounter > ', '\n\t}\n', 'UpdateForCamera laying what is owed'),
        'tick_works.inc': once(table, '\t\tif (GFrameCounter > InPartsUntil && LastWorks.Num() > 0', '\n\t\t}\n', "UpdateForCamera tending the factories"),
    }
    for name, text in pieces.items():
        with open(os.path.join(out, name), 'w', encoding='utf-8') as file:
            file.write(text)


main()
