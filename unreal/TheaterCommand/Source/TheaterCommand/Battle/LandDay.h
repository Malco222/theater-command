#pragma once

#include <cstdint>

/**
 * The land battle's daylight: where the sun stands, what its lamps give, and the colour of the air under it. The sums were
 * HideTheTable's (LandBattle.cpp); they stand here so that the cloud's painter (Tools/land_field) lights its pictures with
 * the very same lamps, and a test can hold them.
 *
 * Release 2, 24 December, the row "hours" (its light alone: the trial word "lowsun"). The Mac's still of a Normandy evening (the sun 8 degrees up) had ground at 14 of
 * 255 under a sky at 175. Flat ground gets the sun's light by the sine of its height, a quarter of a summer noon's, and the
 * battle's picture is taken at one fixed exposure whose contrast squares that again. A film's cameraman opens the lens for
 * the last light, and there is more to see by than the sums gave: with the sun low the sky does over half the work. So with
 * the sun under about 40 degrees the whole light opens a little, under 32 the shade takes a larger share of it, and the sun
 * turns gold and the air with it. A higher sun, a closed sky and a field under snow (bright by itself) keep their light.
 *
 * And the hours themselves: a battle of the campaign is fought at ten or eleven every time. Its seed picks an hour: early
 * light, the forenoon, midday, the late afternoon or the last sun. Looks only: the fight knows no hour.
 *
 * Engine-free; field axes, x east, y north, z up.
 */
namespace LandDay
{
	struct Way
	{
		double X, Y, Z;
	};
	/** The sun is never drawn lower than this, degrees: a battle by day keeps a sun over the hedges. */
	constexpr double LeastSun = 8.0;
	/** The way toward the sun (length 1) in the middle of a month (1 to 12) at an hour of local sun time. */
	Way SunWay(double Lat, int Month, double Hour);
	/** Its true height, degrees, under the horizon by night. */
	double SunHeight(double Lat, int Month, double Hour);

	struct Ask
	{
		/** The day: cloud over the sky (0 to 1), 0 fair to 1 overcast, the sun's way up (its Z), the snow lying (0 to 1). */
		double Cover = 0.3, Overcast = 0.0, SunZ = 0.7, Snow = 0.0;
		/** -TheaterLandFill: shaded ground's share of sunlit in light, fair and overcast; the fill's warmth, kelvin; how high
		 * it stands, degrees. -TheaterLandSkyShare: the shade's share that the sky light carries. */
		double ShadeFair = 0.36, ShadeDull = 0.62, FillKelvin = 7500.0, FillUp = 60.0, SkyShare = 0.6;
		/** The low sun's light, and its numbers (-TheaterLandLowSun=open,shade,kelvin): how far the light opens (0 not at all, 1 to a
		 * sun of 40 degrees'), the shade's share and the sun's warmth with the sun at its lowest. */
		bool bLow = false;
		double Open = 0.9, ShadeLow = 0.6, KelvinLow = 3000.0;
	};
	/** Strengths in the engine's lux; Fill is one lamp's that throws no shadow. */
	struct Lamps
	{
		double Shade = 0.36, Key = 4.0, Fill = 1.5, SkyLight = 0.8, KeyKelvin = 5200.0, FillKelvin = 7500.0;
		/** All the light on open flat ground in the sun. */
		double Whole = 5.0;
		/** The sun's own glitter on water, times its lamp's: the lens is opened for the field, and the path of light a low sun
		 * lays over a river would burn out to one white sheet. */
		double Glitter = 1.0;
	};
	Lamps LampsOf(const Ask& A);

	/** How much of the picture's colour the grade keeps with the sun at its lowest (0.48 by day, a war film's drained light;
	 * the last light is the one hour such a film lets its colour in). */
	constexpr double ColourLow = 0.8;

	/** How much of an evening it is: 0 with the sun at 32 degrees and over or a closed sky, 1 at 8 degrees. */
	double Evening(double SunZ, double Overcast);

	/** How much of the middle tones' colour the picture keeps in the end: Day the ground's own grade's, let go toward Low as
	 * the evening comes on (Late), never less than by day. */
	double ColourKept(double Day, double Low, double Late);

	/**
	 * What the day does to smoke, dust and flung earth, which no lamp of the engine lights (release 2, the row "daysmoke").
	 * Every one of them was painted for a fair forenoon and stood so in every battle: under Italy's December cloud, where the
	 * open ground has half that light, a white screen glowed over a dark field. Light: times a fair day's, by the light on
	 * open ground; a little blue under a closed sky, gold with the sun at its lowest. Sun: the share of the sun's own light
	 * from one side that is left (a cloud's light comes from everywhere, so smoke under it is flatter and duller).
	 * Tan: how sandy the ground is (LandScape::GoldAlready). Sand's dust and smoke are gold by themselves and the evening's
	 * grade brings that out; with the light's gold laid on top they crossed the line past which M_FireSpread takes a colour for
	 * fire, and a shell's dust at Baghdad in the morning was egg yellow (the land testers' LOOKS6-9, 26 December 2026). But with
	 * none of the light on it the same dust read as gray smoke before the glowing sand (their LOOKS8-3): it takes a rosy third,
	 * redder and hardly less blue, which stays under that line.
	 * OnWhite: the light on smoke that has no colour of its own, a smoke round's screen, times Light. Over sand
	 * it takes a cream of its own: with the dust's rosy third a screen stood cool and white before Baghdad's golden morning
	 * clouds, as if laid on (their LOOKS9-7), and with the evening's whole gold it went greenish. 1 where the ground is not
	 * sandy.
	 */
	struct Drift
	{
		double Light[3] = { 1.0, 1.0, 1.0 };
		double OnWhite[3] = { 1.0, 1.0, 1.0 };
		double Sun = 1.0;
	};
	Drift SmokeOf(const Lamps& L, double SunZ, double Overcast, double Tan = 0.0);

	/**
	 * How far the lens opens, in stops, for a man who looks down on the field on a dark day (release 2, the row "darkdays").
	 * Every ground has one exposure, set for a fair day, and a closed sky leaves the open ground half that day's light: from
	 * the general's height Stalingrad at eleven in the rain was dusk, and 99 of a hundred of his men could not be told from
	 * the ground (the land testers' LOOKS12-2, 26 December 2026). His eye gets used to the day as anyone's does: it goes by
	 * the light on open ground itself, Open (Lamps::Whole, less what the rain takes), and gives back what is missing to a
	 * fair winter forenoon's, never more than 0.7 of a stop. A cloudy noon in June has that light and changes nothing. All
	 * of it only from some way up, Up in metres over the ground: near the ground, and in the film, a dark day stays dark.
	 * Snow lying is bright enough by itself, and an evening's low sun under a clear sky (Overcast 0) is no dark day.
	 */
	double EyeOpens(double Open, double Overcast, double Snow, double Up);

	/** The open sky overhead under a low sun, times what it was: the lens that opens for the field opens for the sky too. */
	double SkyTimes(double SunZ, double Overcast);

	/** The air under a low sun: Ink the haze everywhere, Toward what is added looking into the sun, falling off by Tight, a
	 * power of the cosine off its way. Haze: the day's own ink. */
	struct Air
	{
		double Ink[3], Toward[3];
		double Tight = 4.0;
	};
	Air AirOf(const double (&Haze)[3], double SunZ, double Overcast);

	/** The hour a battle of the campaign is fought at: the seed's pick, by the sun's height at that
	 * place and month. A closed sky keeps the hour it
	 * was given, and so does a battle whose recording set an hour of its own (the campaign gives ten or eleven). */
	double HourOf(uint64_t Seed, double Lat, int Month, double Cover, bool bDeck, double Given);
	/** What that hour is called, for the log: "early light", "the forenoon", "midday", "the late afternoon", "the last sun". */
	const char* NameOf(double Lat, int Month, double Hour);
}
