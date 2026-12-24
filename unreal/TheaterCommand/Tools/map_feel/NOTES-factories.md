# Factories that stand out on the campaign map: what to run on the Mac (rows `factorysign` and `bigworks`)

No content step: no new material. The C++ build alone, with one new picture beside the others (`Content/CityGlance/glance-works.png`, read as a loose file). No import, no rules bundle.

Both rows ship ON by Brian's pick of 24 December 2026, "Factory signs and smoking factories", which holds "only if it looks right and the map moves as smoothly as now on your
MacBook Air". They are two rows so that one can stay without the other. His pick also says: "If the map gets slower on your Mac, the smoking factories stay out." So a slower map sets
`bigworks` to false in Release2Ship.cpp and leaves `factorysign`. Tell the thread "Upgrade campaign map graphics" either way, so that Brian hears it.

What they do:
- `factorysign`: a stamped plate with a works on it and a number, to the right of a town's name (under it where there is no room). Gold is the player's, red a country's he is at war with,
  grey anyone else's. "3/5" says that two of five are out of use, only where the rules let him know: the plate keeps its metal under the 3 and is burnt dark behind it, and all of it where none works. From high up a town of two or more keeps it where its name is hidden. The notches on
  the number tag's foot go.
- `bigworks`: one brick hall with a tall chimney for each factory (six at most, the sign has the true number), in a yard beside its town, on flat ground clear of rivers, railways, airfields and armies. Works out of use lie in ruins;
  thin smoke says nothing is on order there. The old small sheds among the houses go.

Mended after the first look on the Mac (24 December, test copy cb397c3cb). To look at again in launch 1:
- 004: no sign lies on a letter of a country's name any more (the Ruhr's lay on the G of GERMANY, Leipzig's on the top of its M). A sign that has no room at its town now stands at the nearest clear place, on a thin
  thread; if there is none it is left out, and the town's number stays. Look at every sign near a letter, at each thread (short, and to the right town), and that no sign is lost that the first look had.
- 008 and 010: the smoke thins out where it passes before an army and stays thin from there on; beside an army it is as thick as it was. Of 95 towns' plumes 19 are thin by half their way. Seen from high up it is left alone.
- 014: Northumbria's name lies clear of Newcastle's hall and its chimney. So does every province's name that lay on a yard or behind one: about 29 names of Europe move, most from north of
  their town to its east or west, all still on their own ground. Look for a name that now lies worse than before: over an army's base, or too far from its town.

Mended after the second look (the same day, 253cf8c52), to look at in launch 1:
- 004 to 006 and 015: the signs of Berlin (2/4) and Hamburg (1/2) are parted, the works that stand on bright gold and "/4", "/2" in pale figures on a dark end. They were a shade duller as a whole, which nobody saw.
- 015: Hamburg's halls stand north-west of the town, not behind its army's flag. A yard now would rather not stand in the ground some five to nineteen units north of its province's first army, which the flag hangs
  before; on Europe's map only Hamburg's moves for it (a little smaller there, 0.76 for 0.94), on the whole world's Osaka's too.

The rows count from the game's next start. Six short launches, about 13 minutes, straight after each other:

| | Steps | Words | Signs | Smoking factories |
|---|---|---|---|---|
| 1 | `factories.steps.txt` | none | on | on |
| 2 | the same | `-TheaterR2Without=factorysign,bigworks` | off | off (the pictures "before") |
| 3 | the same, 001 to 003 and 016 to 018 | `-TheaterR2Without=factorysign,bigworks` | off | off |
| 4 | the same, 001 to 003 and 016 to 018 | none | on | on |
| 5 | the same, 001 to 003 and 016 to 018 | `-TheaterR2Without=bigworks` | on | off |
| 6 | `factories-world.steps.txt` | `-TheaterWorld` | on | on |

Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in, screen lit and unlocked;
launches 1 to 5 also with `-TheaterWrecked=Berlin:2,Hamburg:1`.
The log of 1 must say `Great works (tc.Map.BigWorks): on, ... halls beside ... towns, 3 of them wrecks` and nothing of a glance-works.png that could not be read. That of 2 says `off`.

## The signs stay off (`factorysign`) when
1. In 004 or 005 a sign lies over a name (a country's too), a flag, a badge or another sign, or a town that has its name in launch 2 has lost it for no reason to be seen.
2. The number cannot be read in 005, or gold and red cannot be told apart in 004.
3. Launch 5's mean over 016 to 018 is more than 2 frames a second under the mean of 2 and 3.

## The smoking factories stay off (`bigworks`) when
1. In 005 to 009 a hall stands in water, on a railway, in the air or half in a hill, or over an army or a name.
2. They look clean, bright or like toys beside the towns, or their smoke hides names, armies or the front line.
3. The mean of launches 1 and 4 over 016 to 018 is more than 2 frames a second under the mean of 2 and 3 and launch 5 is not, or any falls under 45.
4. The start of a war, a month's end or a load stands still longer than in launch 2 by more than a tenth of a second (the log's `yards seated in ... ms` tells what the yards cost).

## If it is only a little off
Without a build, on launch 1's line: `-TheaterSet=tc.Map.BigWorksLight=0.85` (darker halls; 1 is as shipped, 0.5 to 1.5), `-TheaterSet=tc.Map.BigWorksSmoke=0.6` (thinner smoke; 0 none, up to 1.6); both in one word with a comma between.

## Send back
Pictures 004 to 015 of launch 1, 004 to 006 and 013 to 015 of 2, all of 6 (JPEG, 90), and the frame rates of 016 to 018 for launches 1 to 5 with the heat word at each start.

## Without the engine
`Tools/big_works/run.sh` lays every yard of both maps, blows the smoke past an army and counts faults; `works_draw` in it runs the game's own mesh code and writes a town's halls as triangles.
`Tools/city_signs/works_sign.py` draws the sign.
