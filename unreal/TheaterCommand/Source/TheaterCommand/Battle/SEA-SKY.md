# The sky over a sea battle

Release 2, the row `seaclouds` (Release2Ship.cpp). OFF until the owner has seen it from the Mac. Launch words:
`-TheaterSeaClouds=film -TheaterSeaCloudShade=1`.

## What you see

Until now a pale empty sky stood behind the ships. With the row on, one of four real-looking skies hangs there: towering
summer clouds, a fair day's small ones, the same clouds under a low sun, or a closed grey lid. Under the grey lid the sea,
the ships, the foam, the spray and the smoke are darker too, so that fires and gun flashes stand out. Under the others the
clouds' shadows drift over the ships and the water with the wind.

It works as a painted backdrop does behind a film set: the clouds were worked out once, off the Mac, and the battle only
hangs the finished picture behind the ships and lights it with its own sun.

## Where it is

| Part | Where |
| --- | --- |
| The four pictures and the program that makes them | the land battle's: `Tools/film_sky`, `Tools/land_look/T_LandSky*.png` |
| The dome they hang on, 14 km round the eye | the land battle's: `Battle/LandDome` |
| Their paint | the land battle's: `M_LandFilmSky` (`Tools/build_content.py`) |
| Which sky a battle gets, and the light left under it | `Battle/SeaFilmSky` (no engine) |
| The dome laid and turned, the shade's drift | `Battle/SeaWeather` (`BeginFilm`, `LayFilm`, `FilmAt`) |
| The lamps, the haze, what the sea mirrors, foam, spray and smoke dimmed | `Battle/SeaBattle` (`ChooseFilmSky`, `LightTheBattle`, `TakeTheRoom`, `SeaSkyNow`, `DressTheDay`, `HourShade` in the tick) |

The land and the sea share the pictures and the paint: a change to either shows in both.

## Which sky

By the battle's own seed, so the same battle has the same sky each time it is watched; never by the year. A closed deck
comes about 1 time in 8 near the line and about 1 in 2 on the northern routes, more in a strong wind. A low sun (as
`LandDome::KindOf` has it) gives the picture of a low sun. Half of the battles have their picture the other way round, so
four pictures make eight skies. If the rules ever send the sea a sky (`field.sky`), or a review asks for one, that decides:
`-TheaterSeaWeather=deck,0.9` the lid, `-TheaterSeaWeather=0.2` a fair day, `-TheaterSeaWeather=0.5` towers.

A night action, `-TheaterSeaDay=field`, and a game without the paint or the picture keep the sky they had; the log says why.

## The light under it

Shares of a clear day's (`SeaFilmSky::Under`):

| Sky | the sun's lamp | the sky's lamp | the horizon, and what the sea mirrors | foam, spray, smoke | sea under a cloud's shadow, sun 35 degrees up |
| --- | --- | --- | --- | --- | --- |
| Fair | 1 | 1 | 1 | 1 | a quarter |
| Towers | 1 | 0.95 | 0.88 | 0.99 | four tenths |
| Low | 1 | 0.90 | 0.85 | 0.97 | a third |
| Deck | 0.42 | 1 | 0.60 | 0.59 | none: it is even |

The real water (row `realsea`) also mirrors the sky higher up (`Over`, `Falls`): half to three fifths of the horizon's light
under towers, a low sun or a deck, a third on a fair day, where a clear sky has a fifth. Without it the sea lay black under
bright clouds. The figures are sums over the four pictures; the deck's are lighter than its picture, because the ships on that
sea are lit by a whole sky's lamp and the water has to go with them.

The shadows are a cumulus day's of as much cover (`SeaSky::ShadeOf`), not the picture's own clouds, which stand nowhere: a
shadow does not lie under the cloud that seems to throw it, and nobody can see that from a ship.

## What it costs

12,288 triangles and one see-through coat over the sky's part of the picture; one picture of 8,192 by 1,024 dots (the lid's
4,096 by 512); nothing painted while the battle runs (the cloud dome before it, `-TheaterSeaClouds=dome`, paints on a
processor core all battle long). The shade is a light function on the sun's lamp, which every lit point of the sea and the
ships reads: that is the part to measure.

## Checks without the engine

`Tools/sea_waves/run_weather.sh` (about 4 minutes): `sea_film_sky_test` (how often each sky comes, the light left, the
horizon on the screen), `sea_sky_test` (the switch's words), `sky_dome_check` (each setting handed to the paint is one it has).
`Tools/fleet_sea/look` draws it: `sky=FILE skyis=Fair|Towers|Low|Deck turned=1`, FILE the picture's dots after a line
"wide high". That program draws no clouds' shadows.

## Owed on the Mac

1. It builds; `TC_REBUILD=M_LandFilmSky` if the paint is not there yet. The log says "Sea weather: a film sky, ...".
2. Each sky (`-TheaterSeaWeather=` as above) low from a ship and from 1,300 m up. Right: the clouds melt into the haze at the
   horizon, bright sides toward the sun, foam and spray no brighter than the clouds under the lid. Wrong: a hard line or a
   light band at the horizon, a seam, a cloud in front of a mast or of smoke, a sea lighter than the sky under the lid.
3. The shadows: they drift, soft at the edge, and no ship flickers as one passes.
4. Speed off Samar three times: without the row, with it, with it but without `-TheaterSeaCloudShade=1`. If only the shadows
   are dear, the row goes on without them.
