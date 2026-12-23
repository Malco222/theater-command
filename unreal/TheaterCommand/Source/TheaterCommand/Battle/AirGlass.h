#pragma once

#include "Battle/AirSheen.h"

#include <string>
#include <vector>

/**
 * Aircraft glass that can be seen through (release 2, the Battle rules card's row "flyGlass"; AIR-SCENE.md item 112).
 * Plain C++, so that the cloud test (Tools/air_show/air_glass_test.cpp) reads the same files by the same law as the game.
 *
 * Brian's Mac, 16 December 2026: the finer B-17's nose is a solid blue cone, though her file carries her whole crew behind
 * it. The game painted glass as one more opaque paint. With the row on, an aircraft's near shape is drawn in three:
 * - all of it but its glass, on the inks it always had;
 * - its PANES (Open's Panes), every triangle whose three corners are painted `glass` or `glint`, on a see-through material
 *   of their own, M_AirGlass (Tools/build_content.py, build_air_glass), whose sums are Look;
 * - its LINING (Open's Lining): the files are single-skinned, so the far wall behind a pane, seen from inside, faces away
 *   from the eye and the engine does not draw it: through the glass the sky would show where her side should be (3 to 7
 *   parts in 100 of what is seen through the panes, 16 in 100 through the B-17's cockpit, counted by rays). Those walls,
 *   near a pane and with their backs to it, are drawn a second time facing in, in the file's own cockpit paint.
 * And its MEN are put right side out (Open's Turned): a man whose head, flying helmet and boots are laid inside out, every
 * one of their facings pointing into them, is turned as he is read, or the engine draws the far inside of a hollow head.
 * The modeller's files of 21 November 2026 and later were all laid so (counted on all of them, 22 December 2026) and nobody
 * saw it through painted glass. Since that evening each is turned in its own file (Tools/planes_fine.py, and
 * Tools/plane_crew.py for the finer B-17) before its shade is baked, so the law finds nobody to turn in today's files; it
 * stands for a file brought in as the modeller lays them.
 * Only a file whose glass has somebody behind it (men, and an inside) is opened: an older file with nothing in it keeps
 * its painted glass, as every far shape does. Nothing here depends on a date, a draw or a counted result.
 */
namespace AirGlass
{
	/** M_AirGlass's stale-asset sentinel, its scalar "GlassEdition": never set by the game. Whoever changes the material's
	 * nodes changes its default and this together. (Not changed for the tint from afar, VeilFromM below: an asset built
	 * before it has no "GlassVeilFar" and is the same glass at any distance, as it was, which the game says once; refusing
	 * it would have cost every aircraft her glass, and the painted aircraft and the new B-17 theirs, for one forgotten
	 * TC_REBUILD=M_AirGlass.) */
	constexpr double Edition = 1.0;

	/** What a file's paint is to the glass, by its name in "paint_names". */
	enum class Sort : unsigned char
	{
		Other, // small fittings and lines: not lined
		Pane,  // glass, glint
		Man,   // skin, suit, vest, leather, goggles, boot, head
		Wall,  // the skin, the frames and the cockpit's own walls: lined where they turn their backs to a pane
	};

	struct Paints
	{
		std::vector<Sort> Of; // by paint number; empty for a file without names
		/** Which paints are the cockpit's own (inside, room), by number. */
		std::vector<bool> Within;
		/** The paints `lens` and `goggles`, by number; -1 for a file without one. */
		int Lens = -1, Goggles = -1;
		/** The lining's colour (sRGB): the file's `inside`, else its `room`, darkened by LiningKept. */
		unsigned char Lining[3] = { 40, 46, 46 };
		Sort At(int Paint) const { return Paint >= 0 && static_cast<size_t>(Paint) < Of.size() ? Of[static_cast<size_t>(Paint)] : Sort::Other; }
		bool IsWithin(int Paint) const { return Paint >= 0 && static_cast<size_t>(Paint) < Within.size() && Within[static_cast<size_t>(Paint)]; }
	};

	/** A model file's paints, from its text ("paint_names", "colours"). */
	Paints PaintsOf(const std::string& FileText);

	/** How far from a pane a wall is lined, metres; and the share of the cockpit paint's sRGB value the lining keeps (the
	 * inside of a hull is in shadow, and nothing in the scene shades it). */
	constexpr double LinedWithinM = 1.2;
	constexpr double LiningKept = 0.8;
	/** How far inside its wall the lining lies, metres: never on the same plane, so neither the shadow maps nor a picture
	 * can mistake one for the other. */
	constexpr double LiningInsetM = 0.005;

	/** The least triangles of a man's piece that may be turned right side out. */
	constexpr int TurnedLeast = 20;

	/**
	 * A flier's goggles (Opened's Lenses). Brian's Mac, 23 December 2026, the silver Mustang from 8 m: a white ring about a
	 * black spot on her pilot's brow, taken for a bullet's hole. The modeller laid each of the two glasses, a pale disc,
	 * a millimetre over the end of its black cup; but the files hold whole millimetres, and on a head that is tipped back that
	 * rounds the disc into the cup's end, so the two were drawn in slices of either. Each is brought out by LensLiftM along
	 * its facing, clear of the cup, and smoked: it keeps LensKept of its sRGB value.
	 */
	constexpr double LensLiftM = 0.002;
	constexpr double LensKept = 0.5;
	/** The most triangles, and the most metres from its middle to its rim, of a glass; and how near its middle a point of
	 * its cup lies. (A dial on the panel wears the same paint, and has no goggles by it.) */
	constexpr int LensMost = 20;
	constexpr double LensRimM = 0.022, LensCupM = 0.032;

	struct Opened
	{
		/** Whether this aircraft's glass is opened: it has panes, men and an inside. */
		bool bOpen = false;
		/** Triangle numbers (a triangle's place in the list given, its first corner's over 3), rising; no triangle in both. */
		std::vector<int> Panes, Lining;
		/** The triangles of its men's pieces laid inside out, to be wound the other way, and those pieces' points, whose
		 * facings turn about; both rising. */
		std::vector<int> Turned, TurnedPoints;
		/** The points of its men's goggles' glasses, rising: to be brought out by LensLiftM and smoked by LensKept. */
		std::vector<int> Lenses;
		/** How many of its points are men's and its cockpit's. */
		int Men = 0, Inside = 0;
	};

	/**
	 * What of a near shape is glass and what is lined. PointPaints: the file's near paints, in the order its points were
	 * brought in (a point past them, a marking laid after the file's, is neither). Points and Facings: x, y, z each, in
	 * metres, one a point of the shape at least as many as PointPaints; any frame, for only distances and turns are read.
	 * Triangles: the shape's as they now stand (its airscrews and its bay already lifted out), three corners each, wound
	 * either way: a triangle faces the way its corners' facings say, as FMiniatureMesh::Face winds it.
	 * A man's piece (what joins at the same places, 0.1 mm, in one paint) is turned when it is whole (TurnedLeast triangles
	 * or more, and four in five of its edges shared by two) and its facings point into it (its volume, summed by them, is
	 * less than nothing).
	 * A wall is lined when its middle lies within LinedWithinM of a pane's middle, behind that pane, with its back to it.
	 */
	Opened Open(const Paints& Are, const std::vector<int>& PointPaints, const std::vector<double>& Points, const std::vector<double>& Facings, const std::vector<int>& Triangles);

	/**
	 * Glass from afar. Brian's Mac, 23 December 2026, a Lancaster from 45 m against a bright sky: her greenhouse and her
	 * mid-upper turret read as cages of bare wire. Close up a pane is seen by what is behind it, the men and the walls; from
	 * 45 m those are a few dots, a dome that stands clear of her back has only sky behind it, and four fifths of that came
	 * through, so nothing was left of the glass but its frames. Perspex seen from afar is seen by its own haze and by what
	 * it mirrors. So a pane's tint grows with its distance from the eye: Tune::Veil within VeilFromM, evenly more to
	 * Tune::Far at VeilFromM + 1 / VeilPerM (60 m) and beyond, where she is close to the painted glass her far shape takes
	 * over with at 300 m. Far set to Veil: the same glass at any distance, as it was. (Tried on her from 45 m by these sums:
	 * 0.70 from 90 m still a cage, 0.85 from 45 m as good as painted.)
	 */
	constexpr double VeilFromM = 12.0;
	constexpr double VeilPerM = 1.0 / 48.0;

	/** The material's numbers (M_AirGlass's "Glass..." parameters; -TheaterAirGlassLook=veil,face,rim,glint,far). */
	struct Tune
	{
		/** How much of what is behind a pane its tint takes, looked at squarely (0 clear, 1 today's solid paint): close up,
		 * and from afar (VeilFromM). */
		double Veil = 0.16, Far = 0.80;
		/** How much of the sky or the cloud it mirrors, looked at squarely (two faces of Perspex, 4 % each) and at its rim. */
		double Face = 0.08, Rim = 0.85;
		/** How bright the sun's glint off it is (1; 0 none). */
		double Glint = 1.0;
	};

	/** Parses -TheaterAirGlassLook= into T: each number optional and clamped (veil, face, rim 0..1, glint 0..4, far 0..1);
	 * false, and Why, for anything not read whole. */
	bool ParseLook(const std::string& Words, Tune& T, std::string& Why);

	/** The types whose glass stays painted with the row on, a comma between two: for one whose cockpit is not fit to be looked
	 * into, so that a fault in one file costs that type alone and not the row. Each by the name of the file she flies from
	 * ("Betty", "BomberFine"). None today. */
	constexpr const char* StillPainted = "";

	/** Whether an aircraft drawn as Shape ("Betty:JAP", or "Betty" alone) keeps her painted glass: named, whole, in
	 * StillPainted or in Asked (a run's own, -TheaterAirGlassNot=Betty,Nell). Spaces about a name do not count. */
	bool StaysPainted(const std::string& Shape, const std::string& Asked);

	/** The sun's glint at Glint 1, in the scene's units (a white wall square to the key's 7 gives back 2.2). */
	constexpr double GlintLight = 4.0;

	struct Seen
	{
		/** The material's emissive and opacity: the picture is Light x Share + what is behind x (1 - Share). */
		AirSheen::Rgb Light;
		double Share = 0.0;
	};

	/** M_AirGlass's sums, in its nodes' order: a pane of colour Albedo (linear) facing N, seen from E, the sun toward S;
	 * Sun the glint's strength (Tune::Glint x GlintLight by day, 0 by night); Sky and Below the two halves of the world's
	 * light (AirSheen::FillOf); AwayM how far from the eye it is, metres along the eye's way (the engine's pixel depth). */
	Seen Look(const AirSheen::Rgb& Albedo, const AirSheen::Vec3& N, const AirSheen::Vec3& E, const AirSheen::Vec3& S, double Sun, const AirSheen::Rgb& Sky, const AirSheen::Rgb& Below, const Tune& T, double AwayM = 0.0);
}
