#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/**
 * The aircraft's own finish and the sky's light on them (release 2; AIR-SCENE.md items 101 and 102). Plain C++, so that
 * the cloud tests (Tools/air_show/air_metal_test.cpp, air_metal_grid.cpp with air_metal_material.py) read the same files
 * by the same law as the game. Nothing here depends on a date, a random draw or a counted result.
 *
 * THE FINISH (rows "flyB17Sheen", "B-17 paint sheen", and "flyMustangMetal", "Silver Mustang"). Brian, 26 November 2026:
 * "make the new ones work" (the look he approved on 25 November: worn olive with a cool satin sheen on her wing tops and
 * back, glinting glass); 27 November, of the Mustang: "thats white. it should be shiny silver", "metalic". Every aircraft
 * is drawn in one flat ink (roughness 0.9, specular 0.15), so bare metal reads as pale grey paint and nothing catches the
 * sky. A point's own finish, `gloss` (roughness x 100) and `metal` (x 100), rides the mesh's first texture coordinate
 * (Carry): U, how far her roughness is below the untouched 0.9 (times the square root of the share of light her corner
 * keeps, the same baked shade the row flyPlaneShade lays on her colour: see Carry), and V, her metal. The material
 * M_AirPaint (Tools/build_content.py, build_map_surface(air=True)) turns them into roughness, specular and metal by Law,
 * the same sums as its nodes; at U = V = 0 it gives the ink's own numbers exactly, so a point with nothing carried (a
 * marking, an earned-colours copy) is drawn as today. Where a low sun would mirror in her skin, the GLARE GUARD (GuardOf)
 * puts the B-17's finish back to the flat ink's (the art director: no sand); bare metal has no glare guard.
 * - The finer B-17: her finish from Content/Data/AirSkin/B17Fine-sheen.json (pass 2's Tools/make_air_skin.py --sheen-out
 *   from the model thread's skin 9; metal on her true fittings alone), one a point of Content/Models/B17Fine.json.
 * - The silver Mustang: her own file, Content/Models/MustangBare.json (Tools/mustang_bare.py from the art director's
 *   issue-13 file), carries `gloss` and `metal` beside its paints (ReadOwn).
 *
 * THE FILL (row "flySkyFill", "Light from the sky and the cloud below on aircraft"). Brian's Mac pictures of 15 December:
 * the B-17s' shaded sides and bellies read 22 to 28 of 255 against a bright sky over a white deck, where her sunlit side
 * is a true olive (131,121,90). The air scene lights an aircraft by the sun, the sky light's capture (its lower half laid
 * once) and a lamp straight up under the aircraft (UnderLight, faces turned down only), so a side turned from the sun
 * sees almost nothing. FillOf works out the light of the two halves of the world round her, the sky above and the cloud
 * deck, sea or ground below, from the key's strength and the day's weather; M_AirPaint gives it back off her paint as the
 * light of two even half-worlds falls on a face (FillLaw), and her bare metal mirrors the same two halves.
 */
namespace AirSheen
{
	/** Roughness of a point with nothing of its own: the flat ink's. */
	constexpr double Untouched = 0.9;

	/** The material's numbers (M_AirPaint's scalar parameters "Sheen..."). Edge is never set by the game: it is the
	 * stale-asset sentinel, read from the asset as it is built. */
	struct Tune
	{
		double Gain = 1.0, Floor = 0.45, Spec = 0.25, Metal = 1.0, Glare = 1.0, Graze = 0.0, MetalFrom = 0.5;
		double LowSun = 0.5, GlassBelow = 0.12, Edge = 20.0;
	};

	struct Vec3
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};

	/** How much of her finish goes back to the flat ink's at a point facing N, seen from E (toward the eye), the sun toward
	 * S (none of them normalised here, as the material's nodes do not): sat(max(glare, graze) x low), where low is 1 with
	 * the sun under some 15 degrees and 0 over 30, glare is 1 within some 25 degrees of the sun's mirror (x Glare), and
	 * graze is 1 for a look along her skin (x Graze, 0 unless asked). 0 for S = (0,0,0). Never NaN for finite input. */
	double GuardOf(const Vec3& N, const Vec3& E, const Vec3& S, const Tune& T);

	/** What one point carries in the first texture coordinate. */
	struct Carried
	{
		float U = 0.0f, V = 0.0f;
	};

	/** U = clamp(0.9 - Gloss/100, 0, 0.9) x sqrt(clamp(Light, 0, 1)), her glass (Gloss under 12) not shaded;
	 * V = clamp(Metal/100, 0, 1). Light is the share of light the point's corner keeps: AirLooks::ShadeKept of her file's
	 * baked shade at the row flyPlaneShade's strength, 1 with that row off. The shade darkens her colour once, in the
	 * miniatures; here it only makes a corner's sheen shallower (a nook sees less of the sky), never her colour again. */
	Carried Carry(int Gloss, int Metal, double Light);

	struct Finish
	{
		double Rough = Untouched, Spec = 0.15, Metal = 0.0;
	};

	/** M_AirPaint's sums (its "if air:" block, in order): her roughness, specular and metal from what she carries (U, V),
	 * the flat ink's (InkRough, InkSpec), the tune, and the guard (GuardOf); then the worn paint's chips (Chipped, 0 to 1,
	 * M_MapSurface's: rough toward 0.34, metal at least 0.85 x Chipped). Law(0, 0, ...) with Chipped 0 is
	 * (InkRough, InkSpec, 0) exactly, whatever the tune and the guard; Guard 1 gives the same, whatever U and V. */
	Finish Law(double U, double V, double InkRough, double InkSpec, const Tune& T, double Guard, double Chipped = 0.0);

	/** The launch word's numbers, "gain,floor,spec,metal,glare,graze,metalfrom", each optional (empty keeps it): each
	 * clamped (gain 0..1.5, floor 0..0.9, spec 0..0.5, metal 0..1.5, glare 0..1, graze 0..1, metalfrom 0..1). Why is
	 * set for a word that is not a number (T keeps its number there), for a number out of range (T takes it clamped)
	 * and for one too many; true when nothing needed saying. */
	bool ParseTune(const std::string& Words, Tune& T, std::string& Why);

	/** One mesh's (near or far) finish, one a point, each 0 to 100. */
	struct Level
	{
		std::vector<uint8_t> Gloss, Metal;
		size_t Count() const { return Gloss.size(); }
	};

	/** The finer B-17's sheen file (Content/Data/AirSkin/B17Fine-sheen.json). */
	struct Sheen
	{
		std::string Of, BaseSha256, SourceSha256;
		uint64_t BaseFnv64 = 0;
		/** Her coat's own finish (the medians over her near paint-0 points): what a point the file does not hold wears
		 * (her star and bar, laid after her file's points). */
		int CoatGloss = 90, CoatMetal = 0;
		/** The paints that may carry metal (her true fittings: the art director, 27 November 00:16Z). */
		std::vector<std::string> MetalPaints;
		Level Near, Far;
		/** Her model file's own baked corner shade (Content/Models/B17Fine.json's "shade", ReadShade), one a point as
		 * Near and Far: read by the game beside the sheen file, not in it. Empty: every corner keeps all its light. */
		std::vector<float> NearShade, FarShade;
		/** The material's numbers for this run (the launch word's, else the defaults): not in the file. */
		Tune Look;
		const Level& LevelOf(bool bFar) const { return bFar ? Far : Near; }
	};

	/** Reads the sheen file: sheen_of "B17Fine", the two sha256s (of the model file she was made for, as it was before
	 * its shade was baked in, and of the model thread's skin) and the base's FNV-1a 64, coat, metal_paints, near and far
	 * gloss and metal of NearCount and FarCount whole numbers 0 to 100; false (and why) otherwise, or where any key
	 * anywhere names a month, a year, a scheme, a mark or a "from". */
	bool Read(const std::string& Text, size_t NearCount, size_t FarCount, Sheen& Out, std::string& Why);

	/**
	 * An aircraft whose own model file carries her finish point by point: the Mustang's bare metal (row
	 * "flyMustangMetal"). Near and far "gloss" and "metal" (whole numbers 0 to 100) and "shade" (the corner shade
	 * Tools/plane_shade.py bakes into every aircraft file, 0 to 1) one a point, as the file lists them beside its paints.
	 * A point the file does not hold (her star and bar and her number, laid after her file's points) wears paint: satin,
	 * no metal (the art director, 27 Nov 03:21Z: "paint stays paint: metal 0, satin at most").
	 */
	struct OwnFinish
	{
		Level Near, Far;
		std::vector<float> NearShade, FarShade;
		int MarkGloss = 50, MarkMetal = 0;
		/** The material's numbers for this run (BareTune, or the launch word's): not in the file. */
		Tune Look;
		const Level& LevelOf(bool bFar) const { return bFar ? Far : Near; }
		const std::vector<float>& ShadeOf(bool bFar) const { return bFar ? FarShade : NearShade; }
	};

	/** Bare metal's numbers on M_AirPaint (the art director, 27 Nov 04:58Z): a floor of its own at 0.25, not the B-17's
	 * 0.45 (her pick is roughness 0.28; 0.32 is the fall-back if the Mac shows sparkle); no glare guard on bare skin;
	 * the rest as the B-17's. */
	Tune BareTune();

	/** Reads OwnFinish from a model file's "near" and "far": gloss, metal and shade, each one a point of its "paints";
	 * false (and why) for a list missing, of another length, a gloss or metal not a whole number 0 to 100, or a shade
	 * not a number 0 to 1. Nothing else in the file is read. */
	bool ReadOwn(const std::string& Text, OwnFinish& Out, std::string& Why);

	/** A model file's baked corner shade (Tools/plane_shade.py: the last list of its "near" and of its "far" shape), read
	 * without parsing the rest of a file of ten megabytes: the first "shade" list after `"near":{` and the first after
	 * `"far":{`, each of NearCount and FarCount numbers 0 to 1; false (and why) otherwise. */
	bool ReadShade(const std::string& Text, size_t NearCount, size_t FarCount, std::vector<float>& Near, std::vector<float>& Far, std::string& Why);

	/** The month (year x 12 + month - 1) from which a model file's own dated paints (its "schemes") stand in a scheme
	 * whose name begins "natural metal" (the Mustang's: April 1944, "natural metal, black bands"); -1 where none does. */
	int BareFromMonth(const std::string& ModelText);

	// ---- The fill (row flySkyFill) ----------------------------------------------------------------------------------

	/** The fill's stale-asset sentinel: M_AirPaint's "FillEdition", never set by the game. */
	constexpr double FillEdition = 1.0;

	/** The fill's numbers (-TheaterAirSkyFill=strength,sky,below,sunhold,mirror): Strength over all (1); Sky, the
	 * light a face turned straight up gets from a clear sky at bomber height, as a share of the light a face square to
	 * the sun gets from the sun (0.10); Below, how much of the UnderLight's own light (the light thrown up from the
	 * deck, the sea or the ground, as the art director set it on a1acb552's frames) the half-world below gives (1: a
	 * belly gets what it got, and a side now half of it); SunHold, the share of the fill held back on a face square to
	 * the sun (0.5), so a sunlit side stays as passed; Mirror, how much of the same two halves her bare metal mirrors
	 * (1). Sources in AIR-SCENE.md item 102. */
	struct FillTune
	{
		double Strength = 1.0, Sky = 0.10, Below = 1.0, SunHold = 0.5, Mirror = 1.0;
	};

	/** Parses the launch word into T as ParseTune does (each optional, each clamped: strength 0..3, sky 0..1, below 0..3,
	 * sunhold 0..1, mirror 0..2). */
	bool ParseFill(const std::string& Words, FillTune& T, std::string& Why);

	struct Rgb
	{
		double R = 0.0, G = 0.0, B = 0.0;
	};

	/** The UnderLight's strength today (AAirBattle::LightTheBattle, before -TheaterUnderLight's scale): 0.23 over the
	 * dark sea (Bounce 0.06) to 0.67 over a whole sunlit deck (about 0.77), 0.23 + 0.62 x (Bounce - 0.06); none by night. */
	double UnderOf(double Bounce, bool bNight);

	/** The two halves' radiance for M_AirPaint's "FillSky" and "FillBelow", in the scene's units (a white face square to
	 * a directional light of strength L gives back L / pi): Sky = SkyTone x T.Sky x Day x Key / pi x T.Strength; Below =
	 * BelowTone(Bounce) x T.Below x Under / pi x T.Strength, so that with the UnderLight dark a face turned straight down
	 * gets from the fill what it got from the UnderLight (Under its strength, UnderOf times -TheaterUnderLight's scale).
	 * Key is the key light's day strength (7), Day the weather's sky light (AAirBattle::WeatherSky, 1 on a clear day
	 * over the cloud), Bounce the light from below (WeatherBounce: 0.06 dark sea to about 0.8 a whole sunlit deck). The
	 * tones: a clear high sky's blue-white; below, the UnderLight's own, sea blue-grey or land grey-green to the deck's
	 * near white by how much of the view down is sunlit cloud. By night both nothing. */
	void FillOf(double Key, double Day, double Under, double Bounce, bool bNight, bool bOverLand, const FillTune& T, Rgb& Sky, Rgb& Below);

	/** M_AirPaint's emissive fill (its "THE FILL" nodes, in order): a point of colour Albedo (linear), facing N, seen from
	 * E, the sun toward S; Metal the material's metal (the finish's and the chips', Law's); Hold FillSun's alpha (T.SunHold).
	 * Diffuse = Albedo x lerp(Below, Sky, (1 + N.z) / 2) x (1 - Hold x sat(2 N.S)) x (1 - Metal); Mirror = Albedo x
	 * lerp(Below, Sky, sat((1 + R.z) / 2)) x Metal x MirrorShare, R = 2 (N.E) N - E; the sum times Edition (1). Nothing
	 * where Sky and Below are nothing. */
	Rgb FillLaw(const Rgb& Albedo, const Vec3& N, const Vec3& E, const Vec3& S, double Hold, const Rgb& Sky, const Rgb& Below, double Metal, double MirrorShare,
		double Edition = FillEdition);
}
