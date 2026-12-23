# NOTES: big moments as a banner, one set of words, flags on a trackpad

Nothing here has been compiled or seen: there is no Unreal where it was written. The six release 2 test files pass
(rules side only). Everything below is to be looked at on the Mac.

## Switches

- `tc.UI.MomentBanner`, ship row `momentbanner`, ON, with its Options row "Map: big moments as a banner".
  `-TheaterMomentBanner` for a run. Before-pictures use `-TheaterR2Without=momentbanner`.
- The words and the note on tanks and planes are under `tc.UI.BuildDoor` (MONEY where `tc.UI.Boards` is on too).
- The flag that waits for a click or a hold is under `tc.Map.Trackpad`.

## What each picture must show

`Tools/map_feel/moments.steps.txt` (Sweden) and `moments-ger.steps.txt` (Germany) say it step by step. In short:

| Step | Picture |
|---|---|
| 003 | The staff note TANKS AND PLANES FOR SWEDEN: the technology and the second factory for tanks, who sells or builds the planes |
| 006 | The Guide: BUILD and MONEY, and the same lesson as a section |
| 008 | POLAND HAS FALLEN as a slim banner; nothing dimmed; the news line under it |
| 009 | G: Warsaw under the eye, the banner still up |
| 010 | K: that one story's film |
| 011 | The next banner, or none; the eye back |
| 013 | December: a declaration of war (Finland) |
| 014 | The year as a banner, not the great card |
| 015 | K: the year's card |

The months are what the rules played at seed 1 when this was written; a change of rules can move them. The step log
prints the banner's words after `BANNER:` and the note's after `STAFF NOTE:`.

## What a step run cannot picture: by hand

1. **After the calm tour.** A picture run watches no tour. In play, end a month in which enemies move near you and a
   country falls: the tour first, then the plate, then the banner. It must never come over the tour.
2. **It leaves by itself** after about 8 seconds, fading. K pressed just as it goes (2 seconds' grace) still plays its
   film. After that K turns newsreels off or on, as ever.
3. **It waits.** Open a page while a banner is up: it goes, and comes back when the page is closed with its time left.
4. **No click is lost**: click and drag the map through the banner.
5. **The sound**: one soft cue as each banner comes. Three in a row must not tire the ear.
6. **G where it is taken**: in a month with new units, SHOW ME holds G and the banner does not name G until the plate goes.
7. **The note by itself**: lead a country into its second month with no other staff note up. It comes once for each
   country, CLOSE puts it away, it goes with the month, and it stays away after the game is started again
   (`armsTold` in options.json). "The adviser" switched off in Options keeps it away.
8. **The trackpad**: press on a flag and slide at once: the map moves. Press, hold a quarter of a second, slide: the
   army comes. A click takes it up. With the army in hand, press and slide carries it at once. Judge whether a quarter
   of a second feels right (the 0.25 in `PlayerTick`). A click now takes the army up as the button is let go, not as it
   goes down. Two-finger slides never pressed the button, on a flag or off it; the slide mended is the pressed one.

## What is unchanged on purpose

- "Play the month before its card" (Options, off as it comes) still plays the film, the year's card and the great
  moments whole: he asked for them. No banner repeats them.
- A campaign won or lost, and his own country's fall, keep their full cards.
- A warning from his staff stays on the month's card: it is not a big moment.
- A capital he takes himself in his own month has no banner: he fought for it and saw it. A capital that changes hands
  after END THE MONTH has one.
- Fleets and agents are still taken up at the press, trackpad or not.
- The arsenal itself is still there behind BUILD's ALL FORCES; its head now says ALL FORCES while the one door is on.

## Engine and Slate calls

None that the same file did not use already (checked by search). New uses of old ones: `SAssignNew(…, SBorder)`,
`BorderBackgroundColor_Lambda`, `ColorAndOpacity_Lambda`, `WrapTextAt_Lambda`, `ToolTipText_Lambda`,
`TArray::StableSort`, `FString::Replace`, `TryGetArrayField`. No new include.

## Risks

- **The banner's place** uses the news line's gap (`NoticeGap`) and pushes that line down by its own height. At LARGE,
  with a narrow gap, a long headline wraps to two or three lines: look at 008 at LARGE.
- **Leaves the war** is read from who is at war before and after. A country whose only enemy fell is "at peace", and
  is said to leave the war (Slovakia, when Poland falls).
- **Many at once**: on the whole-world map several countries can enter in one month. Three banners at most, the
  weightiest first (great powers and his own, the year, other falls, then the rest).
- **The note's words** ask the arsenal once, in the month it is shown. That is the same question the BUILD board asks.
