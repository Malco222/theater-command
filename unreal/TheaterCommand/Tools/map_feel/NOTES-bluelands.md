# The land of blue and violet countries beyond Europe: what to look at on the Mac (no row of its own)

A mend of the film look (`filmmap`), found by the Mac in the night of 24 to 25 December 2026: round Buenos Aires the fields were a chessboard of blue, purple and orange, and the marsh at Resistencia was blue, sand and olive.
The cause is older than the new land: a rule of the bright map ("blue beside gold", rounds 31 and 33) left part of such a country's ground without its colour, in squares on its fields and in crooked paddocks on its wild
ground. Under the film look's dark earth that reads as a chessboard and as camouflage. It lay over every blue or violet country beyond Europe: Argentina, Uruguay, South Africa, French Africa and Indochina, Colombia, Cuba,
Guatemala, Mongolia, Afghanistan and Tibet.

Now, with the film look on, all the ground of such a country is glazed alike, as France is in Europe, in a slate with less red in it (Campaign/CampaignGround.cpp, `GlazeAt` and `PaintTint`; its numbers in CampaignFilmLook.h).
No content step, no new picture, no new material, nothing more to draw. With the film look off nothing changes. Europe, North America and Brazil are painted byte for byte as before.

One launch with `bluelands.steps.txt`, `-TheaterWorld`, about 3 minutes. For the old ground beside it: the same with `-TheaterFilm=Beside:1`.

It is right when 004 to 010 show land and not a pattern, each country can still be told from its neighbours in 004, 006 and 011, and 012 and 013 look as they did.
If a country is too grey or too blue: `-TheaterFilm=SlateBlue:1.05` (bluer), `SlateBlue:0.85` (greyer), `SlateRed:0.6` (warmer), with commas between, without a build. If it is worse than before: `Beside = 1.0f` in CampaignFilmLook.h.
