#pragma once

#include "Battle/LandField.h"
#include "Battle/LandTrench.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * The ground battle's shell holes, in plain C++ so the cloud test lays the same ones the game draws (Brian on the first
 * stills, 21 November: "the graphics for the terrain need a lot of work"; a shell hole was a flat dark disc on the
 * grass). A fresh hole reads as torn earth: a raised ragged rim of thrown soil, drier and lighter at its crest; a
 * darker, damp hollow; rays of thrown soil running out over the grass; clods and torn turf scattered round it; brown
 * earth colours, never a black disc. Sized by the round: a mortar bomb, a 75 or an 88's high explosive, a 105. Every
 * hole stays for the whole battle (the art director's ruling).
 *
 * Brian, 22 November: "explosions should create craters". A hole of a mortar bomb or bigger is dug: its bowl goes down
 * into the ground (a mortar's 0.35 m, a 105's 0.8 m, a 150's 1.2 m at its middle) and the ground drawn over it is cut
 * away inside the bowl's wall (Dug), so a man stands in it, a low camera sees into it and its far wall shades as earth
 * does. The cut runs where the hole's own wall already stands over the ground (the 0.86 ring, short of the crest), so
 * the ground's cut edge is never seen. A grenade's scuff and a small round's hole are laid over the ground as before,
 * their floor a few centimetres up. Older holes, the tracks' marks and the ground are cut alike by a new hole's cut,
 * and a new hole is laid on what is there: the floor of an older one where it was torn in it. Colours are 8-bit sRGB vertex colours for the game's M_MapSurface (made linear
 * there), as LandField's are; the meshes are LandField::Mesh, in the field's frame (metres, x east, y north, z up),
 * counter-clockwise seen from above.
 *
 * Cost: a 105's hole is some 270 points and 480 triangles, a mortar's about 200 and 340 (with crater variety about
 * twice the points and 1.7 times the triangles: its spray, more sides, a puddle's water); a few hundred holes by the
 * end of a battle are some 100,000 points. They are kept by place: each 64 m square of the field (a Patch) is its own
 * mesh in the game, its holes in sections of PerChunk. The engine copies and uploads every section of a mesh again
 * when any one of them changes, and the shadows cached under that mesh's bounds are drawn again; so a new hole makes
 * the game send one section of one small mesh, and only the shadows in and round that square are redrawn.
 */
namespace LandCrater
{
	using LandField::Rgb8;

	/** How big a hole a round leaves. */
	struct Size
	{
		/** The hole across its rim's crest, metres (0: no hole). */
		double Across = 0.0;
		/** How high the rim's crest stands over the ground, metres. */
		double Rim = 0.0;
		/** How far the thrown soil reaches, as a share of the hole's radius (its rays a little further). */
		double Reach = 1.9;
		/** The clods thrown round it, and the biggest's size, metres. */
		int Clods = 0;
		double Clod = 0.1;
		/** Points round each ring (fewer for the small holes). */
		int Sides = 20;
		/** How deep its bowl goes under the ground at its middle, metres (0: laid over the ground, nothing cut). */
		double Deep = 0.0;
		/** 0 a fresh hole; up to 1 one long weathered (scarred ground: Field::Add's Months): no blast soot in it. */
		double Weathered = 0.0;
		/** 1: the thrown soil feathered into the ground past its reach, its thin edge flush on it (the art director, 23
		 * November); 0: the old edge, ended at its reach a little over the ground (Field::bOldEdge, for the A/B). */
		double Feather = 1.0;
		/**
		 * Crater variety (release 2, Field::bVariety; Brian, 23 November: "make the explosion craters different
		 * varations so its not always the same"). Each neutral as given here, and Lay reads none of them while Vary is
		 * 0, so a hole without them is laid as before to the byte. Long: how much longer it is along the way the round
		 * came than across (1 round; a slanting round stretches its hole, a mortar bomb falling steeply hardly at all).
		 * Heading: the way the round was going, radians from east (its long axis, and the soil it threw, lie along it).
		 * Throw: 0 to 1, how much of the thrown soil goes forward and out in two wings to either side of it, the
		 * butterfly a slanting burst throws, with little behind. Scorch: 0 to 1, the burst's star of blackened soil
		 * round it. Subsoil: 0 to 1, the lighter soil from under the topsoil (clay, chalk, loess) a deep hole throws up
		 * on its crest. Vary: the variety's own dice (0: none of it).
		 */
		double Long = 1.0;
		double Heading = 0.0;
		double Throw = 0.0;
		double Scorch = 0.0;
		double Subsoil = 0.0;
		uint64_t Vary = 0;
		/**
		 * Crater variety, the art director's round 1 (23 November: "feather the outer edge into broken, speckled spray:
		 * clods and dots that thin out, rays of uneven length, and no straight edge anywhere"; "in mud, deep holes hold a
		 * puddle with the sky in it, under a dark wet ring"). Spray: specks of soil thrown past the thick soil out over
		 * the thin edge and beyond it, laid after the clods as clods are (Field::TopAt reads them so). Puddle: 0 to 0.6,
		 * the share of the bowl's depth that water stands in it (a flat disc of PuddleWater, which TopAt does not read:
		 * a man wades in it). Both 0 unless Vary.
		 */
		int Spray = 0;
		double Puddle = 0.0;
		/** The soil lying loose (Field::bLoose): how many lumps of it lie on the rim and down the bowl's sides, over what is
		 * laid without them; 0 none of it, the hole as before to the byte. Under a hand high, and not read by TopAt. */
		int Lumps = 0;
		/** Beside a hedge bank, the banks' rise (Field::Bank; none: no bank within its reach): its thrown soil lies up the bank's
		 * face and ends at the top (Avoid), and a side whose faces would stand clear of the ground, spanning from the bank down
		 * to the field, is drawn in till they lie on it. Read only with Vary. */
		const std::function<double(double X, double Y)>* Bank = nullptr;
	};

	/** A flooded hole's water (Size::Puddle): murky brown-grey, darker than the mud round it, as water shows from
	 * above (the sky in it only at a low eye's angle, which a vertex colour cannot do: the material's to give, the art
	 * director's carry, 23 November); a little darker at its edge; two colours only, so a test can tell it. */
	inline constexpr Rgb8 PuddleWater = { 66, 62, 54 };
	inline constexpr Rgb8 PuddleShore = { 58, 54, 47 };

	/**
	 * The hole a round leaves, by the effects kit's name for it (LandPlay::Effect::Name) and its calibre: "grenade" a
	 * scuff half a metre across; "light" (a 37 to 57 mm high explosive) 0.9 m; "mortar" (the 81 mm bomb) 1.3 m; "gun75"
	 * a tank's or anti-tank gun's high explosive, 1.5 m for a 75 and 1.8 m for an 88 (by CalibreMm); "howitzer" or
	 * "field" (the 105) 2.8 m; "heavy" (a 150) 4 m. Any other name: by the calibre, a 75's from nothing given.
	 */
	Size SizeOf(const std::string& Name, double CalibreMm);

	/** The soil a hole is torn in (8-bit sRGB): its damp hollow, its wall, its dry crest, the soil thrown out, the
	 * thrown soil's far thin edge over the grass, and the clods (and torn turf's green). */
	struct Soil
	{
		Rgb8 Hollow, Wall, Crest, Thrown, Edge, Clod, Turf;
		/** An old hole grown over (Field::AddOld): the share of its sides' points still showing bare soil, and that soil. */
		double Bared = 0.0;
		Rgb8 Bare;
		/** How much each point's tone wanders: 1 for torn soil, less for grass grown over it. */
		double Mottle = 1.0;
		/** Crater variety (Size::Subsoil, Size::Scorch): the soil from under the topsoil a deep hole throws up, and how
		 * much of the burst's soot the far spray of specks carries (Size::Spray: snow shows it dark far out on the white,
		 * sand a little; elsewhere the specks are the thrown soil's colour). The thin edge itself is always the ground's
		 * own colour: soot on it drew a grey halo with straight sides on the snow, the art director, 23 November. */
		Rgb8 Sub;
		double EdgeSoot = 0.0;
	};
	/** By the effects kit's ground word: "earth" (the bocage's brown loam), "woods" (darker, with leaf mould), "mud",
	 * "town" (grey with stone and plaster), "sand", "snow" (brown-black earth thrown on the white). Any other: earth. */
	Soil SoilOf(const std::string& Ground);
	/** The soil a shell throws out of a battlefield's open ground (LandField::Ground::MapFields' and UnpaintLaid's); bSteppe:
	 * its black earth. */
	inline Rgb8 ThrownOn(const LandField::Ground& G, bool bSteppe)
	{
		return G.Worn(SoilOf(G.SnowLying() >= 0.5 ? "snow" : bSteppe ? "blackearth" : *G.EarthWord() ? G.EarthWord() : "earth").Thrown);
	}

	/** The drawn ground's height at a place (the field's x and y, metres). */
	using HeightFn = std::function<double(double X, double Y)>;
	/** The drawn ground's own colour at a place (8-bit sRGB): LandField::Ground::ColourAt. */
	using ColourFn = std::function<Rgb8(double X, double Y)>;
	/** The drawn ground's normal at a place, as it is lit there (unit, up): LandField::Ground::DrawnUp. */
	using UpFn = std::function<void(double X, double Y, double& OutX, double& OutY, double& OutZ)>;

	/**
	 * Lays one hole at X, Y into Out (appended), draped on the ground by Height; Seed makes it its own (the same seed,
	 * the same hole). Lift: metres more over the ground for this hole's floor, so two holes laid over each other do not
	 * flicker (Field gives each hole its own few millimetres). Nothing for a size of no width. Under, when given, is the
	 * ground's own colour: the thrown soil's thin edge takes it exactly and the ring inside it leans to it, so the hole
	 * fades into whatever it was torn in (stubble, corn, pasture) with no outline; torn turf takes the ground's colour
	 * too. The same seed lays the same shape with it or without it. A size with Deep digs its bowl under Height and,
	 * when OutCut is given, writes there the outline to cut the ground by (x, y pairs, counter-clockwise, convex: the
	 * hull of its wall's 0.86 ring, where the wall already stands over the ground). The thrown soil is lit by Lit's
	 * normal toward its edge (by the slope of Height across the drawn ground's spacing where none is given), so it is
	 * lit as the ground round it. The thrown soil runs a metre and a half or so past its reach, feathered into the
	 * ground with a broken edge, laid on Thin where given (the ground as drawn, its flat triangles), on Height where not,
	 * its thin edge 2 mm over it. Avoid (read only with Size::Vary): where an older hole's bowl is (Field::InCut) or a
	 * hedge bank falls away behind its top (Field::Bank); the thrown soil is drawn back to stop there, never laid across.
	 * OutLoose (Speed, tc.Speed.FarHolesBare), four numbers where given: the hole's loose soil's own points in Out, as
	 * Field::Hole::Loose keeps them; nothing laid differs.
	 */
	void Lay(double X, double Y, const Size& S, const Soil& Paint, uint64_t Seed, const HeightFn& Height, double Lift, LandField::Mesh& Out,
		const ColourFn& Under = ColourFn(), std::vector<double>* OutCut = nullptr, const UpFn& Lit = UpFn(), const HeightFn& Thin = HeightFn(),
		const std::function<bool(double X, double Y)>& Avoid = std::function<bool(double X, double Y)>(), uint32_t* OutLoose = nullptr);

	/**
	 * Cuts out of a mesh what lies inside a convex outline seen from above (x, y pairs, counter-clockwise): every
	 * triangle that reaches into it is replaced by the pieces of it left outside, on its own plane, their points'
	 * normals and colours taken across it, so the surface outside is unchanged to the last millimetre. Triangles from
	 * index KeepFrom to KeepTo (in Triangles, by threes) are left as they are (a new hole's own). Returns whether
	 * anything was cut.
	 */
	bool CutOut(LandField::Mesh& M, const std::vector<double>& Outline, size_t KeepFrom = 0, size_t KeepTo = 0);
	/** Whether X, Y lies inside a convex outline (x, y pairs, counter-clockwise). */
	bool Inside(const std::vector<double>& Outline, double X, double Y);

	/**
	 * A hedge cutter's breach (release 2; Brian, 22 November 14:19Z, "Let's do 1 and 2": bladed Shermans punch a gap
	 * through a hedgerow where the player picks). Where the bank stood, its earth is torn out down to the field over
	 * the gap; the bank's cut ends are left as ragged faces of fresh earth falling into it, a lip of torn turf at their
	 * tops; the spoil and torn turf she pushed lie heaped on the side she drove out to, a little spilled on the other;
	 * clods strewn. The ground drawn is cut over the bank's footprint (as a dug hole's bowl is), so the tank and the men
	 * go through on the gap's floor. X, Y: the gap's middle on the bank's line; Yaw: the bank's heading there (radians
	 * from east); Half: half the gap at the field's level; Foot: how far the bank's foot reaches either side of its
	 * line; Through: the side she drove out to, +1 to the left of Yaw, -1 to its right.
	 */
	struct Breach
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0, Half = 2.0, Foot = 1.4;
		int Through = 1;
		/** Torn where others may be torn already (the knock-down, LandTopple: a column through one hedge, a corner where
		 * two banks meet): where an older breach has taken the bank away its floor is what this one is laid on, so no
		 * wall of the bank is laid across the gap again. False: laid on the bank as it stood, as a hedge cutter's. */
		bool bOver = false;
	};
	/** The banks' rise over the land at a place (LandField::Ground::BankRise): what a breach takes away. */
	using RiseFn = std::function<double(double X, double Y)>;

	/** All of a battle's holes, kept for the whole battle, grouped by place for the game's meshes. */
	class Field
	{
	public:
		/** Holes a section of a patch's mesh. */
		static constexpr int PerChunk = 24;
		/** A patch's side, metres: a hole belongs to the square its middle is in (its thrown soil may reach a few
		 * metres past the square's edge). */
		static constexpr double PatchSize = 64.0;
		/** Beyond this many, no more are laid (never reached by a battle of the dry run's size; a guard). */
		static constexpr int Most = 2400;

		/** One square of the field's holes: one mesh in the game, one section for each PerChunk of its holes. */
		struct Patch
		{
			/** Which square: its south-west corner is at I * PatchSize, J * PatchSize. */
			int I = 0, J = 0;
			std::vector<LandField::Mesh> Sections;
			int Count = 0;
		};
		/** A section of a patch's mesh. */
		struct Place
		{
			int Patch = 0, Section = 0;
		};

		/** InUnder: the ground's own colour (Lay's Under), or none for the earth colours alone. */
		void Begin(HeightFn InHeight, uint64_t InSeed, ColourFn InUnder = ColourFn());
		/** The soil a hole on plain ground ("earth") throws, where the ground is not the bocage's loam: "blackearth" on
		 * the steppe. Empty for the loam. */
		void SetEarth(const std::string& Word) { Earth = Word; }
		/** A round landed at X, Y on Ground (the effects kit's word): its hole laid, by its name and calibre (SizeOf).
		 * False when it leaves none (a name of no size, water, the guard reached). Dug only where Dig says it may be
		 * (open ground: a field, a pasture, a garden; not a lane, a bank, a yard), when Dig is given. WayX, WayY: the
		 * way the round was going (LandPlay::Effect::Way), read only with bVariety (none: a way of its own dice). */
		bool Add(double X, double Y, const std::string& Name, double CalibreMm, const std::string& Ground, double WayX = 0.0, double WayY = 0.0);
		/**
		 * An old hole from a battle fought here before (scarred ground, release 2: looks only), Months ago: laid as Add
		 * lays a round's, then weathered as the months go, to about a year's: its soot washed out and its clods broken
		 * at once; its bowl silted and slumped, its crest worn down, its thrown soil and then its walls grown over
		 * toward the ground's own colour; the grass round it left standing but over its bowl.
		 */
		bool AddOld(double X, double Y, const std::string& Name, double CalibreMm, const std::string& Ground, double Months);
		/** A hedge cutter's breach torn (Breach), laid as a hole is: its own points in its patch's section, the ground
		 * drawn and older holes cut over the bank's footprint (TakeCuts), the grass round the eye left bare over it and
		 * its spoil. Rise: the banks' rise (the gap's floor is Begin's Height less it). Ground: the effects kit's word
		 * for the soil. False with no Rise, a gap of no width, or past the guard. */
		bool AddBreach(const Breach& B, const RiseFn& Rise, const std::string& Ground);
		/**
		 * Scorched ground round a burnt-out vehicle (release 2, the "scorch" look on trial, off until the art director
		 * and the Mac pass it), laid as a hole is, in its patch's section: a film a centimetre over what lies there (the
		 * ground drawn, an older hole's soil, her own browned grass), its edge the ground's own colour and lit as the
		 * ground. Burnt under 1 (the fire taking hold): the grass round her browned and burnt off, a ring
		 * ScorchReach(Long) out, ragged, darker toward her; 1 (she has burnt a while): her soot core laid over it, her
		 * footprint and 0.8 m more, carried downwind up to 1.6 times as far, black-brown with ash in it. Of: her number;
		 * X, Y: her middle; AlongX, AlongY: her hull's way (a unit way); Long, Wide: her hull, metres; WindX, WindY:
		 * the way the wind blows (any length; 0, 0 none); Ground: the effects kit's word for the soil under her. False
		 * with no ground, a hull of no size, water, past the guard, or when her scorch is already laid that far
		 * (Scorched). Nothing of the holes already laid changes but their sections listed again where it lies over them.
		 */
		bool AddScorch(int Of, double X, double Y, double AlongX, double AlongY, double Long, double Wide, double WindX, double WindY, double Burnt,
			const std::string& Ground);
		/** How far a vehicle's scorch is laid: the most of her records' Burnt (0: none). */
		double Scorched(int Of) const;
		/** Which points of a section are burnt ground and not a hole's (the first, and the one after the last): what lies
		 * between the ground's colour and theirs is soot, not soil (LandField's ThinPaint::Burnt). */
		std::vector<std::pair<uint32_t, uint32_t>> BurntPoints(const Place& Where) const;
		/** How far round her middle a burnt-out vehicle's browned grass reaches, metres (its ring's radius, ragged a tenth
		 * either way): half her length and 2 m. */
		static double ScorchReach(double Long) { return 0.5 * std::max(0.0, Long) + 2.0; }
		/** The floor a vehicle drives on inside a breach's cut (its torn earth, without the clods): false outside every
		 * breach's cut. */
		bool BreachFloor(double X, double Y, double& OutZ) const;
		/** Where a hole may be dug (set before the first Add; none: anywhere). */
		std::function<bool(double X, double Y)> Dig;
		/** How the whole land's colours are worn (LandField::Ground::Worn: "gritty", rain), for the soil to be of the ground
		 * it came from: on ground laid darker the bare soil shone like chalk (set before the first Add; none: as it is). */
		std::function<Rgb8(const Rgb8& C)> Worn;
		/** The drawn ground's normal, to light the thrown soil by (Lay's Lit; set before the first Add). */
		UpFn Lit;
		/** The ground's height as drawn (LandField::Ground::DrawnZ), for the thrown soil to lie on, over Height where
		 * that is higher and not in an older hole's cut (Lay's Thin; set before the first Add; none: Height). */
		HeightFn Drawn;
		/** The hedge banks' rise over the land (LandField::Ground::BankRise; none: the land as it was). A hole's thrown soil
		 * lies up the near face of a bank and ends at its top (Size::Bank, so only with bVariety): its outer rings are one to
		 * two metres apart, and laid right over a bank their triangles stood out of it as pale pyramids and blades. Set
		 * before the first Add. */
		RiseFn Bank;
		/**
		 * The trenches dug before the battle (release 2, on trial "trenches": LandTrench::Works::StandsAt; none: no such
		 * thing): whether anything of theirs stands at X, Y, Z the field's height in and theirs out, bIn in a trench, where
		 * the ground drawn is gone. InCut, TopAt and SurfaceAt answer for them as for the holes, so whoever asks those (the
		 * men's feet, a wire, a fallen tree, the tracks) finds the trench's floor and its banks; a hole torn there is laid
		 * over them, the earth fallen in. Set after Begin; it must bear being asked from several threads at once.
		 */
		std::function<bool(double X, double Y, double& Z, bool& bIn)> Trench;
		/** The crater's edge as it was before 23 November: no feather, its lip 0.6 of the floor's lift over the ground,
		 * a fresh hole's grass cleared to a round 1.2 of its radius (-TheaterLandCraterOldEdge, for the A/B). */
		bool bOldEdge = false;
		/**
		 * Crater variety (release 2, -TheaterLandCraterVariety, off until the art director and the Mac pass it): no two
		 * holes alike. Each round's hole its own size (a fifth either way, now and then a big one), depth and rim; its
		 * fuze (most burst at once; one in eight a delay that digs deep and narrow with a high rim and big clods, one in
		 * ten a graze that scoops a shallow, wide, sooty scar); its slant by the weapon (a tank's or anti-tank gun's
		 * round comes in flat and leaves a long hole with its soil thrown forward and out in two wings, a howitzer's
		 * less, a mortar bomb's falls steeply and leaves a round one), turned along the way the round came; a star of
		 * soot round a fresh burst; a deep hole's lighter subsoil on its crest; and the ground's own ways (mud slumps
		 * wide and low, sand sprays wide and shallow, on snow the thrown earth and soot reach far over the white). The
		 * art director's round 1 (23 November): more points round each hole, its thrown soil broken into tongues and a
		 * spray of specks past its edge, soft rays of soot, a smooth bowl, water in about half the deep holes in mud,
		 * and a newer hole's thrown soil lying on an older one's in its colour (SoilAt).
		 */
		bool bVariety = false;
		/**
		 * The holes' soil lying loose (release 2, on trial "loosesoil"). Seen from a man's height a hole was a black well with a
		 * smooth lip of clay round it: its bowl painted darker than soot lies, its crest one even roll. With this the bowl is the
		 * ground's own damp soil, the crest lies broken and lower, and lumps lie on it, down its sides and on the floor
		 * (Size::Lumps). An old hole, grown over, is as before.
		 */
		bool bLoose = false;
		/** The game's and the checks' one reading of Dig: open ground (a field of corn or stubble, a pasture, rough
		 * grass, the country beyond), not a lane, a bank, a yard, a garden or orchard, the woods (a tree or a hedge would
		 * hang over a bowl dug under it), a floor, a wall's line, water or marsh. bWorks: a dug-in line's bare ground too where no
		 * trench is drawn on it ("loosesoil": it is flat earth, and a hole there was a dark disc in a ring). G must outlive the function. */
		static std::function<bool(double X, double Y)> DigOn(const LandField::Ground& G, bool bWorks = false)
		{
			const LandField::Ground* Gp = &G;
			return [Gp, bWorks](double X, double Y) {
				// (on trial "trenches": a dug-in line's ground is a field round its trenches; a hole on their banks is laid over them)
				const LandTrench::Works* Dug = Gp->Trenches();
				if (Dug && Dug->Off(X, Y) < LandTrench::Works::Reach + 0.3)
				{
					return false;
				}
				switch (Gp->At(X, Y).What)
				{
				case LandField::Drawn::Works:
					return Dug != nullptr || bWorks;
				case LandField::Drawn::Crop:
				case LandField::Drawn::Pasture:
				case LandField::Drawn::Rough:
				case LandField::Drawn::Beyond:
					return true;
				default:
					return false;
				}
			};
		}
		/** The cuts made since the last call (each an outline for CutOut): the game cuts its ground and the tracks'
		 * marks by them. Older holes are cut here, by Add. */
		std::vector<std::vector<double>> TakeCuts();
		/** Whether a point is inside a dug hole's cut (the ground is gone there: what stands on it stands on TopAt). */
		bool InCut(double X, double Y) const;
		/** The surface there now: TopAt inside a cut, else the ground (Begin's Height). */
		double SurfaceAt(double X, double Y) const;
		/** The sections a hole was laid in since the last call, in the order laid: each to be sent to its patch's mesh
		 * again, whole. A patch is numbered when its first hole is laid, so a new patch's number is always the next. */
		std::vector<Place> TakeChanged();
		int Patches() const { return static_cast<int>(PatchList.size()); }
		const Patch& PatchAt(int P) const { return PatchList[static_cast<size_t>(P)]; }
		const LandField::Mesh& Section(const Place& Where) const { return PatchAt(Where.Patch).Sections[static_cast<size_t>(Where.Section)]; }
		int Count() const { return static_cast<int>(Holes.size()); }
		/** A number that goes up each time the torn ground changes (a hole, a breach or a scorch kept, or all of it begun
		 * again): who keeps a height read from TopAt or an answer of InCut asks again once it has moved. */
		uint64_t Edits() const { return EditNo; }
		/** Whether a point is in a hole or on its rim (the grass and corn laid round the eye leave it bare). */
		bool Bare(double X, double Y) const;
		/**
		 * The holes' own face at a point: the highest of their floors, walls, crests, thrown soil and clods over X, Y
		 * (OutZ, metres, the field's height), read from the triangles laid; false where no hole reaches. A hole's rim
		 * stands over the drawn ground (a 105's crest some 0.19 m, a 150's 0.27 m), so a body lying across a rim is laid
		 * on this face, not on the ground under it; inside a dug hole's cut it is the bowl's floor, under the ground. A
		 * hole is not read where a later hole's cut has taken it away.
		 */
		bool TopAt(double X, double Y, double& OutZ) const;
		/**
		 * Crater variety (bVariety): the holes' own soil at a point, as TopAt reads it but their rings' faces only (no
		 * clod, no breach): the highest face's height, and its colour and normal there as laid. A newer hole's thrown
		 * soil lies on an older one's in its colours and light, so no edge shows where it ends over it (the art
		 * director's round 1, 23 November: a grey halo of torn paper with straight sides on the snow, a newer hole's
		 * feathered edge in the field's white lying over an older one's grey thrown soil).
		 */
		bool SoilAt(double X, double Y, double& OutZ, Rgb8& OutColour, double& OutUpX, double& OutUpY, double& OutUpZ) const;
		/**
		 * (Speed, tc.Speed.FarHolesBare, Battle/LandCraterFar.h) Which of a section's triangles are loose soil that a far
		 * level can leave out, a byte a triangle (1: left out): a clod's, a speck of spray's or a lump's faces, and what a
		 * later hole's cut left of one: every triangle with a corner among a hole's own loose points (Hole::Loose). Only
		 * loose soil's faces have such a corner, so nothing else is ever taken: a bowl, thrown soil, a flooded hole's
		 * water, a breach, scorched ground.
		 *
		 * And only loose soil that does not stand out. A hole's clods and spray are one lot and its lumps another; each
		 * lot's points are held against the tone of the hole's own bowl or thrown soil nearest them (0.299 R + 0.587 G +
		 * 0.114 B of the 8-bit colours), and a lot whose mean difference is over LooseShowsOver stays in the far level
		 * whole. Brown soil on brown soil is under it in every land (a recording's holes: clods and spray 9 to 56, lumps
		 * 8 to 28); dark clods and sooty spray on snow or on a city's pale dust are over it (57 to 137 for nine holes in
		 * ten), and drawn both ways those did show from 250 m. Worked out once for each hole, as it is first asked
		 * (Hole::LooseShows), so nothing is worked out while nobody asks. Returns how many triangles are left out. Nothing
		 * else of the holes is changed.
		 */
		size_t LooseFaces(const Place& Where, std::vector<uint8_t>& Out);
		static constexpr float LooseShowsOver = 40.0f;

		struct Hole
		{
			double X = 0.0, Y = 0.0;
			/** Its radius at its rim's crest, and how high its crest stands. */
			double R = 0.0, Rim = 0.0;
			/** Which section of which patch holds its points. */
			Place In;
			/** Its first point in that section (the middle of its floor), the points round each ring, its clods. */
			uint32_t First = 0;
			int Sides = 0, Clods = 0;
			/** How far its thrown soil reaches from its middle at the farthest, metres. */
			double Out = 0.0;
			/** A dug hole's bowl depth and its cut's outline (x, y pairs; empty: laid over the ground). */
			double Deep = 0.0;
			/** How far round it the grass and corn are kept off (Bare), metres; 0: 1.2 of R, a fresh hole's. */
			double BareR = 0.0;
			/** Crater variety: its stretch along Heading (Size::Long; 1: round, R its radius every way). */
			double Long = 1.0, Heading = 0.0;
			std::vector<double> Cut;
			/** A hedge cutter's breach (AddBreach), not a shell's hole: its points a grid in the bank's frame (u along
			 * Yaw, v to its left), NU by NV from First, Step apart from U0, V0; the gap's cut CutU along and CutV across,
			 * the spoil out to SpoilOut on the Through side, BackOut on the other. */
			bool bBreach = false;
			double Yaw = 0.0, U0 = 0.0, V0 = 0.0, Step = 0.3, CutU = 0.0, CutV = 0.0, SpoilOut = 0.0, BackOut = 0.0;
			int NU = 0, NV = 0, Through = 1;
			/** Scorched ground (AddScorch), not a shell's hole: the ground round a burnt-out vehicle, its points a film
			 * laid as a hole's rings are (TopAt and SoilAt read it so), no cut, no clods. Burnt: how far her fire had got
			 * when it was laid (0: none, a shell's hole or a breach; under 1 the grass browned round her as the fire took
			 * hold; 1 her soot core, laid over that once she had burnt a while). BurntOf: her number + 1 (0: none).
			 * BurntX, BurntY: the way the wind laid her soot (a unit way; 0, 0: no wind). */
			double Burnt = 0.0;
			int BurntOf = 0;
			/** The point after its last in that section (a scorch's: BurntPoints). */
			uint32_t Beyond = 0;
			double BurntX = 0.0, BurntY = 0.0;
			/** (Speed, tc.Speed.FarHolesBare, Battle/LandCraterFar.h) Its loose soil's own points in that section: its clods
			 * and spray from Loose[0] up to Loose[1], its lumps from Loose[2] up to Loose[3] (a flooded hole's water lies
			 * between the two); all 0 where it has none (a breach, scorched ground). Kept as Lay lays them; LooseFaces
			 * reads them, and nothing else does. */
			uint32_t Loose[4] = { 0, 0, 0, 0 };
			/** How its clods and spray, and its lumps, stand out from the soil they lie on (LooseFaces; under 0: not yet
			 * worked out). */
			float LooseShows[2] = { -1.0f, -1.0f };
		};
		const std::vector<Hole>& All() const { return Holes; }

	private:
		/** Add and AddOld: Months under 0 a fresh round's hole. */
		bool AddAged(double X, double Y, const std::string& Name, double CalibreMm, const std::string& Ground, double Months, double WayX = 0.0,
			double WayY = 0.0);
		/** Begin's Height, or a trench's bank or floor where one is (Trench). */
		double LandAt(double X, double Y) const;
		HeightFn Height;
		ColourFn Under;
		uint64_t Seed = 1;
		uint64_t EditNo = 0;
		std::string Earth;
		/** SoilOf's paint for a ground word, worn as the land is. */
		Soil WornSoil(const std::string& Ground) const;
		std::vector<Hole> Holes;
		/** The breaches among them (Holes' indexes, in the order laid): BreachFloor looks only at these, never the
		 * squares' lists, since the ground under every eye ray and every tank's footprint asks it. */
		std::vector<int> Breaches;
		/** The scorched ground among them (Holes' indexes, in the order laid): Scorched looks only at these. */
		std::vector<int> Scorches;
		/** The patches by number, and their numbers by square. */
		std::vector<Patch> PatchList;
		std::unordered_map<int64_t, int> PatchOf;
		std::vector<Place> Changed;
		std::vector<std::vector<double>> Cuts;
		/** The holes by 8 m squares of the field. */
		std::unordered_map<int64_t, std::vector<int>> Squares;
		static int64_t SquareOf(int I, int J);
		/** Whether a hole laid after hole After has cut X, Y away. */
		bool CutAfter(int After, double X, double Y) const;
		/** The patch and section a new hole at X, Y is laid in (its patch numbered when its first hole is). */
		Place PlaceFor(double X, double Y);
		/** A new hole laid in Into's section from FirstIndex on: older holes cut by its cut (CutLine, kept in H and
		 * TakeCuts), filed by the 8 m squares its Reach touches, its section listed as changed. */
		void Keep(Hole& H, std::vector<double>&& CutLine, size_t FirstIndex, double Reach);
		/** A new hole's thrown soil (Into's triangles from FirstIndex on) cut away over older holes' bowls where a face of it lies
		 * across one as a lid: its sides are metres apart out there, and two of them stand either side of a small bowl (bLoose
		 * alone). */
		void ClearOlder(const Hole& H, LandField::Mesh& Into, size_t FirstIndex) const;
		/** Whether a face of H's thrown soil (P's points A, B, C) is such a lid over Old's bowl: no corner of it lies in there, or
		 * the bowl lies clear of H's crest. Where it reaches under the crest H's soil falls into it, and those faces stay. */
		static bool Lids(const Hole& H, const Hole& Old, const float* P, uint32_t A, uint32_t B, uint32_t C);
		/** A breach's grid face at X, Y (false off its grid). */
		bool OnBreach(const Hole& H, double X, double Y, double& OutZ) const;
	};

	/**
	 * The ground drawn, cut by the dug holes: a field tile's near ground (LandField::Tile::Near, 250 m) is split, the
	 * first time a hole is dug in it, into Split x Split parts by each triangle's middle (nothing moves, so no seam), each
	 * its own mesh in the game from then on: a new hole then sends only the part or two it is cut in (some 600 triangles,
	 * a 62 m square of shadows), never the tile. The far level is left whole: at 700 m a hole is a few pixels, and its
	 * rim and thrown soil, laid over the ground, still show it.
	 */
	class Dug
	{
	public:
		static constexpr int Split = 4;
		struct Place
		{
			int Tile = 0, Part = 0;
		};
		/** The field's tiles (LandField::Ground::Tiles(); it must outlive this). */
		void Begin(const std::vector<LandField::Tile>* InTiles);
		/** A hole's cut (Field::TakeCuts): the parts it reaches cut. */
		void Cut(const std::vector<double>& Outline);
		/** The tiles split since the last call: their near ground is drawn by parts from now on. */
		std::vector<int> TakeSplit();
		/** The parts cut since the last call (each to be sent again, whole). */
		std::vector<Place> TakeChanged();
		bool IsSplit(int Tile) const { return Tile >= 0 && static_cast<size_t>(Tile) < Parts.size() && !Parts[static_cast<size_t>(Tile)].empty(); }
		const LandField::Mesh& PartOf(const Place& Where) const { return Parts[static_cast<size_t>(Where.Tile)][static_cast<size_t>(Where.Part)]; }
		int Cuts() const { return CutCount; }

	private:
		const std::vector<LandField::Tile>* Tiles = nullptr;
		std::vector<std::vector<LandField::Mesh>> Parts;
		std::vector<std::vector<float>> Boxes; // per tile, per part: x0, y0, x1, y1
		std::vector<int> Split_;
		std::vector<Place> Changed;
		int CutCount = 0;
		void SplitTile(int T);
	};

	/**
	 * The tanks' tracks on the ground (Brian, 21 November: "the way the units move and the landscape"; a tank drove over
	 * standing corn and pasture and left no mark). Under each track, as she drives, a strip of pressed ground: on a
	 * pasture flattened grass with the soil showing in its middle, in standing corn the straw crushed into the soil, on
	 * bare earth or a lane a dark rut; in corn the corn between her tracks laid flat as well, the whole of her width. The
	 * strips fade at their edges to the ground's own colour (Under), as the holes' thrown soil does, and stay for the
	 * whole battle. They are kept by place as the holes are (a mesh a 64 m square, in sections), laid a few millimetres
	 * over the ground and under the holes' floors (a hole torn in a rut covers it). Where a track ran, the grass and corn
	 * laid round the eye leave the ground bare (Flat).
	 */
	class Ruts
	{
	public:
		/** What the ground is at a point, for the strips' colour: none where no mark is left (water, a floor, a wall). Street:
		 * a city's setts and flags, that take a mark only under snow, and the dirt a track carries onto them (Carried). */
		enum class Under : uint8_t { None, Grass, Corn, Earth, Sand, Street };
		using KindFn = std::function<Under(double X, double Y)>;

		static constexpr double PatchSize = 64.0;
		/** Marks a section of a patch's mesh. */
		static constexpr int PerChunk = 48;
		/** How far she drives between one laid piece and the next, metres. */
		static constexpr double Step = 1.2;
		/** In a turn the pieces are shorter: one as soon as she has driven Bend and her hull has turned BendTurn (a tank's
		 * marks used to be ruled lines a Step long, and a tight turn a kite of them: Vinnitsa's bridge on the Mac, 24
		 * December). A tracked machine (tracks TrackLeast wide or more) that turns with less than that driven turns on the
		 * spot: the print of both tracks, TrackLong on the ground, torn into it each PrintTurn. */
		static constexpr double Bend = 0.4, BendTurn = 0.12, PrintTurn = 0.3, TrackLeast = 0.36, TrackLong = 3.4;
		/** The most pieces that lie at once: what the marks may cost the picture. A big tank fight drives some 48 km in its
		 * first two minutes; the marks used to end there, all at once, and the tanks that drove later left none (24
		 * December). Now they never end: past the first Fine they are laid thriftily, and at the most the oldest far from
		 * the eye are given up for the new ones (GiveUp). Room is the same number, smaller in the checks. */
		static constexpr int Most = 40000;
		int Room = Most;
		/** The first pieces of a battle are laid one each Step, ragged from piece to piece. Past this many, a machine that
		 * runs on straight over ground of one kind draws her last piece out instead of laying another: to twice Step, and a
		 * Step more for each Fine again, at most Longest. Within Near of the eye she still lays them short. */
		int Fine = 8000;
		static constexpr double Longest = 6.0;
		static constexpr double Near = 60.0;
		/** Where the eye is (field metres), told by the scene as it moves; not a number: nobody looks. */
		double EyeX = std::numeric_limits<double>::quiet_NaN(), EyeY = std::numeric_limits<double>::quiet_NaN();
		/** The marks as real prints (the row "trackprints"; Brian, 24 December: "Make it look great"): the strips carry the
		 * ground's own paint and say what mark lies where (Mesh's Uvs and Marks), and M_LandTracks draws the print on them, its
		 * torn edges and what she threw up beside it (Battle/LandTrackInk.inl). Off: painted strips, as before. */
		bool bPrints = false;
		/** The prints T_LandTracks holds, and the two marks that have none. */
		enum Print : int { Bars, Waffle, Chevrons, Tyre, Mat, Churned };
		/** Whose track it is: one bar a plate (the German, and the plain plates like them), the Soviet waffle, the American
		 * rubber chevrons; a wheel's lugs. */
		static int PrintOf(const std::string& Name, const std::string& Kind);
		/** One link of it, metres (a tyre: from one lug to the next). */
		static double LinkOf(int Of) { return Of == Tyre ? 0.085 : Of == Waffle ? 0.172 : Of == Chevrons ? 0.152 : 0.126; }
		/** The links are counted round again each so many (T_LandTracks holds 16, its stalks' picture goes round in 12). */
		static constexpr double Wrap = 48.0;
		/** What lies at a strip's points across her, in half widths of her track: its rim, the lip she pushed up, the floor's
		 * edge. */
		static constexpr double PrintRim = 2.3, PrintLip = 1.24, PrintFloor = 0.97;
		/** What her track throws up beside it lies behind her, not beside the track she stands on: a print's lip and its loose
		 * clods are LipLeast of their width at the newest end, under her, begin to widen LipFrom of the way back to the end of
		 * her track on the ground, and are whole LipOver metres past it (the Mac's pictures of 25 December: heaped snow, cut
		 * off square, over the lower half of a tank's own track). A mark's first end and its last keep the narrow one, so it
		 * runs out where it used to stop at a straight line. */
		static constexpr double LipLeast = 0.1, LipFrom = 0.6, LipOver = 0.8;
		/** Where she stops and turns on the spot, how far her mark runs on under her, of half her track's length. */
		static constexpr double RunOn = 0.6;
		/** Where a mark comes to a city's street or leaves it, her tracks carry the yard's dirt a little way onto the setts:
		 * a churned patch this long lies half on each side of the kerb (the mark ended there cut off square). */
		static constexpr double Carried = 3.0;
		/** A strip's points across her way at each of its two ends, laid left to right an end at a time (the checks read
		 * them so): the outer edge (the ground's own colour), the feathered band, the pressed strip's two, the band, the
		 * edge. */
		static constexpr int StripAcross = 6;

		struct Patch
		{
			int I = 0, J = 0;
			std::vector<LandField::Mesh> Sections;
			/** The places taken in them so far (a section given up keeps its number). */
			int Count = 0;
			/** A section: the pieces that lie in it, the number of the last one laid there (its age), and how often it was cut
			 * or given up (a piece laid before that is not drawn out any more: its points are not where they were). */
			struct Book
			{
				int Held = 0;
				int64_t Newest = 0;
				uint32_t Turns = 0;
			};
			std::vector<Book> Books;
		};
		using Place = Field::Place;

		void Begin(HeightFn InHeight, ColourFn InUnder, KindFn InKind);
		/** What a track leaves on this ground (the game's and the checks' one reading): standing corn laid flat, pasture,
		 * rough and gardens pressed grass, stubble, plough, woods and marsh torn earth, a desert's plain, bare stone and
		 * the grit of a city's yards sand; nothing on a lane's floor (its own ruts), a cobbled place, a city's street, a
		 * bank, a wall's line, a house's floor or water. G must outlive the function. */
		static KindFn KindOn(const LandField::Ground& G)
		{
			// (here in the header: a check that never asks it needs no ground of its own)
			const LandField::Ground* Gp = &G;
			return [Gp](double X, double Y) {
				const LandField::Surface Su = Gp->At(X, Y);
				const std::string Fx = Su.Fx;
				if (Fx == "town" || Fx == "water") return Under::None;
				// (a city's own streets are stone, and nothing green grows in the grit behind its houses: pressed grass lay
				// over a ruined block as an olive carpet, Warsaw, 25 December)
				const LandField::Ground::Town City = Gp->TownAt(X, Y);
				if (City == LandField::Ground::Town::Setts) return Under::Street;
				const Under Bare = City == LandField::Ground::Town::Grit || Fx == "sand" || Fx == "rock" ? Under::Sand : Under::Earth;
				switch (Su.What)
				{
				case LandField::Drawn::Crop: return Gp->CornAt(X, Y) ? Under::Corn : Under::Earth;
				case LandField::Drawn::Pasture:
				case LandField::Drawn::Rough:
				case LandField::Drawn::Village:
				case LandField::Drawn::Beyond:
					return Fx == "earth" && Bare == Under::Earth ? Under::Grass : Bare;
				case LandField::Drawn::Works:
				case LandField::Drawn::Woods:
				case LandField::Drawn::Marsh:
					return Bare;
				default: return Under::None; // (a lane's floor, a yard, a bank, a wall's line, a floor, water)
				}
			};
		}
		/** A vehicle's track (or tyre) width, metres, by her model's name and kind: a Tiger's 0.725 m battle tracks, a
		 * Sherman's 0.42, a Panzer IV's 0.40, a lorry's tyres and a gun's wheels narrower. */
		static double TrackWidthOf(const std::string& Name, const std::string& Kind);
		/**
		 * Vehicle V now: the middles of her two tracks on the ground (field metres; left, right), each track's width. A
		 * piece of each track is laid once she has driven Step from the last; the first call only marks where she is.
		 * HerPrint: whose track it is (PrintOf), drawn with bPrints. Behind: how far behind those middles her tracks leave the
		 * ground, metres (LipFrom).
		 * Returns whether anything was laid.
		 */
		bool Drive(int V, double LX, double LY, double RX, double RY, double Width, int HerPrint = Tyre, double Behind = 0.5 * TrackLong);
		/** Vehicle V's marks start afresh at her next Drive (she was seen to jump: a seek, or she left the field). */
		void Lift(int V);
		/** The sections a piece was laid in since the last call (each to be sent to its patch's mesh again, whole). */
		std::vector<Place> TakeChanged();
		int Patches() const { return static_cast<int>(PatchList.size()); }
		const Patch& PatchAt(int P) const { return PatchList[static_cast<size_t>(P)]; }
		const LandField::Mesh& Section(const Place& Where) const { return PatchAt(Where.Patch).Sections[static_cast<size_t>(Where.Section)]; }
		int Pieces() const { return Count; }
		/** How many pieces were laid in all, how many times one was drawn out, and how many were given up for newer ones. */
		int64_t LaidInAll() const { return Serial; }
		int64_t DrawnOut() const { return OutCount; }
		int64_t GivenUp() const { return GoneCount; }
		/** Whether a point is under a track's mark, or between a tank's tracks where she laid the corn flat. */
		bool Flat(double X, double Y) const;
		/** A dug hole's cut (Field::TakeCuts): the marks inside it cut away. */
		void Cut(const std::vector<double>& Outline);
		/**
		 * Mud memory (release 2; Brian 23 November, "Do all of these": a spring battle's ruts stay on that field for the
		 * next battle there; looks only): an earlier battle's worn ways, laid before this one opens. Each way (a line of
		 * points, field metres) laid as one pair of ruts some 2.7 m apart, worn wider than one tank's by the column that
		 * drove it, a piece every OldStep. By Months since: under three the mud dried in them, pale, the grass beside
		 * them flattened (Flat says so: none stands in them); then grassed over, a lusher, darker green line, fainter
		 * month by month to a quarter at two years. bWet (the ground in mud now): puddled, dark. None in standing corn
		 * (sown since), none where no mark is left (Kind None), none across a dug hole. Laid a few millimetres under
		 * the battle's own marks. At most MostOld pieces (and Most in all). Returns how many pieces laid.
		 */
		int LayOld(const std::vector<std::vector<std::pair<double, double>>>& Ways, double Months, bool bWet, uint64_t Seed);
		static constexpr int MostOld = 2500;
		static constexpr double OldStep = 2.4;
		/** Where the ground is cut (Field::InCut): no mark is laid across it. */
		std::function<bool(double X, double Y)> DugAt;
		/** The ground as it is drawn (LandField::Ground::DrawnZ): in a hollow its flat triangles, some 4 m wide, lie a few
		 * centimetres over the smooth height, and a mark laid by that alone was gone under them a stride at a time. Asked
		 * once for a strip's end. (Farther up than HollowMost it is no hollow: a sunken lane's floor.) None: not asked. */
		HeightFn Drawn;
		static constexpr double HollowMost = 0.12;
		/** The drawn ground's normal, each strip lit by it (none: the slope of the height across the ground's spacing). */
		UpFn Lit;
		/** The snow lying on the field (LandField::Ground::SnowLying, 0 to 1). From a half up, a track over white snow is
		 * a trough: its floor some 0.35 to 0.4 m across, a blue-grey in the snow's shade, the snow it pushed aside heaped
		 * on its rims, churned (the art director on Valdai, 24 Nov: drawn as the earth's ruts they read as pencil lines). */
		double Snow = 0.0;

	private:
		/** How a strip was laid, so that its far end can be laid again farther on: the first of that end's points, its half
		 * width and edge, its paint, its height over the ground, and the rest as Strip takes them. */
		struct StripInk
		{
			uint32_t End = 0;
			double Half = 0.0, Edge = 0.0, Lift = 0.0, Rim = 0.0, BandGround = -1.0;
			Rgb8 Paint;
			uint64_t Salt = 0;
			/** With bPrints: what mark it is (Mesh's Marks; None: painted), how far along her track its first end lies (links;
			 * the second's is worked out), and one link of it, metres. */
			uint8_t Mark = NoMark;
			double Along = 0.0, Link = 1.0;
			/** With bPrints: how much higher than Lift its first end lies, where her last piece's strip ended (each piece has
			 * its own height, and a step of a centimetre showed the snow under it as a pale line across her track). */
			double From = 0.0;
			/** With bPrints: it is painted Paint and not as the ground it lies on (dirt carried onto a street). */
			bool bCarried = false;
		};
		static constexpr uint8_t NoMark = 255;
		/** One end of a laid print whose lip still widens (LipFrom): the first of its points in its section, where it lies and
		 * which way her left is there, how far she had driven when her middle stood on it, which of her strips it is (the
		 * corn between her tracks, the left track's, the right's), and whether it is that strip's far end. */
		struct LipEnd
		{
			Place In;
			uint32_t Turns = 0, First = 0;
			StripInk Ink;
			double X = 0.0, Y = 0.0, NX = 0.0, NY = 0.0, At = 0.0, Hollow = 0.0;
			int Which = 0;
			bool bFar = false;
		};
		struct Last
		{
			bool bOn = false;
			double LX = 0.0, LY = 0.0, RX = 0.0, RY = 0.0;
			/** How many links of her left track, her right one and her middle have gone by, round each Wrap. */
			double Gone[3] = { 0.0, 0.0, 0.0 };
			/** With bPrints: how far she has driven, metres, which of her strips ran on her last piece, whether she backed there,
			 * and the ends whose lip still widens. */
			double Driven = 0.0;
			bool bRan[3] = { false, false, false }, bAstern = false;
			/** With bPrints: her last piece's own height (Drive's Own), and what each track ran on there. */
			double Own = 0.0;
			/** How far each of her strips was raised there over a crest (CrestOver). */
			double Rose[3] = { 0.0, 0.0, 0.0 };
			Under Ran[2] = { Under::None, Under::None };
			std::vector<LipEnd> Lips;
			/** Her last piece while it may still be drawn out: where it lies, its strips, what it lies on, its start, and the
			 * places she has passed on it, with the ground's height there. */
			bool bOpen = false;
			Place In;
			uint32_t Turns = 0;
			int Number = 0, StripCount = 0, PassedCount = 0;
			StripInk Strips[3];
			Under Mid = Under::None, Of[2] = { Under::None, Under::None };
			double FromLX = 0.0, FromLY = 0.0, FromRX = 0.0, FromRY = 0.0, FromLZ = 0.0, FromRZ = 0.0;
			struct Spot
			{
				double LX = 0.0, LY = 0.0, LZ = 0.0, RX = 0.0, RY = 0.0, RZ = 0.0;
			};
			Spot Passed[8];
		};
		/** A laid piece, for Flat: from A to B the way she drove, her tracks Apart between middles, Width each; Corn:
		 * the corn between them laid too. */
		struct Piece
		{
			double AX = 0.0, AY = 0.0, BX = 0.0, BY = 0.0, Apart = 0.0, Width = 0.0;
			bool bCorn = false;
		};
		HeightFn Height;
		ColourFn UnderColour;
		KindFn Kind;
		std::vector<Last> Was;
		std::vector<Piece> Laid;
		std::vector<Patch> PatchList;
		std::unordered_map<int64_t, int> PatchOf;
		std::vector<Place> Changed;
		std::unordered_map<int64_t, std::vector<int>> Squares;
		int Count = 0;
		int64_t Serial = 0, OutCount = 0, GoneCount = 0;
		/** One strip from (AX, AY) to (BX, BY), about Half wide each side of its line, about Edge more at each side
		 * feathering to the ground (each end its own, by its place and Salt); Paint at its middle, mottled; Lift metres
		 * over the ground, lit as the ground is. Rim: the feathered band raised that much more (a trough's heaped rims);
		 * BandGround: the band that share the ground's colour (less than 0: a share by its place, 0.35 to 0.65). HullA,
		 * HullB: which way her width lies at each end (x, y; none: straight across the strip). LipA, LipB: how much of a
		 * print's lip lies at each end (LipFrom). Into the mesh. */
		void Strip(LandField::Mesh& Out, double AX, double AY, double BX, double BY, const StripInk& Ink, const double* HullA = nullptr, const double* HullB = nullptr, double LipA = 1.0, double LipB = 1.0) const;
		/** One end of a strip, at (CX, CY), (NX, NY) her left, Along links down her track: its points laid anew, or, given the first of them, laid again
		 * where they are now to lie; Lip: how much of a print's lip lies there. Returns the first of them. */
		uint32_t StripEnd(LandField::Mesh& Out, double CX, double CY, double NX, double NY, const StripInk& Ink, double Along, bool bAgain, double Lip = 1.0) const;
		/** How far a point across a print lies from its middle, left above 0 (K: 0 to StripAcross - 1), with this much of its lip. */
		static double PrintAcross(const StripInk& Ink, int K, double Lip);
		/** How high it lies over the ground there. Heaped: how much of the snow a lip can heap lies there (SnowOn). */
		static double PrintUp(const StripInk& Ink, int K, double X, double Y, double Lip, double Heaped);
		/** How thick the snow lies on a snowy field's ground of this paint, 0 to 1: LandTrackInk.inl's own reading. */
		static double SnowOn(const Rgb8& Paint);
		/** How far the drawn ground lies over the smooth height here (Drawn). */
		double HollowAt(double X, double Y) const;
		/** How far a strip from A to B must be raised so that the drawn ground nowhere crests over it: 0 where it lies clear.
		 * What stands less than CrestLeast over the straight line is under the strip's own height, and no strip is raised
		 * more than CrestMost. */
		double CrestOver(double AX, double AY, double BX, double BY) const;
		static constexpr double CrestLeast = 0.006, CrestMost = 0.08;
		/** The ground at a strip's end, its normal and its hollow, kept for the few asked last: her next piece begins where her
		 * last one ended, and asking the drawn ground twice was the dearest thing in Drive. */
		struct Stand
		{
			double X = std::numeric_limits<double>::quiet_NaN(), Y = std::numeric_limits<double>::quiet_NaN(), Hollow = 0.0;
			float Normal[3] = { 0.0f, 0.0f, 1.0f };
		};
		const Stand& StandAt(double X, double Y) const;
		mutable Stand Stands[128];
		/** How much of the lip lies at an end that her middle passed this far back. */
		static double LipAt(double Past, double Behind);
		/** Her prints' ends widened to what she has now driven, those that are whole let go (bAll: all of them whole). */
		void Widen(Last& L, double Behind, bool bAll);
		/** Her last piece drawn out to where she is now, if it may be (Fine): straight on, over ground of the same kind that
		 * the longer strip still lies on. Whether it was. */
		bool DrawOut(Last& L, double LX, double LY, double RX, double RY, double LZ, double RZ, Under Mid, const Under Of[2]);
		/** A whole section given up for the pieces to come: the oldest of those far from the eye, else the farthest. */
		bool GiveUp();
		Patch& PatchFor(double X, double Y, Place& OutIn);
		/** A laid piece kept for Flat, in the squares it reaches. */
		int Keep(const Piece& Pc);
		/** A kept piece in the squares it reaches (those it is not in yet). */
		void InSquares(int Number);
		/** A section laid in, listed for TakeChanged once. */
		void Touched(const Place& In);
		static int64_t SquareOf(int I, int J) { return (static_cast<int64_t>(I) << 32) ^ static_cast<int64_t>(static_cast<uint32_t>(J)); }
	};

	/**
	 * Mud memory's ways (Ruts::LayOld): where an earlier battle's columns drove over the fought-over ground (Fought, read
	 * as LayScars reads it). Through the hedges' gateways where the field has them there (Gates: the openings' places),
	 * each way from one gateway to another 30 to 220 m on, turning less than 75 degrees, two to four legs, each gently
	 * bowed; on open ground across it along Heading (radians from east, the way the battle's machines went; not a
	 * number: the line its ground is spread along most), wandering a little, 150 to 450 m. Three, and two more for
	 * each battle before, ten at most. Open: where a column may drive (a field, a pasture, rough ground, field works; not a bank, a
	 * lane, a wall, a yard, a wood, water): a leg between gateways crossing anything else but at its ends is not
	 * taken, and a way on open ground ends where it meets one (none: anywhere). Seeded: the same field, the same ways.
	 */
	std::vector<std::vector<std::pair<double, double>>> OldWays(const std::vector<std::pair<double, double>>& Fought, int Battles, uint64_t Seed,
		const std::vector<std::pair<double, double>>& Gates, double Heading, const std::function<bool(double X, double Y)>& Open = nullptr);

	/**
	 * Where an earlier battle's fight lay along (LayScars): the hedgerows', walls' and lanes' middle lines (each a line of
	 * points, the field's metres), and the places a fight gathers at (the lanes' junctions, the village's edge).
	 */
	struct OldLines
	{
		std::vector<std::vector<std::pair<double, double>>> Lines;
		std::vector<std::pair<double, double>> Spots;
	};

	/**
	 * Scarred ground (release 2; Brian 21:21Z, "a field fought over keeps its craters next time"; the design director:
	 * looks only, nothing drawn by the rules reads it): the old holes of Battles fought here before, the last of them
	 * Months ago, laid into Holes before the battle opens (Field::AddOld, weathered by their age). In clusters, a
	 * barrage's or a mortar's few, over the middle of where this battle's men and machines go (Fought: points of their
	 * tracks; its middle four fifths each way, at least 300 m); some 150 for each battle before, at most a sixth of
	 * Field::Most so the battle's own rounds keep their room. Where Lines are given, most of the clusters lie along a
	 * few old lines (the art director, 23 November: found from 300 m up in two seconds, not strewn evenly): each old
	 * line a run of hedges or lanes across the fought-over ground in one heading, its holes mostly on one side of it;
	 * some at the Spots; a few strewn. (A line stepped finer than 4 m, as a lane's is, has its steps joined into pieces
	 * that long; and the old lines take no more holes than about one to 3 m of them. A field thin of old lines, with
	 * less of them over the fought-over ground than would go once round it, one lane across open steppe, takes knots
	 * along its line instead, 10 to 15 holes over 30 to 60 m and then 40 to 80 m clear, each thrown 5 to 25 m off the
	 * line and mostly to one side, under half of all; the rest in the open and at the Spots: the art director, 25
	 * November.) GroundWord: the effects kit's word for the ground at a
	 * place, empty where no old hole is left (a floor, a wall, water, a lane or a yard mended since: the scene's). An
	 * earlier battle's holes are older still. Seeded: the same field and seed, the same holes. Returns how many.
	 */
	int LayScars(Field& Holes, const std::vector<std::pair<double, double>>& Fought, int Battles, double Months, uint64_t Seed,
		const std::function<std::string(double X, double Y)>& GroundWord, const OldLines& Lines = OldLines());

	/** A field's old lines for LayScars: its hedgerows, walls and lanes; its lanes' junctions (a lane's end within 8 m
	 * of another lane); the village's edge, ten places round it (TownR 0: none). */
	OldLines OldLinesOf(const LandField::Ground& G, double TownX, double TownY, double TownR);
}
