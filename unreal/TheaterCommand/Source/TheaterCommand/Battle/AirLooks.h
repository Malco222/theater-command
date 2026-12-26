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

	/** A point in the model's own frame (AirScrew's Vec3). */
	using Vec3 = AirScrew::Vec3;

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
	 * Lays one strike onto Out: soot blown back over her paint (her own paint darkened, thinning out to it, drawn out toward
	 * the tail), bare metal where the paint has flaked off (bright aluminium, uneven, wider to one side), and the hole, near
	 * black and ragged; a shell's torn into a star. No two alike, by their Turn.
	 * Each a fan a few millimetres over the one under it (LiftM each), both faces. Returns the triangles laid.
	 * Skin: her skin's triangles about it (three corners each, any order round), where given: each fan is bent along that
	 * skin and ends at its edge, so that nothing of a mark by a wing's trailing edge or a canopy's rear hangs in the air
	 * (Brian's Mac, 23 December 2026). Without it, or with none near, flat, as it was.
	 */
	int LayStrike(const Strike& S, double Units, Coloured& Out, const std::vector<Vec3>* Skin = nullptr);
	constexpr unsigned char MetalRgb[3] = { 196, 198, 201 };
	constexpr unsigned char HoleRgb[3] = { 14, 13, 12 };
	constexpr unsigned char SootRgb[3] = { 34, 31, 28 };
	constexpr double StrikeLiftM = 0.004;

	/**
	 * A strike on glass that is seen through (the rows "flyGlass" and "flyB17New"). Brian's Mac, 23 December 2026, the silver
	 * Mustang from 8 m: the black hole, the ring of bare metal and the disc of soot of two rounds hung in the air beside her
	 * pilot's face, laid on a clear canopy as on her skin. Perspex has no paint to scorch and no metal to bare: it stars.
	 * The same on painted glass, which is no metal either. Panes: her panes' corners, three a pane, in the frame and units of
	 * the strike's place.
	 */
	struct Pane
	{
		bool bOn = false;
		double Away = 0.0;
		Vec3 At, Out;
	};
	/** The nearest place on the panes to From, and the way its pane faces, on the side Toward points to. */
	Pane NearestPane(const Vec3& From, const Vec3& Toward, const std::vector<Vec3>& Panes);
	/** Where a strike lies on her glass (bOn false: it does not): the glass is as near to where it struck (Struck) as her
	 * skin is (Laid, where it was laid on that), or its marks, reaching Reach round it there, would lie over a pane. */
	Pane PaneStruck(const Vec3& Struck, const Vec3& Laid, const Vec3& Toward, double Reach, const std::vector<Vec3>& Panes);
	/** How far a strike's soot, ring and hole reach round it, as a share of its half width (behind it farther, by the air). */
	constexpr double StrikeReach = 1.3;
	/**
	 * A strike laid on what is inside her cockpit or a turret (her pilot, his sight, the far wall's lining), brought out to
	 * where the round came in. The same Mustang on the day's last build: one black hole in its ring still hung before her
	 * pilot's face, behind the windscreen's frame, for the place it struck was nearer to what is in there than to the glass.
	 * Inside is a place whose own face has a wall or a pane before it nearly whichever way it looks (InsideFar, metres), a
	 * pane somewhere among them; from there the way out (Toward) is followed to the last pane or wall on it. Returns the pane there, or one the
	 * mark would lie over (Reach); or, bOn false, the skin there in Outside, and in Which its triangle. bInside false: it
	 * lay on the outside, and nothing is changed. Skin: every triangle of hers within InsideFar of the place.
	 */
	struct Brought
	{
		bool bInside = false;
		Pane On, Outside;
		size_t Which = 0;
	};
	Brought BringOut(const Vec3& Laid, const Vec3& Out, const Vec3& Toward, double Reach, double Units, const std::vector<Vec3>& Panes, const std::vector<Vec3>& Skin);
	constexpr double InsideFar = 2.0;
	/**
	 * Where a strike's hole and ring (Ring across from their middle) lie whole on her skin, at or beside the place it was laid
	 * on: as it was where they do; else, of twelve places a ring's width or two off, the nearest on which the most of them
	 * does. The same Mustang: a small ring just off her wing's trailing edge, laid on the edge itself, a finger thick, facing aft.
	 * Struck: where the round struck, for the side of a wing it came at. As high over the skin as the place given.
	 * Skin: each triangle's corners in the order that its cross looks out of her.
	 */
	Pane SeatOn(const Vec3& At, const Vec3& Out, const Vec3& Struck, double Ring, double Units, const std::vector<Vec3>& Skin);
	/**
	 * Lays one strike on a pane: a small hole, the crazed white round it, and cracks out from it (seven for a round, ten and
	 * twelve for shells) as long as its marks on the skin are wide, bent along the pane and ending at its edge. No soot, no
	 * metal. Both faces, so it is seen from inside too. Returns the triangles laid.
	 */
	int LayCrack(const Strike& S, double Units, const std::vector<Vec3>& Panes, Coloured& Out);
	constexpr unsigned char CrazedRgb[3] = { 204, 212, 216 };

	// ---- flyMarkFit -----------------------------------------------------------------------------------------------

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

	// ---- flyPropFilm (pass 2 of 11 December 2026: Brian's Mac stills, "close airscrews look frozen") -------------------

	/**
	 * How much of a ring at R (a share of the radius, 0 to 1) the blades of a Blades-bladed airscrew cover seen square
	 * on: every aircraft's blade in Content/Models is Tools/build_plane.py's one blade made to its radius, and this is
	 * that blade measured (air_prop_film_test F1 measures it again on every model and holds this to it): a third of the
	 * ring by the root, a sixth half way out, a twentieth at the tips, for three blades; four blades a third more.
	 * (Four of the small countries' fighters, the P.24, Gladiator, D.XXI and M.S.406, have slimmer blades of their own,
	 * which cover about two thirds of that. Their discs are drawn by this one all the same, and show as well over cloud
	 * as every other machine's: the veil hides 14 per cent more of the sky than their own blades would a quarter of the
	 * way out, 6 half way and 3 by the tips.)
	 */
	double BladeCover(double R, int Blades);
	constexpr double CoverRings[10] = { 0.075, 0.175, 0.275, 0.375, 0.475, 0.575, 0.675, 0.775, 0.875, 0.975 };
	constexpr double CoverOfThree[10] = { 0.0, 0.375, 0.27, 0.217, 0.175, 0.15, 0.125, 0.10, 0.083, 0.05 };

	/**
	 * A turning airscrew close to, as a cine camera's film shows it (the row "flyPropFilm"). A newsreel or gun-camera
	 * frame is open for about half its time (a 180-degree shutter: 1/48 s at 24 frames a second), and at cruise a B-17's
	 * airscrew turns some 150 degrees in that time, more than the 120 between her blades: each blade smears into a
	 * see-through veil, as dark as the blades cover the ring (BladeCover), a little darker on the print (film's own
	 * contrast, FilmGamma), and three softer, darker sweeps where two blades' smears overlap in the one frame. The
	 * painted tips (the file's blade_tip or blur_tip) are a faint ring in their own colour. Nothing in it has an edge:
	 * no blade is drawn at speed, in a still or in motion; the sweeps turn slowly as a film's do (the scene turns the disc
	 * ScrewTurns a second, a film's strobe), and a feathered engine's still blades are drawn apart (MakeFeathered).
	 * Rings FilmRings then, in the tips' paint where it has one, FilmTipRings; FilmRound points about each, both faces
	 * (all the front faces first, as AirScrew::MakeDisc's). Colour FilmRgb as the airscrews' ink takes it (as light,
	 * unmade: a mid grey, darker than a bright sky and lighter than the sea); the tips' paint made linear as
	 * AirScrew::MakeTipArcs makes it. Tip null, or the tips unpainted: the veil goes on to the tips in grey. Strength:
	 * every point's alpha times it (0 to FilmStrengthMost, never past FilmStrongMost), for the Mac's eye to try a darker
	 * or lighter veil without a new build (the development word -TheaterAirPropFilmStrength=; 1, the measured look,
	 * without it).
	 */
	AirScrew::DiscMade MakeFilmDisc(double Radius, int Blades, const unsigned char* Tip, double Strength = 1.0);
	/** How much of what is behind the film disc hides at R (a share of the radius) a share Off of the way from one sweep's
	 * middle to the next's (0 to 1): the blades' cover there, Sweep times it (FilmSweepLow between the sweeps, up to
	 * FilmSweepHigh at a sweep's middle: the one smear and the two), through film's contrast, never over FilmMost. */
	double FilmAlpha(double R, double Off, int Blades);
	/** The sweeps' share at Off: FilmSweepLow, rising in a raised cosine FilmSweepHalf wide each side to FilmSweepHigh; its
	 * mean over the turn is 1 (the veil as dark on average as the blades cover). */
	double FilmSweep(double Off);
	constexpr double FilmGamma = 1.5;       // a film print's overall contrast: 15 per cent of the light lost reads 22
	constexpr double FilmSweepLow = 0.8, FilmSweepHigh = 1.6, FilmSweepHalf = 0.25;
	constexpr double FilmMost = 0.36;       // never more of the sky hidden than this: a veil, never a disc
	constexpr double FilmTipLift = 1.6;     // the tips' paint seen a little more than its cover (bright paint on a dark smear)
	constexpr unsigned char FilmRgb[3] = { 34, 34, 36 };
	constexpr double FilmRings[7] = { 0.14, 0.24, 0.38, 0.52, 0.66, 0.80, 0.93 };
	constexpr double FilmTipRings[3] = { 0.93, 0.965, 1.0 };
	constexpr int FilmRound = 60;
	constexpr double FilmStrengthMost = 2.5, FilmStrongMost = 0.9;

	/**
	 * A stopped engine's feathered blades (the row "flyPropFilm"): Battle/AirBattle.cpp's still blades, point for point
	 * where they were (each blade a broad face along the shaft, its chord edge on to the wind, and a thin one across it,
	 * from 0.12 of the radius to the tip), cut at FeatherTipFrom so that the outer part wears the tips' paint (Tip, sRGB
	 * as the file gives it; null: all the blade's grey). In the airscrew's own frame (shaft along X); sRGB colours, for
	 * the aircraft's lit ink. Both windings of each face.
	 */
	Coloured MakeFeathered(double Radius, int Blades, const unsigned char* Tip);
	constexpr double FeatherTipFrom = 0.934; // (the finer B-17's and the Wellington's blade_tip paint, measured: 0.934 to 1.0)
	constexpr unsigned char FeatherRgb[3] = { 38, 38, 40 };

	// ---- flyPropOverCloud (15 December 2026, pass 3) -----------------------------------------------------------------
	// The Mac's stills of 15 December: over blue sky and the sea the film disc is faintly there, but over a bright white
	// cloud deck it is not seen at all, at strength 1.0 or 1.4, so a near B-17 over cloud looks as if her engines were
	// stopped. The veil is laid in the scene's light, before the battle's grade and the engine's filmic tone curve, and a
	// bright deck sits on that curve's shoulder: there a share of the light taken away moves the screen a third to a
	// quarter as far as it would on a print (Tools/air_show/air_prop_cloud_test.cpp proves it from the curve and
	// measures it in the stills). So with the row on, the veil takes a larger share of the light behind it, in the
	// blades' own dark grey, the share eased in (CloudShare of the ring's film share, never past CloudMost) and the sweeps
	// laid on it, never past CloudPeak. Over cloud it
	// reads by about as much as film shows it; over blue sky it is a grey veil, never a plate; over the sea about as
	// faint as before. The sweeps, the tips' ring (its share eased up the less, CloudTipGain, so it is not a bright hoop
	// over dark ground) and the geometry are the film disc's, point for point. The far copies' faint disc of "flyPropBlur"
	// the same (MakeCloudBlurDisc).

	/** The law the row lays (the development word -TheaterAirPropCloud=gain,most,floor,tipgain tries others): Gain, how
	 * much more of the light behind a ring takes than the film veil (eased in, never past Most); Floor, the light the
	 * blades give back (their own dark grey, as the airscrews' ink takes it: unmade bytes); TipGain the tips' ring's. */
	struct CloudLaw
	{
		double Gain = 0.0, Most = 0.0, TipGain = 0.0;
		unsigned char Floor = 0;
	};
	constexpr double CloudGain = 5.5, CloudMost = 0.45, CloudTipGain = 2.0, CloudTipMost = 0.45;
	constexpr unsigned char CloudFloor = 24;
	/** The most any point takes, a sweep's middle at the hub included; and how deep the sweeps are laid on the eased
	 * share, a share of the film disc's (its FilmSweepLow to FilmSweepHigh about their mean of 1). */
	constexpr double CloudPeak = 0.55, CloudSweepDepth = 0.5;
	constexpr double CloudGainMost = 8.0, CloudMostMost = 0.8;
	CloudLaw CloudLawShipped();
	/** The share of the light behind taken by a ring the film veil would take Share of (0 to 1): Most (1 - exp(-Gain
	 * Share / Most)), Gain times it while small, never past Most; 0 for Most or Gain at 0 or under. */
	double CloudShare(double Share, double Gain, double Most);
	/** MakeFilmDisc's disc, point for point and triangle for triangle (the same rings, sweeps and tips), each veil point
	 * in Law.Floor's grey taking CloudShare of its ring's film share without the sweeps (Strength times it, as
	 * MakeFilmDisc's), times the sweeps (FilmSweep, CloudSweepDepth of it), never past CloudPeak; the tips' ring in the tips' paint the same by
	 * TipGain and CloudTipMost. */
	AirScrew::DiscMade MakeCloudDisc(double Radius, int Blades, const unsigned char* Tip, double Strength, const CloudLaw& Law);
	/** AirScrew::MakeBlurDisc's far disc point for point, in Law.Floor's grey, each ring taking CloudShare of its share. */
	AirScrew::DiscMade MakeCloudBlurDisc(double Radius, int Blades, const CloudLaw& Law);

	// ---- flyPlaneShade and flyPlaneWorn (15 December 2026) ---------------------------------------------------------
	// Brian, 15 December 2026: "use blender of whatever you need to help improving the graphics to make it look even
	// more realistic". Every aircraft was one flat colour a paint, lit only by the sun: no shadow where a wing meets the
	// body, and paint as even as a plastic kit's. Two looks, each behind its own row of the Battle rules card:
	// - flyPlaneShade: the shadow in each aircraft's corners (wing roots, nacelle joins, the cockpit's well, under the
	//   tailplane), worked out in Blender (Tools/plane_shade.py) and kept in its file as "shade", a number a point: 1
	//   open to the sky, less in a corner. The miniatures darken each point's finished paint by it
	//   (FMiniatureMesh::bPlaneShade), and an earned colour keeps it (AAirBattle::UnitColoursLay, ShadeKept below).
	// - flyPlaneWorn: the aircraft drawn on their own meshes wear M_MapSurface's worn paint, which their ink had left
	//   at nothing: soft patches a little darker and paler than the paint, laid out in the aircraft's own space so they
	//   stay put on it, and the paint worn through to bare metal in small specks, most where its file says it is worn
	//   (its leading edges and walkways). The far copies keep the plain ink: the patches' mean is about the paint's
	//   own, so nothing steps where an aircraft changes from one to the other.

	/** The most the development word -TheaterAirPlaneShadeStrength= may ask (1: the file's shade as baked). */
	constexpr double ShadeStrengthMost = 1.5;
	/** How much of a point's light is kept: its file's shade (1 open to the sky) by the row's strength, never under
	 * ShadeLeast. As FMiniatureMesh lays it on the paint (Campaign/CampaignMiniatures.cpp). */
	constexpr double ShadeLeast = 0.2;
	inline double ShadeKept(double Shade, double Strength)
	{
		const double By = Strength < 0.0 ? 0.0 : Strength > ShadeStrengthMost ? ShadeStrengthMost : Strength;
		const double Kept = 1.0 - By * (1.0 - Shade);
		return Kept < ShadeLeast ? ShadeLeast : Kept > 1.0 ? 1.0 : Kept;
	}
	/** The worn paint's settings on the aircraft's ink (M_MapSurface's parameters of the same names; Tools/build_content.py,
	 * build_map_surface): how much of the worn paint ("Wear": the patches run from 0.80 to 1.22 of the paint at 1, so
	 * about 0.89 to 1.12 at 0.55), the patches' size ("BlotTiling", turns of the noise a centimetre: one turn in 2 m),
	 * how readily unworn paint chips ("ChipAt": the pieces' is -0.78; lower, fewer), the bare metal's colour
	 * ("ChipColour": aluminium, where the pieces' is dark steel) and the paler top ("TopLight": none, so that the
	 * patches' mean stays about the paint's own). The development word -TheaterAirPlaneWornLook=wear,blot,chipat tries
	 * others on the Mac without a new build. */
	constexpr double WornWear = 0.55, WornBlotTiling = 0.005, WornChipAt = -0.92, WornTopLight = 0.0;
	constexpr double WornChipRgb[3] = { 0.52, 0.53, 0.55 };
}
