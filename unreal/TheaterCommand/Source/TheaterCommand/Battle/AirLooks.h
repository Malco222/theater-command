#pragma once

// The aircraft's looks of 11 December 2026 (Brian's raid of 10 December on his Play build: items 5, 6, 7 and 11 of his
// list), the parts that are plain arithmetic, kept here so that the cloud tests build them as the game does
// (Tools/air_show/air_looks_test.cpp). Each is drawn only with its own row of the Battle rules card on:
// - flyPropSoft: an airscrew close to a see-through grey blur with a faint arc behind each blade (MakeSoftDisc), in
//   place of "flyPropSpin"'s near-black smear; and never a modeller's blur disc drawn solid (BlurOnly).
// - flyNoseArtSkin: a bomber's nose art painted into a fine mesh of its own on her own paint (PaintPanel), in place of a
//   picture on M_TallyMark, which drew a grey chequer on the Mac (P48) and is not in the repository.
// - flyHitSkin: each strike's hole, torn bare metal and soot laid as a small mesh on her own paint (LayStrike), in
//   place of a decal on M_HitMark (not in the repository either), on her far shape as well as her near one.
// - flyMarkFit: a national mark laid on the curve of her skin (Drape), not a flat disc standing off a cambered wing.

#include "Battle/AirNoseArt.h"
#include "Battle/AirScrew.h"

#include <vector>

namespace AirLooks
{
	// ---- flyPropSoft ----------------------------------------------------------------------------------------------

	/**
	 * A turning airscrew close to, as a film's camera sees one: a see-through grey disc, clear at the boss and soft at the
	 * tips, with a faint arc behind each blade that turns with the disc so that the turn shows. AirScrew::MakeDisc's rings
	 * and its near disc's NearRound points about each, both faces, so it is laid as that disc was (LayDisc). Colour
	 * SoftRgb (the airscrews' ink takes it as light, unmade: a mid grey), alpha SoftAlpha: never above SoftMost, so the
	 * sky or the wing always shows through it (the "flyPropSpin" smear's 8, 8, 8 at up to 0.85 read as a black disc).
	 */
	AirScrew::DiscMade MakeSoftDisc(double Radius, int Blades);
	/** How much of what is behind the soft disc hides at a point (0 to 1): Ahead as AirScrew::SmearAlpha's; Ring 1 at half
	 * the radius, 2 at nine tenths (0 at the boss's ring and the tips'). */
	double SoftAlpha(double Ahead, int Ring);
	constexpr unsigned char SoftRgb[3] = { 46, 46, 48 };
	constexpr double SoftHaze = 0.07;  // all round, between the arcs
	constexpr double SoftArc = 0.45;   // more just behind each blade, fading round to the next
	constexpr double SoftMost = 0.45;

	/** By triangle: true where all three corners wear a blur paint (the modeller's own blur disc and its tips' ring). */
	std::vector<bool> BlurOnly(const std::vector<int>& Paints, const AirScrew::PaintsAre& Are, const std::vector<int>& Triangles);

	// ---- noseArtSkin ----------------------------------------------------------------------------------------------

	/** A small coloured mesh: points and normals (x, y, z each), sRGB colours (r, g, b each), triangles (three points). */
	struct Coloured
	{
		std::vector<double> Points, Normals;
		std::vector<unsigned char> Rgb;
		std::vector<int> Triangles;
		int Count() const { return static_cast<int>(Points.size() / 3); }
	};

	/**
	 * A nose art panel's side painted from its picture (Rgba, Width x Height, rows from the top, sRGB, as the PNG holds
	 * it): each of the panel's triangles cut into cells about CellM metres across (the panel's own points, in the file's
	 * frame, metres), each cell one colour, the picture's average over the cell (its clear pixels not counted), and a cell
	 * whose picture is mostly clear left out (the panel's skin shows there, as M_TallyMark's mask did). Each cell its own
	 * three points, in its triangle's own order (so it faces out as the panel does), its facing the panel's there. A panel
	 * that would be cut into more than PaintMostCells cells (the B-17's 2.7 m2 at 2 cm: 38,000) is cut coarser until it is
	 * not, so that no painting costs more than that many triangles a side however large its panel (paintings cover 13 to
	 * 51 per cent of their pictures, so at most about half of them drawn).
	 */
	constexpr int PaintMostCells = 16000;
	Coloured PaintPanel(const AirNoseArt::Side& Side, const unsigned char* Rgba, int Width, int Height, double CellM);

	// ---- flyHitSkin -----------------------------------------------------------------------------------------------

	/** One strike's mark on her skin, in her mesh's own frame and units (Units a metre): where it lies on the skin and the
	 * way out there; Soot its half width in metres, Hole its hole's share of that, Dark how dark its soot, Ragged and Star
	 * how torn (AirBattleMarks.cpp's MarkLooks), Kind (0 a round, 1 a cannon shell, 2 a heavy one), Turn in degrees, Aft the
	 * way the air runs past her there (her mesh's +X, the tail), and Skin her paint under it (sRGB). */
	struct Strike
	{
		double At[3] = { 0.0, 0.0, 0.0 };
		double Out[3] = { 0.0, 0.0, 1.0 };
		double Aft[3] = { 1.0, 0.0, 0.0 };
		double Soot = 0.06, Hole = 0.55, Dark = 0.35, Ragged = 0.2, Star = 0.0;
		int Kind = 0, Turn = 0;
		unsigned char Skin[3] = { 80, 82, 60 };
	};
	/**
	 * Lays one strike onto Out: soot blown back over her paint (her own paint darkened, drawn out toward the tail), a lip
	 * of torn bare metal (bright aluminium: the paint is gone there), and the hole, near black; a shell's torn into a star.
	 * Each a fan a few millimetres over the one under it (LiftM each), both faces. Returns the triangles laid.
	 */
	int LayStrike(const Strike& S, double Units, Coloured& Out);
	constexpr unsigned char MetalRgb[3] = { 196, 198, 201 };
	constexpr unsigned char HoleRgb[3] = { 14, 13, 12 };
	constexpr unsigned char SootRgb[3] = { 34, 31, 28 };
	constexpr double StrikeLiftM = 0.004;

	// ---- flyMarkFit -----------------------------------------------------------------------------------------------

	/** A point in the model's own frame (AirScrew's Vec3). */
	using Vec3 = AirScrew::Vec3;

	/** What Drape did to a mark: its points moved onto the skin, those with no skin under them (the mark overhangs an
	 * edge there), the most it moved one, and how far its middle stood off the skin before. */
	struct Draped
	{
		int Moved = 0, Overhang = 0;
		double MostMoveM = 0.0, MiddleOffM = 0.0;
	};

	/**
	 * Lays a flat mark onto the curve of the skin under it. The mark was laid flat through Middle, facing Out (a unit
	 * vector), Radius across (metres), its points (Mark, those from First on) a layer's hair apart along Out. Each point is
	 * brought down (or up) along Out onto the nearest of the skin's faces there (Skin, SkinTriangles: the model's own
	 * points and triangles, metres) and kept its own layer's height over it, plus the height the mark's middle stood over
	 * the skin (held between MinLiftM and MaxLiftM). A point with no skin under it within its reach keeps its height from
	 * the nearest one that has (it does not hang in the air past a leading edge), and is counted Overhang. SkinFacings,
	 * where given (a facing a skin point), leaves out the faces that look away from the mark: a wing's other side.
	 */
	Draped Drape(std::vector<Vec3>& Mark, size_t First, const Vec3& Middle, const Vec3& Out, double Radius, const std::vector<Vec3>& Skin,
	             const std::vector<int>& SkinTriangles, const std::vector<Vec3>* SkinFacings = nullptr);
	constexpr double MinLiftM = 0.003, MaxLiftM = 0.02;
}
