#include "Battle/LandScape.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

/**
 * The ruined city (release 2, on trial "city" until the art director passes it and the Mac holds its frame rate): the
 * look bible's T4, bombed-out streets, rubble and the burnt shells of buildings, for every battle the rules fight in a
 * capital's or a city's streets (field.ts layCity: its core of blocks, its terraces, its suburbs, its industry and its
 * parks, the storeys of each built cell). The art director's sheet (art-director/battles/city-battle-look.md) sets it:
 *
 *   - rings from outside in: suburbs of detached houses in their gardens, terraces along their streets, a core of blocks
 *     three to five storeys high on a street grid with its squares, industry by itself, parks; one landmark (a spire, a
 *     dome or a station hall) seen from everywhere, so the player always knows which way the centre lies;
 *   - the region's style: brick and slate in the north and west, stone and plaster with tile roofs in the south, plaster
 *     and timber with plank and iron roofs further east;
 *   - the damage of a city fought over: roofs open to the rafters, walls broken ragged with floors showing (the breach
 *     clip rule: broken, never cut away), burnt shells soot-dark above their windows with the sky through them, rubble
 *     spilling into the streets as irregular chunks, never toy cubes; no two neighbours the same;
 *   - its ground: dark setts in the core's streets dusted pale with masonry, its courtyards ash and trodden earth, the
 *     suburbs' roads pale dust, its gardens and parks worn and torn; the city never ends in a hard edge in the middle of
 *     a field (beyond the field it runs on under the haze as a carpet of roofs).
 *
 * Generic plans only: no real city's streets. Every building is built here from boxes and lumps (no model file to read
 * or to miss), each slot's mesh at three levels (near; the middle from 90 m; plain from 300 m), each slot its own
 * name ("City..."), so no two of the scene's instanced kinds share an Unreal name (the jungle's crash, 25 November).
 * Plain C++, no engine, so the cloud test lays exactly what the game draws.
 */
namespace LandScape
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		// ------------------------------------------------------------------ the kit's slots

		/** Terrace and block buildings: 2 to 5 storeys (Row0 + (storeys - 2) * 4 + state). */
		constexpr int KRow0 = 0;
		/** A building's state: roof holed to the rafters; a burnt shell (no roof, no floors, soot over every window); half
		 * fallen (one end down to a storey, its floors hanging); a stump (its ground floor's walls ragged over a heap). */
		enum State : int
		{
			SHoled = 0,
			SGutted = 1,
			SHalf = 2,
			SStump = 3,
			SWhole = 4 // untouched: its roof on, its windows shuttered or glazed (its own slots, KRowWhole0)
		};
		enum Slot : int
		{
			KVilla0 = 16,   // the suburbs' detached houses: holed, burnt, half fallen, whole but for a few tiles
			KShed = 20,     // a works shed under its north-light roof, its glass gone
			KChimney = 21,  // a works chimney
			KTower = 22,    // a water tower
			KWarehouse = 23, // a gutted warehouse of five storeys
			KSpire = 24,    // the landmark: a church, its tower and spire
			KDome = 25,     // the landmark: a domed hall, its dome's skin half gone
			KStation = 26,  // the landmark: a station hall under its iron arches
			KHeap = 27,     // a rubble heap spilled into a street
			KScatter = 28,  // rubble lying low (under a quarter metre): a man steps over it
			KLoneWall = 29, // a facade standing alone, its building gone behind it
			KShellTree = 30, // a tree torn by shellfire
			KStump = 31,    // a tree's stump
			KLamp = 32,     // a street lamp
			KLampBent = 33, // a street lamp bent over
			KWreck = 34,    // a burnt-out motor car
			KRowWhole0 = 35, // a terrace's or a block's building untouched, 2 to 5 storeys (35 + storeys - 2)
			KBarricade = 39, // a barricade across a street: rubble and torn-up setts, sandbags on its crown, rails through it
			KHedgehog = 40, // a steel hedgehog: three girders crossed
			KWire = 41,     // a coil of barbed wire on its pickets
			KPole = 42,     // a tram's pole, its wire down and hanging
			KPoleLean = 43, // a tram's pole knocked over to lean, its wire trailing
			KLorry = 44,    // a burnt-out lorry
			KTram = 45,     // a burnt-out tram
			KStrike = 46,   // a shell's strike in a paved street: the setts torn up round a shallow hole and thrown about
			KVillaB0 = 47,  // the suburbs' second house, square under a pyramid roof: holed, burnt, half fallen, whole (no two
			                // neighbours the same house)
			KWreckOver = 51, // (the row "citywrecks" only) an open car thrown on its side
			KSlots = 52
		};

		enum Clut : int
		{
			CBrick = 0,  // a few bricks, whole and broken
			CChunk = 1,  // a lump of masonry
			CTiles = 2,  // shards of roof tile or slate
			CTimber = 3, // a splintered beam's end, a lath
			CGrass = 4,  // a worn grass tuft
			CWeed = 5,   // a dry weed
			CLeaf = 6,   // (on trial, "outskirts") a leafy plant of the gardens by itself
			CSpuds = 7,  // (the same, with "beetrows") a metre of a row of potatoes, three plants
			CHeads = 8   // a metre of a row of cabbages, two
		};
		/** With its country round it (on trial, "outskirts") that fills the first clutter slots and the city's own come after. */
		constexpr int CountryClut = 6;

		/** The gardens at the city's edge (on trial, "outskirts"): the one crop of its own among its country's, whose numbers
		 * run up from 0. */
		constexpr int Gardens = 63;
		/** How far from its last house they reach, metres. */
		constexpr double GardensTo = 260.0;

		LandField::Base KitOf(int K) { return static_cast<LandField::Base>(static_cast<int>(LandField::Base::Kit0) + K); }
		LandField::Base ClutterAt(int K) { return static_cast<LandField::Base>(static_cast<int>(LandField::Base::Clut0) + K); }

		/** Frontage and depth of a block building of so many storeys (metres). */
		double FrontOf(int Storeys) { return Storeys <= 2 ? 9.6 : Storeys == 3 ? 13.2 : Storeys == 4 ? 16.0 : 19.5; }
		double DeepOf(int Storeys) { return Storeys <= 2 ? 9.0 : Storeys == 3 ? 11.0 : Storeys == 4 ? 12.5 : 13.5; }
		int BaysOf(int Storeys) { return Storeys <= 2 ? 2 : Storeys == 3 ? 3 : Storeys == 4 ? 4 : 5; }
		constexpr double GroundH = 3.7, StoreyH = 3.25;
		// (how far a building's walls go down into the ground, metres: a street falls by more than a metre along a block, a
		// river's bank by three, and a house whose walls ended above it stood on a block of its own, a ledge a hand's breadth
		// to a stride wide)
		constexpr double WallsDown = 3.7;
		double EavesOf(int Storeys) { return GroundH + (Storeys - 1) * StoreyH; }

		// ------------------------------------------------------------------ the region's style

		enum Style : int
		{
			North, // brick and slate (north-west Europe, Britain)
			East,  // plaster over brick and timber, plank and iron roofs (Poland, Russia, the Ukraine, the Balkans' north)
			South  // stone and plaster, tile roofs (the Mediterranean, the deserts' towns, the tropics' colonial towns)
		};

		/** The colours of a style (sRGB as the eye sees them; the battle camera's grade greys the middles, so painted a
		 * little fuller; the art director's to check). */
		struct Paints
		{
			Tone Face[3];  // the walls' faces: three of the street's houses' own
			Tone Core;     // what a broken wall shows: brick, rubble stone
			Tone Trim;     // sills, cornices, quoins
			Tone Inner;    // the walls' inner faces, rooms' plaster
			Tone Roof;     // slate, tile or iron
			Tone Roofs[3]; // (with bRoofs) three of the town's houses' own
			Tone Timber;   // rafters, joists, floors
			Tone Char;     // burnt timber
			Tone Soot;     // the soot over a burnt room's window
			Tone Dust;     // masonry dust lying
			Tone Rubble[3]; // the heaps' chunks
			bool bPlaster = false; // its faces plaster over the core (fallen in patches from the edges)
			bool bCoursed = false; // (the trial "citywalls") its walls laid in courses, their plaster broken off brick by brick; off: a storey's face at a time
			bool bWindowsFar = false; // (the trial "cityfar") its plain level keeps its windows, its broken top, its soot and its roof; off: plain blocks
			bool bWorked = false; // (the trial "wallwork") every colour says what wears it, brick, plaster, slate or wood, and M_LandWall draws that; a heap lies as rubble does (Debris)
			bool bFlat = false; // (a hot dry land's town) its houses' roofs are flat behind a parapet, with what a household keeps up there
			bool bOffice = false; // (with it) a town block of poured concrete: a water tank on its roof, no lattice bays and no household's things
			bool bMud = false;  // (with it, on the sand) of mud brick: roof logs' ends through the walls, no cornice on a low house
			bool bRoofs = false; // (the trial "wallwork") its houses' roofs by what its country covers them with (RoofsBy)
			bool bPlainest = false; // (with it) the level beyond LandField::BaseMesh::BlocksFrom: a wall one face to its broken top, a bay's windows one dark stripe
		};

		Paints PaintsOf(Style S)
		{
			Paints P;
			switch (S)
			{
			case North:
				P.Face[0] = Rgb(132, 74, 56);
				P.Face[1] = Rgb(118, 70, 58);
				P.Face[2] = Rgb(146, 92, 68);
				P.Core = Rgb(124, 76, 60);
				P.Trim = Rgb(170, 162, 146);
				P.Inner = Rgb(132, 124, 112);
				P.Roof = Rgb(76, 78, 84);
				P.Timber = Rgb(116, 94, 70);
				P.Char = Rgb(44, 38, 34);
				P.Soot = Rgb(36, 33, 31);
				P.Dust = Rgb(150, 142, 132);
				P.Rubble[0] = Rgb(116, 78, 62);
				P.Rubble[1] = Rgb(128, 120, 110);
				P.Rubble[2] = Rgb(88, 66, 56);
				break;
			case East:
				P.Face[0] = Rgb(164, 152, 130);
				P.Face[1] = Rgb(150, 146, 134);
				P.Face[2] = Rgb(170, 156, 122);
				P.Core = Rgb(124, 92, 76);
				P.Trim = Rgb(148, 142, 128);
				P.Inner = Rgb(128, 120, 108);
				P.Roof = Rgb(84, 86, 86);
				P.Timber = Rgb(104, 90, 74);
				P.Char = Rgb(42, 37, 33);
				P.Soot = Rgb(34, 31, 29);
				P.Dust = Rgb(152, 146, 134);
				P.Rubble[0] = Rgb(120, 90, 74);
				P.Rubble[1] = Rgb(136, 130, 118);
				P.Rubble[2] = Rgb(94, 88, 80);
				P.bPlaster = true;
				break;
			case South:
				P.Face[0] = Rgb(168, 156, 134);
				P.Face[1] = Rgb(178, 154, 114);
				P.Face[2] = Rgb(176, 166, 144);
				P.Core = Rgb(138, 124, 102);
				P.Trim = Rgb(176, 168, 150);
				P.Inner = Rgb(138, 128, 112);
				P.Roof = Rgb(122, 88, 71);
				P.Timber = Rgb(110, 92, 70);
				P.Char = Rgb(44, 39, 34);
				P.Soot = Rgb(36, 33, 30);
				P.Dust = Rgb(166, 158, 142);
				P.Rubble[0] = Rgb(142, 128, 106);
				P.Rubble[1] = Rgb(152, 142, 124);
				P.Rubble[2] = Rgb(118, 86, 68);
				P.bPlaster = true;
				break;
			}
			return P;
		}

		/** A town of the southern style with flat roofs: limewash and plaster about the Mediterranean's south and east, or on the
		 * sand of Egypt, Libya and Mesopotamia mud brick and lime plaster the colour of its ground (Cairo stood in Italy's
		 * tiles: the land testers' LOOKS6-3, 26 December 2026). A wall twice as light as the sand reads as white, so none is. */
		void Flatten(Paints& P, bool bSand)
		{
			P.bFlat = true;
			P.bMud = bSand;
			if (!bSand)
			{
				P.Face[0] = Rgb(208, 201, 184);
				P.Face[1] = Rgb(194, 178, 148);
				P.Face[2] = Rgb(200, 192, 174);
				P.Roof = Rgb(172, 160, 136);
				P.Rubble[2] = Rgb(150, 136, 112);
				return;
			}
			P.Face[0] = Rgb(190, 168, 131);
			P.Face[1] = Rgb(178, 152, 112);
			P.Face[2] = Rgb(201, 186, 156);
			P.Core = Rgb(172, 149, 113);
			P.Trim = Rgb(196, 180, 148);
			P.Inner = Rgb(148, 132, 106);
			P.Roof = Rgb(172, 151, 114);
			P.Timber = Rgb(110, 87, 61);
			P.Dust = Rgb(182, 161, 124);
			P.Rubble[0] = Rgb(160, 135, 98);
			P.Rubble[1] = Rgb(174, 153, 118);
			P.Rubble[2] = Rgb(140, 112, 80);
		}

		/** What a style's town is built of (the trial "wallwork"). */
		void Work(Paints& P, Style S)
		{
			P.bWorked = true;
			for (Tone& C : P.Face) C.Made = S == North ? LandField::OfBrick : LandField::OfRender;
			P.Core.Made = S == South ? LandField::OfBlocks : LandField::OfBrick;
			P.Trim.Made = LandField::OfHewn;
			P.Inner.Made = LandField::OfRender;
			// (the east's roofs are sheet iron: no slates on them)
			P.Roof.Made = S == North ? LandField::OfSlate : P.bFlat ? LandField::OfRender : S == South ? LandField::OfTile : LandField::OfNone;
			P.Timber.Made = LandField::OfWood;
			P.Char.Made = LandField::OfChar;
			P.Dust.Made = LandField::OfLoose;
			for (Tone& C : P.Rubble) C.Made = LandField::OfRubble;
		}

		/**
		 * What a town's houses are roofed with, by its country, three of a street's own; Roof is the commonest (the trial
		 * "wallwork"). A town seen from the general's height is mostly roofs, and every one north of the Alps was near-black
		 * slate, sheet iron a shade lighter (the land tester's LOOKS12-4, Rotterdam). Red pantiles along the North Sea and the
		 * Baltic, plain brown-red tiles from Alsace to Hungary, slate and zinc in France, Welsh slate with tiles among them in
		 * Britain, and in the Soviet west sheet iron: bare, or painted with red lead or green. All of it old and sooty.
		 */
		void RoofsBy(Paints& P, Style S, double Lat, double Lon)
		{
			if (S == South || P.bFlat) return;
			auto Of = [](int R, int G, int B, uint8_t Made) { Tone C = Rgb(R, G, B); C.Made = Made; return C; };
			auto In = [Lat, Lon](double South0, double North0, double West0, double East0) { return Lat > South0 && Lat < North0 && Lon > West0 && Lon < East0; };
			const Tone Slate = Of(99, 101, 105, LandField::OfSlate), Dark = Of(84, 86, 90, LandField::OfSlate), Iron = Of(112, 112, 108, LandField::OfNone);
			const Tone Pantile = Of(146, 90, 68, LandField::OfTile), Old = Of(122, 81, 65, LandField::OfTile), Plain0 = Of(130, 86, 68, LandField::OfTile);
			const Tone RedLead = Of(120, 77, 64, LandField::OfNone), Green = Of(89, 100, 85, LandField::OfNone), Zinc = Of(122, 125, 128, LandField::OfNone);
			auto Set = [&P](const Tone& A, const Tone& B, const Tone& C) { P.Roofs[0] = A; P.Roofs[1] = B; P.Roofs[2] = C; };
			if (In(58.5, 72.0, 4.0, 31.0)) Set(Old, Iron, Green);
			else if (In(50.8, 58.5, 3.2, 15.0) || In(53.0, 60.0, 11.0, 20.0) || In(53.0, 56.0, 14.9, 23.0)) Set(Pantile, Old, Slate);
			else if (In(56.0, 60.0, 19.9, 28.0)) Set(Old, Iron, Pantile);
			else if (In(46.0, 50.9, 6.5, 18.6) || In(44.4, 49.6, 14.9, 26.0)) Set(Plain0, Old, Slate);
			else if (In(49.0, 53.1, 14.9, 23.0)) Set(Old, Iron, Plain0);
			else if (In(49.7, 61.0, -11.0, 1.95)) Set(Slate, Dark, Old);
			else if (In(49.5, 51.6, 1.9, 6.6)) Set(Old, Slate, Dark);
			else if (In(44.0, 51.0, -6.0, 6.6)) Set(Slate, Zinc, Old);
			else if (S == East) Set(Iron, RedLead, Green);
			else Set(Slate, Dark, Of(104, 94, 88, LandField::OfSlate));
			P.Roof = P.Roofs[0];
			P.bRoofs = true;
			// (broken tiles among a tiled town's bricks)
			if (P.Roof.Made == LandField::OfTile) P.Rubble[2] = Wearing(Mixed(P.Rubble[2], P.Roof, 0.5), LandField::OfRubble);
		}

		/** A house's own roof out of its town's three. */
		void RoofOwn(Paints& P, uint64_t Key)
		{
			if (!P.bRoofs) return;
			const double U = Unit(Hash(Key, 0x4007));
			P.Roof = Wearing(Varied(P.Roofs[U < 0.46 ? 0 : U < 0.78 ? 1 : 2], 0.94 + 0.12 * Unit(Hash(Key, 0x4008)), 0.0), P.Roofs[U < 0.46 ? 0 : U < 0.78 ? 1 : 2].Made);
		}

		// ------------------------------------------------------------------ a small kit of shapes

		struct V3d
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
		};
		inline V3d operator+(const V3d& A, const V3d& B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
		inline V3d operator-(const V3d& A, const V3d& B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
		inline V3d operator*(const V3d& A, double K) { return { A.X * K, A.Y * K, A.Z * K }; }
		inline double Dot3(const V3d& A, const V3d& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		inline V3d Cross3(const V3d& A, const V3d& B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
		inline V3d Norm3(const V3d& A)
		{
			const double L = std::sqrt(Dot3(A, A));
			return L > 1e-12 ? A * (1.0 / L) : V3d{ 0.0, 0.0, 1.0 };
		}

		/** A six-faced solid from its eight corners (0-3 its foot, 4-7 its head, each four counter-clockwise from above when
		 * its axes are right-handed), each face lit flat, each corner painted by Ink(corner, face normal). No underside
		 * unless bUnder; no face Skip (as Faces lists them), where one is laid otherwise. */
		template <class InkFn>
		void Hexa(Writer& W, const V3d (&C)[8], bool bUnder, InkFn&& Ink, int Skip = -1)
		{
			static const int Faces[6][4] = { { 0, 3, 2, 1 }, { 4, 5, 6, 7 }, { 0, 1, 5, 4 }, { 1, 2, 6, 5 }, { 2, 3, 7, 6 }, { 3, 0, 4, 7 } };
			for (int F = 0; F < 6; ++F)
			{
				if ((F == 0 && !bUnder) || F == Skip) continue;
				const V3d& A = C[Faces[F][0]];
				const V3d N = Norm3(Cross3(C[Faces[F][1]] - A, C[Faces[F][2]] - A));
				uint32_t Id[4];
				for (int K = 0; K < 4; ++K)
				{
					const V3d& P = C[Faces[F][K]];
					Id[K] = W.Vert(P.X, P.Y, P.Z, N.X, N.Y, N.Z, Ink(P, N));
				}
				W.Tri(Id[0], Id[1], Id[2]);
				W.Tri(Id[0], Id[2], Id[3]);
			}
		}

		/** A box in a frame: origin O, axes U (along), V (across) and Up, from U0..U1, V0..V1, W0..W1 (V = Up x U keeps it
		 * right-handed: pass V so). */
		template <class InkFn>
		void Block(Writer& W, const V3d& O, const V3d& U, const V3d& V, const V3d& Up, double U0, double U1, double V0, double V1, double W0, double W1, bool bUnder, InkFn&& Ink, int Skip = -1)
		{
			const V3d C[8] = {
				O + U * U0 + V * V0 + Up * W0, O + U * U1 + V * V0 + Up * W0, O + U * U1 + V * V1 + Up * W0, O + U * U0 + V * V1 + Up * W0,
				O + U * U0 + V * V0 + Up * W1, O + U * U1 + V * V0 + Up * W1, O + U * U1 + V * V1 + Up * W1, O + U * U0 + V * V1 + Up * W1,
			};
			Hexa(W, C, bUnder, Ink, Skip);
		}

		/** A plain box along x/y/z, one colour, lit flat (the far level's blocks). */
		void Plain(Writer& W, double X0, double X1, double Y0, double Y1, double Z0, double Z1, const Tone& Side, const Tone& Top)
		{
			Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, X0, X1, Y0, Y1, Z0, Z1, false, [&](const V3d&, const V3d& N) { return N.Z > 0.5 ? Top : Side; });
		}

		/** A beam from A to B, Thick square, its colour. */
		void Beam(Writer& W, const V3d& A, const V3d& B, double Thick, const Tone& C)
		{
			const V3d U = Norm3(B - A);
			V3d Side = Cross3(V3d{ 0, 0, 1 }, U);
			if (Dot3(Side, Side) < 1e-6) Side = V3d{ 1, 0, 0 };
			Side = Norm3(Side);
			const V3d Up = Cross3(U, Side);
			const double L = std::sqrt(Dot3(B - A, B - A)), H = 0.5 * Thick;
			// (wood's grain runs along it, lying or standing: "wallwork")
			const Tone Own = C.Made == LandField::OfWood && std::fabs(U.Z) < 0.75 ? Wearing(C, LandField::OfBeam) : C;
			const Tone Lit = Varied(Own, 1.08, 0.0), Dim = Varied(Own, 0.8, 0.0);
			Block(W, A, U, Side, Up, 0.0, L, -H, H, -H, H, true, [&](const V3d&, const V3d& N) { return N.Z > 0.3 ? Lit : N.Z < -0.3 ? Dim : Own; });
		}

		/** A lump of masonry of some 24 triangles: a squashed, tilted, irregular block, its foot a little sunk. */
		void Lump(Writer& W, double CX, double CY, double CZ, double R, double H, uint64_t S, const Tone& Lit, const Tone& Under)
		{
			const double Yaw = 2.0 * Pi * Unit(Hash(S, 1));
			const double TiltX = 0.5 * (Unit(Hash(S, 2)) - 0.5), TiltY = 0.5 * (Unit(Hash(S, 3)) - 0.5);
			const double Ca = std::cos(Yaw), Sa = std::sin(Yaw);
			auto Put = [&](double U, double V, double Z) {
				const double X = U * Ca - V * Sa, Y = U * Sa + V * Ca;
				return V3d{ CX + X, CY + Y, CZ + Z + TiltX * X + TiltY * Y };
			};
			// (a box with its corners pushed about: never a cube)
			V3d C[8];
			for (int K = 0; K < 8; ++K)
			{
				const double SU = (K == 1 || K == 2 || K == 5 || K == 6) ? 1.0 : -1.0;
				const double SV = (K == 2 || K == 3 || K == 6 || K == 7) ? 1.0 : -1.0;
				const double Pu = 0.6 + 0.7 * Unit(Hash(S, 10 + K)), Pv = 0.5 + 0.6 * Unit(Hash(S, 20 + K)), Pz = 0.7 + 0.6 * Unit(Hash(S, 30 + K));
				C[K] = Put(SU * R * Pu, SV * R * Pv, K < 4 ? -0.25 * H : H * Pz);
			}
			Hexa(W, C, false, [&](const V3d& P, const V3d& N) { return Mixed(Under, Lit, Clamp01(0.35 + 0.65 * N.Z + 0.15 * (P.Z - CZ) / std::max(H, 0.05))); });
		}

		double Noise01(double X, double Y, uint64_t S) { return 0.5 + 0.5 * Noise(X, Y, S); }

		/** A thing lying as it came to rest: its middle, along it, across it and up out of it (right-handed). */
		struct Lying
		{
			V3d O, U, V, Up;
		};

		/** A piece of broken stone, brick or plaster: a box with its corners pushed about by Rough of its size. */
		void Shard(Writer& W, const Lying& L, double HX, double HY, double HZ, double Rough, uint64_t S, const Tone& C)
		{
			V3d Q[8];
			for (int K = 0; K < 8; ++K)
			{
				const double SU = (K == 1 || K == 2 || K == 5 || K == 6) ? 1.0 : -1.0, SV = (K == 2 || K == 3 || K == 6 || K == 7) ? 1.0 : -1.0;
				const double Pu = 1.0 - Rough * Unit(Hash(S, 10 + static_cast<uint64_t>(K))), Pv = 1.0 - Rough * Unit(Hash(S, 20 + static_cast<uint64_t>(K))), Pz = 1.0 - Rough * Unit(Hash(S, 30 + static_cast<uint64_t>(K)));
				Q[K] = L.O + L.U * (SU * HX * Pu) + L.V * (SV * HY * Pv) + L.Up * ((K < 4 ? -HZ : HZ) * Pz);
			}
			Hexa(W, Q, false, [&](const V3d&, const V3d& N) { return Varied(C, 0.84 + 0.2 * Clamp01(N.Z), 0.0); });
		}

		/** A piece of wall that came down whole: a few courses of brick still in their mortar, its edges toothed, and, off a
		 * plastered wall, its plaster still on the side that looks up. Long by High, Thick through. */
		void WallPiece(Writer& W, const Lying& L, double Long, double High, double Thick, uint64_t S, const Paints& P, double Dusty)
		{
			constexpr double Course = 0.075, Brick = 0.235, Joint = 0.006;
			const int Rows = std::max(3, static_cast<int>(High / Course));
			const Tone Mortar = Wearing(Mixed(Varied(P.Dust, 0.86, 0.0), P.Core, 0.25), LandField::OfNone);
			const bool bPlastered = P.bPlaster && Unit(Hash(S, 1)) < 0.6;
			const Tone Coat = Mixed(Varied(Unit(Hash(S, 2)) < 0.5 ? P.Inner : P.Face[S % 3], 0.92, 0.0), P.Dust, 0.4 * Dusty);
			auto At = [&](double X, double Y, double Z) { return L.O + L.U * X + L.V * Y + L.Up * Z; };
			auto Four = [&](const V3d& A, const V3d& B, const V3d& C, const V3d& D, const V3d& N, const Tone& K) {
				const uint32_t I = W.Vert(A.X, A.Y, A.Z, N.X, N.Y, N.Z, K), J = W.Vert(B.X, B.Y, B.Z, N.X, N.Y, N.Z, K);
				const uint32_t M = W.Vert(C.X, C.Y, C.Z, N.X, N.Y, N.Z, K), O = W.Vert(D.X, D.Y, D.Z, N.X, N.Y, N.Z, K);
				const bool bTurn = Dot3(Cross3(B - A, C - A), N) < 0.0;
				W.Tri(I, bTurn ? M : J, bTurn ? J : M);
				W.Tri(I, bTurn ? O : M, bTurn ? M : O);
			};
			const double Top = 0.5 * Thick, Y0 = -0.5 * Rows * Course;
			for (int R = 0; R < Rows; ++R)
			{
				// (each course broken off at a brick's end, wider in the piece's middle)
				const double T = (R + 0.5) / Rows, Bulge = std::sqrt(std::max(0.0, 1.0 - 0.8 * (2.0 * T - 1.0) * (2.0 * T - 1.0)));
				const double Shift = R % 2 ? 0.5 * Brick : 0.0;
				const double Ra = 0.5 * Long * Bulge * (0.72 + 0.4 * Unit(Hash(S, 40, static_cast<uint64_t>(R)))), Rb = 0.5 * Long * Bulge * (0.72 + 0.4 * Unit(Hash(S, 41, static_cast<uint64_t>(R))));
				const double Xa = std::floor((-Ra - Shift) / (0.5 * Brick)) * 0.5 * Brick + Shift, Xb = std::max(Xa + Brick, std::floor((Rb - Shift) / (0.5 * Brick)) * 0.5 * Brick + Shift);
				const double Ya = Y0 + R * Course, Yb = Ya + Course;
				auto Own = [&](uint64_t H, double Lit) { return Wearing(Mixed(Varied(P.Core, Lit * (0.82 + 0.34 * Unit(H)), 0.05 * (2.0 * Unit(Hash(H, 1)) - 1.0)), P.Dust, Dusty * Unit(Hash(H, 2))), LandField::OfHewn); };
				const uint64_t Hr = Hash(S, 50, static_cast<uint64_t>(R));
				// its ends and the course's own two edges
				Four(At(Xb, Ya, -Top), At(Xb, Yb, -Top), At(Xb, Yb, Top), At(Xb, Ya, Top), L.U, Own(Hash(Hr, 3), 0.95));
				Four(At(Xa, Ya, -Top), At(Xa, Yb, -Top), At(Xa, Yb, Top), At(Xa, Ya, Top), L.U * -1.0, Own(Hash(Hr, 4), 0.95));
				Four(At(Xa, Yb, -Top), At(Xb, Yb, -Top), At(Xb, Yb, Top), At(Xa, Yb, Top), L.V, Mixed(Own(Hash(Hr, 5), 0.9), Mortar, 0.45));
				Four(At(Xa, Ya, -Top), At(Xb, Ya, -Top), At(Xb, Ya, Top), At(Xa, Ya, Top), L.V * -1.0, Mixed(Own(Hash(Hr, 6), 0.9), Mortar, 0.45));
				// (the plaster gone from its rim, a course or a half brick in)
				const bool bCoat = bPlastered && R > 0 && R + 1 < Rows;
				const double Ca = Xa + 0.05 + 0.25 * Unit(Hash(Hr, 7)), Cb = Xb - 0.05 - 0.25 * Unit(Hash(Hr, 8));
				Four(At(Xa, Ya, Top), At(Xb, Ya, Top), At(Xb, Yb, Top), At(Xa, Yb, Top), L.Up, Mortar);
				for (double X = std::floor((Xa - Shift) / Brick + 0.01) * Brick + Shift; X < Xb - 0.02; X += Brick)
				{
					const double A = std::max(X, Xa) + Joint, B = std::min(X + Brick, Xb) - Joint;
					if (B - A < 0.03 || (bCoat && A > Ca && B < Cb)) continue;
					Four(At(A, Ya + Joint, Top + 0.004), At(B, Ya + Joint, Top + 0.004), At(B, Yb - Joint, Top + 0.004), At(A, Yb - Joint, Top + 0.004), L.Up, Own(Hash(Hr, 9, static_cast<uint64_t>(std::llround(X * 100.0 + 5000.0))), 1.0));
				}
				if (bCoat && Cb - Ca > 0.08) Four(At(Ca, Ya, Top + 0.018), At(Cb, Ya, Top + 0.018), At(Cb, Yb, Top + 0.018), At(Ca, Yb, Top + 0.018), L.Up, Varied(Coat, 0.96 + 0.08 * Unit(Hash(Hr, 10)), 0.0));
			}
		}

		/** A joist or a rafter from A to B, Wide by Tall, snapped at B: its end drawn out into a few long splinters. */
		void Snapped(Writer& W, const V3d& A, const V3d& B, double Wide, double Tall, uint64_t S, const Tone& Grain, bool bSplinters)
		{
			const V3d U = Norm3(B - A);
			V3d Side = Cross3(V3d{ 0, 0, 1 }, U);
			if (Dot3(Side, Side) < 1e-6) Side = V3d{ 1, 0, 0 };
			Side = Norm3(Side);
			const V3d Up = Cross3(U, Side);
			const double L = std::sqrt(Dot3(B - A, B - A)), HS = 0.5 * Wide, HT = 0.5 * Tall;
			// (its grain along it, lying or standing)
			const Tone C = Grain.Made == LandField::OfWood && std::fabs(U.Z) < 0.75 ? Wearing(Grain, LandField::OfBeam) : Grain;
			Block(W, A, U, Side, Up, 0.0, L, -HS, HS, -HT, HT, true, [&](const V3d&, const V3d& N) { return Varied(C, N.Z > 0.3 ? 1.08 : N.Z < -0.3 ? 0.8 : 1.0, 0.0); });
			if (!bSplinters) return;
			// (raw wood where it broke, whatever the fire did to its outside)
			const Tone Raw = Mixed(C, Rgb(150, 124, 90), 0.5);
			for (int K = 0; K < 3; ++K)
			{
				const double T0 = -HT + Tall * K / 3.0, T1 = T0 + Tall / 3.0, Reach = 0.06 + 0.3 * Unit(Hash(S, 60, static_cast<uint64_t>(K)));
				const V3d Q[4] = { B + Side * -HS + Up * T0, B + Side * HS + Up * T0, B + Side * HS + Up * T1, B + Side * -HS + Up * T1 };
				const V3d Tip = B + U * Reach + Side * (HS * (2.0 * Unit(Hash(S, 61, static_cast<uint64_t>(K))) - 1.0)) + Up * (0.5 * (T0 + T1));
				for (int E = 0; E < 4; ++E)
				{
					const V3d &P0 = Q[E], &P1 = Q[(E + 1) % 4];
					const V3d N = Norm3(Cross3(P1 - P0, Tip - P0));
					const uint32_t I = W.Vert(P0.X, P0.Y, P0.Z, N.X, N.Y, N.Z, Raw), J = W.Vert(P1.X, P1.Y, P1.Z, N.X, N.Y, N.Z, Raw), M = W.Vert(Tip.X, Tip.Y, Tip.Z, N.X, N.Y, N.Z, Raw);
					W.Tri(I, J, M);
				}
			}
		}

		/** Something round and long through the places given (a pipe, a mast, a lamp's post), its radius at each. */
		void Rod(Writer& W, const V3d* At, const double* Rad, int Count, int Round, const Tone& C)
		{
			std::vector<uint32_t> Ring;
			for (int K = 0; K < Count; ++K)
			{
				const V3d U = Norm3(At[std::min(K + 1, Count - 1)] - At[std::max(K - 1, 0)]);
				V3d Side = Cross3(V3d{ 0, 0, 1 }, U);
				if (Dot3(Side, Side) < 1e-4) Side = V3d{ 1, 0, 0 };
				Side = Norm3(Side);
				const V3d Up = Cross3(U, Side);
				for (int A = 0; A < Round; ++A)
				{
					const double Th = 2.0 * Pi * A / Round;
					const V3d N = Side * std::cos(Th) + Up * std::sin(Th), P = At[K] + N * Rad[K];
					Ring.push_back(W.Vert(P.X, P.Y, P.Z, N.X, N.Y, N.Z, C));
				}
			}
			for (int K = 0; K + 1 < Count; ++K)
				for (int A = 0; A < Round; ++A)
				{
					const uint32_t I = Ring[static_cast<size_t>(K * Round + A)], J = Ring[static_cast<size_t>(K * Round + (A + 1) % Round)];
					const uint32_t M = Ring[static_cast<size_t>((K + 1) * Round + (A + 1) % Round)], O = Ring[static_cast<size_t>((K + 1) * Round + A)];
					W.Tri(I, J, M);
					W.Tri(I, M, O);
				}
		}

		/** A bent iron pipe through the places given, Rad thick. */
		void Pipe(Writer& W, const V3d* At, int Count, double Rad, const Tone& C)
		{
			double Same[8];
			std::fill_n(Same, 8, Rad);
			Rod(W, At, Same, std::min(Count, 8), 5, C);
		}

		/** The rise of a heap of loose rubble (Debris), for the heap and for what is built on it. */
		struct Mound
		{
			double RX, RY, High, Down;
			uint64_t S;
			bool bNear;

			double Seed() const { return static_cast<double>(S % 977); }
			double Rim(double Th) const
			{
				return 0.93 + 0.13 * Noise(1.9 * std::cos(Th) + Seed(), 1.9 * std::sin(Th), S ^ 0xD1) + 0.07 * Noise(5.0 * std::cos(Th), 5.0 * std::sin(Th) + Seed(), S ^ 0xD2);
			}
			/** How high it stands at a place X, Y off its middle. */
			double Rise(double X, double Y) const
			{
				const double Rr = std::hypot(X / RX, Y / RY), Rg = Rim(std::atan2(Y / RY, X / RX)), T = Rr / Rg;
				if (T >= 1.0)
				{
					// (past its foot: the street, or on down where that falls away from the wall it lies against)
					const double Far = Rr > 1e-6 ? std::hypot(X, Y) * (1.0 - Rg / Rr) : 0.0;
					return -0.05 - (Down > 0.0 ? 1.2 * Far * (0.9 + 0.2 * Noise(X / 0.9, Y / 0.9, S ^ 0xD3)) : 0.0);
				}
				const double In = Smooth(1.0, 0.72, T), Rough = std::min(0.17, 0.4 * High);
				// (steep at its crown and run out thin at its foot, as loose stuff that slid)
				double Z = High * (0.45 * (1.0 - std::pow(T, 1.6)) + 0.55 * (1.0 - T) * (1.0 - T) * (1.0 + 2.0 * T)) * (0.8 + 0.42 * Noise01(X / 1.7 + Seed(), Y / 1.7, S ^ 0xD4));
				Z += In * Rough * (Noise(X / 0.8, Y / 0.8 + Seed(), S ^ 0xD5) + (bNear ? 0.42 * Noise(X / 0.31, Y / 0.31, S ^ 0xD6) : 0.0));
				return Z - 0.05 * Smooth(0.9, 1.0, T);
			}
		};

		/**
		 * A heap of rubble as it lies (release 2, "wallwork"; Brian, 24 December 2026: "Make it look great"): most of it ground
		 * small, mortar dust and crushed brick in a mound of humps and hollows that runs out on the street; in it and on it
		 * whole and broken bricks (by the Mediterranean, stones), pieces of wall still in their mortar, plates of plaster,
		 * slates or tiles, the floors' joists snapped to splinters, laths, a water pipe. Heap's place, size and levels; Lumps
		 * says how much lies on it. The middle level: the mound, its largest pieces, its joists.
		 */
		void Debris(Writer& W, double CX, double CY, double RX, double RY, double High, uint64_t S, const Paints& P, int Lod, int Lumps, int Beams, double Down)
		{
			const bool bNear = Lod == 0, bStone = P.Core.Made == LandField::OfBlocks;
			const double Mid = 0.5 * (RX + RY), Seed = static_cast<double>(S % 977);
			const Mound Pile{ RX, RY, High, Down, S, bNear };
			auto Rim = [&](double Th) { return Pile.Rim(Th); };
			auto Rise = [&](double X, double Y) { return Pile.Rise(X, Y); };
			auto On = [&](double X, double Y, double Dz) { return V3d{ CX + X, CY + Y, Rise(X, Y) + Dz }; };
			auto Facing = [&](double X, double Y, double E) { return Norm3(V3d{ -(Rise(X + E, Y) - Rise(X - E, Y)) / (2.0 * E), -(Rise(X, Y + E) - Rise(X, Y - E)) / (2.0 * E), 1.0 }); };
			auto Skin = [&](double X, double Y, double T) {
				const Tone Crushed = Mixed(P.Rubble[0], P.Rubble[2], Noise01(X / 1.3, Y / 1.3 + Seed, S ^ 0xD7));
				Tone K = Mixed(Crushed, P.Dust, 0.2 + 0.55 * Smooth(0.3, 0.75, Noise01(X / 1.0 + Seed, Y / 1.0, S ^ 0xD8)));
				K = Mixed(K, P.Char, 0.42 * Smooth(0.62, 0.85, Noise01(X / 1.5, Y / 1.5 + 2.0 * Seed, S ^ 0xD9)));
				// (its foot is mostly dust and grit, trodden and rained into the street)
				K = Mixed(K, Varied(P.Dust, 0.62, 0.0), 0.6 * Smooth(0.7, 1.0, T));
				return Varied(K, 0.8 + 0.14 * Noise01(X / 0.35, Y / 0.35, S ^ 0xDA), 0.0);
			};
			// The mound.
			const int NA = bNear ? std::clamp(static_cast<int>(2.0 * Pi * Mid / 0.45), 12, 44) : std::clamp(static_cast<int>(2.0 * Pi * Mid / 1.5), 7, 14);
			const int NIn = bNear ? std::clamp(static_cast<int>(Mid / 0.45), 3, 10) : 3, NOut = Down > 0.0 ? (bNear ? 3 : 1) : 0;
			const double Spill = Down > 0.0 ? 0.85 * Down : 0.0, E = bNear ? 0.1 : 0.35;
			std::vector<uint32_t> Ring;
			{
				const V3d Q = On(0.0, 0.0, 0.0), N = Facing(0.0, 0.0, E);
				Ring.push_back(W.Vert(Q.X, Q.Y, Q.Z, N.X, N.Y, N.Z, Wearing(Skin(0.0, 0.0, 0.0), LandField::OfRubble)));
			}
			// (its outermost band is loose dust with a few stones in it, its inner edge's points laid twice: what a point is made of
			// is not to be mixed across a face)
			std::vector<uint32_t> Skirt;
			for (int R = 1; R <= NIn + NOut; ++R)
				for (int A = 0; A < NA; ++A)
				{
					const double Th = 2.0 * Pi * (A + 0.5 * (R % 2)) / NA, Rg = Rim(Th), Xr = RX * Rg * std::cos(Th), Yr = RY * Rg * std::sin(Th);
					const double T = std::min(1.0, static_cast<double>(R) / NIn), Out = R > NIn ? Spill * (R - NIn) / NOut : 0.0;
					const double X = Xr * T + Out * std::cos(Th), Y = Yr * T + Out * std::sin(Th);
					V3d Q = On(X, Y, 0.0);
					const V3d N = Facing(X, Y, E);
					// (down a slope it reaches as deep as the walls beside it, or on the steepest its foot hangs a hand over the grass)
					if (Down > 0.0 && R == NIn + NOut) Q.Z = std::min(Q.Z, -Down);
					const Tone C = Skin(X, Y, T + Out);
					Ring.push_back(W.Vert(Q.X, Q.Y, Q.Z, N.X, N.Y, N.Z, Wearing(C, R >= NIn ? LandField::OfLoose : LandField::OfRubble)));
					if (R == NIn - 1) Skirt.push_back(W.Vert(Q.X, Q.Y, Q.Z, N.X, N.Y, N.Z, Wearing(C, LandField::OfLoose)));
				}
			// (Lower: the inner edge of the band from ring R out)
			auto At = [&](int R, int A, bool bLower = false) {
				const size_t K = static_cast<size_t>(((A % NA) + NA) % NA);
				return R == 0 ? Ring[0] : bLower && R == NIn - 1 ? Skirt[K] : Ring[static_cast<size_t>(1 + (R - 1) * NA) + K];
			};
			for (int A = 0; A < NA; ++A) W.Tri(Ring[0], At(1, A), At(1, A + 1));
			for (int R = 1; R < NIn + NOut; ++R)
				for (int A = 0; A < NA; ++A)
				{
					// (every second ring is turned half a step)
					if (R % 2)
					{
						W.Tri(At(R, A, true), At(R + 1, A), At(R + 1, A + 1));
						W.Tri(At(R, A, true), At(R + 1, A + 1), At(R, A + 1, true));
					}
					else
					{
						W.Tri(At(R, A, true), At(R + 1, A), At(R, A + 1, true));
						W.Tri(At(R, A + 1, true), At(R + 1, A), At(R + 1, A + 1));
					}
				}
			// What lies on it and half in it.
			Rng R(S ^ 0x7AB1);
			// (it thins out past the heap's foot over the street, unless that falls away there or walls stand round it)
			const double Reach = Down < 0.0 ? 0.95 : Down > 0.0 ? 1.1 : 1.0 + 0.9 / std::max(1.0, Mid);
			auto Rest = [&](double Tip, double Sunk, double Within) {
				const double Th = R.Range(0.0, 2.0 * Pi), Far = Within * std::sqrt(R.Next()) * (Within > 1.0 ? 1.0 + 0.25 * std::pow(R.Next(), 3.0) : 1.0), Rg = Rim(Th), X = RX * Rg * Far * std::cos(Th), Y = RY * Rg * Far * std::sin(Th);
				Lying L;
				const bool bStreet = Down <= 0.0 && Far > 1.0;
				if (bStreet) Tip *= 0.3;
				L.Up = Norm3((bStreet ? V3d{ 0.0, 0.0, 1.0 } : Facing(X, Y, 0.18)) + V3d{ R.Range(-Tip, Tip), R.Range(-Tip, Tip), 0.0 });
				const double Turn = R.Range(0.0, 2.0 * Pi);
				L.U = Norm3(Cross3(V3d{ -std::sin(Turn), std::cos(Turn), 0.0 }, L.Up));
				L.V = Cross3(L.Up, L.U);
				L.O = (bStreet ? V3d{ CX + X, CY + Y, 0.012 } : On(X, Y, 0.0)) + L.Up * Sunk;
				return L;
			};
			const double Room = Pi * RX * RY;
			const int Bricks = bNear ? std::min(static_cast<int>(Room * 5.0), 14 + 3 * Lumps) : std::min(static_cast<int>(Room * 0.4), 2 + Lumps / 3);
			for (int K = 0; K < Bricks; ++K)
			{
				const uint64_t H = Hash(S, 0x7AC, static_cast<uint64_t>(K));
				const double Pick = R.Next();
				if (!bNear)
				{
					const double Sz = R.Range(0.16, 0.42);
					const Lying L = Rest(0.4, 0.2 * Sz, 0.9);
					Shard(W, L, Sz, Sz * R.Range(0.5, 0.9), Sz * R.Range(0.3, 0.6), 0.45, H, Mixed(Varied(P.Core, R.Range(0.8, 1.1), 0.0), P.Dust, 0.6 * Pick));
					continue;
				}
				if (Pick < (bStone ? 0.75 : 0.12))
				{
					// (a stone of the wall, or a lump of bricks and lime that no longer shows which)
					const double Sz = 0.06 + 0.13 * std::pow(R.Next(), 1.7);
					const Lying L = Rest(0.5, 0.25 * Sz, Reach);
					Shard(W, L, Sz, Sz * R.Range(0.6, 0.95), Sz * R.Range(0.45, 0.8), 0.42, H, Wearing(Mixed(Varied(P.Rubble[K % 2], R.Range(0.85, 1.15), 0.0), P.Dust, 0.5 * R.Next()), LandField::OfHewn));
					continue;
				}
				// (a brick, every second one broken; lime on it, one in ten black)
				const double Half = R.Next() < 0.5 ? 0.118 : R.Range(0.045, 0.09);
				const Lying L = Rest(0.55, R.Range(-0.005, 0.03), Reach);
				Tone C = Mixed(Varied(bStone ? P.Rubble[2] : P.Core, R.Range(0.78, 1.16), R.Range(-0.05, 0.06)), P.Dust, 0.6 * R.Next() * R.Next());
				if (R.Next() < 0.1) C = Mixed(C, P.Soot, 0.6);
				Shard(W, L, Half, 0.056, 0.036, 0.1, H, Wearing(C, LandField::OfHewn));
			}
			const int Walls = Room < 5.0 || High < 0.5 ? 0 : bNear ? std::min(static_cast<int>(Room / 5.0), 2 + Lumps / 5) : 0;
			for (int K = 0; K < Walls; ++K)
			{
				const uint64_t H = Hash(S, 0x7AD, static_cast<uint64_t>(K));
				const double Long = R.Range(0.5, 1.25), Tall = R.Range(0.26, 0.7), Thick = R.Next() < 0.6 ? 0.24 : 0.36;
				const Lying L = Rest(R.Next() < 0.3 ? 1.3 : 0.45, 0.18 * Thick, 0.86);
				if (bStone) Shard(W, L, 0.36 * Long, 0.5 * Tall, 0.5 * Thick, 0.4, H, Wearing(Mixed(Varied(P.Core, R.Range(0.85, 1.05), 0.0), P.Dust, 0.3 * R.Next()), LandField::OfRubble));
				else WallPiece(W, L, Long, Tall, Thick, H, P, 0.45);
			}
			if (bNear)
			{
				const int Plates = std::min(static_cast<int>(Room * (P.bPlaster ? 0.5 : 0.2)), 3 + Lumps / 3), Tiles = std::min(static_cast<int>(Room * 1.1), Lumps), Crumbs = std::min(static_cast<int>(Room * 3.0), 10 + 2 * Lumps);
				for (int K = 0; K < Plates; ++K)
				{
					const Lying L = Rest(0.4, 0.012, 0.95);
					Shard(W, L, R.Range(0.09, 0.28), R.Range(0.07, 0.17), 0.012, 0.5, Hash(S, 0x7AE, static_cast<uint64_t>(K)), Mixed(Varied(P.Inner, R.Range(0.85, 1.1), 0.0), P.Dust, 0.35 * R.Next()));
				}
				for (int K = 0; K < Tiles; ++K)
				{
					const Lying L = Rest(0.4, 0.015, Reach);
					Shard(W, L, R.Range(0.05, 0.14), R.Range(0.05, 0.1), 0.007, 0.3, Hash(S, 0x7AF, static_cast<uint64_t>(K)), Wearing(Mixed(Varied(P.Roof, R.Range(0.8, 1.15), 0.0), P.Dust, 0.35 * R.Next()), LandField::OfHewn));
				}
				for (int K = 0; K < Crumbs; ++K)
				{
					// (the small stuff between them: three faces)
					const Lying L = Rest(0.3, -0.01, 1.04 * Reach);
					const double Sz = 0.025 + 0.045 * R.Next(), Turn = R.Range(0.0, 2.0 * Pi);
					V3d Foot[3];
					for (int A = 0; A < 3; ++A)
					{
						const double Th = Turn + 2.0 * Pi * A / 3.0, Rd = Sz * R.Range(0.7, 1.4);
						Foot[A] = L.O + L.U * (Rd * std::cos(Th)) + L.V * (Rd * std::sin(Th));
					}
					const V3d Tip = L.O + L.Up * (Sz * R.Range(0.6, 1.1)) + L.U * (Sz * R.Range(-0.4, 0.4));
					const Tone C = Wearing(Mixed(Varied(K % 3 ? P.Core : P.Rubble[1], R.Range(0.75, 1.15), 0.0), P.Dust, 0.6 * R.Next()), LandField::OfHewn);
					for (int A = 0; A < 3; ++A)
					{
						const V3d &P0 = Foot[A], &P1 = Foot[(A + 1) % 3];
						const V3d N = Norm3(Cross3(P1 - P0, Tip - P0));
						const uint32_t I = W.Vert(P0.X, P0.Y, P0.Z, N.X, N.Y, N.Z, C), J = W.Vert(P1.X, P1.Y, P1.Z, N.X, N.Y, N.Z, C), M = W.Vert(Tip.X, Tip.Y, Tip.Z, N.X, N.Y, N.Z, C);
						W.Tri(I, J, M);
					}
				}
			}
			// The floors and the roof came down with the walls: joists, near also laths, out of the heap at all angles.
			const int Joists = bNear ? Beams : Beams / 2, Laths = bNear && High > 0.5 ? Lumps / 4 : 0;
			for (int K = 0; K < Joists + Laths; ++K)
			{
				const bool bLath = K >= Joists;
				const double Th = R.Range(0.0, 2.0 * Pi), Far = 0.62 * std::sqrt(R.Next()), X = RX * Far * std::cos(Th), Y = RY * Far * std::sin(Th);
				const double Turn = Th + R.Range(-1.3, 1.3), Tilt = bLath ? R.Range(-0.15, 0.9) : R.Range(-0.05, 0.6), Len = bLath ? R.Range(0.5, 1.3) : R.Range(1.6, 3.8);
				const V3d Way{ std::cos(Turn) * std::cos(Tilt), std::sin(Turn) * std::cos(Tilt), std::sin(Tilt) };
				const V3d From = On(X, Y, -0.12) - Way * (bLath ? 0.15 : 0.5);
				const Tone C = bLath ? Mixed(Varied(P.Timber, 1.12, 0.0), P.Char, R.Next() < 0.3 ? 0.7 : 0.0) : R.Next() < 0.5 ? P.Char : Mixed(P.Timber, P.Char, 0.4 * R.Next());
				Snapped(W, From, From + Way * Len, bLath ? 0.03 : R.Range(0.075, 0.12), bLath ? 0.012 : R.Range(0.14, 0.22), Hash(S, 0x7B0, static_cast<uint64_t>(K)), C, bNear && !bLath);
			}
			if (bNear && High > 1.0 && Room > 12.0)
			{
				const double Th = R.Range(0.0, 2.0 * Pi), X = 0.45 * RX * std::cos(Th), Y = 0.45 * RY * std::sin(Th), Turn = Th + R.Range(-0.8, 0.8);
				const V3d A = On(X, Y, -0.2), Run{ std::cos(Turn), std::sin(Turn), 0.0 }, Off{ -std::sin(Turn), std::cos(Turn), 0.0 };
				const V3d Bend[5] = { A, A + Run * 0.3 + V3d{ 0, 0, 0.42 }, A + Run * 0.75 + Off * 0.1 + V3d{ 0, 0, 0.6 }, A + Run * 1.2 + Off * 0.32 + V3d{ 0, 0, 0.52 }, A + Run * 1.75 + Off * 0.75 + V3d{ 0, 0, 0.16 } };
				Pipe(W, Bend, 5, 0.028, Rgb(104, 76, 56));
			}
		}

		/** A heap of rubble: a lumpy mound RX by RY, High at its crown, its skin the rubble's dust and broken brick, lumps on
		 * it (Lumps of them), a few beams thrown across it; Lod 1 fewer, Lod 2 the mound alone. Its foot runs out flush with
		 * the ground, or, lying against a wall outside, on down and outward by Down metres where the street falls
		 * away (less than nothing: only its beams keep their low ends in it, a heap inside walls they reach through). */
		void Heap(Writer& W, double CX, double CY, double RX, double RY, double High, uint64_t S, const Paints& P, int Lod, int Lumps, int Beams, double Down = 0.0)
		{
			if (P.bWorked && Lod <= 1)
			{
				Debris(W, CX, CY, RX, RY, High, S, P, Lod, Lumps, Beams, Down);
				return;
			}
			// (a big one near, laid as broken masonry: finer, so its faces are a slab's size and not a cart's)
			const bool bBroken = P.bCoursed && Lod <= 1;
			const bool bBig = bBroken && Lod == 0 && RX + RY > 7.0;
			const int Rings = P.bPlainest ? 2 : Lod >= 2 ? 3 : Lod == 1 ? 4 : bBig ? 9 : 6, Round = P.bPlainest ? 6 : Lod >= 2 ? 8 : Lod == 1 ? 10 : bBig ? 22 : 14;
			const Tone Skin = Varied(Mixed(P.Dust, P.Rubble[2], 0.5), 0.9, 0.0);
			std::vector<uint32_t> Id;
			std::vector<std::pair<V3d, Tone>> Skins;
			const uint32_t Top = bBroken ? 0u : W.Vert(CX, CY, High, 0, 0, 1, Varied(Skin, 1.05, 0.0));
			auto HeightAt = [&](double T, double Th) {
				// (a mound with a ragged skin: its height falling off as a soft cone, pushed by the lumps under it)
				const double Push = 0.82 + 0.36 * Unit(Hash(S, static_cast<uint64_t>(std::lround(Th * 100.0)), static_cast<uint64_t>(std::lround(T * 100.0))));
				return High * (1.0 - T * T * (0.6 + 0.4 * T)) * (T >= 0.999 ? 0.0 : Push);
			};
			for (int R = 1; R <= Rings; ++R)
			{
				const double T = static_cast<double>(R) / Rings;
				for (int K = 0; K < Round; ++K)
				{
					const double Th = 2.0 * Pi * K / Round + 0.3 * R;
					const double Wob = 0.85 + 0.3 * Unit(Hash(S, 100 + R, static_cast<uint64_t>(K)));
					const double X = CX + RX * T * Wob * std::cos(Th), Y = CY + RY * T * Wob * std::sin(Th);
					const double Z = R == Rings ? -0.05 : HeightAt(T, Th);
					const double Slope = High / std::max(0.5, 0.5 * (RX + RY));
					// (its skin broken: each point's normal tipped a little its own way, so it reads as chunks, not a cloth)
					const double TipX = 0.7 * (Unit(Hash(S, 1800 + R, static_cast<uint64_t>(K))) - 0.5);
					const double TipY = 0.7 * (Unit(Hash(S, 1900 + R, static_cast<uint64_t>(K))) - 0.5);
					const V3d N = Norm3(V3d{ std::cos(Th) * Slope + TipX, std::sin(Th) * Slope + TipY, 1.0 });
					const double Mix = Unit(Hash(S, 300 + R, static_cast<uint64_t>(K)));
					const Tone C = Mix < 0.3 ? P.Rubble[0] : Mix < 0.6 ? P.Rubble[1] : Mix < 0.88 ? P.Rubble[2] : P.Char;
					const double Shade = 0.82 + 0.3 * Unit(Hash(S, 2000 + R, static_cast<uint64_t>(K)));
					if (bBroken)
					{
						Skins.push_back({ V3d{ X, Y, Z }, Varied(Mixed(Skin, C, 0.55 + 0.25 * T), Shade, 0.0) });
						continue;
					}
					Id.push_back(W.Vert(X, Y, Z, N.X, N.Y, N.Z, Varied(Mixed(Skin, C, 0.55 + 0.25 * T), Shade, 0.0)));
				}
			}
			if (bBroken)
			{
				// (each face its own flat piece of one colour: broken masonry, not a cloth thrown over it; its own dust paler
				// where it lies level)
				auto Slab = [&](const std::pair<V3d, Tone>& A, const std::pair<V3d, Tone>& B, const std::pair<V3d, Tone>& C, uint64_t H) {
					const V3d N = Norm3(Cross3(B.first - A.first, C.first - A.first));
					const double Pick = Unit(H);
					const Tone Own = Varied(Pick < 0.34 ? A.second : Pick < 0.67 ? B.second : C.second, 0.9 + 0.2 * Unit(Hash(H, 3)), 0.0);
					const Tone Ink = Mixed(Own, Varied(P.Dust, 0.92, 0.0), 0.4 * Smooth(0.75, 0.98, N.Z));
					const uint32_t I = W.Vert(A.first.X, A.first.Y, A.first.Z, N.X, N.Y, N.Z, Ink), J = W.Vert(B.first.X, B.first.Y, B.first.Z, N.X, N.Y, N.Z, Ink);
					const uint32_t K = W.Vert(C.first.X, C.first.Y, C.first.Z, N.X, N.Y, N.Z, Ink);
					W.Tri(I, J, K);
				};
				const std::pair<V3d, Tone> Crown{ V3d{ CX, CY, High }, Varied(Skin, 1.05, 0.0) };
				for (int K = 0; K < Round; ++K) Slab(Crown, Skins[static_cast<size_t>(K)], Skins[static_cast<size_t>((K + 1) % Round)], Hash(S, 2100, static_cast<uint64_t>(K)));
				for (int R = 0; R + 1 < Rings; ++R)
					for (int K = 0; K < Round; ++K)
					{
						const auto &A = Skins[static_cast<size_t>(R * Round + K)], &B = Skins[static_cast<size_t>(R * Round + (K + 1) % Round)];
						const auto &C = Skins[static_cast<size_t>((R + 1) * Round + (K + 1) % Round)], &D = Skins[static_cast<size_t>((R + 1) * Round + K)];
						const uint64_t H = Hash(S, 2200 + static_cast<uint64_t>(R), static_cast<uint64_t>(K));
						Slab(A, D, C, H);
						Slab(A, C, B, Hash(H, 5));
					}
			}
			else for (int K = 0; K < Round; ++K) W.Tri(Top, Id[static_cast<size_t>(K)], Id[static_cast<size_t>((K + 1) % Round)]);
			for (int R = 0; !bBroken && R + 1 < Rings; ++R)
				for (int K = 0; K < Round; ++K)
				{
					const uint32_t A = Id[static_cast<size_t>(R * Round + K)], B = Id[static_cast<size_t>(R * Round + (K + 1) % Round)];
					const uint32_t C = Id[static_cast<size_t>((R + 1) * Round + (K + 1) % Round)], D = Id[static_cast<size_t>((R + 1) * Round + K)];
					W.Tri(A, D, C);
					W.Tri(A, C, B);
				}
			if (Down > 0.0)
			{
				// (the foot of the mound carried on down in broken faces: under the street where that lies level)
				const int Steps = Lod == 0 ? 4 : Lod == 1 ? 2 : 1;
				auto Foot = [&](int K, int Step) {
					const int At = K % Round;
					const double Th = 2.0 * Pi * K / Round + 0.3 * Rings, Wob = 0.85 + 0.3 * Unit(Hash(S, 100 + Rings, static_cast<uint64_t>(At)));
					const double T = static_cast<double>(Step) / Steps, U = Unit(Hash(S, 2310 + static_cast<uint64_t>(Step), static_cast<uint64_t>(At))), V = Unit(Hash(S, 2320 + static_cast<uint64_t>(Step), static_cast<uint64_t>(At)));
					const double Out = Step == 0 ? 0.0 : Down * (0.75 * T + 0.3 * (U - 0.5) / Steps), Fall = Step == 0 ? 0.05 : Down * (T + 0.45 * (V - 0.5) / Steps);
					return V3d{ CX + (RX * Wob + Out) * std::cos(Th), CY + (RY * Wob + Out) * std::sin(Th), -Fall };
				};
				auto Face = [&](const V3d& A, const V3d& B, const V3d& C, uint64_t H) {
					const V3d N = Norm3(Cross3(B - A, C - A));
					const Tone Ink = Varied(Mixed(Skin, Unit(Hash(H, 1)) < 0.08 ? P.Char : P.Rubble[static_cast<size_t>(Hash(H, 2) % 3)], 0.6), 0.76 + 0.3 * Unit(Hash(H, 3)), 0.0);
					const uint32_t I = W.Vert(A.X, A.Y, A.Z, N.X, N.Y, N.Z, Ink), J = W.Vert(B.X, B.Y, B.Z, N.X, N.Y, N.Z, Ink), K = W.Vert(C.X, C.Y, C.Z, N.X, N.Y, N.Z, Ink);
					W.Tri(I, J, K);
				};
				for (int Step = 0; Step < Steps; ++Step)
					for (int K = 0; K < Round; ++K)
					{
						const V3d A = Foot(K, Step), B = Foot(K + 1, Step), C = Foot(K + 1, Step + 1), D = Foot(K, Step + 1);
						const uint64_t H = Hash(S, 2330 + static_cast<uint64_t>(Step), static_cast<uint64_t>(K));
						Face(A, D, C, H);
						Face(A, C, B, Hash(H, 7));
					}
				for (int K = 0; K < (Lod == 0 ? Round / 2 : 0); ++K)
				{
					// (a lump of masonry half out of it, here and there)
					const uint64_t H = Hash(S, 2340, static_cast<uint64_t>(K));
					const V3d A = Foot(static_cast<int>(Hash(H, 1) % static_cast<uint64_t>(Round)), 1 + static_cast<int>(Hash(H, 2) % 3));
					const double Size = 0.16 + 0.3 * Unit(Hash(H, 3));
					const Tone C = P.Rubble[static_cast<size_t>(Hash(H, 4) % 3)];
					Lump(W, CX + 0.88 * (A.X - CX), CY + 0.88 * (A.Y - CY), A.Z, Size, Size * 0.6, Hash(H, 5), Varied(C, 1.08, 0.0), Varied(C, 0.62, 0.0));
				}
			}
			if (Lod >= 2) return;
			const int N = Lod == 1 ? Lumps / 3 : Lumps;
			for (int K = 0; K < N; ++K)
			{
				const double A = 2.0 * Pi * Unit(Hash(S, 500 + K)), T = std::sqrt(Unit(Hash(S, 600 + K)));
				const double In = Down > 0.0 ? 0.78 : 0.95, X = CX + In * RX * T * std::cos(A), Y = CY + In * RY * T * std::sin(A);
				const double Z = HeightAt(T, A) * 0.9;
				const double Size = (0.22 + 0.62 * Unit(Hash(S, 700 + K))) * (1.0 - 0.4 * T);
				const double Pick = Unit(Hash(S, 800 + K));
				const Tone C = Pick < 0.45 ? P.Rubble[0] : Pick < 0.8 ? P.Rubble[1] : P.Rubble[2];
				Lump(W, X, Y, Z, Size, Size * (0.5 + 0.4 * Unit(Hash(S, 900 + K))), Hash(S, 1000 + K), Varied(C, 1.08, 0.0), Varied(C, 0.62, 0.0));
			}
			const int NB = Lod == 1 ? Beams / 2 : Beams;
			for (int K = 0; K < NB; ++K)
			{
				const double A = 2.0 * Pi * Unit(Hash(S, 1100 + K)), Len = 2.0 + 3.0 * Unit(Hash(S, 1200 + K));
				const double T = 0.5 * Unit(Hash(S, 1300 + K));
				const double X = CX + RX * T * std::cos(A), Y = CY + RY * T * std::sin(A), Z = HeightAt(T, A);
				const double Turn = 2.0 * Pi * Unit(Hash(S, 1400 + K)), Rise = 0.5 + 1.2 * Unit(Hash(S, 1500 + K));
				// (where the street falls away beside the mound, a beam is stuck in it and points out and up: no end of it in the air)
				const double Back = Down != 0.0 ? 0.12 : 0.5, Lift = Down != 0.0 ? 0.35 : 0.0;
				const V3d From{ X - Back * Len * std::cos(Turn), Y - Back * Len * std::sin(Turn), Z - 0.3 };
				const V3d To{ X + (1.0 - Back) * Len * std::cos(Turn), Y + (1.0 - Back) * Len * std::sin(Turn), Z + Rise + Lift };
				Beam(W, From, To, 0.16 + 0.08 * Unit(Hash(S, 1600 + K)), Unit(Hash(S, 1700 + K)) < 0.6 ? P.Char : P.Timber);
			}
		}

		// ------------------------------------------------------------------ walls with their windows, broken

		/** A hole blown through a wall: its middle (metres along, metres up) and half its size each way. */
		struct Hole
		{
			double S = 0.0, Z = 0.0, RS = 1.0, RZ = 1.0;
		};

		/** A wall to build: its outer face's line from A along T (unit, level) for Len metres, Out its outward normal
		 * (level), Thick deep; its foot at Foot (below the ground), its storeys from the floor (0) up, its bays of windows
		 * (none: a blank party wall), its top line (metres up at metres along: TopAt), how ragged its broken top is, and
		 * the holes through it. */
		struct WallLay
		{
			V3d A, T, Out;
			double Len = 10.0, Thick = 0.45, Foot = -WallsDown;
			double Skip = 0.0;       // its run built only from Skip to Len - Skip (an end wall between the long walls' ends, so no two faces lie in one plane at a corner)
			int Storeys = 3, Bays = 3;
			bool bShops = false;     // the ground floor's wide shop fronts (a main street's)
			bool bCornice = true;
			bool bShut = false;      // an untouched building's: its windows filled (shutters, glass, boards), its door shut
			std::vector<std::pair<double, double>> Top; // (metres along, metres up), in order along it; none: the eaves plus a parapet
			double Rag = 0.0;        // its broken top steps up and down by up to this, brick by brick
			std::vector<Hole> Holes;
			std::vector<uint8_t> Burnt; // a storey burnt out (soot over its windows), by storey; none: none
			int Face = 0;            // which of the style's faces
			uint64_t Key = 1;
			int Lod = 0;
		};

		class Mason
		{
		public:
			Mason(Writer& InW, const Paints& InP) : W(InW), P(InP) {}

			double TopAt(const WallLay& L, double S) const
			{
				if (L.Top.empty()) return EavesOf(L.Storeys) + 0.7;
				if (S <= L.Top.front().first) return L.Top.front().second;
				for (size_t K = 1; K < L.Top.size(); ++K)
					if (S <= L.Top[K].first)
					{
						const double T = (S - L.Top[K - 1].first) / std::max(1e-6, L.Top[K].first - L.Top[K - 1].first);
						return Lerp(L.Top[K - 1].second, L.Top[K].second, T);
					}
				return L.Top.back().second;
			}

			/** The wall's face colour at (metres along, metres up): its stone or plaster, varied in broad patches, grimed
			 * low, streaked by the rain, plaster fallen from its edges to the core, soot over a burnt room's window. */
			Tone FaceAt(const WallLay& L, double S, double Z) const
			{
				const Tone& Base = P.Face[L.Face % 3];
				const double N1 = Noise(S / 2.7 + 0.37 * static_cast<double>(L.Key % 13), Z / 2.3, L.Key ^ 0xFA1);
				const double N2 = Noise(S / 0.9, Z / 6.0, L.Key ^ 0xFA2); // (rain streaks: long up and down)
				Tone C = Varied(Base, 1.0 + 0.07 * N1 + 0.04 * N2, 0.02 * N1);
				// (grime low down, the splash of the street; the ground floor's dirt over its height; the street's dust)
				C = Mixed(C, Varied(Base, 0.68, 0.03), 0.55 * Smooth(1.1, 0.1, Z) + 0.18 * Smooth(4.5, 0.5, Z));
				// (the war's own dirt: smoke and brick dust in broad patches, darker under a broken top, where the fire was)
				const double Smoke = Smooth(-0.2, 0.7, Noise(S / 5.5, Z / 4.0, L.Key ^ 0xFA4));
				const double UnderTop = L.Top.empty() ? 0.0 : Smooth(1.6, 0.0, TopAt(L, S) - Z);
				C = Mixed(C, Varied(P.Soot, 1.25, 0.0), 0.22 * Smoke + 0.4 * UnderTop * (L.Burnt.empty() ? 0.5 : 1.0));
				if (P.bPlaster)
				{
					// (the plaster come away from an edge: up from the foot, down from under the eaves, round a corner and
					// round a window's reveal, never a closed patch in the middle; its brick showing, the plaster's edge ragged)
					const double Edge = std::min({ S, L.Len - S, Z + 0.4, std::fabs(TopAt(L, S) - Z) });
					const double Bare = Smooth(0.15, -0.25, Noise(S / 1.6, Z / 1.1, L.Key ^ 0xFA3) + (P.bFlat ? 0.85 : 0.55) - 0.42 * Smooth(0.0, 2.6, Edge));
					C = Mixed(C, Varied(P.Core, 0.95 + 0.06 * N2, 0.0), 0.75 * Bare);
				}
				// (round a shell's hole: the plaster or the face blown off to the brick in a ragged ring, scorched at its lip)
				for (const Hole& H : L.Holes)
				{
					const double D = std::hypot((S - H.S) / H.RS, (Z - H.Z) / H.RZ) + 0.3 * Noise(S / 0.45, Z / 0.45, L.Key ^ 0x401F);
					if (D > 2.4) continue;
					C = Mixed(C, Varied(P.Core, 0.92, 0.0), 0.85 * Smooth(2.3, 1.3, D));
					C = Mixed(C, P.Soot, 0.5 * Smooth(1.7, 1.0, D));
				}
				// (soot over each burnt room's windows: a dark plume from its head up a storey and more, widest at its root)
				if (!L.Burnt.empty() && L.Bays > 0)
				{
					double Sooted = 0.0;
					const double Bay = L.Len / L.Bays, Win = WinOf(Bay);
					for (int K = 0; K < L.Storeys && K < static_cast<int>(L.Burnt.size()); ++K)
					{
						if (!L.Burnt[static_cast<size_t>(K)]) continue;
						const double Head = FloorZ(K) + StoreyHigh(K) - 0.55;
						const double Up = Z - (Head - 0.35);
						if (Up < 0.0 || Up > 4.2) continue;
						const double Spread = 0.55 * Win + 0.32 * Up;
						const double Along = std::fmod(S, Bay) - 0.5 * Bay;
						const double Across = Clamp01(1.0 - std::fabs(Along) / Spread);
						Sooted = std::max(Sooted, Across * std::exp(-Up / 1.7));
					}
					C = Mixed(C, P.Soot, 0.88 * Sooted);
				}
				return C;
			}

			/** A place on a wall's face as it is laid (the trial "citywalls"): its plaster's colour and its bricks', and how far
			 * the plaster is off there (0 on, 1 off: from a half up the bricks show). */
			struct Skin
			{
				Tone Plaster, Brick;
				double Off = 0.0;
			};

			/** FaceAt's wall, its plaster and its bricks apart, so that where one ends and the other begins is an edge and not
			 * a blur. bFine: with the rain's streaks and the plaster's ragged rim, too small for the middle level's cells. */
			Skin SkinAt(const WallLay& L, double S, double Z, bool bFine) const
			{
				const Tone& Base = P.Face[L.Face % 3];
				const double N1 = Noise(S / 2.7 + 0.37 * static_cast<double>(L.Key % 13), Z / 2.3, L.Key ^ 0xFA1);
				const double N2 = bFine ? Noise(S / 0.9, Z / 6.0, L.Key ^ 0xFA2) : 0.0;
				const double Smoke = Smooth(-0.2, 0.7, Noise(S / 5.5, Z / 4.0, L.Key ^ 0xFA4));
				const double UnderTop = L.Top.empty() ? 0.0 : Smooth(1.6, 0.0, TopAt(L, S) - Z);
				// (in a hot dry country no coal smoke and no winter's damp up a wall, and more of its plaster on it)
				const double Dark = (0.22 * Smoke + 0.4 * UnderTop * (L.Burnt.empty() ? 0.5 : 1.0)) * (P.bFlat ? 0.55 : 1.0);
				const double Grime = (0.55 * Smooth(1.1, 0.1, Z) + 0.18 * Smooth(4.5, 0.5, Z)) * (P.bFlat ? 0.6 : 1.0);
				Skin K;
				K.Plaster = Varied(Base, 1.0 + 0.07 * N1 + 0.04 * N2, 0.02 * N1);
				K.Plaster = Mixed(Mixed(K.Plaster, Varied(Base, 0.68, 0.03), Grime), Varied(P.Soot, 1.25, 0.0), Dark);
				if (P.bPlaster)
				{
					K.Brick = Mixed(Mixed(Varied(P.Core, 0.98 + 0.05 * N2, 0.0), Varied(P.Core, 0.68, 0.0), Grime), Varied(P.Soot, 1.25, 0.0), 0.8 * Dark);
					// (come away from the wall's edges inward: its foot, its broken top, its corners; seldom out in its middle)
					const double Edge = std::min({ S, L.Len - S, Z + 0.4, std::fabs(TopAt(L, S) - Z) });
					const double Rim = bFine ? 0.22 * Noise(S / 0.5, Z / 0.42, L.Key ^ 0xFA5) : 0.0;
					K.Off = Smooth(0.2, -0.2, Noise(S / 1.9, Z / 1.4, L.Key ^ 0xFA3) + Rim + (P.bFlat ? 0.34 : 0.08) + 0.38 * Smooth(0.0, 2.4, Edge));
				}
				else
				{
					K.Brick = K.Plaster;
					K.Off = 1.0;
				}
				double Black = 0.0;
				for (const Hole& H : L.Holes)
				{
					const double D = std::hypot((S - H.S) / H.RS, (Z - H.Z) / H.RZ) + 0.3 * Noise(S / 0.45, Z / 0.45, L.Key ^ 0x401F);
					if (D > 2.4) continue;
					K.Off = std::max(K.Off, Smooth(2.3, 1.3, D));
					Black = std::max(Black, 0.5 * Smooth(1.7, 1.0, D));
				}
				if (!L.Burnt.empty() && L.Bays > 0) Black = std::max(Black, 0.88 * PlumeAt(L, S, Z));
				K.Plaster = Mixed(K.Plaster, P.Soot, Black);
				K.Brick = Mixed(K.Brick, P.Soot, Black);
				return K;
			}

			/** The soot up a wall from its burnt rooms' windows, 0 to 1 (FaceAt's plumes). */
			double PlumeAt(const WallLay& L, double S, double Z) const
			{
				double Sooted = 0.0;
				const double Bay = L.Len / L.Bays, Win = WinOf(Bay);
				for (int K = 0; K < L.Storeys && K < static_cast<int>(L.Burnt.size()); ++K)
				{
					if (!L.Burnt[static_cast<size_t>(K)]) continue;
					const double Up = Z - (FloorZ(K) + StoreyHigh(K) - 0.55 - 0.35);
					if (Up < 0.0 || Up > 4.2) continue;
					const double Across = Clamp01(1.0 - std::fabs(std::fmod(S, Bay) - 0.5 * Bay) / (0.55 * Win + 0.32 * Up));
					Sooted = std::max(Sooted, Across * std::exp(-Up / 1.7));
				}
				return Sooted;
			}

			static double WinOf(double Bay) { return std::clamp(0.44 * Bay, 1.0, 1.65); }
			static double FloorZ(int Storey) { return Storey == 0 ? 0.0 : GroundH + (Storey - 1) * StoreyH; }
			static double StoreyHigh(int Storey) { return Storey == 0 ? GroundH : StoreyH; }

			/** Build a wall. */
			void Build(const WallLay& L)
			{
				Lay = &L;
				if (L.Lod >= 2 && P.bWindowsFar)
				{
					BuildFar(L);
					return;
				}
				const double Eaves = EavesOf(L.Storeys);
				const double Crown = L.Top.empty() ? Eaves + 0.7 : 0.0;
				(void)Crown;
				// The pieces: piers between the windows, the spandrels under and over each window, the plinth and the band
				// over the top storey; each cut to the wall's top and to its holes.
				if (L.Bays <= 0)
				{
					// a blank wall: courses a storey high, cut every 2.5 m
					const int Cols = std::max(1, static_cast<int>(std::ceil(L.Len / 2.6)));
					double Up = 0.0;
					double Hi = 0.0;
					for (size_t K = 0; K < L.Top.size(); ++K) Hi = std::max(Hi, L.Top[K].second);
					if (L.Top.empty()) Hi = Eaves + 0.7;
					Piece(0.0, L.Len, L.Foot, 0.0, false);
					for (int Row = 0; Up < Hi - 0.01; ++Row)
					{
						const double Next = std::min(Hi, Up + (Row == 0 ? GroundH : StoreyH));
						for (int C = 0; C < Cols; ++C) Piece(L.Len * C / Cols, L.Len * (C + 1) / Cols, Up, Next, false);
						Up = Next;
					}
					return;
				}
				const double Bay = L.Len / L.Bays, Win = WinOf(Bay);
				// the plinth, below the floor
				for (int B = 0; B < L.Bays; ++B) Piece(B * Bay, (B + 1) * Bay, L.Foot, 0.0, false);
				for (int K = 0; K < L.Storeys; ++K)
				{
					const double Z0 = FloorZ(K), H = StoreyHigh(K);
					for (int B = 0; B < L.Bays; ++B)
					{
						const double Mid = (B + 0.5) * Bay;
						// (a ground floor's shop front on a main street: wide and from near the pavement; a door in one bay
						// of the others')
						const bool bShop = K == 0 && L.bShops;
						const bool bDoor = K == 0 && !L.bShops && B == static_cast<int>(L.Key % static_cast<uint64_t>(L.Bays));
						const double WW = bShop ? 0.72 * Bay : bDoor ? std::min(1.3, Win) : Win;
						const double Sill = bShop ? 0.4 : bDoor ? 0.05 : K == 0 ? 0.95 : 0.88;
						const double Head = H - (bShop ? 0.6 : 0.55);
						const double W0 = Mid - 0.5 * WW, W1 = Mid + 0.5 * WW;
						// the pier to the left of the window (from the bay's edge; the first bay's from the corner)
						Piece(B * Bay, W0, Z0, Z0 + H, true);
						Piece(W1, (B + 1) * Bay, Z0, Z0 + H, true);
						Piece(W0, W1, Z0, Z0 + Sill, true);
						Piece(W0, W1, Z0 + Head, Z0 + H, true, true);
						if (L.bShut && L.Lod <= 1) Infill(W0, W1, Z0 + Sill, Z0 + Head, K, B, bShop, bDoor);
						// (its sill: a stone ledge under the window, proud of the face)
						if (L.Lod == 0 && !bShop && !bDoor) Ledge(W0 - 0.1, W1 + 0.1, Z0 + Sill - 0.08, Z0 + Sill, 0.08);
					}
				}
				// the band over the top storey: a parapet or the wall under the eaves, its cornice
				for (int B = 0; B < L.Bays; ++B) Piece(B * Bay, (B + 1) * Bay, Eaves, Eaves + 0.7, false);
				if (L.bCornice && L.Lod <= 1) Ledge(0.0, L.Len, Eaves + 0.05, Eaves + 0.3, 0.22);
				// a string course at the first floor
				if (L.Lod == 0 && L.Storeys >= 2) Ledge(0.0, L.Len, GroundH - 0.12, GroundH + 0.06, 0.07);
			}

			/**
			 * A wall far off (the trial "cityfar"; the hill's view of 25 December: past 300 m a town was blank grey boxes): the
			 * same wall, its same broken top, its windows in their places and as dark or as shuttered, the soot over the burnt
			 * ones, a shell's hole, painted on one flat face of a few pieces. From 300 m a window is some 5 pixels.
			 */
			void BuildFar(const WallLay& L)
			{
				const V3d Up{ 0, 0, 1 };
				const bool bBroken = L.Rag > 0.0;
				// (a wall with windows is laid to its storeys' height and the band over them, wherever its line runs: a church's
				// upper wall stands on its lower one)
				const double Most = L.Bays > 0 ? EavesOf(L.Storeys) + 0.7 : 1e9;
				auto TopOf = [&](double S) { return std::min(Most, TopAt(L, S)); };
				auto At = [&](double S, double Z, double Proud) { return L.A + L.T * S + Up * Z + L.Out * Proud; };
				// (four corners, counter-clockwise or not: turned to face N)
				auto Four = [&](const V3d (&Q)[4], const V3d& N, const Tone (&C)[4]) {
					uint32_t Id[4];
					for (int K = 0; K < 4; ++K) Id[K] = W.Vert(Q[K].X, Q[K].Y, Q[K].Z, N.X, N.Y, N.Z, C[K]);
					const bool bTurn = Dot3(Cross3(Q[1] - Q[0], Q[2] - Q[0]) + Cross3(Q[2] - Q[0], Q[3] - Q[0]), N) < 0.0;
					W.Tri(Id[0], Id[bTurn ? 2 : 1], Id[bTurn ? 1 : 2]);
					W.Tri(Id[0], Id[bTurn ? 3 : 2], Id[bTurn ? 2 : 3]);
				};
				// (where the plaster is off, its bricks are laid on it as patches of their own, below)
				const bool bPatched = P.bCoursed && P.bPlaster && !P.bPlainest;
				// The face's colour round a place, as the finer levels' many points wear it on the whole.
				auto Wide = [&](double S, double Z, double RS, double RZ) {
					double R = 0.0, G = 0.0, B = 0.0;
					int N = 0;
					for (int I = -2; I <= 2; ++I)
						for (int J = -2; J <= 2; ++J)
						{
							const double Sa = std::clamp(S + 0.4 * RS * I, 0.1, L.Len - 0.1), Za = std::clamp(Z + 0.4 * RZ * J, 0.1, std::max(0.2, TopOf(Sa) - 0.1));
							Tone C;
							if (P.bCoursed)
							{
								const Skin K = SkinAt(L, Sa, Za, false);
								C = bPatched ? K.Plaster : Mixed(K.Plaster, K.Brick, Smooth(0.35, 0.65, K.Off));
							}
							else C = FaceAt(L, Sa, Za);
							R += C.R;
							G += C.G;
							B += C.B;
							++N;
						}
					return Tone{ R / N, G / N, B / N };
				};
				// Its line along the top: at the corners it was given, or a step every few metres where it is broken.
				std::vector<double> Ss;
				if (bBroken)
				{
					const int N = std::max(2, static_cast<int>(std::lround(L.Len / (P.bPlainest ? 5.0 : 3.4))));
					for (int K = 0; K <= N; ++K) Ss.push_back(L.Len * K / N);
				}
				else
				{
					const int N = P.bPlainest ? 1 : std::max(1, static_cast<int>(std::lround(L.Len / 6.5)));
					for (int K = 0; K <= N; ++K) Ss.push_back(L.Len * K / N);
					for (const std::pair<double, double>& T : L.Top)
						if (std::none_of(Ss.begin(), Ss.end(), [&](double S) { return std::fabs(S - T.first) < 0.3; })) Ss.push_back(T.first);
					std::sort(Ss.begin(), Ss.end());
				}
				const Tone Broken = Mixed(P.Core, P.Dust, 0.35);
				auto Inside = [&](double S) {
					const bool bBurnt = std::any_of(L.Burnt.begin(), L.Burnt.end(), [](uint8_t B) { return B != 0; });
					return Mixed(Varied(P.Inner, 0.7 + 0.12 * Noise(S / 3.0, 0.5, L.Key ^ 0x1A), 0.0), P.Soot, !bBurnt ? 0.15 : P.bRoofs ? 0.4 : 0.6);
				};
				for (size_t K = 0; K + 1 < Ss.size(); ++K)
				{
					const double S0 = Ss[K], S1 = Ss[K + 1], T0 = TopOf(S0), T1 = TopOf(S1), Rs = 0.5 * (S1 - S0);
					const double M0 = L.Foot + 0.42 * (T0 - L.Foot), M1 = L.Foot + 0.42 * (T1 - L.Foot);
					const Tone F0 = Wide(S0, 0.4, Rs, 0.6), F1 = Wide(S1, 0.4, Rs, 0.6), C0 = Wide(S0, M0, Rs, 0.25 * T0), C1 = Wide(S1, M1, Rs, 0.25 * T1);
					const Tone H0 = Wide(S0, T0, Rs, 0.2 * T0), H1 = Wide(S1, T1, Rs, 0.2 * T1);
					if (!bBroken && !P.bPlainest)
					{
						Four({ At(S0, L.Foot, 0.0), At(S1, L.Foot, 0.0), At(S1, M1, 0.0), At(S0, M0, 0.0) }, L.Out, { F0, F1, C1, C0 });
						Four({ At(S0, M0, 0.0), At(S1, M1, 0.0), At(S1, T1, 0.0), At(S0, T0, 0.0) }, L.Out, { C0, C1, H1, H0 });
						continue;
					}
					const Tone L0 = Mixed(F0, C0, 0.6), L1 = Mixed(F1, C1, 0.6), U0 = Mixed(C0, H0, 0.6), U1 = Mixed(C1, H1, 0.6);
					Four({ At(S0, L.Foot, 0.0), At(S1, L.Foot, 0.0), At(S1, T1, 0.0), At(S0, T0, 0.0) }, L.Out, { L0, L1, U1, U0 });
					if (!bBroken) continue;
					// (no roof on it: its broken top and its inner face)
					const double Foot = std::max(0.0, L.Foot);
					const Tone I0 = Inside(S0), I1 = Inside(S1);
					Four({ At(S0, T0, 0.0), At(S1, T1, 0.0), At(S1, T1, -L.Thick), At(S0, T0, -L.Thick) }, Up, { Broken, Broken, Broken, Broken });
					Four({ At(S0, Foot, -L.Thick), At(S1, Foot, -L.Thick), At(S1, T1, -L.Thick), At(S0, T0, -L.Thick) }, L.Out * -1.0, { I0, I1, I1, I0 });
				}
				if (bPatched) BarePatches(L, Four, At, TopOf);
				if (L.Bays > 0 && P.bPlainest)
				{
					// (from BlocksFrom a window is some two pixels: a bay's stand as one stripe, as dark as they and the wall
					// between them are together)
					const double Bay = L.Len / L.Bays, Win = WinOf(Bay);
					for (int B = 0; B < L.Bays; ++B)
					{
						const double Mid = (B + 0.5) * Bay, S0 = Mid - 0.5 * Win, S1 = Mid + 0.5 * Win, Lo = 0.95;
						const double Hi = std::min(EavesOf(L.Storeys) - 0.55, std::min(TopOf(S0), TopOf(S1)) - 0.1);
						if (Hi - Lo < 0.8) continue;
						const double At0 = 0.5 * (Lo + Hi);
						const int K = std::clamp(static_cast<int>((At0 - GroundH) / StoreyH + 1.0), 0, L.Storeys - 1);
						const bool bBurnt = K < static_cast<int>(L.Burnt.size()) && L.Burnt[static_cast<size_t>(K)];
						const Tone Dark = L.bShut ? ShutTone(K, B, false, false) : bBurnt ? P.Soot : Mixed(Varied(P.Inner, 0.42, 0.0), P.Soot, 0.35);
						const Tone Whole = Mixed(Wide(Mid, At0, 0.5 * Bay, 0.4 * (Hi - Lo)), Dark, bBurnt ? 0.74 : 0.56);
						Four({ At(S0, Lo, 0.05), At(S1, Lo, 0.05), At(S1, Hi, 0.05), At(S0, Hi, 0.05) }, L.Out, { Whole, Whole, Whole, Whole });
					}
				}
				else if (L.Bays > 0)
				{
					const double Bay = L.Len / L.Bays, Win = WinOf(Bay);
					for (int K = 0; K < L.Storeys; ++K)
						for (int B = 0; B < L.Bays; ++B)
						{
							const double Mid = (B + 0.5) * Bay, Z0 = FloorZ(K), H = StoreyHigh(K);
							const bool bShop = K == 0 && L.bShops;
							const bool bDoor = K == 0 && !L.bShops && B == static_cast<int>(L.Key % static_cast<uint64_t>(L.Bays));
							const double WW = bShop ? 0.72 * Bay : bDoor ? std::min(1.3, Win) : Win;
							const double Lo = Z0 + (bShop ? 0.4 : bDoor ? 0.05 : K == 0 ? 0.95 : 0.88);
							const double S0 = Mid - 0.5 * WW, S1 = Mid + 0.5 * WW;
							// (a window at the wall's broken top stands open upward)
							const double Hi = std::min(Z0 + H - (bShop ? 0.6 : 0.55), std::min(TopOf(S0), TopOf(S1)) - 0.1);
							if (Hi - Lo < 0.4 || InHole(Mid, 0.5 * (Lo + Hi))) continue;
							const bool bBurnt = K < static_cast<int>(L.Burnt.size()) && L.Burnt[static_cast<size_t>(K)];
							const double Own = 0.9 + 0.2 * Unit(Hash(L.Key ^ 0x5402, static_cast<uint64_t>(K * 16 + B)));
							const Tone Dark = L.bShut ? ShutTone(K, B, bShop, bDoor) : bBurnt ? Varied(P.Soot, 0.85 * Own, 0.0) : Mixed(Varied(P.Inner, 0.42 * Own, 0.0), P.Soot, 0.35);
							// (the lintel's shade in its head)
							const Tone Shade = Varied(Dark, L.bShut ? 0.82 : 0.75, 0.0);
							Four({ At(S0, Lo, 0.05), At(S1, Lo, 0.05), At(S1, Hi, 0.05), At(S0, Hi, 0.05) }, L.Out, { Dark, Dark, Shade, Shade });
							if (!bBurnt || L.bShut) continue;
							// (its soot, up to the next window's sill)
							const double Top = std::min(Hi + 1.45, std::min(TopOf(S0), TopOf(S1)) - 0.05);
							if (Top - Hi < 0.4) continue;
							const Tone Wall = Wide(Mid, Top, 0.4 * Bay, 0.4), Root = Mixed(Wall, P.Soot, 0.82), Thin = Mixed(Wall, P.Soot, 0.3);
							Four({ At(S0 + 0.05, Hi, 0.04), At(S1 - 0.05, Hi, 0.04), At(S1 + 0.25, Top, 0.04), At(S0 - 0.25, Top, 0.04) }, L.Out, { Root, Root, Thin, Thin });
						}
				}
				// The holes shot through it: a ragged dark mouth, the plaster off round it.
				for (const Hole& H : L.Holes)
				{
					const int Round = P.bPlainest ? 5 : 7;
					const Tone Mouth = Varied(P.Soot, 0.9, 0.0), Ring = Mixed(Varied(P.Core, 0.92, 0.0), P.Soot, 0.2);
					auto Rim = [&](int K, double Wider, double Proud) {
						const double A = 2.0 * Pi * K / Round, Rag = Wider * (0.82 + 0.3 * Unit(Hash(L.Key ^ 0x401E, static_cast<uint64_t>(K % Round))));
						const double S = std::clamp(H.S + H.RS * Rag * std::cos(A), 0.0, L.Len);
						return At(S, std::clamp(H.Z + H.RZ * Rag * std::sin(A), 0.0, std::max(0.1, TopOf(S) - 0.05)), Proud);
					};
					const V3d Middle = At(H.S, std::min(H.Z, TopOf(H.S) - 0.1), 0.0);
					for (int K = 0; K < Round; ++K)
					{
						const V3d A = Rim(K, 1.0, 0.08), B = Rim(K + 1, 1.0, 0.08), C = Middle + L.Out * 0.08;
						const uint32_t I = W.Vert(A.X, A.Y, A.Z, L.Out.X, L.Out.Y, L.Out.Z, Mouth), J = W.Vert(B.X, B.Y, B.Z, L.Out.X, L.Out.Y, L.Out.Z, Mouth);
						const uint32_t Q = W.Vert(C.X, C.Y, C.Z, L.Out.X, L.Out.Y, L.Out.Z, Mouth);
						const bool bTurn = Dot3(Cross3(B - A, C - A), L.Out) < 0.0;
						W.Tri(I, bTurn ? Q : J, bTurn ? J : Q);
						if (P.bPlaster && !bPatched && !P.bPlainest) Four({ A + L.Out * -0.01, B + L.Out * -0.01, Rim(K + 1, 1.55, 0.06), Rim(K, 1.55, 0.06) }, L.Out, { Ring, Ring, Ring, Ring });
					}
				}
			}

		private:
			Writer& W;
			const Paints& P;
			const WallLay* Lay = nullptr;

			/** The bare bricks of a far wall whose plaster has come off (SkinAt): where they show on each of its level lines, a
			 * line every 1.6 m, joined from one line to the next, so that a patch is a few pieces with slanting sides. */
			template <class FourFn, class AtFn, class TopFn>
			void BarePatches(const WallLay& L, FourFn&& Four, AtFn&& At, TopFn&& TopOf)
			{
				constexpr double Row = 1.6, Step = 0.45, Proud = 0.025;
				double Highest = 0.0;
				for (double S = 0.0; S <= L.Len; S += Step) Highest = std::max(Highest, TopOf(S));
				struct Run
				{
					double S0, S1;
				};
				auto BareAt = [&](double Z) {
					std::vector<Run> Out;
					bool bIn = false;
					for (double S = 0.0; S < L.Len + Step; S += Step)
					{
						const double Sa = std::min(S, L.Len);
						const bool bBare = Z < TopOf(Sa) + 0.8 && SkinAt(L, Sa, std::min(Z, TopOf(Sa)), false).Off > 0.5;
						if (bBare && !bIn) Out.push_back({ Sa, Sa });
						if (bBare) Out.back().S1 = Sa;
						bIn = bBare;
					}
					std::erase_if(Out, [](const Run& R) { return R.S1 - R.S0 < 0.5; });
					return Out;
				};
				auto Put = [&](double A0, double A1, double Za, double B0, double B1, double Zb) {
					const double Mid = 0.25 * (A0 + A1 + B0 + B1), Z = 0.5 * (Za + Zb);
					const Tone C = Varied(SkinAt(L, Mid, std::min(Z, TopOf(Mid)), false).Brick, 0.94 + 0.12 * Unit(Hash(L.Key ^ 0xBA2E, static_cast<uint64_t>(std::llround(Mid * 7.0 + Z * 131.0)))), 0.0);
					// (never over the wall's broken top)
					auto Under = [&](double S, double Zu) { return At(S, std::min(Zu, TopOf(S)), Proud); };
					Four({ Under(A0, Za), Under(A1, Za), Under(B1, Zb), Under(B0, Zb) }, L.Out, { C, C, C, C });
				};
				std::vector<Run> Low = BareAt(0.0);
				for (double Z = 0.0; Z < Highest; Z += Row)
				{
					const std::vector<Run> Up = BareAt(Z + Row);
					std::vector<uint8_t> Met(Up.size(), 0);
					for (const Run& A : Low)
					{
						bool bMet = false;
						for (size_t K = 0; K < Up.size(); ++K)
							if (Up[K].S0 < A.S1 && Up[K].S1 > A.S0)
							{
								Put(A.S0, A.S1, Z, Up[K].S0, Up[K].S1, Z + Row);
								Met[K] = 1;
								bMet = true;
							}
						// (a patch's head and its foot run out between the lines)
						const double M = 0.5 * (A.S0 + A.S1), W0 = 0.2 * (A.S1 - A.S0);
						if (!bMet) Put(A.S0, A.S1, Z, M - W0, M + W0, Z + 0.55 * Row);
					}
					for (size_t K = 0; K < Up.size(); ++K)
						if (!Met[K])
						{
							const double M = 0.5 * (Up[K].S0 + Up[K].S1), W0 = 0.2 * (Up[K].S1 - Up[K].S0);
							Put(M - W0, M + W0, Z + 0.45 * Row, Up[K].S0, Up[K].S1, Z + Row);
						}
					Low = Up;
				}
			}

			/** What fills an untouched building's window (Infill), as one colour. */
			Tone ShutTone(int Storey, int Bay, bool bShop, bool bDoor) const
			{
				const WallLay& L = *Lay;
				const double U = Unit(Hash(L.Key ^ 0x5401, static_cast<uint64_t>(Storey * 16 + Bay)));
				const Tone Shutter = ShutterOf(L);
				if (bDoor) return Mixed(Shutter, Rgb(70, 54, 42), 0.6);
				if (bShop) return Rgb(98, 96, 92);
				return U < 0.42 ? Shutter : U < 0.8 ? Rgb(66, 72, 79) : U < 0.9 ? Rgb(92, 81, 66) : Rgb(28, 26, 25);
			}
			static Tone ShutterOf(const WallLay& L)
			{
				const double Paint = Unit(Hash(L.Key, 0x5402));
				return Paint < 0.3 ? Rgb(84, 98, 80) : Paint < 0.55 ? Rgb(94, 104, 110) : Paint < 0.8 ? Rgb(100, 80, 62) : Rgb(132, 114, 80);
			}

			bool InHole(double S, double Z) const
			{
				for (const Hole& H : Lay->Holes)
				{
					// (each hole's edge ragged: its reach wanders brick by brick round it)
					const double A = std::atan2((Z - H.Z) / H.RZ, (S - H.S) / H.RS);
					const double Rag = 0.78 + 0.4 * Unit(Hash(Lay->Key ^ 0x401E, static_cast<uint64_t>(std::lround((A + Pi) * 6.0))));
					const double D = ((S - H.S) / H.RS) * ((S - H.S) / H.RS) + ((Z - H.Z) / H.RZ) * ((Z - H.Z) / H.RZ);
					if (D < Rag * Rag) return true;
				}
				return false;
			}
			bool CrossesHole(double S0, double S1, double Z0, double Z1) const
			{
				for (const Hole& H : Lay->Holes)
					if (S1 > H.S - 1.25 * H.RS && S0 < H.S + 1.25 * H.RS && Z1 > H.Z - 1.25 * H.RZ && Z0 < H.Z + 1.25 * H.RZ) return true;
				return false;
			}

			/** One box of wall from S0 to S1 along, Z0 to Z1 up; Cut its sides raw (broken), not a reveal. */
			void Emit(double S0, double S1, double Z0, double Z1, bool bCut, bool bUnder)
			{
				if (S1 - S0 < 0.02 || Z1 - Z0 < 0.02) return;
				const WallLay& L = *Lay;
				const V3d Up{ 0, 0, 1 };
				const V3d V = Cross3(Up, L.T); // (left of the run: into or out of the wall)
				const double Sign = Dot3(V, L.Out) >= 0.0 ? 1.0 : -1.0;
				const double V0 = Sign > 0.0 ? -L.Thick : 0.0, V1 = Sign > 0.0 ? 0.0 : L.Thick;
				const Tone Raw = P.Core;
				const bool bLaid = P.bCoursed && L.Lod <= 1;
				if (bLaid) LayFace(S0, S1, Z0, Z1);
				Block(W, L.A, L.T, V, Up, S0, S1, V0, V1, Z0, Z1, bUnder, [&](const V3d& Q, const V3d& N) {
					const double S = Dot3(Q - L.A, L.T);
					const double Facing = Dot3(N, L.Out);
					if (Facing > 0.5) return FaceAt(L, S, Q.Z);
					if (Facing < -0.5)
					{
						// (inside: the rooms' plaster, dark, its patches fallen to the brick, the papered walls' lines where
						// the floors were, and black where they burnt)
						const int Storey = Q.Z < GroundH ? 0 : 1 + static_cast<int>((Q.Z - GroundH) / StoreyH);
						const bool bBurnt = Storey >= 0 && Storey < static_cast<int>(L.Burnt.size()) && L.Burnt[static_cast<size_t>(Storey)];
						Tone In = Varied(P.Inner, 0.74 + 0.16 * Noise(S / 1.7, Q.Z / 1.7, L.Key ^ 0x1A), 0.015 * Noise(S / 3.1, Q.Z / 2.2, L.Key ^ 0x1E));
						// (the plaster off in patches: the brick or stone behind it)
						const double Off = Smooth(0.1, 0.55, Noise(S / 2.3, Q.Z / 1.9, L.Key ^ 0x1C));
						In = Mixed(In, Varied(P.Core, 0.82, 0.0), 0.7 * Off);
						// (a line of dirt where each floor was, and the dark of the skirting under it)
						const double Floor = Q.Z - FloorZ(std::max(0, Storey));
						In = Mixed(In, Varied(P.Char, 1.3, 0.0), 0.35 * Smooth(0.45, 0.0, std::fabs(Floor)) + 0.25 * Smooth(1.4, 0.2, Q.Z));
						return bBurnt ? Mixed(In, P.Soot, (P.bRoofs ? 0.4 : 0.6) + 0.25 * Noise(S / 1.1, Q.Z / 0.9, L.Key ^ 0x1B)) : In;
					}
					if (N.Z > 0.5) return bCut ? Varied(Raw, 1.06, 0.0) : Mixed(FaceAt(L, S, Q.Z), P.Dust, 0.35);
					if (N.Z < -0.5) return Varied(P.Trim, 0.6, 0.0);
					return bCut ? Varied(Raw, 0.92, 0.0) : Varied(FaceAt(L, S, Q.Z), 0.86, 0.0);
				}, bLaid ? (Sign > 0.0 ? 4 : 2) : -1);
			}

			/**
			 * A box's outer face laid as a wall is (the trial "citywalls"; Brian's Mac pictures of 22 December, Tula: a
			 * storey's face coloured at its four corners only, so whatever lay between them was drawn out from its head to its
			 * foot in streaks). Its plaster in cells of half a metre, their points shared, so it varies as smoothly as it did;
			 * where the plaster is off, bricks: near, two courses at a time in broken bond, each its own shade, those just under
			 * the plaster's broken rim in its shadow; a bare brick wall the same, coarser. The middle level cells of a metre and
			 * more. All on one lattice up and along the wall, so no piece's courses stop at its neighbour's.
			 */
			void LayFace(double S0, double S1, double Z0, double Z1)
			{
				const WallLay& L = *Lay;
				const bool bNear = L.Lod == 0;
				const double Wide = bNear ? (P.bPlaster ? 0.5 : 0.8) : 1.5, High = bNear ? (P.bPlaster ? 0.45 : 0.6) : 1.25;
				const V3d Up{ 0, 0, 1 };
				const V3d N = L.Out;
				const bool bFlip = Dot3(Cross3(L.T, Up), L.Out) < 0.0; // (along, then up, turns clockwise seen from outside)
				auto Lines = [](double A, double B, double Step) {
					std::vector<double> Out{ A };
					for (double K = std::floor(A / Step) + 1.0; K * Step < B - 0.12 * Step; K += 1.0)
						if (K * Step > A + 0.12 * Step) Out.push_back(K * Step);
					Out.push_back(B);
					return Out;
				};
				auto Put = [&](double S, double Z, const Tone& C) {
					const V3d Q = L.A + L.T * S + Up * Z;
					return W.Vert(Q.X, Q.Y, Q.Z, N.X, N.Y, N.Z, C);
				};
				auto Four = [&](uint32_t A, uint32_t B, uint32_t C, uint32_t D) {
					if (bFlip)
					{
						W.Tri(A, C, B);
						W.Tri(A, D, C);
					}
					else
					{
						W.Tri(A, B, C);
						W.Tri(A, C, D);
					}
				};
				const std::vector<double> Ss = Lines(S0, S1, Wide), Zs = Lines(Z0, Z1, High);
				const size_t NS = Ss.size(), NZ = Zs.size();
				std::vector<Skin> At(NS * NZ);
				for (size_t R = 0; R < NZ; ++R)
					for (size_t C = 0; C < NS; ++C) At[R * NS + C] = SkinAt(L, Ss[C], Zs[R], bNear);
				std::vector<int64_t> Id(NS * NZ, -1);
				auto Shared = [&](size_t R, size_t C) {
					int64_t& I = Id[R * NS + C];
					const Skin& K = At[R * NS + C];
					// (the middle level's cells: the bricks mixed in by how much of the plaster is off)
					if (I < 0) I = static_cast<int64_t>(Put(Ss[C], Zs[R], bNear ? K.Plaster : Mixed(K.Plaster, K.Brick, K.Off)));
					return static_cast<uint32_t>(I);
				};
				auto Bricks = [&](size_t R, size_t C) {
					// (a bare brick wall's own bricks are M_LandWall's to draw)
					if (!bNear || (P.bWorked && !P.bPlaster)) return false;
					double Most = SkinAt(L, 0.5 * (Ss[C] + Ss[C + 1]), 0.5 * (Zs[R] + Zs[R + 1]), true).Off;
					for (const size_t I : { R * NS + C, R * NS + C + 1, (R + 1) * NS + C, (R + 1) * NS + C + 1 }) Most = std::max(Most, At[I].Off);
					return Most >= 0.5;
				};
				for (size_t R = 0; R + 1 < NZ; ++R)
					for (size_t C = 0; C + 1 < NS;)
					{
						size_t E = C;
						while (E + 1 < NS && Bricks(R, E)) ++E;
						if (E > C)
						{
							Courses(Ss[C], Ss[E], Zs[R], Zs[R + 1], Wide, High, Put, Four);
							C = E;
							continue;
						}
						Four(Shared(R, C), Shared(R, C + 1), Shared(R + 1, C + 1), Shared(R + 1, C));
						++C;
					}
			}

			/** A run of LayFace's cells in their courses: three rows of brick in broken bond, each place plaster or brick by its
			 * middle. */
			template <class PutFn, class FourFn>
			void Courses(double S0, double S1, double Z0, double Z1, double Wide, double High, PutFn&& Put, FourFn&& Four)
			{
				const WallLay& L = *Lay;
				const double Row = High / 3.0, Brick = 0.5 * Wide;
				for (double K = std::floor(Z0 / Row + 0.02); K * Row < Z1 - 0.01; K += 1.0)
				{
					const double Za = std::max(Z0, K * Row), Zb = std::min(Z1, (K + 1.0) * Row);
					if (Zb - Za < 0.01) continue;
					const double Shift = std::fmod(std::fabs(K), 2.0) < 0.5 ? 0.0 : 0.5 * Brick; // (each row half a piece on from the one below)
					// (each place in the row: whether its plaster is off, and whether plaster hangs over it)
					struct Place
					{
						double Sa = 0.0, Sb = 0.0;
						Skin Is;
						bool bOff = false, bUnderLip = false;
						uint64_t H = 0;
					};
					std::vector<Place> Places;
					for (double J = std::floor((S0 - Shift) / Brick + 0.02); J * Brick + Shift < S1 - 0.01; J += 1.0)
					{
						Place A;
						A.Sa = std::max(S0, J * Brick + Shift);
						A.Sb = std::min(S1, (J + 1.0) * Brick + Shift);
						if (A.Sb - A.Sa < 0.01) continue;
						const double Sm = (J + 0.5) * Brick + Shift, Zm = (K + 0.5) * Row;
						A.Is = SkinAt(L, Sm, Zm, true);
						A.bOff = A.Is.Off >= 0.5;
						A.bUnderLip = A.bOff && P.bPlaster && SkinAt(L, Sm, Zm + Row, true).Off < 0.5;
						A.H = Hash(L.Key ^ 0xB21C5, static_cast<uint64_t>(static_cast<int64_t>(K) + 4096), static_cast<uint64_t>(static_cast<int64_t>(J) + 4096));
						Places.push_back(A);
					}
					for (size_t I = 0; I < Places.size();)
					{
						// (bricks of one shade run together, two or three now and then; the plaster between, up to a metre)
						const Place& A = Places[I];
						size_t E = I + 1;
						while (E < Places.size() && E - I < (A.bOff ? 3u : 4u) && Places[E].bOff == A.bOff && Places[E].bUnderLip == A.bUnderLip && (!A.bOff || Unit(Hash(A.H, E - I)) < 0.55)) ++E;
						const double Sa = A.Sa, Sb = Places[E - 1].Sb;
						I = E;
						if (!A.bOff)
						{
							Four(Put(Sa, Za, SkinAt(L, Sa, Za, true).Plaster), Put(Sb, Za, SkinAt(L, Sb, Za, true).Plaster), Put(Sb, Zb, SkinAt(L, Sb, Zb, true).Plaster), Put(Sa, Zb, SkinAt(L, Sa, Zb, true).Plaster));
							continue;
						}
						const double Own = P.bWorked ? 0.05 : P.bPlaster ? 0.12 : 0.07;
						const Tone C = Varied(A.Is.Brick, (1.0 + Own * (2.0 * Unit(A.H) - 1.0)) * (A.bUnderLip ? 0.72 : 1.0), 0.03 * (2.0 * Unit(Hash(A.H, 7)) - 1.0));
						Four(Put(Sa, Za, C), Put(Sb, Za, C), Put(Sb, Zb, C), Put(Sa, Zb, C));
					}
				}
			}

			/** The top a broken wall's column of bricks from A to B stands to, in the piece from Z0 up. */
			double BrokenTop(double A, double B, double Z0) const
			{
				const WallLay& L = *Lay;
				const uint64_t Brick = Hash(L.Key ^ 0xB41C, static_cast<uint64_t>(std::lround(A * 20.0)), static_cast<uint64_t>(std::lround(Z0 * 10.0)));
				// (the break wanders up and down over a metre or so, the same across the pieces it runs through, and each
				// brick a course or so off it: toothed like real brickwork torn down, not a comb of bars)
				const double Wander = Noise(0.5 * (A + B) / 1.3, 3.7, L.Key ^ 0xB41D) + 0.5 * Noise(0.5 * (A + B) / 0.45, 8.1, L.Key ^ 0xB41E);
				const double Jag = L.Rag * (0.5 * Wander + 1.0 * (Unit(Brick) - 0.5));
				// (courses: a broken top steps by whole courses, 0.075 m)
				return std::floor((TopAt(L, 0.5 * (A + B)) + Jag) / 0.075) * 0.075;
			}

			/** A piece of wall cut to the wall's top and its holes. Reveal: its sides frame a window. */
			void Piece(double S0, double S1, double Z0, double Z1, bool bReveal, bool bUnder = false)
			{
				const WallLay& L = *Lay;
				S0 = std::max(S0, L.Skip);
				S1 = std::min(S1, L.Len - L.Skip);
				if (S1 - S0 < 0.03) return;
				const double TopMin = std::min({ TopAt(L, S0), TopAt(L, 0.5 * (S0 + S1)), TopAt(L, S1) });
				const bool bHole = !L.Holes.empty() && CrossesHole(S0, S1, Z0, Z1);
				if (TopMin - L.Rag >= Z1 && !bHole)
				{
					Emit(S0, S1, Z0, Z1, !bReveal, bUnder);
					return;
				}
				if (TopMin + L.Rag <= Z0 - 0.02 && std::max(TopAt(L, S0), TopAt(L, S1)) + L.Rag <= Z0) return;
				// broken: brick by brick along the top (near, columns a brick's length, 0.24 m; the middle level's 1.1 m), and
				// through a hole in rows too
				const double Step = L.Lod == 0 ? 0.24 : L.Lod == 1 ? 1.1 : 2.4;
				const int Cols = std::max(1, static_cast<int>(std::ceil((S1 - S0) / Step)));
				// (laid in courses: whole up to its lowest brick's top, so only what stands above that is in columns)
				double Whole = Z0;
				if (P.bCoursed && L.Lod <= 1 && !bHole)
				{
					Whole = Z1;
					for (int C = 0; C < Cols; ++C) Whole = std::min(Whole, BrokenTop(S0 + (S1 - S0) * C / Cols, S0 + (S1 - S0) * (C + 1) / Cols, Z0));
					if (Whole > Z0 + 0.04) Emit(S0, S1, Z0, Whole, true, bUnder);
					else Whole = Z0;
				}
				for (int C = 0; C < Cols; ++C)
				{
					const double A = S0 + (S1 - S0) * C / Cols, B = S0 + (S1 - S0) * (C + 1) / Cols;
					const double Hi = std::min(Z1, BrokenTop(A, B, Z0));
					if (Hi <= Z0 + 0.04) continue;
					if (!bHole)
					{
						Emit(A, B, Whole, Hi, true, bUnder && Whole <= Z0);
						continue;
					}
					// through the hole: rows of some 0.45 m, kept where outside it, run together up the column
					// (a course at a time near, so the hole's edge is toothed brick by brick, not stepped in big squares)
					const double RowStep = L.Lod == 0 ? 0.075 : 0.5;
					const int Rows = std::max(1, static_cast<int>(std::ceil((Hi - Z0) / RowStep)));
					double RunFrom = -1.0;
					for (int R = 0; R <= Rows; ++R)
					{
						const double Za = Z0 + (Hi - Z0) * R / Rows;
						const bool bKeep = R < Rows && !InHole(0.5 * (A + B), Za + 0.5 * (Hi - Z0) / Rows);
						if (bKeep && RunFrom < 0.0) RunFrom = Za;
						if (!bKeep && RunFrom >= 0.0)
						{
							Emit(A, B, RunFrom, Za, true, true);
							RunFrom = -1.0;
						}
					}
				}
			}

			/** An untouched building's window or door filled, set back in its reveal: its shutters closed, its glass in its
			 * frame (the sky's light on its upper panes), boards nailed over it, or the glass gone (dark); a shop's iron
			 * shutter; a door. A building's shutters all one paint. */
			void Infill(double S0, double S1, double Z0, double Z1, int Storey, int Bay, bool bShop, bool bDoor)
			{
				const WallLay& L = *Lay;
				if (S1 - S0 < 0.1 || Z1 - Z0 < 0.1) return;
				const V3d Up{ 0, 0, 1 };
				const V3d V = Cross3(Up, L.T);
				const double Sign = Dot3(V, L.Out) >= 0.0 ? 1.0 : -1.0;
				// (into the wall from its face: Sign > 0, the wall runs from 0 to -Thick)
				auto Set = [&](double Back, double Thin, double& V0, double& V1) {
					V0 = Sign > 0.0 ? -(Back + Thin) : Back;
					V1 = Sign > 0.0 ? -Back : Back + Thin;
				};
				const double U = Unit(Hash(L.Key ^ 0x5401, static_cast<uint64_t>(Storey * 16 + Bay)));
				const Tone Shutter = ShutterOf(L);
				const Tone Frame = Mixed(P.Trim, Rgb(70, 66, 60), 0.25);
				const int Kind = bDoor ? 4 : bShop ? 5 : U < 0.42 ? 0 : U < 0.8 ? 1 : U < 0.9 ? 2 : 3;
				double V0 = 0.0, V1 = 0.0;
				auto Panel = [&](double A, double B, double Za, double Zb, double Back, double Thin, const Tone& C, double Sky) {
					Set(Back, Thin, V0, V1);
					Block(W, L.A, L.T, V, Up, A, B, V0, V1, Za, Zb, false, [&](const V3d& Q, const V3d& N) {
						const double Weather = 0.9 + 0.12 * Noise(Dot3(Q - L.A, L.T) / 0.7, Q.Z / 0.9, L.Key ^ 0x5403);
						const Tone T = Varied(C, std::fabs(Dot3(N, L.Out)) > 0.5 ? Weather : 0.8, 0.0);
						return Sky > 0.0 ? Mixed(T, Rgb(118, 126, 134), Sky * Clamp01((Q.Z - Za) / std::max(0.1, Zb - Za))) : T;
					});
				};
				if (Kind == 0)
				{
					// shutters closed: two leaves, a crack of dark between
					const double Mid = 0.5 * (S0 + S1);
					Panel(S0, Mid - 0.015, Z0, Z1, 0.1, 0.04, Shutter, 0.0);
					Panel(Mid + 0.015, S1, Z0, Z1, 0.1, 0.04, Shutter, 0.0);
					Panel(Mid - 0.015, Mid + 0.015, Z0, Z1, 0.2, 0.03, Rgb(30, 28, 26), 0.0);
				}
				else if (Kind == 1)
				{
					// glass in its frame: dark, the sky's grey in its upper panes; a mullion and a transom near
					Panel(S0, S1, Z0, Z1, 0.16, 0.04, Rgb(46, 52, 58), 0.45);
					if (L.Lod == 0)
					{
						const double Mid = 0.5 * (S0 + S1), Tr = Z0 + 0.66 * (Z1 - Z0);
						Panel(Mid - 0.04, Mid + 0.04, Z0, Z1, 0.1, 0.06, Frame, 0.0);
						Panel(S0, S1, Tr - 0.04, Tr + 0.04, 0.1, 0.06, Frame, 0.0);
						Panel(S0, S1, Z0, Z0 + 0.07, 0.1, 0.06, Frame, 0.0);
					}
				}
				else if (Kind == 2)
				{
					// boarded: dark behind, planks across
					Panel(S0, S1, Z0, Z1, 0.3, 0.04, Rgb(34, 31, 29), 0.0);
					const int Planks = std::max(2, static_cast<int>((Z1 - Z0) / 0.45));
					for (int K = 0; K < Planks; ++K)
					{
						const double Za = Z0 + (Z1 - Z0) * (K + 0.2) / Planks, Zb = Za + 0.6 * (Z1 - Z0) / Planks;
						Panel(S0 - 0.05, S1 + 0.05, Za, Zb, 0.02, 0.03, Rgb(122, 106, 84), 0.0);
					}
				}
				else if (Kind == 3)
				{
					// the glass blown in: the dark of the room behind
					Panel(S0, S1, Z0, Z1, 0.9, 0.05, Rgb(28, 26, 25), 0.0);
				}
				else if (Kind == 4)
				{
					// a door, shut
					Panel(S0, S1, Z0, Z1, 0.14, 0.06, Mixed(Shutter, Rgb(70, 54, 42), 0.6), 0.0);
				}
				else
				{
					// a shop's iron shutter rolled down
					Panel(S0, S1, Z0, Z1, 0.12, 0.04, Rgb(98, 96, 92), 0.0);
				}
			}

			/** A ledge proud of the face (a sill, a cornice, a string course), cut to the wall's top and its holes. */
			void Ledge(double S0, double S1, double Z0, double Z1, double Proud)
			{
				const WallLay& L = *Lay;
				S0 = std::max(S0, L.Skip);
				S1 = std::min(S1, L.Len - L.Skip);
				if (S1 - S0 < 0.03) return;
				const V3d Up{ 0, 0, 1 };
				const V3d V = Cross3(Up, L.T);
				const double Sign = Dot3(V, L.Out) >= 0.0 ? 1.0 : -1.0;
				const double V0 = Sign > 0.0 ? 0.0 : -Proud, V1 = Sign > 0.0 ? Proud : 0.0;
				const double Step = 1.2;
				const int Cols = std::max(1, static_cast<int>(std::ceil((S1 - S0) / Step)));
				double RunFrom = -1.0;
				for (int C = 0; C <= Cols; ++C)
				{
					const double A = S0 + (S1 - S0) * C / Cols;
					const double Mid = A + 0.5 * (S1 - S0) / Cols;
					const bool bKeep = C < Cols && TopAt(L, Mid) - 0.6 * L.Rag > Z1 && !InHole(Mid, 0.5 * (Z0 + Z1)) && Mid > 0.05 && Mid < L.Len - 0.05;
					if (bKeep && RunFrom < 0.0) RunFrom = A;
					if (!bKeep && RunFrom >= 0.0)
					{
						const Tone Lit = P.Trim, Dim = Varied(P.Trim, 0.66, 0.0);
						Block(W, L.A, L.T, V, Up, RunFrom, A, V0, V1, Z0, Z1, true, [&](const V3d& Q, const V3d& N) {
							const double Grime = 0.85 + 0.1 * Noise(Dot3(Q - L.A, L.T) / 2.0, 0.5, L.Key ^ 0x5D);
							return N.Z > 0.5 ? Mixed(Lit, P.Dust, 0.3) : N.Z < -0.5 ? Dim : Varied(Lit, Grime, 0.0);
						});
						RunFrom = -1.0;
					}
				}
			}
		};

		// ------------------------------------------------------------------ a building of a terrace or a block

		/**
		 * A terrace's or a block's building: Long along x (its street front on -y), Deep along y, its foot at the floor (0),
		 * so many storeys, in a state; Lod 0 near, 1 the middle, 2 plain. Each its own shape from Key.
		 */
		Tone RoofInk(const Paints& P, const V3d& Q, const V3d& N, uint64_t Key);
		void TornPatch(Writer& W, const V3d& At, const V3d& U, const V3d& V, const V3d& N, const Tone& C, uint64_t Key);
		void TornSlope(Writer& W, const Paints& P, uint64_t Key, const V3d& E0, const V3d& E1, const V3d& R0, const V3d& R1, const V3d& Nrm, double HoleX, double HoleR);

		/**
		 * A thing turned about an upright line at O, a dome, a minaret's shaft, a jar: through the places given (radius, height),
		 * from its foot up, Round sides. bSoft: its line lit as a curve, else each step an edge of its own. Keep says which of its
		 * pieces stand (the middle's turn and step); bInside: its inner face is seen too, through what is gone.
		 */
		template <class InkFn, class KeepFn>
		void Turned(Writer& W, const V3d& O, const std::vector<std::pair<double, double>>& At, int Round, bool bSoft, bool bInside, const Tone& Inside, InkFn&& Ink, KeepFn&& Keep)
		{
			const int Steps = static_cast<int>(At.size()) - 1;
			// (each step's own lean: out, and up)
			auto Lean = [&](int K) {
				const size_t I = static_cast<size_t>(std::clamp(K, 0, Steps - 1));
				const double DR = At[I + 1].first - At[I].first, DZ = At[I + 1].second - At[I].second, L = std::max(1e-9, std::hypot(DR, DZ));
				return std::pair<double, double>(DZ / L, -DR / L);
			};
			auto LeanAt = [&](int Ring, int Step) {
				if (!bSoft) return Lean(Step);
				const std::pair<double, double> A = Lean(Ring - 1), B = Lean(Ring);
				const double X = A.first + B.first, Y = A.second + B.second, L = std::max(1e-9, std::hypot(X, Y));
				return std::pair<double, double>(X / L, Y / L);
			};
			const bool bFaceted = Round <= 8;
			for (int K = 0; K < Steps; ++K)
				for (int A = 0; A < Round; ++A)
				{
					const double T0 = 2.0 * Pi * A / Round, T1 = 2.0 * Pi * (A + 1) / Round, Mid = 0.5 * (T0 + T1);
					if (!Keep(Mid, K)) continue;
					const int Rings[4] = { K, K, K + 1, K + 1 };
					const double Ts[4] = { T0, T1, T1, T0 };
					uint32_t F[4], B[4];
					for (int N = 0; N < 4; ++N)
					{
						const std::pair<double, double>& P = At[static_cast<size_t>(Rings[N])];
						const std::pair<double, double> L = LeanAt(Rings[N], K);
						const double Tn = bFaceted ? Mid : Ts[N];
						const V3d Q{ O.X + P.first * std::cos(Ts[N]), O.Y + P.first * std::sin(Ts[N]), O.Z + P.second }, Nn{ L.first * std::cos(Tn), L.first * std::sin(Tn), L.second };
						F[N] = W.Vert(Q.X, Q.Y, Q.Z, Nn.X, Nn.Y, Nn.Z, Ink(Q, Nn));
						B[N] = bInside ? W.Vert(Q.X - 0.12 * Nn.X, Q.Y - 0.12 * Nn.Y, Q.Z - 0.12 * Nn.Z, -Nn.X, -Nn.Y, -Nn.Z, Inside) : 0;
					}
					const bool bFoot = At[static_cast<size_t>(K)].first > 1e-4, bHead = At[static_cast<size_t>(K) + 1].first > 1e-4;
					if (bFoot) W.Tri(F[0], F[1], F[2]);
					if (bHead) W.Tri(F[0], F[2], F[3]);
					if (!bInside) continue;
					if (bFoot) W.Tri(B[0], B[2], B[1]);
					if (bHead) W.Tri(B[0], B[3], B[2]);
				}
		}

		/** A length of cloth, reed or matting on four poles, some two metres up: a roof's shade, a yard's. */
		void Shade(Writer& W, const Paints& P, const V3d& O, double Long, double Deep, double High, uint64_t Key, int Lod)
		{
			const Tone Reed = Wearing(Rgb(158, 137, 98), P.bWorked ? LandField::OfThatch : LandField::OfNone), Pole = Varied(P.Timber, 1.1, 0.0);
			const double Sag = 0.16 + 0.1 * Unit(Hash(Key, 1));
			for (int K = 0; K < 4 && Lod <= 1; ++K)
			{
				const double X = (K == 1 || K == 2 ? 0.5 : -0.5) * (Long - 0.2), Y = (K >= 2 ? 0.5 : -0.5) * (Deep - 0.2);
				Beam(W, O + V3d{ X, Y, -0.15 }, O + V3d{ X + 0.1 * (Unit(Hash(Key, 5u + static_cast<uint64_t>(K))) - 0.5), Y, High + (K >= 2 ? Sag : 0.0) }, 0.09, Pole);
			}
			const int N = Lod == 0 ? 6 : 2;
			for (int K = 0; K < N; ++K)
			{
				// (laid in bundles side by side, their ends uneven, one or two slipped)
				const double X0 = -0.5 * Long - 0.15 + (Long + 0.3) * K / N, X1 = X0 + (Long + 0.3) / N, Slip = Lod == 0 ? 0.5 * (Unit(Hash(Key, 20u + static_cast<uint64_t>(K))) - 0.5) : 0.0;
				const V3d Down = Norm3(V3d{ 0.0, Deep, Sag });
				const Tone C = Varied(Reed, 0.85 + 0.25 * Unit(Hash(Key, 30u + static_cast<uint64_t>(K))), 0.0);
				Block(W, O + V3d{ 0.0, -0.5 * Deep, High + 0.05 }, V3d{ 1, 0, 0 }, Down, Cross3(V3d{ 1, 0, 0 }, Down), X0, X1, -0.25 + Slip, Deep + 0.25 + Slip, 0.0, 0.07, true, [&](const V3d&, const V3d& Nn) { return Nn.Z < 0.0 ? Varied(C, 0.6, 0.0) : C; });
			}
		}

		/** A flat roof between its parapets, its beaten floor at Z, with a shell's hole through it (HoleR 0: none); and what a
		 * household keeps up there: the stair's head with its door, a reed shade to sleep under, a pigeon loft, jars, brushwood. */
		void FlatRoof(Writer& W, const Paints& P, uint64_t Key, int Lod, double HX, double HY, double Z, double HoleX, double HoleR)
		{
			const V3d Up{ 0, 0, 1 }, Ax{ 1, 0, 0 }, Ay{ 0, 1, 0 };
			auto Floor = [&](double X, double Y) {
				// (washed by the winters' rain to its spouts, darker along the parapets where the dust lies)
				const double Rim = Smooth(0.9, 0.0, std::min(HX - std::fabs(X), HY - std::fabs(Y)));
				return Varied(P.Roof, (0.98 + 0.1 * Noise(X / 2.6, Y / 2.1, Key ^ 0x2F)) * (1.0 - 0.18 * Rim), 0.02 * Noise(X / 1.3, Y / 1.7, Key ^ 0x31));
			};
			if (HoleR > 0.0 && Lod == 0)
			{
				TornSlope(W, P, Key, V3d{ -HX, -HY, Z }, V3d{ HX, -HY, Z }, V3d{ -HX, HY, Z }, V3d{ HX, HY, Z }, Up, HoleX, HoleR);
			}
			else
			{
				const double Step = Lod == 0 ? 1.4 : Lod == 1 ? 2.4 : 99.0;
				const int NX = std::max(1, static_cast<int>(std::ceil(2.0 * HX / Step))), NY = std::max(1, static_cast<int>(std::ceil(2.0 * HY / Step)));
				for (int J = 0; J < NY; ++J)
					for (int I = 0; I < NX; ++I)
					{
						const double X0 = -HX + 2.0 * HX * I / NX, X1 = -HX + 2.0 * HX * (I + 1) / NX, Y0 = -HY + 2.0 * HY * J / NY, Y1 = -HY + 2.0 * HY * (J + 1) / NY;
						if (Lod == 1 && HoleR > 0.0 && std::hypot((0.5 * (X0 + X1) - HoleX) / HoleR, 0.5 * (Y0 + Y1) / std::min(0.64 * HY, 0.95 * HoleR)) < 1.0) continue;
						const uint32_t A = W.Vert(X0, Y0, Z, 0, 0, 1, Floor(X0, Y0)), B = W.Vert(X1, Y0, Z, 0, 0, 1, Floor(X1, Y0)), C = W.Vert(X1, Y1, Z, 0, 0, 1, Floor(X1, Y1)), D = W.Vert(X0, Y1, Z, 0, 0, 1, Floor(X0, Y1));
						W.Tri(A, B, C);
						W.Tri(A, C, D);
					}
				if (Lod >= 2 && HoleR > 0.0) TornPatch(W, V3d{ HoleX, 0.0, Z + 0.06 }, Ax * HoleR, Ay * std::min(0.64 * HY, 0.95 * HoleR), Up, Mixed(Varied(P.Timber, 0.6, 0.0), P.Soot, 0.55), Key ^ 0x7003);
			}
			if (P.bPlainest) return;
			// The stair's head in the corner away from the hole.
			const double Way = HoleX > 0.0 ? -1.0 : 1.0, Back = Unit(Hash(Key, 0x5A1)) < 0.75 ? 1.0 : -1.0;
			const double SX = Way * (HX - 1.75), SY = Back * (HY - 1.55);
			if (Unit(Hash(Key, 0x5A2)) < 0.8 && HX > 3.4 && HY > 3.0)
			{
				const Tone Wall = Varied(P.Face[(Key >> 7) % 3], 0.95, 0.0);
				const double High = 2.25 + 0.3 * Unit(Hash(Key, 0x5A3));
				Block(W, V3d{ SX, SY, Z }, Ax, Ay, Up, -1.3, 1.3, -1.1, 1.1, 0.0, High, false, [&](const V3d& Q, const V3d& Nn) {
					return Nn.Z > 0.5 ? Varied(P.Roof, 0.95, 0.0) : Mixed(Varied(Wall, 1.0 + 0.06 * Noise(Q.X, Q.Z, Key), 0.0), Varied(Wall, 0.7, 0.0), 0.5 * Smooth(0.5, 0.0, Q.Z - Z));
				});
				if (Lod <= 1) Block(W, V3d{ SX, SY - Back * 1.11, Z }, Ax, Ay, Up, -0.42, 0.42, -0.015, 0.015, 0.05, 1.8, false, [&](const V3d&, const V3d&) { return Rgb(52, 42, 33); });
			}
			const double Free = -Way * (HX - 1.9); // (the other end, past the hole or before it)
			if (P.bOffice)
			{
				// (the lift's or the water's tank on four posts)
				if (Unit(Hash(Key, 0x5AA)) > 0.65 || HY < 3.0) return;
				const V3d O{ Free, -Back * (HY - 2.0), Z };
				const Tone Steel = Rgb(92, 88, 82), Tank = Varied(Rgb(118, 104, 90), 0.85 + 0.3 * Unit(Hash(Key, 0x5AB)), 0.0);
				Turned(W, O, { { 1.15, 1.5 }, { 1.15, 3.3 }, { 0.0, 3.62 } }, Lod == 0 ? 12 : 6, false, false, Tank, [&](const V3d& Q, const V3d&) { return Varied(Tank, 0.86 + 0.16 * Smooth(1.5, 3.3, Q.Z - Z) + 0.05 * Noise(Q.X * 3.0, Q.Z, Key), 0.0); }, [](double, int) { return true; });
				if (Lod <= 1)
					for (const double Px : { -0.75, 0.75 })
						for (const double Py : { -0.75, 0.75 }) Beam(W, O + V3d{ Px, Py, 0.0 }, O + V3d{ Px, Py, 1.55 }, 0.12, Steel);
				Block(W, O, Ax, Ay, Up, -1.0, 1.0, -1.0, 1.0, 1.42, 1.52, true, [&](const V3d&, const V3d&) { return Steel; });
				return;
			}
			if (Lod >= 2) return;
			const double Which = Unit(Hash(Key, 0x5A4));
			if (Which < 0.5 && HY > 3.2) Shade(W, P, V3d{ Free, -Back * (HY - 1.9), Z }, 2.7, 2.4, 1.9, Key ^ 0x5A5, Lod);
			else if (Which < 0.8 && HY > 3.0)
			{
				// (a pigeon loft: mud over sticks, its rows of holes)
				const V3d O{ Free, Back * (HY - 1.3), Z };
				const Tone Mud = Varied(P.Core, 1.04, 0.0);
				Block(W, O, Ax, Ay, Up, -0.9, 0.9, -0.7, 0.7, 0.0, 1.7, false, [&](const V3d& Q, const V3d& Nn) { return Nn.Z > 0.5 ? Varied(Mud, 1.05, 0.0) : Varied(Mud, 0.9 + 0.1 * (Q.Z - Z), 0.0); });
				for (int K = 0; K < 8 && Lod == 0; ++K)
					Block(W, O + V3d{ -0.6 + 0.4 * (K % 4), -Back * 0.71, 0.75 + 0.45 * (K / 4) }, Ax, Ay, Up, -0.08, 0.08, -0.01, 0.01, 0.0, 0.17, false, [&](const V3d&, const V3d&) { return Rgb(44, 36, 28); });
			}
			if (Lod != 0) return;
			// (water jars along the parapet, a stack of brushwood and cane for the oven)
			const Tone Clay = Rgb(160, 112, 78);
			const int Jars = static_cast<int>(4.0 * Unit(Hash(Key, 0x5A6)));
			for (int K = 0; K < Jars; ++K)
			{
				const double S = 0.8 + 0.4 * Unit(Hash(Key, 0x5A7, static_cast<uint64_t>(K)));
				Turned(W, V3d{ SX - Way * (1.9 + 0.55 * K), Back * (HY - 0.45), Z }, { { 0.09 * S, 0.0 }, { 0.2 * S, 0.17 * S }, { 0.21 * S, 0.3 * S }, { 0.11 * S, 0.48 * S }, { 0.13 * S, 0.54 * S }, { 0.0, 0.5 * S } }, 9, true, false, Clay,
				       [&](const V3d& Q, const V3d&) { return Varied(Clay, 0.8 + 0.4 * (Q.Z - Z), 0.0); }, [](double, int) { return true; });
			}
			if (Unit(Hash(Key, 0x5A8)) < 0.55)
				for (int K = 0; K < 14; ++K)
				{
					const uint64_t H = Hash(Key, 0x5A9, static_cast<uint64_t>(K));
					const double X = Free + 1.4 * (Unit(H) - 0.5), Y = -Back * (HY - 0.6 - 0.45 * Unit(Hash(H, 1))), Turn = 0.5 * (Unit(Hash(H, 2)) - 0.5), Zk = Z + 0.05 + 0.5 * Unit(Hash(H, 3));
					Beam(W, V3d{ X - 0.8, Y - 0.8 * Turn, Zk }, V3d{ X + 0.8, Y + 0.8 * Turn, Zk + 0.12 * (Unit(Hash(H, 4)) - 0.5) }, 0.05, Varied(Rgb(148, 126, 90), 0.75 + 0.4 * Unit(Hash(H, 5)), 0.0));
				}
		}

		/** What stands out of a hot country's house front (on -y at -HD): the ends of its roof's logs, and on one of its floors a
		 * bay of turned wooden lattice, a woman's window on the street. Hole: the front's shell hole along it, or none. */
		void FrontOfSouth(Writer& W, const Paints& P, uint64_t Key, int Lod, int Storeys, int Bays, double Long, double HD, const std::vector<Hole>& Holes)
		{
			const V3d Up{ 0, 0, 1 }, Ax{ 1, 0, 0 }, Ay{ 0, 1, 0 };
			const auto Struck = [&](double S, double Z, double Room) { return std::any_of(Holes.begin(), Holes.end(), [&](const Hole& H) { return std::hypot((S - H.S) / (H.RS + Room), (Z - H.Z) / (H.RZ + Room)) < 1.0; }); };
			if (P.bMud && Storeys <= 3 && Lod == 0)
				for (double S = 0.55; S < Long - 0.4; S += 0.78)
				{
					const double Out = 0.14 + 0.2 * Unit(Hash(Key, 0x5B0, static_cast<uint64_t>(std::lround(S * 10.0)))), Z = EavesOf(Storeys) - 0.12;
					if (Struck(S, Z, 0.3)) continue;
					Beam(W, V3d{ S - 0.5 * Long, -HD + 0.05, Z }, V3d{ S - 0.5 * Long, -HD - Out, Z - 0.02 }, 0.13, Varied(P.Timber, 0.85 + 0.3 * Out, 0.0));
				}
			const double Bay = Long / Bays;
			const Tone Wood = Rgb(102, 74, 50);
			int Hung = 0;
			for (int B = 0; B < Bays; ++B)
				for (int K = 1; K < Storeys; ++K)
				{
					if (Unit(Hash(Key, 0x5B1, static_cast<uint64_t>(K * 16 + B))) > (K == 1 ? 0.34 : 0.2)) continue;
					const double S = (B + 0.5) * Bay, Z0 = Mason::FloorZ(K) + 0.45, High = 2.45, Half = std::min(0.5 * Bay - 0.12, 1.05), Out = 0.72;
					if (Struck(S, Z0 + 1.2, 1.1) || (Lod >= 2 && ++Hung > 1)) continue; // (far off one of them says it)
					const V3d O{ S - 0.5 * Long, -HD, Z0 };
					const Tone C = Varied(Wood, 0.85 + 0.35 * Unit(Hash(Key, 0x5B2, static_cast<uint64_t>(K * 16 + B))), 0.0);
					// (the box, darker behind its lattice; its cap and its brackets)
					const Tone Dim = Varied(C, 0.62, 0.0);
					Block(W, O, Ax, Ay, Up, -Half, Half, -Out, 0.0, 0.0, High, true, [&](const V3d&, const V3d& Nn) { return Lod == 0 && std::fabs(Nn.Z) < 0.5 ? Dim : C; });
					if (Lod >= 2) continue;
					Block(W, O, Ax, Ay, Up, -Half - 0.14, Half + 0.14, -Out - 0.16, 0.0, High, High + 0.12, true, [&](const V3d&, const V3d&) { return C; });
					Block(W, O, Ax, Ay, Up, -Half - 0.05, Half + 0.05, -Out - 0.06, 0.0, -0.1, 0.0, true, [&](const V3d&, const V3d&) { return C; });
					if (Lod != 0) continue;
					for (const double X : { -0.8 * Half, 0.8 * Half }) Beam(W, O + V3d{ X, 0.05, -0.75 }, O + V3d{ X, -0.62 * Out, -0.08 }, 0.1, C);
					const int Posts = std::max(3, static_cast<int>(std::lround(2.0 * Half / 0.42)));
					for (int Q = 0; Q <= Posts; ++Q) Block(W, O + V3d{ -Half + 2.0 * Half * Q / Posts, -Out, 0.0 }, Ax, Ay, Up, -0.035, 0.035, -0.035, 0.0, 0.0, High, false, [&](const V3d&, const V3d&) { return C; });
					for (const double Z : { 0.02, 0.75, 1.25, 1.75, High - 0.1 }) Block(W, O + V3d{ 0.0, -Out, Z }, Ax, Ay, Up, -Half, Half, -0.03, 0.0, 0.0, Z < 0.1 ? 0.12 : 0.06, true, [&](const V3d&, const V3d&) { return C; });
					for (const double Sd : { -1.0, 1.0 })
						for (const double Z : { 0.02, 0.75, 1.25, 1.75, High - 0.1 }) Block(W, O + V3d{ Sd * Half, 0.0, Z }, Ax, Ay, Up, Sd < 0.0 ? -0.03 : 0.0, Sd < 0.0 ? 0.0 : 0.03, -Out, 0.0, 0.0, Z < 0.1 ? 0.12 : 0.06, true, [&](const V3d&, const V3d&) { return C; });
				}
		}

		void RowHouse(Writer& W, const Paints& P, int Storeys, int St, uint64_t Key, int Lod, bool bShops, double Long, double Deep)
		{
			const double HL = 0.5 * Long, HD = 0.5 * Deep;
			const double Eaves = EavesOf(Storeys);
			const int Face = static_cast<int>(Key % 3);
			Rng R(Key ^ 0x2EA7);
			// The top line of each wall by the state: the eaves (and the gables' triangle at the ends), or broken.
			// (front and back: along x from -HL; the ends: along y)
			auto Ragged = [&](double Len, double From, double To, double Dip, uint64_t K) {
				// a broken top from From at one end to To at the other, dipping between by Dip, wandering storey by storey
				std::vector<std::pair<double, double>> T;
				const int N = std::max(3, static_cast<int>(Len / 1.6));
				for (int I = 0; I <= N; ++I)
				{
					const double S = Len * I / N, U = static_cast<double>(I) / N;
					const double Wander = 1.1 * (Unit(Hash(K, static_cast<uint64_t>(I))) - 0.5) + 0.8 * Noise(S / 3.0, 0.5, K);
					T.push_back({ S, std::max(0.6, Lerp(From, To, U) - Dip * std::sin(Pi * U) + Wander) });
				}
				return T;
			};
			const double Ridge = Eaves + 0.42 * Deep * 0.5 * 1.6; // (a pitch of some 40 degrees over half the depth)
			std::vector<std::pair<double, double>> TopFront, TopBack, TopLeft, TopRight;
			std::vector<Hole> HolesFront, HolesBack;
			std::vector<uint8_t> Burnt(static_cast<size_t>(Storeys), 0);
			const double Fall = R.Range(0.0, 1.0) < 0.5 ? -1.0 : 1.0; // (which end a half-fallen building lost)
			switch (St)
			{
			case SHoled:
			{
				// whole walls to the eaves, the gables to the ridge; a shell's hole through the front at one storey
				const double HoleS = R.Range(0.25, 0.75) * Long, HoleZ = Mason::FloorZ(static_cast<int>(R.Range(1.0, Storeys - 0.01))) + 1.6;
				const double HoleW = R.Range(1.2, 2.0);
				const double HoleH = R.Range(1.0, 1.6);
				HolesFront.push_back({ HoleS, HoleZ, HoleW, HoleH });
				if (!P.bFlat) TopLeft = { { 0.0, Eaves + 0.7 }, { HD, Ridge + 0.3 }, { Deep, Eaves + 0.7 } };
				TopRight = TopLeft;
				// (one room in three burnt out: its windows sooted)
				for (int K = 0; K < Storeys; ++K)
				{
					const double U = R.Next();
					Burnt[static_cast<size_t>(K)] = U < 0.3 ? 1 : 0;
				}
				break;
			}
			case SWhole:
			{
				// untouched: its walls to the eaves, its gables to the ridge, its roof on, its windows shut
				if (!P.bFlat) TopLeft = { { 0.0, Eaves + 0.7 }, { HD, Ridge + 0.3 }, { Deep, Eaves + 0.7 } };
				TopRight = TopLeft;
				break;
			}
			case SGutted:
			{
				// a burnt shell: the walls standing, their tops broken a storey's height in places, every window sooted
				const double Loss = R.Range(1.0, 3.2);
				TopFront = Ragged(Long, Eaves + 0.5, Eaves + 0.3, Loss, Key ^ 0xF1);
				TopBack = Ragged(Long, Eaves + 0.2, Eaves + 0.6, Loss * 1.2, Key ^ 0xF2);
				TopLeft = Ragged(Deep, Eaves + 0.5, Eaves + 0.2, P.bFlat ? 0.5 : -2.0, Key ^ 0xF3); // (a gable's stump higher in the middle)
				TopRight = Ragged(Deep, Eaves + 0.3, Eaves + 0.5, P.bFlat ? 0.7 : -1.6, Key ^ 0xF4);
				for (int K = 0; K < Storeys; ++K) Burnt[static_cast<size_t>(K)] = 1;
				const double HoleS = R.Range(0.2, 0.8) * Long;
				const double HoleW = R.Range(1.0, 1.8);
				HolesBack.push_back({ HoleS, R.Range(1.5, Eaves - 2.0), HoleW, 1.4 });
				break;
			}
			case SHalf:
			{
				// one end down to its first floor or lower, the walls falling to it diagonally
				const double High = Eaves + 0.4, Low = R.Range(1.6, GroundH + 1.4);
				const double A = Fall > 0.0 ? High : Low, B = Fall > 0.0 ? Low : High;
				TopFront = Ragged(Long, A, B, -0.8, Key ^ 0xF5);
				TopBack = Ragged(Long, A + 0.2, B - 0.3, -0.5, Key ^ 0xF6);
				TopLeft = Ragged(Deep, A, A - 0.4, -1.2, Key ^ 0xF7);
				TopRight = Ragged(Deep, B, B + 0.3, 0.0, Key ^ 0xF8);
				for (int K = 0; K < Storeys; ++K)
				{
					const double U = R.Next();
					Burnt[static_cast<size_t>(K)] = U < 0.55 ? 1 : 0;
				}
				break;
			}
			default:
			{
				// a stump: the ground floor's walls a storey high or less, broken; its heap over all
				const double H1 = R.Range(1.4, GroundH + 0.6), H2 = R.Range(0.8, GroundH);
				TopFront = Ragged(Long, H1, H2, 0.4, Key ^ 0xF9);
				TopBack = Ragged(Long, H2, H1, 0.2, Key ^ 0xFA);
				TopLeft = Ragged(Deep, H1, H2 + 0.6, -0.5, Key ^ 0xFB);
				TopRight = Ragged(Deep, H2, H1, 0.3, Key ^ 0xFC);
				Burnt[0] = 1;
				break;
			}
			}
			const double Rag = (St == SHoled || St == SWhole) ? 0.0 : 0.35;
			Mason M(W, P);
			// the front, on -y (a main street's shops at its foot)
			WallLay F;
			F.A = { -HL, -HD, 0.0 };
			F.T = { 1, 0, 0 };
			F.Out = { 0, -1, 0 };
			F.Len = Long;
			F.Storeys = Storeys;
			F.Bays = BaysOf(Storeys) + (Long > FrontOf(Storeys) + 2.0 ? 1 : 0);
			F.bShops = bShops;
			F.Top = TopFront;
			F.Rag = Rag;
			F.Holes = HolesFront;
			F.Burnt = Burnt;
			F.Face = Face;
			F.Key = Key ^ 0xF0;
			F.Lod = Lod;
			F.bCornice = (St == SHoled || St == SWhole) && !(P.bMud && Storeys <= 3);
			F.bShut = St == SWhole;
			M.Build(F);
			// the back, on +y, its face to the courtyard (from the far end, so its run's left is outward)
			WallLay B = F;
			B.A = { HL, HD, 0.0 };
			B.T = { -1, 0, 0 };
			B.Out = { 0, 1, 0 };
			B.bShops = false;
			B.Top.clear();
			for (auto It = TopBack.rbegin(); It != TopBack.rend(); ++It) B.Top.push_back({ Long - It->first, It->second });
			if (TopBack.empty()) B.Top.clear();
			B.Holes.clear();
			for (const Hole& H : HolesBack) B.Holes.push_back({ Long - H.S, H.Z, H.RS, H.RZ });
			B.Key = Key ^ 0xB0;
			B.bCornice = false;
			M.Build(B);
			// (what a shell blew out of a wall, spilt at its foot below the hole: in the street, or in the courtyard)
			if (Lod <= 1)
			{
				for (const Hole& Hh : HolesFront) Heap(W, -HL + Hh.S, -HD - 0.8, 1.3, 0.8, 0.35 + 0.05 * Hh.Z, Key ^ 0x5B2, P, Lod, 12, 1, WallsDown);
				for (const Hole& Hh : HolesBack) Heap(W, -HL + Hh.S, HD + 0.8, 1.3, 0.8, 0.35 + 0.05 * Hh.Z, Key ^ 0x5B3, P, Lod, 12, 1, WallsDown);
			}
			// the ends: party walls, blank (a neighbour stood against them), along y
			WallLay E;
			E.A = { -HL, HD, 0.0 };
			E.T = { 0, -1, 0 };
			E.Out = { -1, 0, 0 };
			E.Len = Deep;
			E.Storeys = Storeys;
			E.Bays = 0;
			E.Rag = Rag;
			E.Face = Face;
			E.Lod = Lod;
			E.Key = Key ^ 0xE0;
			E.Burnt = Burnt;
			E.Thick = 0.38;
			E.Skip = F.Thick; // (between the front's and the back's ends)
			for (auto It = TopLeft.rbegin(); It != TopLeft.rend(); ++It) E.Top.push_back({ Deep - It->first, It->second });
			M.Build(E);
			WallLay E2 = E;
			E2.A = { HL, -HD, 0.0 };
			E2.T = { 0, 1, 0 };
			E2.Out = { 1, 0, 0 };
			E2.Top = TopRight;
			E2.Key = Key ^ 0xE1;
			M.Build(E2);
			// Inside: the floors (whole where the walls stand to them), the hanging ends of a fallen half, the joists' stubs of
			// a burnt shell; the heap of what came down.
			const double In = 0.45;
			if ((Lod <= 1 && St == SHoled) || (St == SHalf && (Lod <= 1 || P.bWindowsFar)))
				for (int K = 1; K < Storeys; ++K)
				{
					const double Z = Mason::FloorZ(K);
					double X0 = -HL + In, X1 = HL - In;
					if (St == SHalf)
					{
						// (only as far as both long walls still stand a storey over it, the front's and the back's)
						const int N = 24;
						double Lo = 1e9, Hi = -1e9;
						for (int I = 0; I <= N; ++I)
						{
							const double S = Long * I / N;
							if (std::min(M.TopAt(F, S), M.TopAt(B, Long - S)) > Z + 1.8) { Lo = std::min(Lo, S); Hi = std::max(Hi, S); }
						}
						if (Hi < Lo) continue;
						X0 = std::max(X0, -HL + Lo);
						X1 = std::min(X1, -HL + Hi);
						// (each floor broken back its own way from where the walls fell: no two floors the same depth)
						const double Back = R.Range(0.2, 2.4);
						if (Fall > 0.0) X1 -= Back;
						else X0 += Back;
						if (X1 - X0 < 1.0) continue;
						const double Dir = Fall > 0.0 ? 1.0 : -1.0;
						auto FloorInk = [&](const V3d& Q, const V3d& Nn) {
							if (Nn.Z > 0.3) return Mixed(Mixed(P.Timber, P.Dust, 0.35 + 0.2 * Noise(Q.X / 2.0, Q.Y / 2.0, Key ^ 0x77)), P.Char, 0.25 * Burnt[static_cast<size_t>(K)]);
							return Nn.Z < -0.3 ? Varied(P.Inner, 0.72, 0.0) : Varied(P.Core, 0.85, 0.0);
						};
						// The floor in strips from front to back, each broken off at its own reach: the flat run, then its
						// broken end sagging or snapped and hanging at its own angle (some gone), so its edge is ragged.
						const int Strips = Lod == 0 ? 5 : Lod == 1 ? 3 : 1;
						const double Wd = (Deep - 2.0 * In) / Strips;
						for (int J = 0; J < Strips; ++J)
						{
							const double Y0 = -HD + In + J * Wd, Y1 = Y0 + Wd;
							const double Short = R.Range(0.0, 1.4);
							const double F0 = Fall > 0.0 ? X0 : X0 + Short, F1 = Fall > 0.0 ? X1 - Short : X1;
							Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, F0, F1, Y0, Y1, Z - 0.24, Z, true, FloorInk);
							const double Hang = R.Next();
							const double Drop = R.Range(0.12, 1.15);
							const double Reach = R.Range(0.7, 2.6);
							if (Hang > 0.82 || Lod >= 2) continue; // (this strip gone with the rest)
							const V3d A0{ Fall > 0.0 ? F1 : F0, 0.0, Z };
							const V3d U = Norm3(V3d{ Dir * std::cos(Drop), 0.0, -std::sin(Drop) });
							const V3d Across{ 0.0, 1.0, 0.0 };
							const V3d Up = Cross3(U, Across);
							// (its thickness below the floor's top line whichever way it fell: Up points down when Dir < 0)
							const double W0 = Dir > 0.0 ? -0.22 : 0.0, W1 = Dir > 0.0 ? 0.0 : 0.22;
							Block(W, A0, U, Across, Up, 0.0, Reach, Y0 + 0.03, Y1 - 0.03, W0, W1, true, FloorInk);
						}
						// what fell on it: rubble lying along the broken edge, a beam or two
						if (Lod == 0)
						{
							const double Edge = Fall > 0.0 ? X1 : X0;
							for (int L = 0; L < 9; ++L)
							{
								const double In2 = R.Range(0.2, 3.2);
								const double Y = R.Range(-HD + In + 0.3, HD - In - 0.3);
								const double Size = R.Range(0.14, 0.42);
								const double Pick = R.Next();
								const Tone C = Pick < 0.45 ? P.Rubble[0] : Pick < 0.8 ? P.Rubble[1] : P.Rubble[2];
								Lump(W, Edge - Dir * In2, Y, Z, Size, Size * 0.6, Hash(Key ^ 0x9F1, static_cast<uint64_t>(K * 16 + L)), Varied(C, 1.06, 0.0), Varied(C, 0.62, 0.0));
							}
							const double By = R.Range(-HD + In + 1.0, HD - In - 1.0);
							const double Lift = R.Range(0.1, 0.6);
							Beam(W, V3d{ Edge - Dir * 2.6, By, Z + 0.1 }, V3d{ Edge + Dir * 0.4, By + 0.8, Z + Lift }, 0.16, P.Char);
						}
						continue;
					}
					Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, X0, X1, -HD + In, HD - In, Z - 0.24, Z, true, [&](const V3d& Q, const V3d& Nn) {
						if (Nn.Z > 0.5) return Mixed(P.Timber, P.Dust, 0.3 + 0.2 * Noise(Q.X / 2.0, Q.Y / 2.0, Key ^ 0x77));
						return Nn.Z < -0.5 ? Varied(P.Inner, 0.72, 0.0) : Varied(P.Inner, 0.85, 0.0);
					});
				}
			if (Lod == 0 && St == SGutted)
			{
				// the joists' stubs along the long walls at each floor, charred
				for (int K = 1; K < Storeys; ++K)
				{
					const double Z = Mason::FloorZ(K) - 0.12;
					for (double X = -HL + 0.8; X < HL - 0.6; X += 0.9)
					{
						const double U1 = Unit(Hash(Key ^ 0x1015, static_cast<uint64_t>(K * 100 + static_cast<int>((X + HL) * 2.0))));
						if (U1 < 0.35 || M.TopAt(F, X + HL) < Z + 0.3) continue;
						const double Reach = 0.25 + 0.6 * U1;
						Beam(W, V3d{ X, -HD + In, Z }, V3d{ X, -HD + In + Reach, Z - 0.05 * U1 }, 0.16, P.Char);
						Beam(W, V3d{ X + 0.2, HD - In, Z }, V3d{ X + 0.2, HD - In - Reach * 0.8, Z - 0.04 }, 0.16, P.Char);
					}
				}
			}
			// the floor of the ground floor: rubble and ash over it
			if (Lod <= 1 || (St != SHoled && St != SWhole))
				Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -HL + 0.2, HL - 0.2, -HD + 0.2, HD - 0.2, -0.3, 0.04, false,
			      [&](const V3d&, const V3d& Nn) { return Nn.Z > 0.5 ? Mixed(P.Dust, P.Char, St == SHoled ? 0.15 : 0.45) : P.Inner; });
			// the heap inside (a burnt shell's floors fallen, a half's, a stump's over all)
			if (St != SHoled && St != SWhole)
			{
				const double Over = St == SStump ? 1.0 : St == SHalf ? 0.75 : 0.65;
				const double High = St == SStump ? R.Range(2.4, 3.6) : R.Range(1.4, 2.4);
				const double CX = St == SHalf ? Fall * HL * 0.35 : 0.0;
				Heap(W, CX, 0.0, HL * Over, HD * (St == SGutted ? 0.8 : 0.95), High, Key ^ 0x4EA9, P, Lod, St == SStump ? 46 : 26, St == SStump ? 6 : 4, St == SGutted ? -1.0 : WallsDown);
			}
			// The roof (a holed one, or an untouched one's whole): rafters bare where its slates or tiles are gone; its ridge
			// along x. A stack on each gable. In a hot dry land a flat one.
			if (P.bFlat && !P.bOffice && St != SStump && St != SHalf) FrontOfSouth(W, P, Key ^ 0x50F, Lod, Storeys, F.Bays, Long, HD, HolesFront);
			if (P.bFlat && (St == SHoled || St == SWhole))
			{
				const double HoleX = R.Range(-0.25, 0.25) * Long, HoleR = R.Range(0.18, 0.28) * Long;
				FlatRoof(W, P, Key ^ 0xF7A7, Lod, HL - 0.2, HD - 0.2, Eaves + 0.06, HoleX, St == SHoled ? HoleR : 0.0);
			}
			else if (St == SHoled || St == SWhole)
			{
				const double Pitch = std::atan2(Ridge - Eaves, HD);
				const double Slope = std::hypot(Ridge - Eaves, HD);
				const double HoleX = R.Range(-0.3, 0.3) * Long, HoleR = R.Range(0.22, 0.38) * Long;
				const double HoleSide = R.Next() < 0.5 ? -1.0 : 1.0; // (the slope the hole is in)
				for (int Side = -1; Side <= 1; Side += 2)
				{
					// each slope's frame: U along x, Down the slope from the ridge to the eaves, its outward normal
					const V3d Top{ 0.0, 0.0, Ridge };
					const V3d Down = Norm3(V3d{ 0.0, Side * std::cos(Pitch), -std::sin(Pitch) });
					const V3d U{ 1, 0, 0 };
					const V3d Nrm = Cross3(Side > 0 ? U : U * -1.0, Down) * (Side > 0 ? 1.0 : 1.0);
					const bool bHoleHere = St == SHoled && Side == static_cast<int>(HoleSide);
					const double Spacing = Lod == 0 ? 0.75 : Lod == 1 ? 1.5 : 99.0;
					// the slates or tiles: in strips down the slope between the rafters, each strip cut back at the hole
					const double Strip = Lod == 0 ? 1.5 : Lod == 1 ? 3.0 : Long;
					for (double X = -HL - 0.3; X < HL + 0.3 - 1e-6; X += Strip)
					{
						const double X1 = std::min(HL + 0.3, X + Strip);
						double D0 = 0.0, D1 = Slope + 0.35;
						if (bHoleHere && Lod <= 1)
						{
							const double DX = 0.5 * (X + X1) - HoleX;
							if (std::fabs(DX) < HoleR)
							{
								// (the hole's reach down the slope at this strip, ragged)
								const double Rg = std::sqrt(std::max(0.0, 1.0 - (DX / HoleR) * (DX / HoleR)));
								const double J = 0.25 * (Unit(Hash(Key ^ 0x7001, static_cast<uint64_t>(std::lround(X * 4.0)))) - 0.5);
								const double Gap0 = Slope * (0.45 - 0.35 * Rg + J), Gap1 = Slope * (0.55 + 0.4 * Rg + J);
								// upper part, then lower part
								if (Gap0 > 0.2)
									Block(W, Top, U, Down, Nrm, X, X1, D0, Gap0, 0.0, 0.07, true, [&](const V3d& Q, const V3d& Nn) { return RoofInk(P, Q, Nn, Key); });
								if (Gap1 < D1 - 0.2)
									Block(W, Top, U, Down, Nrm, X, X1, Gap1, D1, 0.0, 0.07, true, [&](const V3d& Q, const V3d& Nn) { return RoofInk(P, Q, Nn, Key); });
								continue;
							}
						}
						Block(W, Top, U, Down, Nrm, X, X1, D0, D1, 0.0, 0.07, true, [&](const V3d& Q, const V3d& Nn) { return RoofInk(P, Q, Nn, Key); });
					}
					// (far off the hole is a dark patch on the slope: the loft under its bare rafters)
					if (bHoleHere && Lod >= 2)
						TornPatch(W, Top + V3d{ HoleX, 0.0, 0.0 } + Down * (0.52 * Slope) + Nrm * 0.12, U * (0.95 * HoleR), Down * (0.36 * Slope), Nrm, Mixed(Varied(P.Timber, 0.6, 0.0), P.Soot, 0.55), Key ^ 0x7003);
					// the rafters under it, bare in the hole (some broken short)
					if (Lod <= 1 && St == SHoled)
						for (double X = -HL + 0.3; X <= HL - 0.3; X += Spacing)
						{
							double Reach = Slope;
							if (bHoleHere && std::fabs(X - HoleX) < HoleR)
							{
								const double U1 = Unit(Hash(Key ^ 0x7002, static_cast<uint64_t>(std::lround(X * 4.0))));
								if (U1 < 0.3) continue;
								if (U1 < 0.65) Reach = Slope * (0.25 + 0.4 * U1);
							}
							else if (Lod == 1) continue;
							const V3d From = Top + Down * 0.0 + Nrm * -0.1 + V3d{ X, 0.0, 0.0 };
							const V3d To = Top + Down * Reach + Nrm * -0.1 + V3d{ X, 0.0, 0.0 };
							Beam(W, From, To, 0.12, P.Timber);
						}
				}
				// the ridge and the stacks on the gables
				if (Lod <= 1 || P.bWindowsFar)
				{
					for (int Side = -1; Side <= 1; Side += 2)
					{
						const double X = Side * (HL - 0.5);
						Block(W, V3d{ X, 0.0, 0.0 }, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -0.45, 0.45, -0.32, 0.32, Ridge - 1.0, Ridge + 1.2, false,
						      [&](const V3d& Q, const V3d& Nn) { return Nn.Z > 0.5 ? P.Soot : Mason(W, P).FaceAt(F, Q.X + HL, Q.Z); });
					}
				}
			}
		}

		/** A ragged patch of one colour on a face, seven-sided: its middle, its reach each way along the face, the face's normal. */
		void TornPatch(Writer& W, const V3d& At, const V3d& U, const V3d& V, const V3d& N, const Tone& C, uint64_t Key)
		{
			constexpr int Round = 7;
			uint32_t Id[Round];
			for (int K = 0; K < Round; ++K)
			{
				const double A = 2.0 * Pi * K / Round, Rag = 0.78 + 0.4 * Unit(Hash(Key, static_cast<uint64_t>(K)));
				const V3d Q = At + U * (Rag * std::cos(A)) + V * (Rag * std::sin(A));
				Id[K] = W.Vert(Q.X, Q.Y, Q.Z, N.X, N.Y, N.Z, C);
			}
			const uint32_t Mid = W.Vert(At.X, At.Y, At.Z, N.X, N.Y, N.Z, C);
			const bool bTurn = Dot3(Cross3(U, V), N) < 0.0;
			for (int K = 0; K < Round; ++K) W.Tri(Mid, Id[bTurn ? (K + 1) % Round : K], Id[bTurn ? K : (K + 1) % Round]);
		}

		/** The roof's colour at a place on it: slate or tile weathered in patches, mossy low, a few slipped. */
		Tone RoofInk(const Paints& P, const V3d& Q, const V3d& N, uint64_t Key)
		{
			if (N.Z < 0.0) return Varied(P.Timber, 0.7, 0.0);
			const double N1 = Noise(Q.X / 2.4, Q.Y / 1.3 + Q.Z, Key ^ 0x2F);
			return Varied(P.Roof, 0.95 + 0.1 * N1, 0.02 * N1);
		}

		/** A plain far level of a terrace building: its walls as blocks to their broken tops, the windows' rows darkened. */
		void RowFar(Writer& W, const Paints& P, int Storeys, int St, uint64_t Key, double Long, double Deep)
		{
			const double HL = 0.5 * Long, HD = 0.5 * Deep, Eaves = EavesOf(Storeys);
			if (St == SWhole) St = SHoled; // (far off, an untouched building and a holed one are one shape)
			const Tone Face = Mixed(P.Face[Key % 3], Rgb(40, 38, 36), St == SHoled ? 0.22 : 0.4);
			const Tone Top = Mixed(P.Dust, P.Core, 0.5);
			Rng R(Key ^ 0x2EA7);
			const double Kept = St == SHoled ? 1.0 : St == SGutted ? R.Range(0.75, 0.95) : St == SHalf ? R.Range(0.45, 0.7) : R.Range(0.2, 0.35);
			const double High = std::max(1.2, Eaves * Kept);
			if (St == SStump)
			{
				Plain(W, -HL, HL, -HD, HD, -WallsDown, High, Face, Top);
				Heap(W, 0.0, 0.0, HL * 1.05, HD, R.Range(2.4, 3.6), Key ^ 0x4EA9, P, 2, 0, 0);
				return;
			}
			if (St == SHalf)
			{
				// (a step down the fallen end)
				const double Cut = R.Range(-0.2, 0.25) * Long;
				Plain(W, -HL, Cut, -HD, HD, -WallsDown, Eaves + 0.4, Face, Top);
				Plain(W, Cut, HL, -HD, HD, -WallsDown, High * 0.6, Face, Top);
				Heap(W, 0.4 * HL, 0.0, HL * 0.7, HD, 2.0, Key ^ 0x4EA9, P, 2, 0, 0);
				return;
			}
			// (a holed roof's ridge as a low prism; a shell's walls as a ring, open to the sky, its top stepped)
			if (St == SHoled)
			{
				Plain(W, -HL, HL, -HD, HD, -WallsDown, Eaves + 0.6, Face, P.bFlat ? P.Roof : Top);
				if (P.bFlat) return;
				const double Ridge = Eaves + 0.42 * Deep * 0.5 * 1.6;
				const uint32_t A = W.Vert(-HL, -HD, Eaves + 0.6, 0, -0.7, 0.7, P.Roof), B = W.Vert(HL, -HD, Eaves + 0.6, 0, -0.7, 0.7, P.Roof);
				const uint32_t C = W.Vert(HL, 0.0, Ridge, 0, -0.7, 0.7, P.Roof), D = W.Vert(-HL, 0.0, Ridge, 0, -0.7, 0.7, P.Roof);
				W.Tri(A, B, C);
				W.Tri(A, C, D);
				const uint32_t A2 = W.Vert(HL, HD, Eaves + 0.6, 0, 0.7, 0.7, P.Roof), B2 = W.Vert(-HL, HD, Eaves + 0.6, 0, 0.7, 0.7, P.Roof);
				const uint32_t C2 = W.Vert(-HL, 0.0, Ridge, 0, 0.7, 0.7, P.Roof), D2 = W.Vert(HL, 0.0, Ridge, 0, 0.7, 0.7, P.Roof);
				W.Tri(A2, B2, C2);
				W.Tri(A2, C2, D2);
				return;
			}
			const double T = 0.5;
			const int Steps = 3;
			for (int K = 0; K < Steps; ++K)
			{
				const double X0 = -HL + Long * K / Steps, X1 = -HL + Long * (K + 1) / Steps;
				const double H = std::max(1.0, High + R.Range(-1.4, 1.0));
				Plain(W, X0, X1, -HD, -HD + T, -WallsDown, H, Face, Top);
				const double H2 = std::max(1.0, High + R.Range(-1.6, 0.8));
				Plain(W, X0, X1, HD - T, HD, -WallsDown, H2, Face, Top);
			}
			Plain(W, -HL, -HL + T, -HD, HD, -WallsDown, High, Face, Top);
			Plain(W, HL - T, HL, -HD, HD, -WallsDown, High, Face, Top);
		}

		// ------------------------------------------------------------------ the other buildings

		/** A roof's slope with a hole blown through it, E0 to E1 its eave and R0 to R1 its ridge: the tiles gone in a ragged
		 * round HoleR wide about HoleX, the boards bare along its rim, its rafters standing across it, some of them broken off.
		 * (Whole strips had been left out: from above, a fan of black stripes.) */
		void TornSlope(Writer& W, const Paints& P, uint64_t Key, const V3d& E0, const V3d& E1, const V3d& R0, const V3d& R1, const V3d& Nrm, double HoleX, double HoleR)
		{
			constexpr int Wide = 18, High = 10;
			constexpr double Middle = 0.5;
			const V3d Climb = R0 + (R1 - R0) * 0.5 - (E0 + (E1 - E0) * 0.5);
			const double Slope = std::sqrt(Dot3(Climb, Climb)), HoleHigh = std::min(0.32 * Slope, 0.95 * HoleR);
			const auto At = [&](double U, double V) { return E0 + (E1 - E0) * U + (R0 + (R1 - R0) * U - E0 - (E1 - E0) * U) * V; };
			const auto Dice = [&](int I, int J, uint64_t Which) { return Unit(Hash(Key ^ Which, static_cast<uint64_t>(I), static_cast<uint64_t>(J))); };
			// (how far out of the hole's middle a place is: 1 at its edge)
			const auto Out = [&](const V3d& Q, double V) { return std::hypot((Q.X - HoleX) / HoleR, (V - Middle) * Slope / HoleHigh); };
			std::array<V3d, (Wide + 1) * (High + 1)> Q;
			for (int J = 0; J <= High; ++J)
				for (int I = 0; I <= Wide; ++I)
				{
					double U = static_cast<double>(I) / Wide, V = static_cast<double>(J) / High;
					// (its courses straight away from the hole, broken at it)
					const double Near = Clamp01(2.0 - Out(At(U, V), V));
					if (I > 0 && I < Wide) U += 0.6 * Near * (Dice(I, J, 0x7061) - 0.5) / Wide;
					if (J > 0 && J < High) V += 0.6 * Near * (Dice(I, J, 0x7062) - 0.5) / High;
					Q[static_cast<size_t>(J * (Wide + 1) + I)] = At(U, V);
				}
			const Tone Boards = Mixed(P.Timber, P.Dust, 0.25), Under = Varied(P.Timber, 0.7, 0.0);
			for (int J = 0; J < High; ++J)
				for (int I = 0; I < Wide; ++I)
				{
					const double U = (I + 0.5) / Wide, V = (J + 0.5) / High, Off = Out(At(U, V), V) + 0.5 * (Dice(I, J, 0x7063) - 0.5);
					if (Off < 1.0) continue;
					const bool bBoards = Off < 1.32 && J > 0;
					const size_t K0 = static_cast<size_t>(J * (Wide + 1) + I);
					const V3d C[4] = { Q[K0], Q[K0 + 1], Q[K0 + Wide + 2], Q[K0 + Wide + 1] };
					// (the boards lie a tile's thickness lower)
					const V3d Sunk = bBoards ? Nrm * -0.05 : V3d{};
					uint32_t F[4], B[4];
					for (int N = 0; N < 4; ++N)
					{
						const V3d T = C[N] + Sunk;
						F[N] = W.Vert(T.X, T.Y, T.Z, Nrm.X, Nrm.Y, Nrm.Z, bBoards ? Varied(Boards, 0.8 + 0.35 * Dice(I, J, 0x7064), 0.0) : RoofInk(P, C[N], Nrm, Key));
						B[N] = W.Vert(T.X, T.Y, T.Z - 0.05, -Nrm.X, -Nrm.Y, -Nrm.Z, Under);
					}
					W.Tri(F[0], F[1], F[2]);
					W.Tri(F[0], F[2], F[3]);
					W.Tri(B[0], B[2], B[1]);
					W.Tri(B[0], B[3], B[2]);
				}
			const int Rafters = std::max(2, static_cast<int>(2.0 * HoleR / 0.75));
			for (int K = 0; K < Rafters; ++K)
			{
				const double X = HoleX + HoleR * (2.0 * (K + 0.5) / Rafters - 1.0), U = Clamp01((X - E0.X) / (E1.X - E0.X));
				const V3d Low = At(U, 0.08) + Nrm * -0.12, Top = At(U, 0.94) + Nrm * -0.12;
				const double Cut = Dice(K, 0, 0x7065);
				if (Cut > 0.62) Beam(W, Low, Top, 0.1, P.Timber);
				else
				{
					// (blown through: a stump from the eave, and what hangs from the ridge)
					Beam(W, Low, Low + (Top - Low) * (0.24 + 0.4 * Cut), 0.1, P.Timber);
					Beam(W, Low + (Top - Low) * (0.72 + 0.2 * Dice(K, 1, 0x7065)) + V3d{ 0, 0, -0.12 }, Top, 0.1, P.Timber);
				}
			}
		}

		/** A suburb's detached house: Long by Deep, two storeys under a hipped roof; its state (0 holed, 1 burnt, 2 half
		 * fallen, 3 whole but for slipped tiles). */
		void Villa(Writer& W, const Paints& P, int St, uint64_t Key, int Lod, double Long, double Deep)
		{
			const double HL = 0.5 * Long, HD = 0.5 * Deep;
			const int Storeys = 2;
			const double Eaves = EavesOf(Storeys) - 0.3;
			Rng R(Key ^ 0x7111A);
			if (Lod == 2 && !P.bWindowsFar)
			{
				const Tone Face = Mixed(P.Face[Key % 3], Rgb(60, 56, 52), 0.25);
				const double High = St == 2 ? Eaves * 0.55 : St == 1 ? Eaves * 0.9 : Eaves;
				Plain(W, -HL, HL, -HD, HD, -WallsDown, High, Face, Mixed(P.Dust, P.Core, 0.4));
				if ((St == 0 || St == 3) && !P.bFlat)
				{
					// (the hipped roof as a low pyramid)
					const double Peak = Eaves + 0.38 * Deep;
					const uint32_t T = W.Vert(0, 0, Peak, 0, 0, 1, P.Roof);
					const double Cx[4] = { -HL - 0.4, HL + 0.4, HL + 0.4, -HL - 0.4 }, Cy[4] = { -HD - 0.4, -HD - 0.4, HD + 0.4, HD + 0.4 };
					uint32_t C[4];
					for (int K = 0; K < 4; ++K) C[K] = W.Vert(Cx[K], Cy[K], Eaves, Cx[K] / Long, Cy[K] / Deep, 0.7, P.Roof);
					for (int K = 0; K < 4; ++K) W.Tri(T, C[K], C[(K + 1) % 4]);
				}
				return;
			}
			const double Rag = St == 0 || St == 3 ? 0.0 : 0.3;
			Mason M(W, P);
			std::vector<uint8_t> Burnt(2, St == 1 ? 1 : 0);
			if (St == 2) Burnt[0] = 1;
			auto Top = [&](double Len, double A, double B, uint64_t K) {
				std::vector<std::pair<double, double>> T;
				for (int I = 0; I <= 6; ++I)
				{
					const double U = I / 6.0;
					T.push_back({ Len * U, std::max(0.8, Lerp(A, B, U) + 1.0 * (Unit(Hash(K, static_cast<uint64_t>(I))) - 0.5)) });
				}
				return T;
			};
			const bool bOpen = St == 1 || St == 2;
			const double A = St == 2 ? Eaves + 0.3 : Eaves + 0.2, B = St == 2 ? R.Range(1.2, 3.0) : Eaves - R.Range(0.5, 1.6);
			for (int Side = 0; Side < 4; ++Side)
			{
				WallLay L;
				const double Len = Side % 2 == 0 ? Long : Deep;
				switch (Side)
				{
				case 0: L.A = { -HL, -HD, 0 }; L.T = { 1, 0, 0 }; L.Out = { 0, -1, 0 }; break;
				case 1: L.A = { HL, -HD, 0 }; L.T = { 0, 1, 0 }; L.Out = { 1, 0, 0 }; break;
				case 2: L.A = { HL, HD, 0 }; L.T = { -1, 0, 0 }; L.Out = { 0, 1, 0 }; break;
				default: L.A = { -HL, HD, 0 }; L.T = { 0, -1, 0 }; L.Out = { -1, 0, 0 }; break;
				}
				L.Len = Len;
				L.Storeys = Storeys;
				L.Bays = Side % 2 == 0 ? 3 : 2;
				L.Thick = 0.36;
				if (Side % 2 == 1) L.Skip = L.Thick; // (the ends between the long walls)
				L.Face = static_cast<int>(Key % 3);
				L.Key = Key ^ static_cast<uint64_t>(0x710 + Side);
				L.Lod = Lod;
				L.Burnt = Burnt;
				L.Rag = Rag;
				L.bCornice = !bOpen;
				if (bOpen) L.Top = Top(Len, Side < 2 ? A : B, Side < 2 ? B : A, Key ^ static_cast<uint64_t>(0x720 + Side));
				else if (P.bFlat) L.Top = { { 0.0, EavesOf(Storeys) + 0.55 }, { Len, EavesOf(Storeys) + 0.55 } };
				else L.Top = { { 0.0, Eaves }, { Len, Eaves } };
				if (P.bMud) L.bCornice = false;
				if (St == 0 && Side == 0) L.Holes.push_back({ R.Range(0.3, 0.7) * Len, R.Range(1.4, 4.2), 1.0, 1.0 });
				M.Build(L);
				// (what the shell blew out of it, spilt at the wall's foot below the hole)
				if (Lod <= 1)
					for (const Hole& Hh : L.Holes) Heap(W, -HL + Hh.S, -HD - 0.75, 1.1, 0.7, 0.32 + 0.06 * Hh.Z, Key ^ 0x5B1, P, Lod, 10, 1, WallsDown);
			}
			if (Lod <= 1 || bOpen)
				Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -HL + 0.2, HL - 0.2, -HD + 0.2, HD - 0.2, -0.3, 0.04, false,
			      [&](const V3d&, const V3d& Nn) { return Nn.Z > 0.5 ? Mixed(P.Dust, P.Char, bOpen ? 0.5 : 0.1) : P.Inner; });
			if (bOpen)
			{
				Heap(W, St == 2 ? 0.25 * Long : 0.0, 0.0, HL * 0.8, HD * 0.85, R.Range(1.3, 2.2), Key ^ 0x4EAA, P, Lod, 22, 4, St == 2 ? WallsDown : P.bWorked ? -1.0 : 0.0);
				return;
			}
			// the first floor (seen through the windows)
			if (Lod == 0)
				Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -HL + 0.36, HL - 0.36, -HD + 0.36, HD - 0.36, GroundH - 0.24, GroundH, true,
				      [&](const V3d&, const V3d& Nn) { return Nn.Z > 0.5 ? P.Timber : Varied(P.Inner, 0.75, 0.0); });
			// the hipped roof: four slopes in strips, a hole torn in a holed house's front slope
			const double Peak = Eaves + 0.38 * Deep, Over = 0.4;
			const double HoleX = R.Range(-0.25, 0.25) * Long, HoleR = St == 0 ? R.Range(1.4, 2.4) : St == 3 ? 0.6 : 0.0;
			if (P.bFlat)
			{
				FrontOfSouth(W, P, Key ^ 0x50F, Lod, Storeys, 3, Long, HD, {});
				FlatRoof(W, P, Key ^ 0xF7A7, Lod, HL - 0.2, HD - 0.2, EavesOf(Storeys) + 0.06, HoleX, St == 0 ? HoleR : 0.0);
				return;
			}
			for (int Side = 0; Side < 4; ++Side)
			{
				// each slope a fan of strips from its eave to the ridge line (the ridge shortened to a point over a square)
				const double Ridge = std::max(0.0, HL - HD);
				V3d E0, E1, R0, R1;
				switch (Side)
				{
				case 0: E0 = { -HL - Over, -HD - Over, Eaves }; E1 = { HL + Over, -HD - Over, Eaves }; R0 = { -Ridge, 0, Peak }; R1 = { Ridge, 0, Peak }; break;
				case 1: E0 = { HL + Over, -HD - Over, Eaves }; E1 = { HL + Over, HD + Over, Eaves }; R0 = { Ridge, 0, Peak }; R1 = { Ridge, 0, Peak }; break;
				case 2: E0 = { HL + Over, HD + Over, Eaves }; E1 = { -HL - Over, HD + Over, Eaves }; R0 = { Ridge, 0, Peak }; R1 = { -Ridge, 0, Peak }; break;
				default: E0 = { -HL - Over, HD + Over, Eaves }; E1 = { -HL - Over, -HD - Over, Eaves }; R0 = { -Ridge, 0, Peak }; R1 = { -Ridge, 0, Peak }; break;
				}
				const V3d Nrm = Norm3(Cross3(E1 - E0, R0 - E0));
				if (Side == 0 && HoleR > 0.0 && Lod == 0 && P.bWorked)
				{
					TornSlope(W, P, Key, E0, E1, R0, R1, Nrm, HoleX, HoleR);
					// (the loft's boards under it, strewn with what fell: without them the hole looked down into black)
					Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -HL + 0.36, HL - 0.36, -HD + 0.36, HD - 0.36, Eaves - 0.2, Eaves - 0.05, true,
					      [&](const V3d& Q, const V3d& Nn) { return Nn.Z > 0.5 ? Varied(Mixed(Mixed(P.Timber, P.Dust, 0.45), P.Soot, 0.25), 0.8 + 0.3 * Unit(Hash(Key ^ 0x10F7, static_cast<uint64_t>(std::llround(Q.X * 7.0) + 4096), static_cast<uint64_t>(std::llround(Q.Y * 7.0) + 4096))), 0.0) : Varied(P.Inner, 0.7, 0.0); });
					continue;
				}
				const int Strips = Lod == 0 ? 8 : Lod == 1 ? 3 : 1;
				for (int K = 0; K < Strips; ++K)
				{
					const double U0 = static_cast<double>(K) / Strips, U1 = static_cast<double>(K + 1) / Strips;
					const V3d A0 = E0 + (E1 - E0) * U0, A1 = E0 + (E1 - E0) * U1;
					const V3d B0 = R0 + (R1 - R0) * U0, B1 = R0 + (R1 - R0) * U1;
					const double MidX = 0.25 * (A0.X + A1.X + B0.X + B1.X);
					const bool bGap = Side == 0 && HoleR > 0.0 && std::fabs(MidX - HoleX) < HoleR && Lod == 0;
					auto Quad = [&](const V3d& Q0, const V3d& Q1, const V3d& Q2, const V3d& Q3) {
						const uint32_t I0 = W.Vert(Q0.X, Q0.Y, Q0.Z, Nrm.X, Nrm.Y, Nrm.Z, RoofInk(P, Q0, Nrm, Key));
						const uint32_t I1 = W.Vert(Q1.X, Q1.Y, Q1.Z, Nrm.X, Nrm.Y, Nrm.Z, RoofInk(P, Q1, Nrm, Key));
						const uint32_t I2 = W.Vert(Q2.X, Q2.Y, Q2.Z, Nrm.X, Nrm.Y, Nrm.Z, RoofInk(P, Q2, Nrm, Key));
						const uint32_t I3 = W.Vert(Q3.X, Q3.Y, Q3.Z, Nrm.X, Nrm.Y, Nrm.Z, RoofInk(P, Q3, Nrm, Key));
						W.Tri(I0, I1, I2);
						W.Tri(I0, I2, I3);
						if (Lod >= 2) return;
						// (its underside, the boards seen from below the eaves and through the hole)
						const Tone Under = Varied(P.Timber, 0.7, 0.0);
						const uint32_t J0 = W.Vert(Q0.X, Q0.Y, Q0.Z - 0.05, -Nrm.X, -Nrm.Y, -Nrm.Z, Under), J1 = W.Vert(Q1.X, Q1.Y, Q1.Z - 0.05, -Nrm.X, -Nrm.Y, -Nrm.Z, Under);
						const uint32_t J2 = W.Vert(Q2.X, Q2.Y, Q2.Z - 0.05, -Nrm.X, -Nrm.Y, -Nrm.Z, Under), J3 = W.Vert(Q3.X, Q3.Y, Q3.Z - 0.05, -Nrm.X, -Nrm.Y, -Nrm.Z, Under);
						W.Tri(J0, J2, J1);
						W.Tri(J0, J3, J2);
					};
					if (!bGap)
					{
						Quad(A0, A1, B1, B0);
						continue;
					}
					// (the hole: the strip's middle torn out, its rafter bare across it)
					const double G0 = 0.25 + 0.15 * Unit(Hash(Key ^ 0x99, static_cast<uint64_t>(K))), G1 = 0.7 + 0.15 * Unit(Hash(Key ^ 0x9A, static_cast<uint64_t>(K)));
					Quad(A0, A1, A1 + (B1 - A1) * G0, A0 + (B0 - A0) * G0);
					Quad(A0 + (B0 - A0) * G1, A1 + (B1 - A1) * G1, B1, B0);
					Beam(W, A0 + V3d{ 0, 0, -0.12 }, B0 + V3d{ 0, 0, -0.12 }, 0.1, P.Timber);
				}
				if (Lod >= (P.bWorked ? 1 : 2) && Side == 0 && St == 0)
				{
					const V3d Down = Norm3(Cross3(E1 - E0, Nrm)), Mid = (E0 + E1) * 0.25 + (R0 + R1) * 0.25;
					TornPatch(W, V3d{ HoleX, Mid.Y, Mid.Z } + Nrm * 0.1, V3d{ HoleR, 0.0, 0.0 }, Down * (0.24 * std::hypot(Peak - Eaves, HD)), Nrm, Mixed(Varied(P.Timber, 0.6, 0.0), P.Soot, 0.55), Key ^ 0x99);
				}
			}
		}

		/** A works shed: Long by Deep, brick walls 7 m with tall windows, its north-light roof's trusses bare, the glass
		 * gone, the slates half off. */
		void Shed(Writer& W, const Paints& P, uint64_t Key, int Lod, double Long, double Deep)
		{
			const double HL = 0.5 * Long, HD = 0.5 * Deep, Wall = 6.8;
			Paints Q = P;
			// (works are brick everywhere: the style's core for its faces)
			Q.Face[0] = Varied(P.Core, 1.0, 0.0);
			Q.Face[1] = Varied(P.Core, 0.92, 0.0);
			Q.Face[2] = Varied(P.Core, 1.06, 0.0);
			Q.bPlaster = false;
			if (Lod == 2 && !P.bWindowsFar)
			{
				Plain(W, -HL, HL, -HD, HD, -WallsDown, Wall, Mixed(Q.Face[0], Rgb(50, 46, 42), 0.25), Mixed(P.Roof, P.Dust, 0.3));
				return;
			}
			Mason M(W, Q);
			Rng R(Key ^ 0x5E3D);
			for (int Side = 0; Side < 4; ++Side)
			{
				WallLay L;
				const double Len = Side % 2 == 0 ? Long : Deep;
				switch (Side)
				{
				case 0: L.A = { -HL, -HD, 0 }; L.T = { 1, 0, 0 }; L.Out = { 0, -1, 0 }; break;
				case 1: L.A = { HL, -HD, 0 }; L.T = { 0, 1, 0 }; L.Out = { 1, 0, 0 }; break;
				case 2: L.A = { HL, HD, 0 }; L.T = { -1, 0, 0 }; L.Out = { 0, 1, 0 }; break;
				default: L.A = { -HL, HD, 0 }; L.T = { 0, -1, 0 }; L.Out = { -1, 0, 0 }; break;
				}
				L.Len = Len;
				L.Storeys = 2;
				L.Bays = std::max(2, static_cast<int>(Len / 4.2));
				L.Thick = 0.5;
				if (Side % 2 == 1) L.Skip = L.Thick; // (the ends between the long walls)
				L.Face = Side % 3;
				L.Key = Key ^ static_cast<uint64_t>(0x5E0 + Side);
				L.Lod = Lod;
				L.bCornice = false;
				L.Rag = 0.35;
				L.Top.clear();
				const int N = 8;
				for (int I = 0; I <= N; ++I)
				{
					const double U = Unit(Hash(L.Key, static_cast<uint64_t>(I)));
					L.Top.push_back({ Len * I / N, U < 0.2 ? Wall - R.Range(1.0, 3.5) : Wall });
				}
				M.Build(L);
			}
			Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -HL + 0.2, HL - 0.2, -HD + 0.2, HD - 0.2, -0.3, 0.04, false,
			      [&](const V3d&, const V3d& Nn) { return Nn.Z > 0.5 ? Mixed(P.Dust, Rgb(70, 66, 60), 0.4) : P.Inner; });
			// the saw-tooth roof's trusses across the depth, every 5 m: a steep glazed face (empty) and a long slated slope
			const int Bays = std::max(2, static_cast<int>(Long / 5.0));
			for (int K = 0; K < Bays; ++K)
			{
				const double X0 = -HL + Long * K / Bays, X1 = -HL + Long * (K + 1) / Bays;
				const double Peak = Wall + 3.2;
				const bool bDown = Unit(Hash(Key ^ 0x7055, static_cast<uint64_t>(K))) < 0.3;
				// the truss's two rafters at each end and the glazing's frame
				for (double Y = -HD + 0.3; Y <= HD - 0.3; Y += (Lod == 0 ? 3.0 : Lod == 1 ? 6.0 : 8.7))
				{
					Beam(W, V3d{ X0, Y, Wall }, V3d{ X1 - 0.6, Y, Peak }, 0.16, Rgb(70, 62, 56));
					Beam(W, V3d{ X1 - 0.6, Y, Peak }, V3d{ X1, Y, Wall }, 0.14, Rgb(70, 62, 56));
				}
				if (bDown) continue;
				// the slated slope (its far half gone in one bay in three)
				const V3d A0{ X0, -HD, Wall }, A1{ X1 - 0.6, -HD, Peak };
				const double Keep = Unit(Hash(Key ^ 0x7056, static_cast<uint64_t>(K))) < 0.4 ? R.Range(0.3, 0.7) : 1.0;
				const V3d U = Norm3(A1 - A0);
				const V3d Across{ 0, 1, 0 };
				const V3d Nrm = Cross3(U, Across) * -1.0;
				Block(W, A0, U, Across, Norm3(Nrm), 0.0, std::sqrt(Dot3(A1 - A0, A1 - A0)), 0.0, Deep * Keep, 0.0, 0.06, true,
				      [&](const V3d& Qp, const V3d& Nn) { return RoofInk(P, Qp, Nn, Key); });
			}
		}

		/** A works chimney: round brick, tapering, some 34 m, its top bitten by a shell. */
		void Chimney(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			const int Round = Lod == 0 ? 12 : Lod == 1 ? 8 : 6;
			const int Rings = Lod == 0 ? 14 : 4;
			const double High = 34.0, R0 = 1.7, R1 = 1.0;
			const Tone Brick = Varied(P.Core, 1.0, 0.0);
			std::vector<uint32_t> Id;
			for (int J = 0; J <= Rings; ++J)
			{
				const double T = static_cast<double>(J) / Rings, Z = -WallsDown + (High + WallsDown) * T, Rad = Lerp(R0, R1, T);
				for (int K = 0; K < Round; ++K)
				{
					const double A = 2.0 * Pi * K / Round, X = std::cos(A), Y = std::sin(A);
					// (the shell's bite: a notch out of one side of the last few metres)
					double Bite = 0.0;
					if (T > 0.85 && std::cos(A - 1.3) > 0.4) Bite = (T - 0.85) / 0.15 * 0.8;
					const double Soot = Smooth(0.75, 1.0, T);
					const Tone C = Mixed(Varied(Brick, 0.95 + 0.1 * Noise(A * 2.0, Z / 3.0, Key), 0.0), P.Soot, 0.8 * Soot);
					Id.push_back(W.Vert(X * Rad * (1.0 - Bite * 0.6), Y * Rad * (1.0 - Bite * 0.6), Z - Bite * 2.0, X, Y, 0.0, C));
				}
			}
			for (int J = 0; J < Rings; ++J)
				for (int K = 0; K < Round; ++K)
				{
					const uint32_t A = Id[static_cast<size_t>(J * Round + K)], B = Id[static_cast<size_t>(J * Round + (K + 1) % Round)];
					const uint32_t C = Id[static_cast<size_t>((J + 1) * Round + (K + 1) % Round)], D = Id[static_cast<size_t>((J + 1) * Round + K)];
					W.Tri(A, B, C);
					W.Tri(A, C, D);
				}
			// its square base
			Plain(W, -2.2, 2.2, -2.2, 2.2, -WallsDown, 3.0, Varied(Brick, 0.9, 0.0), Mixed(Brick, P.Dust, 0.4));
		}

		/** A water tower: a brick drum 14 m, an iron tank on it, holed. */
		void Tower(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			const int Round = Lod == 0 ? 14 : 8;
			auto Drum = [&](double Z0, double Z1, double Rad, const Tone& C, bool bTop) {
				std::vector<uint32_t> Lo, Hi;
				for (int K = 0; K <= Round; ++K)
				{
					const double A = 2.0 * Pi * K / Round, X = std::cos(A), Y = std::sin(A);
					const Tone Cv = Varied(C, 0.94 + 0.1 * Noise(A * 2.0, Z0, Key), 0.0);
					Lo.push_back(W.Vert(X * Rad, Y * Rad, Z0, X, Y, 0, Cv));
					Hi.push_back(W.Vert(X * Rad, Y * Rad, Z1, X, Y, 0, Cv));
				}
				for (int K = 0; K < Round; ++K)
				{
					W.Tri(Lo[static_cast<size_t>(K)], Lo[static_cast<size_t>(K + 1)], Hi[static_cast<size_t>(K + 1)]);
					W.Tri(Lo[static_cast<size_t>(K)], Hi[static_cast<size_t>(K + 1)], Hi[static_cast<size_t>(K)]);
				}
				if (bTop)
				{
					const uint32_t Mid = W.Vert(0, 0, Z1 + 1.0, 0, 0, 1, Varied(C, 0.9, 0.0));
					for (int K = 0; K < Round; ++K)
					{
						const double A = 2.0 * Pi * K / Round, A2 = 2.0 * Pi * (K + 1) / Round;
						const uint32_t E0 = W.Vert(std::cos(A) * Rad, std::sin(A) * Rad, Z1, std::cos(A) * 0.5, std::sin(A) * 0.5, 0.8, Varied(C, 0.9, 0.0));
						const uint32_t E1 = W.Vert(std::cos(A2) * Rad, std::sin(A2) * Rad, Z1, std::cos(A2) * 0.5, std::sin(A2) * 0.5, 0.8, Varied(C, 0.9, 0.0));
						W.Tri(Mid, E0, E1);
					}
				}
			};
			Drum(-WallsDown, 14.0, 3.4, P.Core, false);
			Drum(14.0, 15.0, 4.2, P.Trim, false);
			Drum(15.0, 20.0, 5.2, Rgb(84, 78, 72), true);
			if (Lod == 0)
			{
				// (shell holes through the tank, dark)
				for (int K = 0; K < 3; ++K)
				{
					const double A = 2.0 * Pi * Unit(Hash(Key, static_cast<uint64_t>(K))), Z = 16.0 + 3.0 * Unit(Hash(Key, static_cast<uint64_t>(10 + K)));
					Lump(W, 5.25 * std::cos(A), 5.25 * std::sin(A), Z - 0.4, 0.5, 0.8, Hash(Key, static_cast<uint64_t>(20 + K)), Rgb(30, 28, 26), Rgb(24, 22, 20));
				}
			}
		}

		/** The landmark church: a nave 30 by 13 m gutted to the sky, its west tower 8 m square to 34 m and a spire on it
		 * to some 56 m, the spire's tip shot away, its ribs bare at the break. Along x, the tower at -x. */
		void Church(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			Paints Q = P;
			Q.Face[0] = Varied(P.Trim, 0.92, 0.0);
			Q.Face[1] = Varied(P.Trim, 0.86, 0.01);
			Q.Face[2] = Varied(P.Trim, 0.98, 0.0);
			Q.bPlaster = false;
			const double NL = 30.0, ND = 13.0, NH = 13.0, TS = 8.0, TH = 34.0;
			const double NX0 = -NL * 0.5 + TS * 0.5, NX1 = NX0 + NL;
			if (Lod == 2 && !P.bWindowsFar)
			{
				const Tone F = Mixed(Q.Face[0], Rgb(60, 56, 52), 0.2), T = Mixed(P.Dust, Q.Face[0], 0.5);
				Plain(W, NX0, NX1, -0.5 * ND, 0.5 * ND, -WallsDown, NH, F, T);
				Plain(W, NX0 - TS, NX0, -0.5 * TS, 0.5 * TS, -WallsDown, TH, F, T);
				const uint32_t Tip = W.Vert(NX0 - 0.5 * TS, 0.0, TH + 18.0, 0, 0, 1, P.Roof);
				const double Cx[4] = { NX0 - TS, NX0, NX0, NX0 - TS }, Cy[4] = { -0.5 * TS, -0.5 * TS, 0.5 * TS, 0.5 * TS };
				uint32_t C[4];
				for (int K = 0; K < 4; ++K) C[K] = W.Vert(Cx[K], Cy[K], TH, Cx[K] - (NX0 - 0.5 * TS), Cy[K], 0.4, P.Roof);
				for (int K = 0; K < 4; ++K) W.Tri(Tip, C[K], C[(K + 1) % 4]);
				return;
			}
			Mason M(W, Q);
			Rng R(Key ^ 0xC4C4);
			// the nave's long walls: tall arched windows (as bays of one tall storey), their tops broken, burnt inside
			for (int Side = -1; Side <= 1; Side += 2)
			{
				WallLay L;
				L.A = Side < 0 ? V3d{ NX0, -0.5 * ND, 0 } : V3d{ NX1, 0.5 * ND, 0 };
				L.T = Side < 0 ? V3d{ 1, 0, 0 } : V3d{ -1, 0, 0 };
				L.Out = { 0, static_cast<double>(Side), 0 };
				L.Len = NL;
				L.Storeys = 1;
				L.Bays = 6;
				L.Thick = 0.9;
				L.Face = 0;
				L.Key = Key ^ static_cast<uint64_t>(0xC10 + Side + 1);
				L.Lod = Lod;
				L.Burnt = { 1 };
				L.Rag = 0.35;
				for (int I = 0; I <= 10; ++I)
				{
					const double U = Unit(Hash(L.Key, static_cast<uint64_t>(I)));
					L.Top.push_back({ NL * I / 10.0, NH - (U < 0.3 ? R.Range(1.0, 4.5) : 0.0) });
				}
				M.Build(L);
				// (the tall windows: a nave storey's window is the wall from 2.5 m to 10 m: cut as holes)
			}
			// the nave's tall windows as holes in both long walls are given by the pieces of one storey of GroundH; for a
			// church the storey is taller: add the upper wall over the windows' heads to the broken top
			for (int Side = -1; Side <= 1; Side += 2)
			{
				WallLay L;
				L.A = Side < 0 ? V3d{ NX0, -0.5 * ND, 0 } : V3d{ NX1, 0.5 * ND, 0 };
				L.T = Side < 0 ? V3d{ 1, 0, 0 } : V3d{ -1, 0, 0 };
				L.Out = { 0, static_cast<double>(Side), 0 };
				L.Len = NL;
				L.Storeys = 1;
				L.Bays = 0;
				L.Thick = 0.9;
				L.Key = Key ^ static_cast<uint64_t>(0xC20 + Side + 1);
				L.Lod = Lod;
				L.Rag = 0.3;
				L.Foot = GroundH + 0.7;
				for (int I = 0; I <= 10; ++I)
				{
					const double U = Unit(Hash(Key ^ static_cast<uint64_t>(0xC10 + Side + 1), static_cast<uint64_t>(I)));
					L.Top.push_back({ NL * I / 10.0, NH - (U < 0.3 ? R.Range(1.0, 4.5) : 0.0) });
				}
				// (the window heads' pointed arches: the wall's openings run up to 9 m; the pieces between them)
				const double Bay = NL / 6.0;
				for (int B = 0; B < 6; ++B) L.Holes.push_back({ (B + 0.5) * Bay, 6.6, 0.8, 2.6 });
				M.Build(L);
			}
			// the east end (a blank gable, broken) and the tower
			{
				WallLay L;
				L.A = { NX1, -0.5 * ND, 0 };
				L.T = { 0, 1, 0 };
				L.Out = { 1, 0, 0 };
				L.Len = ND;
				L.Bays = 0;
				L.Thick = 0.9;
				L.Key = Key ^ 0xC30;
				L.Lod = Lod;
				L.Rag = 0.4;
				L.Top = { { 0.0, NH }, { 0.5 * ND, NH + 5.0 - R.Range(0.0, 4.0) }, { ND, NH } };
				L.Holes.push_back({ 0.5 * ND, 8.0, 1.8, 3.2 });
				M.Build(L);
			}
			for (int Side = 0; Side < 4; ++Side)
			{
				WallLay L;
				const double X0 = NX0 - TS, X1 = NX0, Y0 = -0.5 * TS, Y1 = 0.5 * TS;
				switch (Side)
				{
				case 0: L.A = { X0, Y0, 0 }; L.T = { 1, 0, 0 }; L.Out = { 0, -1, 0 }; break;
				case 1: L.A = { X1, Y0, 0 }; L.T = { 0, 1, 0 }; L.Out = { 1, 0, 0 }; break;
				case 2: L.A = { X1, Y1, 0 }; L.T = { -1, 0, 0 }; L.Out = { 0, 1, 0 }; break;
				default: L.A = { X0, Y1, 0 }; L.T = { 0, -1, 0 }; L.Out = { -1, 0, 0 }; break;
				}
				L.Len = TS;
				L.Bays = 0;
				L.Thick = 1.0;
				if (Side % 2 == 1) L.Skip = L.Thick; // (the ends between the long walls)
				L.Face = 1;
				L.Key = Key ^ static_cast<uint64_t>(0xC40 + Side);
				L.Lod = Lod;
				L.Top = { { 0.0, TH }, { TS, TH } };
				// the belfry's openings and a shell's scar
				L.Holes.push_back({ 0.5 * TS, TH - 4.0, 1.1, 2.0 });
				if (Side == 0) L.Holes.push_back({ 0.5 * TS, 2.2, 1.0, 2.0 }); // (the west door)
				if (Side == 1 || Side == 3) L.Holes.push_back({ 0.5 * TS + R.Range(-1.5, 1.5), R.Range(14.0, 24.0), 1.3, 1.1 });
				M.Build(L);
			}
			// the spire: eight-sided, from the tower's top to 56 m, its last metres gone, its ribs standing at the break
			{
				const double Base = TH, Tip = TH + 22.0, Break = TH + 15.0 + R.Range(0.0, 3.0);
				const double CX = NX0 - 0.5 * TS, Rad = 0.5 * TS - 0.2;
				const int Sides = 8;
				for (int K = 0; K < Sides; ++K)
				{
					const double A0 = 2.0 * Pi * (K + 0.5) / Sides, A1 = 2.0 * Pi * (K + 1.5) / Sides;
					const double T = (Break - Base) / (Tip - Base);
					const V3d P0{ CX + Rad * std::cos(A0), Rad * std::sin(A0), Base }, P1{ CX + Rad * std::cos(A1), Rad * std::sin(A1), Base };
					const V3d Q0{ CX + Rad * (1.0 - T) * std::cos(A0), Rad * (1.0 - T) * std::sin(A0), Break };
					const V3d Q1{ CX + Rad * (1.0 - T) * std::cos(A1), Rad * (1.0 - T) * std::sin(A1), Break };
					// (one face torn down further, its rib bare)
					const double Cut = K == static_cast<int>(Key % 8) ? 0.55 : K == static_cast<int>((Key / 8) % 8) ? 0.8 : 1.0;
					const V3d Q0c = P0 + (Q0 - P0) * Cut, Q1c = P1 + (Q1 - P1) * Cut;
					const V3d N = Norm3(Cross3(P1 - P0, Q0c - P0));
					const Tone C = Varied(P.Roof, 0.95 + 0.1 * Noise(A0, 0.5, Key), 0.0);
					const uint32_t I0 = W.Vert(P0.X, P0.Y, P0.Z, N.X, N.Y, N.Z, C), I1 = W.Vert(P1.X, P1.Y, P1.Z, N.X, N.Y, N.Z, C);
					const uint32_t I2 = W.Vert(Q1c.X, Q1c.Y, Q1c.Z, N.X, N.Y, N.Z, Mixed(C, P.Soot, 0.4)), I3 = W.Vert(Q0c.X, Q0c.Y, Q0c.Z, N.X, N.Y, N.Z, Mixed(C, P.Soot, 0.4));
					W.Tri(I0, I1, I2);
					W.Tri(I0, I2, I3);
					// (inside face, dark)
					const uint32_t J0 = W.Vert(P0.X, P0.Y, P0.Z, -N.X, -N.Y, -N.Z, P.Char), J1 = W.Vert(P1.X, P1.Y, P1.Z, -N.X, -N.Y, -N.Z, P.Char);
					const uint32_t J2 = W.Vert(Q1c.X, Q1c.Y, Q1c.Z, -N.X, -N.Y, -N.Z, P.Char), J3 = W.Vert(Q0c.X, Q0c.Y, Q0c.Z, -N.X, -N.Y, -N.Z, P.Char);
					W.Tri(J0, J2, J1);
					W.Tri(J0, J3, J2);
					// the rib up from the break toward where the tip was
					if (Lod == 0)
					{
						const double Up = R.Range(0.2, 0.6);
						const V3d RibTop{ CX + Rad * (1.0 - T - Up * (1.0 - T)) * std::cos(A0), Rad * (1.0 - T - Up * (1.0 - T)) * std::sin(A0), Break + Up * (Tip - Break) };
						Beam(W, Q0, RibTop, 0.18, P.Char);
					}
				}
			}
			Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, NX0 - TS, NX1, -0.5 * ND, 0.5 * ND, -0.3, 0.04, false,
			      [&](const V3d&, const V3d& Nn) { return Nn.Z > 0.5 ? Mixed(P.Dust, P.Char, 0.4) : P.Inner; });
			Heap(W, NX0 + 0.55 * NL, 0.0, 0.32 * NL, 0.4 * ND, 3.0, Key ^ 0x4EAB, P, Lod, 40, 8);
		}

		/** The landmark dome: a hall 24 m square and 15 m high, a drum on it, its dome's skin half fallen and its ribs
		 * standing (the ribs carry it from everywhere). */
		void DomeHall(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			Paints Q = P;
			Q.Face[0] = Varied(P.Trim, 0.95, 0.0);
			Q.Face[1] = Varied(P.Face[2], 1.0, 0.0);
			Q.Face[2] = Varied(P.Trim, 0.9, 0.0);
			const double S = 24.0, H = 15.0, DrumR = 9.0, DrumH = 5.0;
			if (Lod == 2 && !P.bWindowsFar)
			{
				Plain(W, -0.5 * S, 0.5 * S, -0.5 * S, 0.5 * S, -WallsDown, H, Mixed(Q.Face[0], Rgb(60, 56, 52), 0.2), Mixed(P.Dust, Q.Face[0], 0.5));
				Plain(W, -DrumR * 0.8, DrumR * 0.8, -DrumR * 0.8, DrumR * 0.8, H, H + DrumH + 6.0, Mixed(Q.Face[0], Rgb(60, 56, 52), 0.25), P.Roof);
				return;
			}
			Mason M(W, Q);
			Rng R(Key ^ 0xD0E);
			for (int Side = 0; Side < 4; ++Side)
			{
				WallLay L;
				switch (Side)
				{
				case 0: L.A = { -0.5 * S, -0.5 * S, 0 }; L.T = { 1, 0, 0 }; L.Out = { 0, -1, 0 }; break;
				case 1: L.A = { 0.5 * S, -0.5 * S, 0 }; L.T = { 0, 1, 0 }; L.Out = { 1, 0, 0 }; break;
				case 2: L.A = { 0.5 * S, 0.5 * S, 0 }; L.T = { -1, 0, 0 }; L.Out = { 0, 1, 0 }; break;
				default: L.A = { -0.5 * S, 0.5 * S, 0 }; L.T = { 0, -1, 0 }; L.Out = { -1, 0, 0 }; break;
				}
				L.Len = S;
				L.Storeys = 3;
				L.Bays = 5;
				L.Thick = 0.8;
				if (Side % 2 == 1) L.Skip = L.Thick; // (the ends between the long walls)
				L.Face = Side % 3;
				L.Key = Key ^ static_cast<uint64_t>(0xD10 + Side);
				L.Lod = Lod;
				L.Burnt = { 1, 1, 0 };
				L.Rag = 0.3;
				L.Top = { { 0.0, H }, { S, H } };
				if (Side == 1) L.Holes.push_back({ R.Range(6.0, 18.0), R.Range(4.0, 10.0), 2.4, 2.0 });
				M.Build(L);
			}
			// the drum: a ring of piers with windows between, round
			const int Round = Lod == 0 ? 16 : 10;
			for (int K = 0; K < Round; ++K)
			{
				const double A = 2.0 * Pi * K / Round, A1 = A + 2.0 * Pi / Round * 0.5;
				const V3d P0{ DrumR * std::cos(A), DrumR * std::sin(A), H }, P1{ DrumR * std::cos(A1), DrumR * std::sin(A1), H };
				const V3d U = Norm3(P1 - P0), Up{ 0, 0, 1 }, V = Cross3(Up, U);
				const double L = std::sqrt(Dot3(P1 - P0, P1 - P0));
				Block(W, P0, U, V, Up, 0.0, L, -0.7, 0.0, 0.0, DrumH, false, [&](const V3d&, const V3d& Nn) { return Nn.Z > 0.5 ? P.Dust : Varied(Q.Face[0], 0.95, 0.0); });
			}
			// the dome: ribs from the drum to the lantern; the skin between them kept on one side only
			const int Ribs = Lod == 0 ? 16 : 8, Arcs = Lod == 0 ? 8 : 4;
			const double DomeR = DrumR - 0.2, Base = H + DrumH;
			const double Torn = 2.0 * Pi * Unit(Hash(Key, 0xD20));
			for (int K = 0; K < Ribs; ++K)
			{
				const double A = 2.0 * Pi * K / Ribs, A1 = 2.0 * Pi * (K + 1) / Ribs;
				const double Gone = std::cos(A + Pi / Ribs - Torn);
				const int Stop = Gone > 0.3 ? (Unit(Hash(Key, static_cast<uint64_t>(K))) < 0.4 ? Arcs / 2 : Arcs - 1) : Arcs;
				for (int J = 0; J < Stop; ++J)
				{
					const double E0 = 0.5 * Pi * J / Arcs, E1 = 0.5 * Pi * (J + 1) / Arcs;
					auto At = [&](double Az, double El) { return V3d{ DomeR * std::cos(El) * std::cos(Az), DomeR * std::cos(El) * std::sin(Az), Base + DomeR * 0.95 * std::sin(El) }; };
					if (Lod <= 1 || Gone >= -0.1) Beam(W, At(A, E0), At(A, E1), 0.35, Varied(P.Roof, 0.8, 0.0));
					// (the skin between this rib and the next, where it is kept: the side away from the hit)
					if (Gone < -0.1 || (Gone < 0.3 && J < Arcs / 2))
					{
						const V3d Q0 = At(A, E0), Q1 = At(A1, E0), Q2 = At(A1, E1), Q3 = At(A, E1);
						const V3d N = Norm3((Q0 + Q1 + Q2 + Q3) * 0.25 - V3d{ 0, 0, Base });
						const Tone C = Varied(P.Roof, 0.92 + 0.12 * Noise(A, E0, Key), 0.0);
						const uint32_t I0 = W.Vert(Q0.X, Q0.Y, Q0.Z, N.X, N.Y, N.Z, C), I1 = W.Vert(Q1.X, Q1.Y, Q1.Z, N.X, N.Y, N.Z, C);
						const uint32_t I2 = W.Vert(Q2.X, Q2.Y, Q2.Z, N.X, N.Y, N.Z, C), I3 = W.Vert(Q3.X, Q3.Y, Q3.Z, N.X, N.Y, N.Z, C);
						W.Tri(I0, I1, I2);
						W.Tri(I0, I2, I3);
						const uint32_t J0 = W.Vert(Q0.X, Q0.Y, Q0.Z, -N.X, -N.Y, -N.Z, P.Char), J1 = W.Vert(Q1.X, Q1.Y, Q1.Z, -N.X, -N.Y, -N.Z, P.Char);
						const uint32_t J2 = W.Vert(Q2.X, Q2.Y, Q2.Z, -N.X, -N.Y, -N.Z, P.Char), J3 = W.Vert(Q3.X, Q3.Y, Q3.Z, -N.X, -N.Y, -N.Z, P.Char);
						W.Tri(J0, J2, J1);
						W.Tri(J0, J3, J2);
					}
				}
			}
			Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -0.5 * S, 0.5 * S, -0.5 * S, 0.5 * S, -0.3, 0.04, false,
			      [&](const V3d&, const V3d& Nn) { return Nn.Z > 0.5 ? Mixed(P.Dust, P.Char, 0.35) : P.Inner; });
			Heap(W, 2.0, -1.0, 7.0, 6.0, 3.2, Key ^ 0x4EAC, P, Lod, 40, 6);
		}

		/** The stone a mosque is built of: the street's own trim, in courses. */
		Tone MosqueStone(const Paints& P) { return P.bWorked ? Wearing(P.Trim, LandField::OfBlocks) : P.Trim; }

		/** A minaret on its corner at O (its foot in the ground), High metres to its cap. bSquare: the Maghreb's, a square tower
		 * with a lantern on it; else Egypt's and the East's, a square foot, an eight-sided shaft, two galleries and a cap. Cut:
		 * broken off by a shell at that height, its stair open to the sky (0: whole). */
		void Minaret(Writer& W, const Paints& P, const V3d& O, double High, double Cut, bool bSquare, uint64_t Key, int Lod)
		{
			const V3d Up{ 0, 0, 1 }, Ax{ 1, 0, 0 }, Ay{ 0, 1, 0 };
			const Tone Stone = MosqueStone(P), Dark = Rgb(48, 41, 34), Inside = Varied(P.Core, 1.0, 0.0);
			const double S = High / 33.0;
			auto Ink = [&](const V3d& Q, const V3d& Nn) {
				// (its courses light and dark by turns up the foot; washed by the rain, dusty at the ledges)
				const double Row = std::fmod(std::floor((Q.Z - O.Z + 40.0) / (1.2 * S)), 2.0);
				Tone C = Varied(Stone, (0.98 + 0.06 * Noise(Q.X * 1.3 + Q.Y, Q.Z / 2.2, Key)) * (Row > 0.5 && !bSquare ? 0.93 : 1.0), 0.0);
				if (Nn.Z < -0.3) C = Varied(C, 0.75, 0.0);
				return Cut > 0.0 ? Mixed(C, P.Soot, 0.25 * Smooth(2.0, 0.0, Cut - (Q.Z - O.Z))) : C;
			};
			if (bSquare)
			{
				const double Half = 1.75 * S * 1.3, Top = Cut > 0.0 ? Cut : 0.74 * High;
				Block(W, O, Ax, Ay, Up, -Half, Half, -Half, Half, -WallsDown, Top, false, Ink);
				if (Lod <= 1)
					for (int K = 0; K < 4; ++K)
					{
						// (a blind arch and a slit in each face, high up)
						const V3d N = K == 0 ? Ax : K == 1 ? Ay : K == 2 ? Ax * -1.0 : Ay * -1.0, U = Cross3(Up, N);
						const double Z = std::min(Top - 3.6, 0.52 * High);
						Block(W, O + N * Half, U, N * -1.0, Up, -0.62 * Half, 0.62 * Half, -0.03, 0.0, Z, Z + 2.6, false, [&](const V3d&, const V3d&) { return Varied(Stone, 0.78, 0.02); });
						Block(W, O + N * Half, U, N * -1.0, Up, -0.16, 0.16, -0.05, 0.0, Z + 0.7, Z + 1.9, false, [&](const V3d&, const V3d&) { return Dark; });
					}
				if (Cut > 0.0)
				{
					for (int K = 0; K < 7 && Lod <= 1; ++K)
						Lump(W, O.X + 1.6 * Half * (Unit(Hash(Key, 5u + static_cast<uint64_t>(K))) - 0.5), O.Y + 1.6 * Half * (Unit(Hash(Key, 15u + static_cast<uint64_t>(K))) - 0.5), O.Z + Top, 0.55, 0.9 * Unit(Hash(Key, 25u + static_cast<uint64_t>(K))) + 0.3, Hash(Key, 35u + static_cast<uint64_t>(K)), Varied(P.Core, 1.05, 0.0), Varied(P.Core, 0.7, 0.0));
					return;
				}
				const int Teeth = Lod == 0 ? 4 : 0;
				for (int K = 0; K < 4; ++K)
				{
					const V3d N = K == 0 ? Ax : K == 1 ? Ay : K == 2 ? Ax * -1.0 : Ay * -1.0, U = Cross3(Up, N);
					for (int T = 0; T < Teeth; ++T)
					{
						const double A = -Half + 2.0 * Half * (T + 0.22) / Teeth;
						Block(W, O + N * Half, U, N * -1.0, Up, A, A + 1.1 * Half / Teeth, 0.0, 0.3, Top, Top + 0.7, false, Ink);
					}
				}
				Block(W, O, Ax, Ay, Up, -0.52 * Half, 0.52 * Half, -0.52 * Half, 0.52 * Half, Top, Top + 0.17 * High, false, Ink);
				const double R = 0.5 * Half, Z = Top + 0.17 * High;
				Turned(W, O, { { R, Z }, { 1.04 * R, Z + 0.3 * R }, { 0.86 * R, Z + 0.8 * R }, { 0.45 * R, Z + 1.2 * R }, { 0.0, Z + 1.45 * R } }, Lod == 0 ? 12 : 8, true, false, Inside, [&](const V3d& Q, const V3d& Nn) { return Varied(Ink(Q, Nn), 0.94, 0.0); }, [](double, int) { return true; });
				return;
			}
			const double Foot = 9.2 * S, Half = 1.72 * S;
			Block(W, O, Ax, Ay, Up, -Half, Half, -Half, Half, -WallsDown, Foot, false, Ink);
			std::vector<std::pair<double, double>> Line{ { 1.05 * Half, Foot }, { 0.93 * Half, Foot + 1.3 * S } };
			if (Cut > 0.0)
			{
				// (up its shaft in short steps, the last of them broken away on the side the shell came from)
				const int Steps = std::max(3, static_cast<int>((Cut - Foot) / 0.9));
				for (int K = 1; K <= Steps; ++K) Line.push_back({ (0.93 - 0.04 * K / Steps) * Half, Foot + 1.3 * S + (Cut - Foot - 1.3 * S) * K / Steps });
				const int All = static_cast<int>(Line.size()) - 1;
				const double From = 2.0 * Pi * Unit(Hash(Key, 41));
				Turned(W, O, Line, 8, false, true, Inside, Ink, [&](double A, int K) { return K < All - 4 || (All - K) > 1.1 + 1.3 * std::cos(A - From) + 1.0 * (Unit(Hash(Key, 43, static_cast<uint64_t>(std::lround(A * 10.0)))) - 0.5); });
				return;
			}
			const double Rest[][2] = { { 1.5, 19.3 }, { 1.62, 19.8 }, { 2.3, 20.7 }, { 2.35, 20.8 }, { 2.35, 21.8 }, { 2.22, 21.8 }, { 2.22, 21.0 }, { 1.2, 21.0 }, { 1.12, 27.2 }, { 1.22, 27.6 }, { 1.7, 28.2 }, { 1.7, 29.0 }, { 1.58, 29.0 }, { 1.58, 28.4 },
				                           { 0.6, 28.4 }, { 0.56, 30.6 }, { 0.72, 30.9 }, { 0.92, 31.5 }, { 0.8, 32.1 }, { 0.42, 32.6 }, { 0.12, 33.0 }, { 0.0, 33.1 } };
			for (const double(&R)[2] : Rest) Line.push_back({ R[0] * S, R[1] * S });
			Turned(W, O, Line, P.bPlainest ? 6 : 8, false, false, Inside, Ink, [](double, int) { return true; });
			if (Lod != 0) return;
			// (slits up its stair, the doors onto its galleries, the crescent on its cap)
			for (int K = 0; K < 8; ++K)
			{
				const double A = 2.0 * Pi * (K + 0.5) / 8.0;
				const V3d N{ std::cos(A), std::sin(A), 0.0 }, U = Cross3(Up, N);
				const double Z = K % 2 == 0 ? 13.0 * S + 0.55 * K : 21.2 * S, R = K % 2 == 0 ? 1.44 * S : 1.09 * S;
				Block(W, O + N * R, U, N * -1.0, Up, -0.14, 0.14, -0.04, 0.1, Z, Z + (K % 2 == 0 ? 1.1 : 1.7), false, [&](const V3d&, const V3d&) { return Dark; });
			}
			Beam(W, O + V3d{ 0, 0, High }, O + V3d{ 0, 0, High + 1.3 }, 0.07, Rgb(112, 96, 62));
			Turned(W, O + V3d{ 0, 0, High + 0.5 }, { { 0.0, 0.0 }, { 0.17, 0.15 }, { 0.0, 0.32 } }, 8, true, false, Inside, [&](const V3d&, const V3d&) { return Rgb(122, 104, 66); }, [](double, int) { return true; });
		}

		/**
		 * A mosque: its prayer hall's walls with stepped teeth along their heads, the tall gateway on its street, a dome on its
		 * drum. The city's great one (24 m square) with two minarets, one of them shot off halfway, a shell through its dome;
		 * a quarter's own (13 m), with one, whole.
		 */
		void Mosque(Writer& W, const Paints& P, uint64_t Key, int Lod, bool bGreat, bool bSquare)
		{
			const V3d Up{ 0, 0, 1 }, Ax{ 1, 0, 0 }, Ay{ 0, 1, 0 };
			Paints Q = P;
			const Tone Stone = MosqueStone(P), Dark = Rgb(46, 39, 32), Inside = Varied(P.Core, 0.6, 0.0);
			for (int K = 0; K < 3; ++K) Q.Face[K] = Varied(Stone, 1.0 - 0.03 * K, 0.0);
			Q.bPlaster = P.bPlaster && !P.bMud;
			const double S = bGreat ? 21.0 : 12.0, H2 = 0.5 * S;
			const int Storeys = bGreat ? 2 : 1;
			const double High = EavesOf(Storeys) + 0.7, Roof = High - 0.75;
			Mason M(W, Q);
			for (int Side = 0; Side < 4; ++Side)
			{
				WallLay L;
				switch (Side)
				{
				case 0: L.A = { -H2, -H2, 0 }; L.T = { 1, 0, 0 }; L.Out = { 0, -1, 0 }; break;
				case 1: L.A = { H2, -H2, 0 }; L.T = { 0, 1, 0 }; L.Out = { 1, 0, 0 }; break;
				case 2: L.A = { H2, H2, 0 }; L.T = { -1, 0, 0 }; L.Out = { 0, 1, 0 }; break;
				default: L.A = { -H2, H2, 0 }; L.T = { 0, -1, 0 }; L.Out = { -1, 0, 0 }; break;
				}
				L.Len = S;
				L.Storeys = Storeys;
				L.Bays = bGreat ? 5 : 3;
				L.Thick = 0.7;
				if (Side % 2 == 1) L.Skip = L.Thick;
				L.Face = Side % 3;
				L.Key = Key ^ static_cast<uint64_t>(0xE10 + Side);
				L.Lod = Lod;
				L.bShut = true;
				if (bGreat && Side == 1) L.Holes.push_back({ 0.34 * S, 4.4, 1.7, 1.5 });
				M.Build(L);
				// (the teeth along its head, each two steps)
				if (P.bPlainest) continue;
				const int Teeth = static_cast<int>(S / (Lod == 0 ? 1.35 : 2.7));
				for (int T = 0; T < Teeth; ++T)
				{
					if (bGreat && Unit(Hash(Key, 0xE20, static_cast<uint64_t>(Side * 64 + T))) < 0.12) continue;
					const double Wide = S / Teeth;
					const V3d O = L.A + L.T * ((T + 0.5) * Wide) + Up * High;
					const auto Ink = [&](const V3d&, const V3d& Nn) { return Varied(Stone, Nn.Z > 0.5 ? 1.02 : 0.95, 0.0); };
					Block(W, O, L.T, L.Out * -1.0, Up, -0.38 * Wide, 0.38 * Wide, 0.02, 0.4, -0.02, 0.5, false, Ink);
					if (Lod == 0) Block(W, O, L.T, L.Out * -1.0, Up, -0.2 * Wide, 0.2 * Wide, 0.02, 0.4, 0.5, 0.95, false, Ink);
				}
			}
			// The gateway: higher than the wall, its deep niche and the door in it.
			{
				const double Half = bGreat ? 3.0 : 1.9, Tall = High + (bGreat ? 2.6 : 1.7), Out = 1.1, Open = 0.6 * Half, Head = Tall - 0.32 * Tall;
				const V3d O{ bGreat ? -0.18 * S : 0.0, -H2, 0.0 };
				const auto Ink = [&](const V3d& A, const V3d& Nn) {
					const double Row = std::fmod(std::floor((A.Z + 40.0) / 0.9), 2.0);
					return Varied(Stone, (Row > 0.5 ? 0.9 : 1.02) * (Nn.Z > 0.5 ? 1.02 : 1.0), 0.0);
				};
				const int Rows = Lod == 0 ? static_cast<int>(Head / 0.9) : 1;
				for (const double Sd : { -1.0, 1.0 })
					for (int K = 0; K < Rows; ++K)
						Block(W, O, Ax, Ay, Up, Sd < 0.0 ? -Half : Open, Sd < 0.0 ? -Open : Half, -Out, 0.0, K == 0 ? -WallsDown : Head * K / Rows, Head * (K + 1) / Rows, false, Ink);
				Block(W, O, Ax, Ay, Up, -Half, Half, -Out, 0.5, Head, Tall, true, Ink);
				Block(W, O, Ax, Ay, Up, -Open, Open, -0.12, -0.1, 0.0, Head, false, [&](const V3d& A, const V3d&) { return Varied(Stone, 0.5 + 0.12 * Smooth(0.6 * Head, 0.0, A.Z), 0.0); });
				Block(W, O, Ax, Ay, Up, -0.55 * Open, 0.55 * Open, -0.2, -0.12, 0.0, 0.62 * Head, false, [&](const V3d&, const V3d&) { return Rgb(84, 60, 42); });
				if (Lod <= 1) Block(W, O, Ax, Ay, Up, -Open - 0.3, Open + 0.3, -Out - 0.7, -Out, -WallsDown, 0.18, false, [&](const V3d&, const V3d&) { return Varied(Stone, 0.92, 0.0); });
			}
			// Its roof, and the dome on its drum.
			const double DX = 0.0, DY = 0.12 * S;
			{
				const int N = Lod == 0 ? 8 : Lod == 1 ? 4 : 1;
				const double E = H2 - 0.35;
				for (int J = 0; J < N; ++J)
					for (int I = 0; I < N; ++I)
					{
						const double X0 = -E + 2.0 * E * I / N, X1 = -E + 2.0 * E * (I + 1) / N, Y0 = -E + 2.0 * E * J / N, Y1 = -E + 2.0 * E * (J + 1) / N;
						const auto Put = [&](double X, double Y) { return W.Vert(X, Y, Roof, 0, 0, 1, Varied(P.Roof, 0.98 + 0.08 * Noise(X / 2.6, Y / 2.1, Key), 0.0)); };
						const uint32_t A = Put(X0, Y0), B = Put(X1, Y0), C = Put(X1, Y1), D = Put(X0, Y1);
						W.Tri(A, B, C);
						W.Tri(A, C, D);
					}
			}
			const double R = bGreat ? 4.7 : 2.7, Drum = bGreat ? 3.2 : 1.7;
			const int Round = Lod == 0 ? 28 : Lod == 1 ? 16 : 10;
			const V3d C{ DX, DY, Roof };
			const auto Ribbed = [&](const V3d& A, const V3d&) {
				// (ribs down its skin, the hollows between them in shade; bird lime and dust on its crown)
				const double Az = std::atan2(A.Y - DY, A.X - DX);
				const int Rib = static_cast<int>(std::lround((Az + Pi) / (2.0 * Pi) * Round));
				return Varied(Stone, (Lod == 0 && Rib % 2 ? 0.86 : 1.0) * (0.97 + 0.08 * Noise(Az * 2.0, A.Z / 1.5, Key)), 0.0);
			};
			const auto All = [](double, int) { return true; };
			Turned(W, C, { { 1.12 * R, 0.0 }, { 1.12 * R, 0.34 * Drum }, { 1.03 * R, 0.4 * Drum }, { 1.03 * R, 0.94 * Drum }, { 1.09 * R, Drum } }, Lod == 0 ? 16 : 8, false, false, Inside, [&](const V3d& A, const V3d&) { return Varied(Stone, 0.95 + 0.05 * Noise(A.X, A.Y + A.Z, Key), 0.0); }, All);
			if (Lod <= 1)
				for (int K = 0; K < 8; ++K)
				{
					const double A = 2.0 * Pi * (K + 0.5) / 8.0;
					const V3d N{ std::cos(A), std::sin(A), 0.0 }, U = Cross3(Up, N);
					Block(W, C + N * (1.03 * R * (Lod == 0 ? 0.985 : 0.93)), U, N * -1.0, Up, -0.3, 0.3, -0.06, 0.1, 0.48 * Drum, 0.86 * Drum, false, [&](const V3d&, const V3d&) { return Dark; });
				}
			const double Line[9][2] = { { 1.0, 0.0 }, { 1.05, 0.16 }, { 1.04, 0.36 }, { 0.97, 0.58 }, { 0.84, 0.8 }, { 0.65, 1.0 }, { 0.42, 1.18 }, { 0.18, 1.32 }, { 0.0, 1.42 } };
			std::vector<std::pair<double, double>> Dome;
			for (const double(&T)[2] : Line) Dome.push_back({ T[0] * R, Drum + T[1] * R });
			const double From = 2.0 * Pi * Unit(Hash(Key, 0xE31));
			Turned(W, C, Dome, Round, true, bGreat && Lod <= 1, Inside, Ribbed, [&](double A, int K) {
				if (!bGreat || Lod >= 2) return true;
				const double Da = std::remainder(A - From, 2.0 * Pi) * (1.0 - 0.09 * K), Dk = (K - 3.6) * 0.21;
				return std::hypot(Da, Dk) > 0.52 + 0.2 * (Unit(Hash(Key ^ 0xE32, static_cast<uint64_t>(std::lround(A * 40.0)), static_cast<uint64_t>(K))) - 0.5);
			});
			if (bGreat && Lod >= 2) TornPatch(W, C + V3d{ 0.99 * R * std::cos(From), 0.99 * R * std::sin(From), Drum + 0.7 * R }, V3d{ -std::sin(From), std::cos(From), 0.0 } * (0.45 * R), V3d{ -0.45 * std::cos(From), -0.45 * std::sin(From), 0.9 } * (0.42 * R), Norm3(V3d{ std::cos(From), std::sin(From), 0.4 }), Mixed(Inside, P.Soot, 0.5), Key ^ 0xE33);
			if (Lod == 0) Beam(W, C + Up * (Drum + 1.4 * R), C + Up * (Drum + 1.4 * R + 1.2), 0.07, Rgb(112, 96, 62));
			// Its minarets at the corners of its front.
			const double At = H2 - 0.3;
			Minaret(W, P, V3d{ At, -At, 0.0 }, bGreat ? 33.0 : 20.0, 0.0, bSquare, Key ^ 0xE41, Lod);
			if (bGreat)
			{
				Minaret(W, P, V3d{ -At, -At, 0.0 }, 33.0, 15.5, bSquare, Key ^ 0xE42, Lod);
				Heap(W, -At - 1.0, -At - 1.6, 3.0, 2.2, 1.5, Key ^ 0xE43, P, Lod, 26, 1, WallsDown);
			}
		}

		/** A date palm the shells have been at: its trunk ringed with the stubs of old fronds, its crown shot away or hanging dead
		 * and brown; a stump: snapped at a man's height, splintered. */
		void TornPalm(Writer& W, uint64_t Key, int Lod, bool bStump)
		{
			const Tone Bark = Rgb(128, 107, 82), Raw = Rgb(176, 150, 108), Dead = Rgb(142, 119, 80);
			const double High = bStump ? 1.5 : 6.6, LeanX = bStump ? 0.05 : 0.5;
			constexpr int Rings = 15;
			V3d At[Rings];
			double Rad[Rings];
			const int N = Lod == 0 ? Rings : 6;
			auto Mid = [&](double T) { return V3d{ LeanX * T * T, 0.12 * std::sin(3.0 * T), -0.35 + (High + 0.35) * T }; };
			for (int K = 0; K < N; ++K)
			{
				const double T = static_cast<double>(K) / (N - 1);
				At[K] = Mid(T);
				Rad[K] = (0.27 - 0.07 * T + (K == 0 ? 0.08 : 0.0)) * (Lod == 0 && K % 2 ? 1.1 : 0.97);
			}
			Rod(W, At, Rad, N, Lod == 0 ? 9 : 6, Bark);
			const V3d Top = Mid(1.0);
			const int Splinters = Lod == 0 ? 9 : 5;
			for (int K = 0; K < Splinters; ++K)
			{
				const double A = 2.0 * Pi * K / Splinters, L = 0.18 + 0.5 * Unit(Hash(Key, 3, static_cast<uint64_t>(K)));
				W.Blade(Top.X + 0.13 * std::cos(A), Top.Y + 0.13 * std::sin(A), Top.Z - 0.05, Top.X + 0.2 * std::cos(A), Top.Y + 0.2 * std::sin(A), Top.Z + L, 0.13, Varied(Bark, 0.9, 0.0), Raw);
			}
			W.Bead(Top.X, Top.Y, Top.Z - 0.02, 0.19, 0.06, Raw, Bark);
			if (bStump) return;
			// (what is left of its crown: broken fronds hanging down the trunk, one or two still held out)
			const int Fronds = Lod >= 2 ? 4 : 7;
			for (int K = 0; K < Fronds; ++K)
			{
				const uint64_t H = Hash(Key, 5, static_cast<uint64_t>(K));
				const double A = 2.0 * Pi * (K + 0.6 * Unit(H)) / Fronds, Ca = std::cos(A), Sa = std::sin(A), Long = 1.5 + 1.5 * Unit(Hash(H, 1));
				const bool bUp = K % 3 == 0;
				const Tone C = Varied(Dead, 0.8 + 0.4 * Unit(Hash(H, 2)), 0.0);
				V3d Was = Top + V3d{ 0.12 * Ca, 0.12 * Sa, -0.12 };
				double Tilt = bUp ? 0.9 : 0.35;
				const int Steps = Lod == 0 ? 7 : 3;
				for (int J = 0; J < Steps; ++J)
				{
					Tilt -= (bUp ? 1.4 : 3.4) / Steps * (1.2 - 0.5 * J / Steps);
					Tilt = std::max(Tilt, -1.45);
					const double Step = Long / Steps;
					const V3d Now = Was + V3d{ Step * std::cos(Tilt) * Ca, Step * std::cos(Tilt) * Sa, Step * std::sin(Tilt) };
					if (Lod <= 1) Beam(W, Was, Now, 0.035, C);
					for (const double Sd : { -1.0, 1.0 })
					{
						const double Reach = (Lod == 0 ? 0.42 : 0.5) * (1.0 - 0.4 * J / Steps);
						W.Blade(Was.X, Was.Y, Was.Z, Now.X - Sd * Sa * Reach, Now.Y + Sd * Ca * Reach, Now.Z - 0.3 * Reach, Lod == 0 ? 0.09 : 0.24, C, Varied(C, 1.12, 0.0));
						if (Lod == 0) W.Blade(0.5 * (Was.X + Now.X), 0.5 * (Was.Y + Now.Y), 0.5 * (Was.Z + Now.Z), Now.X - Sd * Sa * 0.8 * Reach + 0.1 * Ca, Now.Y + Sd * Ca * 0.8 * Reach + 0.1 * Sa, Now.Z - 0.42 * Reach, 0.07, C, Varied(C, 0.9, 0.0));
					}
					Was = Now;
				}
			}
		}

		/** The landmark station: a hall 54 by 30 m under iron arches, the glass gone, the end screen's frame standing, a
		 * clock tower at its front. Along x, its front at -x. */
		void Station(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			const double L = 54.0, D = 30.0, Wall = 9.0, Arch = 9.0;
			Paints Q = P;
			if (Lod == 2 && !P.bWindowsFar)
			{
				Plain(W, -0.5 * L, 0.5 * L, -0.5 * D, 0.5 * D, -WallsDown, Wall, Mixed(P.Face[0], Rgb(60, 56, 52), 0.2), Mixed(P.Dust, P.Roof, 0.4));
				Plain(W, -0.5 * L - 6.0, -0.5 * L, -3.5, 3.5, -WallsDown, 30.0, Mixed(P.Trim, Rgb(60, 56, 52), 0.2), P.Roof);
				return;
			}
			Mason M(W, Q);
			Rng R(Key ^ 0x57A7);
			for (int Side = -1; Side <= 1; Side += 2)
			{
				WallLay Lw;
				Lw.A = Side < 0 ? V3d{ -0.5 * L, -0.5 * D, 0 } : V3d{ 0.5 * L, 0.5 * D, 0 };
				Lw.T = Side < 0 ? V3d{ 1, 0, 0 } : V3d{ -1, 0, 0 };
				Lw.Out = { 0, static_cast<double>(Side), 0 };
				Lw.Len = L;
				Lw.Storeys = 2;
				Lw.Bays = 9;
				Lw.Thick = 0.7;
				Lw.Face = Side < 0 ? 0 : 2;
				Lw.Key = Key ^ static_cast<uint64_t>(0x5710 + Side + 1);
				Lw.Lod = Lod;
				Lw.Rag = 0.3;
				for (int I = 0; I <= 12; ++I)
				{
					const double U = Unit(Hash(Lw.Key, static_cast<uint64_t>(I)));
					Lw.Top.push_back({ L * I / 12.0, Wall - (U < 0.25 ? R.Range(1.0, 4.0) : 0.0) });
				}
				M.Build(Lw);
			}
			// the arches: iron ribs across the depth every 6 m, a few fallen
			const int Ribs = Lod == 0 ? 10 : 5, Segs = Lod == 0 ? 10 : 6;
			for (int K = 0; K <= Ribs; ++K)
			{
				const double X = -0.5 * L + L * K / Ribs;
				if (Unit(Hash(Key ^ 0x57A0, static_cast<uint64_t>(K))) < 0.2) continue;
				for (int J = 0; J < Segs; ++J)
				{
					const double A0 = Pi * J / Segs, A1 = Pi * (J + 1) / Segs;
					const V3d P0{ X, -0.5 * D * std::cos(A0), Wall + Arch * std::sin(A0) }, P1{ X, -0.5 * D * std::cos(A1), Wall + Arch * std::sin(A1) };
					Beam(W, P0, P1, 0.3, Rgb(64, 60, 58));
				}
			}
			// the purlins along it, a few, and the front screen's frame
			for (int J = 1; J < 6; ++J)
			{
				const double A = Pi * J / 6.0;
				if (Unit(Hash(Key ^ 0x57A1, static_cast<uint64_t>(J))) < 0.35) continue;
				Beam(W, V3d{ -0.5 * L, -0.5 * D * std::cos(A), Wall + Arch * std::sin(A) }, V3d{ 0.5 * L, -0.5 * D * std::cos(A), Wall + Arch * std::sin(A) }, 0.2, Rgb(70, 66, 62));
			}
			// the clock tower at the front
			for (int Side = 0; Side < 4; ++Side)
			{
				WallLay Lw;
				const double X0 = -0.5 * L - 6.5, X1 = -0.5 * L + 0.5, Y0 = -3.5, Y1 = 3.5;
				switch (Side)
				{
				case 0: Lw.A = { X0, Y0, 0 }; Lw.T = { 1, 0, 0 }; Lw.Out = { 0, -1, 0 }; Lw.Len = X1 - X0; break;
				case 1: Lw.A = { X1, Y0, 0 }; Lw.T = { 0, 1, 0 }; Lw.Out = { 1, 0, 0 }; Lw.Len = Y1 - Y0; break;
				case 2: Lw.A = { X1, Y1, 0 }; Lw.T = { -1, 0, 0 }; Lw.Out = { 0, 1, 0 }; Lw.Len = X1 - X0; break;
				default: Lw.A = { X0, Y1, 0 }; Lw.T = { 0, -1, 0 }; Lw.Out = { -1, 0, 0 }; Lw.Len = Y1 - Y0; break;
				}
				Lw.Bays = 0;
				Lw.Thick = 0.8;
				if (Side % 2 == 1) Lw.Skip = Lw.Thick; // (the ends between the long walls)
				Lw.Face = 1;
				Lw.Key = Key ^ static_cast<uint64_t>(0x5720 + Side);
				Lw.Lod = Lod;
				Lw.Top = { { 0.0, 30.0 }, { Lw.Len, 30.0 } };
				Lw.Holes.push_back({ 0.5 * Lw.Len, 26.0, 1.2, 1.2 }); // (the clock's face, gone)
				if (Side == 0 || Side == 3) Lw.Holes.push_back({ 0.5 * Lw.Len, 2.4, 1.4, 2.2 });
				M.Build(Lw);
			}
			Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -0.5 * L, 0.5 * L, -0.5 * D, 0.5 * D, -0.3, 0.04, false,
			      [&](const V3d&, const V3d& Nn) { return Nn.Z > 0.5 ? Mixed(P.Dust, Rgb(70, 66, 60), 0.4) : P.Inner; });
			// (one draw a line: the order of two in one call's arguments is the compiler's, and gcc and clang differ)
			const double HX = R.Range(-10.0, 10.0);
			const double HY = R.Range(-6.0, 6.0);
			Heap(W, HX, HY, 8.0, 6.0, 2.4, Key ^ 0x4EAD, P, Lod, 30, 8);
		}

		/** A facade standing alone, its building gone: 12 m long, three storeys, broken, its windows open to the sky. */
		void LoneWall(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			Mason M(W, P);
			Rng R(Key ^ 0x10E);
			WallLay L;
			L.A = { -6.0, 0.2, 0 };
			L.T = { 1, 0, 0 };
			L.Out = { 0, -1, 0 };
			L.Len = 12.0;
			L.Storeys = 3;
			L.Bays = 3;
			L.Face = static_cast<int>(Key % 3);
			L.Key = Key;
			L.Lod = Lod;
			L.Burnt = { 1, 1, 1 };
			L.Rag = 0.4;
			for (int I = 0; I <= 8; ++I)
			{
				const double U = static_cast<double>(I) / 8.0;
				L.Top.push_back({ 12.0 * U, std::max(1.5, EavesOf(3) * (0.95 - 0.7 * std::fabs(U - 0.35)) + R.Range(-1.0, 1.0)) });
			}
			M.Build(L);
			Heap(W, 0.0, 3.0, 6.5, 3.5, 2.0, Key ^ 0x4EAE, P, Lod, 26, 4, WallsDown);
		}

		/** A tree torn by shellfire: its trunk snapped some metres up, a few broken limbs, a handful of leaves left. */
		void ShellTree(Writer& W, uint64_t Key, int Lod, bool bStump)
		{
			Rng R(Key ^ 0x7EE);
			const Tone Bark = Rgb(84, 74, 62), Raw = Rgb(176, 156, 120), Leaf = Rgb(78, 92, 54);
			const double High = bStump ? R.Range(0.6, 1.4) : R.Range(3.5, 6.5), Rad = bStump ? 0.32 : 0.26;
			const int Round = Lod == 0 ? 7 : 5;
			// the trunk, tapering, its top splintered (the points pulled up and down)
			std::vector<uint32_t> Lo, Hi;
			for (int K = 0; K < Round; ++K)
			{
				const double A = 2.0 * Pi * K / Round, X = std::cos(A), Y = std::sin(A);
				const double Splinter = R.Range(-0.6, 0.8);
				Lo.push_back(W.Vert(X * Rad, Y * Rad, -0.3, X, Y, 0, Bark));
				Hi.push_back(W.Vert(X * Rad * 0.75, Y * Rad * 0.75, High + Splinter, X, Y, 0.2, Mixed(Bark, Raw, 0.6)));
			}
			for (int K = 0; K < Round; ++K)
			{
				W.Tri(Lo[static_cast<size_t>(K)], Lo[static_cast<size_t>((K + 1) % Round)], Hi[static_cast<size_t>((K + 1) % Round)]);
				W.Tri(Lo[static_cast<size_t>(K)], Hi[static_cast<size_t>((K + 1) % Round)], Hi[static_cast<size_t>(K)]);
			}
			const uint32_t Mid = W.Vert(0, 0, High + 0.2, 0, 0, 1, Raw);
			for (int K = 0; K < Round; ++K) W.Tri(Mid, Hi[static_cast<size_t>(K)], Hi[static_cast<size_t>((K + 1) % Round)]);
			if (bStump || Lod == 2) return;
			// limbs and leaves
			const int Limbs = 3 + static_cast<int>(R.Next() * 3.0);
			for (int K = 0; K < Limbs; ++K)
			{
				const double A = R.Range(0.0, 2.0 * Pi), Z = R.Range(0.5, 0.95) * High, Len = R.Range(1.0, 3.2), Lift = R.Range(0.2, 1.0);
				const V3d From{ 0.2 * std::cos(A), 0.2 * std::sin(A), Z };
				const V3d To{ Len * std::cos(A), Len * std::sin(A), Z + Lift * Len };
				Beam(W, From, To, 0.12, Bark);
				if (R.Next() < 0.6)
				{
					const double S = R.Range(0.5, 0.9);
					W.Bead(To.X, To.Y, To.Z + 0.2, S, S * 0.8, Varied(Leaf, 1.1, 0.0), Varied(Leaf, 0.7, 0.0));
				}
			}
		}

		/** A tree torn by shellfire as the war left them (with the trial "wallwork"): a trunk snapped off some metres up, its
		 * head a crown of splinters, raw and pale where it broke; boughs broken short, one or two that still carry their
		 * twigs, one that hangs by its bark; the foot spread into the ground, one side scorched. Leaves (0 to 1) only in
		 * their season, a few ragged sprays on the twigs that are left. A stump: snapped at a man's height or lower, its
		 * broken bough at its foot. */
		void TornTree(Writer& W, uint64_t Key, int Lod, bool bStump, double Leaves, const Tone& Leaf)
		{
			Rng R(Key ^ 0x7043);
			const Tone Bark = Rgb(92, 82, 70), Raw = Rgb(172, 148, 108), Scorch = Rgb(50, 45, 41);
			const int Round = Lod == 0 ? 9 : Lod == 1 ? 7 : 5;
			const double High = bStump ? R.Range(1.0, 1.7) : R.Range(5.0, 6.8), Rad = bStump ? 0.3 : 0.27;
			const double LeanTo = R.Range(0.0, 2.0 * Pi), Lean = bStump ? 0.03 : R.Range(0.03, 0.07), Bent = R.Range(0.0, 2.0 * Pi), Side = R.Range(0.0, 2.0 * Pi);
			// (the trunk's middle and its girth at a height: it leans a little and is not straight)
			auto Heart = [&](double Z) {
				const double U = std::max(0.0, Z) / High;
				return V3d{ Lean * Z * std::cos(LeanTo) + 0.1 * (bStump ? 0.2 : 1.0) * std::sin(2.6 * U) * std::cos(Bent), Lean * Z * std::sin(LeanTo) + 0.1 * (bStump ? 0.2 : 1.0) * std::sin(2.6 * U) * std::sin(Bent), Z };
			};
			auto Girth = [&](double Z) { return Rad * (1.0 - 0.32 * std::clamp(Z / High, 0.0, 1.0)) + 0.17 * std::exp(-std::max(0.0, Z + 0.05) / 0.22); };
			// (its bark at a place round it: scorched on the side the fire was, no two strips of one tone)
			auto Skin = [&](double A, double Z) {
				const double Black = std::clamp(0.75 * std::cos(A - Side) + 0.25 - 0.09 * Z, 0.0, 1.0);
				return Varied(Mixed(Bark, Scorch, 0.8 * Black), 0.86 + 0.28 * Unit(Hash(Key ^ 0xBA2C, static_cast<uint64_t>(std::lround(8.0 * A)), static_cast<uint64_t>(std::lround(3.0 * (Z + 1.0))))), 0.0);
			};
			std::vector<double> Rings = { -0.35, 0.02, 0.16, 0.45 };
			if (Lod < 2) for (int K = 1; K <= (bStump ? 1 : 4); ++K) Rings.push_back(0.45 + (High - 0.45) * K / (bStump ? 1.0 : 4.0));
			else Rings = { -0.35, 0.3, High };
			std::vector<uint32_t> Ring;
			for (const double Z : Rings)
				for (int K = 0; K < Round; ++K)
				{
					const double A = 2.0 * Pi * K / Round;
					// (roots: the foot runs out between its hollows)
					const double Root = Z < 0.2 ? 1.0 + 0.2 * std::sin(3.0 * A + Side) : 1.0 + 0.05 * std::sin(2.0 * A + Bent);
					const V3d O = Heart(Z), N{ std::cos(A), std::sin(A), Z < 0.3 ? 0.35 : 0.04 };
					const V3d M = Norm3(N);
					Ring.push_back(W.Vert(O.X + std::cos(A) * Girth(Z) * Root, O.Y + std::sin(A) * Girth(Z) * Root, Z, M.X, M.Y, M.Z, Skin(A, Z)));
				}
			for (size_t K = 0; K + 1 < Rings.size(); ++K)
				for (int A = 0; A < Round; ++A)
				{
					const size_t N = static_cast<size_t>(Round), I = K * N + static_cast<size_t>(A), J = K * N + static_cast<size_t>((A + 1) % Round);
					W.Tri(Ring[I], Ring[J], Ring[J + N]);
					W.Tri(Ring[I], Ring[J + N], Ring[I + N]);
				}

			// (a splinter: three thin faces from a foot to a point)
			auto Spike = [&](const V3d& Foot, const V3d& Tip, double Wide, const Tone& Low, const Tone& Top) {
				const V3d U = Norm3(Tip - Foot);
				V3d S = Cross3(V3d{ 0, 0, 1 }, U);
				if (Dot3(S, S) < 1e-4) S = V3d{ 1, 0, 0 };
				S = Norm3(S);
				const V3d T = Cross3(U, S);
				V3d C[3];
				for (int K = 0; K < 3; ++K)
				{
					const double A = 2.0 * Pi * K / 3.0 + 0.4;
					C[K] = Foot + S * (Wide * std::cos(A)) + T * (Wide * std::sin(A));
				}
				for (int K = 0; K < 3; ++K)
				{
					const V3d &A = C[K], &B = C[(K + 1) % 3];
					const V3d N = Norm3(Cross3(B - A, Tip - A));
					const uint32_t I = W.Vert(A.X, A.Y, A.Z, N.X, N.Y, N.Z, Low), J = W.Vert(B.X, B.Y, B.Z, N.X, N.Y, N.Z, Low), M = W.Vert(Tip.X, Tip.Y, Tip.Z, N.X, N.Y, N.Z, Top);
					W.Tri(I, J, M);
				}
			};
			const Tone Grain = Wearing(Raw, LandField::OfWood), Dark = Mixed(Raw, Scorch, 0.55);
			// its head: the heart sunk in, dark, and round it splinters, long on the side that tore last
			const V3d Head = Heart(High);
			const double TopR = Girth(High), Tear = R.Range(0.0, 2.0 * Pi);
			const size_t Last = (Rings.size() - 1) * static_cast<size_t>(Round);
			const uint32_t Pith = W.Vert(Head.X, Head.Y, High - 0.12, 0.0, 0.0, 1.0, Dark);
			for (int A = 0; A < Round; ++A) W.Tri(Pith, Ring[Last + static_cast<size_t>(A)], Ring[Last + static_cast<size_t>((A + 1) % Round)]);
			const int Spikes = Lod == 0 ? 9 : Lod == 1 ? 6 : 3;
			for (int K = 0; K < Spikes; ++K)
			{
				const double A = Tear + 2.0 * Pi * (K + R.Range(-0.3, 0.3)) / Spikes, Long = 0.5 + 0.5 * std::cos(A - Tear);
				const double Tall = (0.18 + (bStump ? 0.75 : 1.25) * Long * Long) * R.Range(0.7, 1.15), Out = R.Range(-0.02, 0.1) + 0.06 * Long;
				const V3d Foot{ Head.X + std::cos(A) * TopR * 0.72, Head.Y + std::sin(A) * TopR * 0.72, High - 0.1 };
				Spike(Foot, V3d{ Foot.X + std::cos(A) * Out, Foot.Y + std::sin(A) * Out, High + Tall }, TopR * (0.34 + 0.22 * Long), Varied(Grain, R.Range(0.72, 0.95), 0.0), Varied(Grain, R.Range(0.95, 1.12), 0.0));
			}
			// (strips of bark torn down with it, the wood bare behind them)
			if (Lod == 0)
				for (int K = 0; K < (bStump ? 2 : 3); ++K)
				{
					const double A = Tear + Pi + R.Range(-1.2, 1.2), Z = High - R.Range(0.0, 0.35), Down = R.Range(0.35, 0.9);
					const V3d O = Heart(Z);
					const double X = O.X + std::cos(A) * Girth(Z) * 1.02, Y = O.Y + std::sin(A) * Girth(Z) * 1.02;
					W.Blade(X, Y, Z, X + std::cos(A) * R.Range(0.12, 0.3), Y + std::sin(A) * R.Range(0.12, 0.3), std::max(0.05, Z - Down), 0.09, Skin(A, Z), Varied(Bark, 0.8, 0.0));
				}

			// the boughs: up and out from the trunk, most broken short, their ends splintered; twigs on what is left whole
			auto Spray = [&](const V3d& At, const V3d& To) {
				// (leaves that hang on at a twig's end)
				if (Leaves <= 0.0) return;
				const int Many = static_cast<int>(std::lround((Lod == 0 ? 11.0 : Lod == 1 ? 6.0 : 8.0) * Leaves));
				for (int K = 0; K < Many; ++K)
				{
					const double T = R.Range(0.2, 1.05), A = R.Range(0.0, 2.0 * Pi), L = (Lod == 0 ? 0.17 : Lod == 1 ? 0.26 : 0.4) * R.Range(0.75, 1.3);
					const V3d P = At + (To - At) * T + V3d{ 0.09 * std::cos(A), 0.09 * std::sin(A), R.Range(-0.06, 0.06) };
					W.Blade(P.X, P.Y, P.Z, P.X + L * std::cos(A), P.Y + L * std::sin(A), P.Z + R.Range(-0.16, 0.08), L * 0.62, Varied(Leaf, R.Range(0.7, 0.95), 0.0), Varied(Leaf, R.Range(0.95, 1.25), R.Range(-0.04, 0.08)));
				}
			};
			auto Bough = [&](const V3d& From, double Turn, double Climb, double Long, double Thick, bool bWhole) {
				// (four places along it, each step off the last one's way)
				V3d P[4];
				double T[4];
				P[0] = From;
				T[0] = Thick;
				double A = Turn, E = Climb;
				for (int K = 1; K < 4; ++K)
				{
					P[K] = P[K - 1] + V3d{ std::cos(A) * std::cos(E), std::sin(A) * std::cos(E), std::sin(E) } * (Long / 3.0);
					T[K] = Thick * (bWhole ? 1.0 - 0.26 * K : 1.0 - 0.13 * K);
					A += R.Range(-0.35, 0.35);
					E += R.Range(-0.16, 0.3);
				}
				Rod(W, P, T, 4, Lod == 0 ? 6 : Lod == 1 ? 4 : 3, Varied(Bark, R.Range(0.78, 0.98), 0.0));
				const V3d On = Norm3(P[3] - P[2]);
				if (!bWhole)
				{
					const int Many = Lod == 0 ? 4 : 1;
					for (int K = 0; K < Many; ++K)
					{
						const double B = 2.0 * Pi * K / Many;
						const V3d Off{ 0.5 * T[3] * std::cos(B), 0.5 * T[3] * std::sin(B), 0.35 * T[3] * std::sin(B + 1.0) };
						const V3d Foot = P[3] + (Many > 1 ? Off : V3d{});
						Spike(Foot - On * 0.05, Foot + On * R.Range(0.12, 0.42) + Off * 0.6, T[3] * (Many > 1 ? 0.62 : 1.0), Varied(Grain, 0.85, 0.0), Grain);
					}
					return;
				}
				if (Lod == 2)
				{
					Spray(P[1], P[3]);
					return;
				}
				// (its twigs, forked)
				constexpr int Twigs = 5;
				for (int K = 0; K < Twigs; ++K)
				{
					const double At = 0.45 + 0.55 * (K + 0.6) / Twigs, Q = At * 3.0;
					const int I = std::min(2, static_cast<int>(Q));
					const V3d Foot = P[I] + (P[I + 1] - P[I]) * (Q - I);
					const double B = A + (K % 2 ? 1.0 : -1.0) * R.Range(0.35, 1.0), F = E + R.Range(-0.3, 0.45), L = R.Range(0.55, 1.25) * (1.25 - 0.5 * At);
					V3d Tw[3] = { Foot, Foot + V3d{ std::cos(B) * std::cos(F), std::sin(B) * std::cos(F), std::sin(F) } * (0.5 * L), {} };
					const double B2 = B + R.Range(-0.4, 0.4), F2 = F + R.Range(-0.1, 0.4);
					Tw[2] = Tw[1] + V3d{ std::cos(B2) * std::cos(F2), std::sin(B2) * std::cos(F2), std::sin(F2) } * (0.5 * L);
					const double Th[3] = { T[3] * 0.62, T[3] * 0.4, 0.006 };
					Rod(W, Tw, Th, 3, 3, Varied(Bark, 0.72, 0.0));
					Spray(Tw[1], Tw[2]);
					if (Lod > 0) continue;
					for (int J = 0; J < 2; ++J)
					{
						const double B3 = B2 + (J ? 0.7 : -0.7) * R.Range(0.6, 1.2), F3 = F2 + R.Range(-0.2, 0.4), L3 = L * R.Range(0.22, 0.45);
						const V3d Fine[2] = { Tw[1] + (Tw[2] - Tw[1]) * R.Range(0.1, 0.7), {} };
						const V3d End = Fine[0] + V3d{ std::cos(B3) * std::cos(F3), std::sin(B3) * std::cos(F3), std::sin(F3) } * L3;
						const V3d Pair[2] = { Fine[0], End };
						const double Thin[2] = { 0.011, 0.004 };
						Rod(W, Pair, Thin, 2, 3, Varied(Bark, 0.7, 0.0));
						Spray(Pair[0], Pair[1]);
					}
				}
			};
			if (bStump)
			{
				// (a bough that came down, at its foot, along the street: a tree stands with its x across it)
				if (Lod < 2) Bough(V3d{ 0.42, -0.5, 0.06 }, 0.5 * Pi + R.Range(-0.25, 0.25), 0.02, R.Range(1.4, 2.0), 0.075, false);
				return;
			}
			const int Boughs = Lod == 2 ? 4 : 6;
			const double First = R.Range(0.0, 2.0 * Pi);
			for (int K = 0; K < Boughs; ++K)
			{
				const double Share = (K + 0.5) / Boughs, Z = High * (0.42 + 0.52 * Share), A = First + 2.39996 * K + R.Range(-0.3, 0.3);
				const bool bWhole = K == 1 || K == 3;
				const V3d O = Heart(Z);
				Bough(V3d{ O.X + std::cos(A) * 0.5 * Girth(Z), O.Y + std::sin(A) * 0.5 * Girth(Z), Z }, A, R.Range(0.35, 0.95), bWhole ? R.Range(1.9, 2.9) : R.Range(0.45, 1.6), R.Range(0.075, 0.12) * (1.15 - 0.4 * Share), bWhole);
			}
			if (Lod == 2) return;
			// (one hangs by its bark, down along the trunk)
			const double A = First + 1.1, Z = 0.62 * High;
			const V3d O = Heart(Z);
			Bough(V3d{ O.X + std::cos(A) * (Girth(Z) + 0.12), O.Y + std::sin(A) * (Girth(Z) + 0.12), Z }, A, -1.25, R.Range(1.6, 2.3), 0.06, true);
		}

		/** A street lamp: an iron post 5.5 m, its arm and lantern; bent over where a tank or a blast caught it. */
		void Lamp(Writer& W, const Paints& P, int Lod, bool bBent)
		{
			const Tone Iron = Rgb(56, 58, 58);
			if (P.bWorked && Lod == 0)
			{
				// (cast iron: a stepped foot, a collar, a post that tapers, a swan's neck, an enamelled shade; knocked over, its post
				// bent where it was struck, its lantern on the street)
				const Tone Cast = Mixed(Rgb(66, 66, 62), Rgb(96, 74, 58), 0.25), Shade = Rgb(148, 144, 130);
				const V3d Foot[8] = { { 0, 0, -0.3 }, { 0, 0, 0.12 }, { 0, 0, 0.16 }, { 0, 0, 0.72 }, { 0, 0, 0.78 }, { 0, 0, 0.86 }, { 0, 0, 0.9 }, { 0, 0, 1.3 } };
				const double FootR[8] = { 0.17, 0.17, 0.125, 0.105, 0.13, 0.13, 0.068, 0.062 };
				Rod(W, Foot, FootR, 8, 8, Cast);
				V3d Lamp0, Down;
				if (!bBent)
				{
					const V3d Post[8] = { { 0, 0, 1.3 }, { 0, 0, 3.4 }, { 0, 0, 5.1 }, { 0.05, 0, 5.38 }, { 0.22, 0, 5.6 }, { 0.5, 0, 5.68 }, { 0.8, 0, 5.6 }, { 0.92, 0, 5.42 } };
					const double PostR[8] = { 0.062, 0.05, 0.04, 0.032, 0.028, 0.026, 0.026, 0.026 };
					Rod(W, Post, PostR, 8, 6, Cast);
					// (the bars it is lit and climbed by)
					const V3d Bar[2] = { { 0, -0.3, 4.5 }, { 0, 0.3, 4.5 } };
					Pipe(W, Bar, 2, 0.014, Cast);
					Lamp0 = Post[7];
					Down = V3d{ 0, 0, -1 };
				}
				else
				{
					const V3d Post[8] = { { 0, 0, 1.3 }, { 0.12, 0.02, 1.75 }, { 0.6, 0.06, 2.05 }, { 1.6, 0.16, 1.85 }, { 3.0, 0.3, 1.1 }, { 3.9, 0.42, 0.52 }, { 4.3, 0.55, 0.34 }, { 4.52, 0.72, 0.24 } };
					const double PostR[8] = { 0.062, 0.058, 0.055, 0.05, 0.042, 0.034, 0.028, 0.026 };
					Rod(W, Post, PostR, 8, 6, Cast);
					Lamp0 = Post[7];
					Down = Norm3(V3d{ 0.5, 0.75, -0.35 });
				}
				const V3d Bell[5] = { Lamp0, Lamp0 + Down * 0.05, Lamp0 + Down * 0.1, Lamp0 + Down * 0.2, Lamp0 + Down * 0.205 };
				const double BellR[5] = { 0.03, 0.06, 0.13, 0.21, 0.02 };
				Rod(W, Bell, BellR, 5, 9, Mixed(Shade, Cast, 0.25));
				return;
			}
			if (!bBent)
			{
				Beam(W, V3d{ 0, 0, -0.3 }, V3d{ 0, 0, 5.5 }, 0.14, Iron);
				Beam(W, V3d{ 0, 0, 5.3 }, V3d{ 0.9, 0, 5.5 }, 0.07, Iron);
				W.Box(0.95, 0.0, 5.25, 0.18, 0.18, 0.22, 0.0, Rgb(70, 70, 66));
				Plain(W, -0.22, 0.22, -0.22, 0.22, -0.3, 0.6, Iron, Iron);
				return;
			}
			Beam(W, V3d{ 0, 0, -0.3 }, V3d{ 0, 0, 1.4 }, 0.14, Iron);
			Beam(W, V3d{ 0, 0, 1.4 }, V3d{ 2.6, 0.3, 3.4 }, 0.13, Iron);
			Beam(W, V3d{ 2.6, 0.3, 3.4 }, V3d{ 4.0, 0.5, 2.6 }, 0.12, Iron);
			Plain(W, -0.22, 0.22, -0.22, 0.22, -0.3, 0.6, Iron, Iron);
		}

		/** A burnt-out motor car: its body rusted and black, its glass gone, on its rims. Along x. */
		void Wreck(Writer& W, uint64_t Key, int Lod)
		{
			Rng R(Key ^ 0xC4A);
			const Tone Rust = Rgb(92, 62, 46), Black = Rgb(40, 36, 34), Ash = Rgb(110, 104, 96);
			auto Ink = [&](const V3d& Q, const V3d& N) {
				const double K = 0.5 + 0.5 * Noise(Q.X * 1.3, Q.Y * 1.3 + Q.Z, Key);
				return N.Z > 0.5 ? Mixed(Black, Ash, 0.3 * K) : Mixed(Rust, Black, 0.6 * K);
			};
			const V3d O{}, U{ 1, 0, 0 }, V{ 0, 1, 0 }, Up{ 0, 0, 1 };
			Block(W, O, U, V, Up, -2.1, 2.1, -0.82, 0.82, 0.25, 0.95, true, Ink);
			Block(W, O, U, V, Up, -0.9, 0.9, -0.74, 0.74, 0.95, 1.45, false, Ink);
			if (Lod == 0)
			{
				// (its bonnet sprung, its wheels' rims)
				Block(W, V3d{ 1.4, 0.0, 0.98 }, Norm3(V3d{ 1.0, 0.0, 0.25 }), V, Norm3(V3d{ -0.25, 0.0, 1.0 }), -0.7, 0.7, -0.7, 0.7, 0.0, 0.04, true, Ink);
				for (int K = 0; K < 4; ++K)
				{
					const double X = K < 2 ? -1.35 : 1.35, Y = K % 2 == 0 ? -0.8 : 0.8;
					W.Box(X, Y, 0.3, 0.32, 0.08, 0.3, 0.0, Black);
				}
			}
			(void)R;
		}

		/** A ribbon of wire from A to B, Wide across (along Side), seen from both faces. */
		void Wire(Writer& W, const V3d& A, const V3d& B, const V3d& Side, double Wide, const Tone& C)
		{
			const V3d D = Norm3(B - A);
			const V3d S = Side * (0.5 * Wide);
			V3d N = Norm3(Cross3(D, Side));
			if (N.Z < 0.0) N = N * -1.0;
			const V3d Nl = Norm3(V3d{ N.X, N.Y, std::fabs(N.Z) + 0.5 });
			const V3d Nb = Norm3(V3d{ -N.X, -N.Y, std::fabs(N.Z) + 0.5 });
			const V3d P0 = A - S, P1 = A + S, P2 = B + S, P3 = B - S;
			const uint32_t I0 = W.Vert(P0.X, P0.Y, P0.Z, Nl.X, Nl.Y, Nl.Z, C), I1 = W.Vert(P1.X, P1.Y, P1.Z, Nl.X, Nl.Y, Nl.Z, C);
			const uint32_t I2 = W.Vert(P2.X, P2.Y, P2.Z, Nl.X, Nl.Y, Nl.Z, C), I3 = W.Vert(P3.X, P3.Y, P3.Z, Nl.X, Nl.Y, Nl.Z, C);
			W.Tri(I0, I2, I1);
			W.Tri(I0, I3, I2);
			const uint32_t J0 = W.Vert(P0.X, P0.Y, P0.Z, Nb.X, Nb.Y, Nb.Z, C), J1 = W.Vert(P1.X, P1.Y, P1.Z, Nb.X, Nb.Y, Nb.Z, C);
			const uint32_t J2 = W.Vert(P2.X, P2.Y, P2.Z, Nb.X, Nb.Y, Nb.Z, C), J3 = W.Vert(P3.X, P3.Y, P3.Z, Nb.X, Nb.Y, Nb.Z, C);
			W.Tri(J0, J1, J2);
			W.Tri(J0, J2, J3);
		}

		/** A filled sandbag, its middle at O, lying along U: a pillow of coarse cloth, broad below, its two ends sewn flat;
		 * Sag 0 to 1 how far its middle has sunk between what it lies on. */
		void Sack(Writer& W, const V3d& O, const V3d& U, const V3d& Up, double Long, double Wide, double High, double Sag, uint64_t S, const Tone& Cloth)
		{
			constexpr int Rows = 5, Round = 8;
			static constexpr double Along[Rows] = { -1.0, -0.8, 0.0, 0.8, 1.0 }, Broad[Rows] = { 0.86, 1.0, 1.05, 1.0, 0.86 }, Tall[Rows] = { 0.12, 0.78, 1.0, 0.78, 0.12 };
			const V3d Side = Norm3(Cross3(Up, U));
			const Tone C = Wearing(Cloth, LandField::OfSacking);
			auto Odd = [S](int K) { return Unit(Hash(S, 70, static_cast<uint64_t>(K))) - 0.5; };
			const double Slid = 0.4 * Odd(100);
			uint32_t Id[Rows][Round];
			for (int R = 0; R < Rows; ++R)
				for (int K = 0; K < Round; ++K)
				{
					const double Th = 2.0 * Pi * K / Round, Cs = std::cos(Th), Sn = std::sin(Th);
					const double Px = std::copysign(std::pow(std::fabs(Cs), 0.7), Cs), Pz = Sn > 0.0 ? std::pow(Sn, 0.8) : -0.9 * std::pow(-Sn, 0.5);
					const double Full = Tall[R] * (1.0 + Slid * Along[R]) * (1.0 + 0.12 * Odd(R * Round + K)), Mid = 1.0 - Along[R] * Along[R];
					const bool bEnd = R == 0 || R == Rows - 1;
					const V3d Q = O + U * (0.5 * Long * Along[R]) + Side * (0.5 * Wide * Broad[R] * Px) + Up * (0.5 * High * (Pz * Full - 0.35 * Sag * Mid));
					const V3d N = Norm3(Side * (Px * High) + Up * (Pz * Wide * 0.8) + U * (bEnd ? 0.5 * Along[R] : 0.12 * Along[R]));
					// (dark where the bags lie on one another and at their sewn ends)
					const double Lit = (0.6 + 0.42 * Smooth(-0.8, 0.5, Pz)) * (bEnd ? 0.66 : 1.0) * (1.0 + 0.1 * Odd(50 + R * Round + K));
					Id[R][K] = W.Vert(Q.X, Q.Y, Q.Z, N.X, N.Y, N.Z, Varied(C, Lit, 0.0));
				}
			for (int R = 0; R + 1 < Rows; ++R)
				for (int K = 0; K < Round; ++K)
				{
					const int N = (K + 1) % Round;
					W.Tri(Id[R][K], Id[R][N], Id[R + 1][N]);
					W.Tri(Id[R][K], Id[R + 1][N], Id[R + 1][K]);
				}
			for (int K = 1; K + 1 < Round; ++K)
			{
				W.Tri(Id[0][0], Id[0][K + 1], Id[0][K]);
				W.Tri(Id[Rows - 1][0], Id[Rows - 1][K], Id[Rows - 1][K + 1]);
			}
		}

		/** A length of tramway rail from A to B: its foot, its web, its head worn bright on top. */
		void Rail(Writer& W, const V3d& A, const V3d& B, const Tone& Rust)
		{
			const V3d U = Norm3(B - A), Side = Norm3(Cross3(V3d{ 0, 0, 1 }, U)), Up = Cross3(U, Side);
			const double L = std::sqrt(Dot3(B - A, B - A));
			const Tone Head = Mixed(Rust, Rgb(120, 116, 110), 0.45);
			auto Of = [&](const Tone& C) { return [C](const V3d&, const V3d& N) { return Varied(C, N.Z > 0.3 ? 1.06 : N.Z < -0.3 ? 0.78 : 0.92, 0.0); }; };
			Block(W, A, U, Side, Up, 0.0, L, -0.065, 0.065, -0.08, -0.062, true, Of(Rust));
			Block(W, A, U, Side, Up, 0.0, L, -0.009, 0.009, -0.062, 0.045, true, Of(Varied(Rust, 0.82, 0.0)));
			Block(W, A, U, Side, Up, 0.0, L, -0.032, 0.032, 0.045, 0.08, true, Of(Head));
		}

		/** Barricade as it was built (release 2, "wallwork"): the street's rubble in a bank; along its crown a wall of
		 * sandbags three courses high, laid in bond, with a gap or two to fire through; tram rails and charred beams thrust
		 * out toward -y, doors and a shop's shutter carried out of the houses and leaned on its face. */
		void BarricadeWorked(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			constexpr double RX = 4.6, RY = 1.35, High = 1.25, Down = 1.2;
			const bool bNear = Lod == 0;
			const Mound Pile{ RX, RY, High, Down, Key ^ 0xBA1, bNear };
			Debris(W, 0.0, 0.0, RX, RY, High, Pile.S, P, Lod, 30, 0, Down);
			Rng R(Key ^ 0xBA2);
			const Tone Cloth[3] = { Rgb(124, 113, 90), Rgb(110, 101, 82), Rgb(133, 124, 104) };
			// (the bed the wall stands on: the heap's crown, evened out along it with the spade)
			constexpr double Pitch = 0.56, Wall = -0.28;
			auto Bed = [&](double X) {
				double Sum = 0.0;
				for (int K = -3; K <= 3; ++K) Sum += Pile.Rise(X + 0.3 * K, Wall);
				return Sum / 7.0;
			};
			const int Loop = 4 + static_cast<int>(3.0 * R.Next());
			for (int Row = 0; Row < 3; ++Row)
				for (int K = 0; K < 12 - Row; ++K)
				{
					// (a gap in the second course to fire through, bridged by the third)
					if (Row == 1 && K == Loop) continue;
					if (Row == 2 && (K < 1 || K > 8) && R.Next() < 0.6) continue;
					const double X = (K - 5.5 + 0.5 * Row) * Pitch + R.Range(-0.03, 0.03), Slope = (Bed(X + 0.3) - Bed(X - 0.3)) / 0.6;
					const V3d Way = Norm3(V3d{ 1.0, R.Range(-0.1, 0.1), Slope + R.Range(-0.05, 0.05) });
					const V3d Up = Norm3(Cross3(Way, Norm3(Cross3(V3d{ R.Range(-0.05, 0.05), R.Range(-0.08, 0.08), 1.0 }, Way))));
					Sack(W, V3d{ X, Wall + R.Range(-0.025, 0.025) + 0.03 * Row, Bed(X) + 0.05 + 0.145 * Row }, Way, Up, Pitch + R.Range(0.0, 0.06), 0.34, 0.185, R.Next(), Hash(Key, 0xBA3, static_cast<uint64_t>(Row * 16 + K)),
					     Varied(Mixed(Cloth[K % 3], P.Dust, 0.35 * R.Next()), R.Range(0.86, 1.06), 0.0));
				}
			// (some more laid behind it, a step to fire from)
			for (int K = 0; bNear && K < 5; ++K)
			{
				const double X = -1.3 + 0.62 * K + R.Range(-0.05, 0.05), Y = 0.5 + R.Range(-0.06, 0.06);
				Sack(W, V3d{ X, Y, Pile.Rise(X, Y) + 0.08 }, Norm3(V3d{ 1.0, R.Range(-0.3, 0.3), 0.0 }), V3d{ 0, 0, 1 }, 0.58, 0.34, 0.18, 0.3, Hash(Key, 0xBA4, static_cast<uint64_t>(K)), Varied(Cloth[(K + 1) % 3], R.Range(0.84, 1.0), 0.0));
			}
			// the rails and beams: their butts deep in the heap, their ends breast high over the street
			const Tone Rust = Rgb(92, 72, 58);
			for (int K = 0; K < 5; ++K)
			{
				const double X = -3.6 + 1.8 * K + R.Range(-0.35, 0.35), Lean = R.Range(0.32, 0.72), Long = R.Range(2.2, 3.3), Turn = R.Range(-0.35, 0.35);
				const V3d From{ X, 0.35, Pile.Rise(X, 0.0) - 0.55 }, Way{ std::sin(Turn) * std::cos(Lean), -std::cos(Turn) * std::cos(Lean), std::sin(Lean) };
				if (K % 2 == 0) Rail(W, From, From + Way * Long, Varied(Rust, R.Range(0.8, 1.1), 0.0));
				else Snapped(W, From, From + Way * Long, 0.13, 0.18, Hash(Key, 0xBA5, static_cast<uint64_t>(K)), R.Next() < 0.5 ? P.Char : Mixed(P.Timber, P.Char, 0.35), bNear);
			}
			// two doors and a shutter against its face
			static const Tone Paint[4] = { Rgb(58, 66, 55), Rgb(76, 57, 41), Rgb(84, 78, 67), Rgb(54, 59, 66) };
			for (int K = 0; K < 3; ++K)
			{
				const double X = -2.9 + 2.5 * K + R.Range(-0.5, 0.5), Tall = K == 1 ? 1.35 : 2.0, Wide = K == 1 ? 1.1 : 0.86, Lean = R.Range(0.75, 1.0), Roll = R.Range(-0.3, 0.3);
				const V3d Rise = V3d{ 0.0, std::cos(Lean), std::sin(Lean) }, U = Norm3(V3d{ std::cos(Roll), 0.0, 0.0 } + Rise * std::sin(Roll)), Out = Norm3(Cross3(U, Rise)), V = Cross3(Out, U);
				const V3d Foot{ X, -RY - 0.25, -0.12 };
				const Tone C = Wearing(Mixed(Paint[(K + static_cast<int>(Key % 4)) % 4], P.Dust, 0.14), LandField::OfBoards), Dim = Varied(C, 0.72, 0.0);
				Block(W, Foot, U, V, Out, -0.5 * Wide, 0.5 * Wide, 0.0, Tall, -0.02, 0.02, true, [&](const V3d&, const V3d& N) { return Dot3(N, Out) > 0.5 ? C : Dim; });
				// (its frame, and a rail across, stand proud of its boards)
				if (!bNear) continue;
				const Tone Bar = Wearing(Varied(C, 0.93, 0.0), LandField::OfBeam);
				for (const double Side : { -0.5, 0.5 }) Block(W, Foot, U, V, Out, Side * Wide - (Side > 0.0 ? 0.1 : 0.0), Side * Wide + (Side > 0.0 ? 0.0 : 0.1), 0.0, Tall, 0.02, 0.034, false, [&](const V3d&, const V3d&) { return Varied(C, 0.94, 0.0); });
				for (const double At : { 0.0, 0.46, 1.0 }) Block(W, Foot, U, V, Out, -0.5 * Wide, 0.5 * Wide, At * (Tall - 0.16), At * (Tall - 0.16) + 0.16, 0.02, 0.036, false, [&](const V3d&, const V3d&) { return Bar; });
			}
		}

		/** A barricade across a street: a long heap of rubble and torn-up setts some 9 m along x, sandbags along its crown,
		 * rails and beams thrust out of it toward -y (the side it faces). */
		void Barricade(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			const double RX = 4.6, RY = 1.35, High = 1.55;
			if (P.bWorked && Lod <= 1)
			{
				BarricadeWorked(W, P, Key, Lod);
				return;
			}
			Heap(W, 0.0, 0.0, RX, RY, High, Key ^ 0xBA1, P, Lod, Lod == 0 ? 34 : 0, Lod == 0 ? 3 : 0, Lod <= 1 ? 1.2 : 0.0);
			if (Lod >= 2) return;
			auto Crown = [&](double X, double Y) {
				const double T = std::min(1.0, std::hypot(X / RX, Y / RY));
				return High * (1.0 - T * T * (0.6 + 0.4 * T)) * 0.82;
			};
			// sandbags, two courses along the crown, on its face side, bonded
			const Tone Bag = Rgb(128, 116, 92), BagDim = Rgb(86, 78, 64);
			for (int Row = 0; Row < 2; ++Row)
			{
				const int N = 8 - Row;
				for (int K = 0; K < N; ++K)
				{
					const double X = -3.0 + K * 0.78 + Row * 0.39 + 0.1 * (Unit(Hash(Key, 40u + static_cast<uint64_t>(Row * 20 + K))) - 0.5);
					const double Y = -0.35 + 0.08 * (Unit(Hash(Key, 80u + static_cast<uint64_t>(Row * 20 + K))) - 0.5);
					const double Z = Crown(X, Y) - 0.06 + Row * 0.17;
					Lump(W, X, Y, Z, 0.36, 0.13, Hash(Key, 120u + static_cast<uint64_t>(Row * 20 + K)), Bag, BagDim);
				}
			}
			// rails torn from the tramway and beams, thrust out toward the enemy
			const Tone Steel = Rgb(64, 60, 58);
			for (int K = 0; K < 4; ++K)
			{
				const double X = -3.4 + 2.2 * K + 0.6 * (Unit(Hash(Key, 200u + static_cast<uint64_t>(K))) - 0.5);
				const double Lean = 0.5 + 0.35 * Unit(Hash(Key, 210u + static_cast<uint64_t>(K)));
				const double Reach = 2.0 + 1.0 * Unit(Hash(Key, 220u + static_cast<uint64_t>(K)));
				const V3d From{ X, 0.4, 0.2 };
				const V3d To{ X + 0.4 * (Unit(Hash(Key, 230u + static_cast<uint64_t>(K))) - 0.5), From.Y - Reach * std::cos(Lean), From.Z + Reach * std::sin(Lean) };
				if (K % 2 == 0) Beam(W, From, To, 0.11, Steel);
				else Beam(W, From, To, 0.18, Unit(Hash(Key, 240u + static_cast<uint64_t>(K))) < 0.5 ? P.Char : P.Timber);
			}
		}

		/** A steel hedgehog: three girders 2.4 m long crossed square at their middles, standing on three ends (1.4 m high). */
		void Hedgehog(Writer& W, uint64_t Key)
		{
			const Tone Rust = Mixed(Rgb(92, 66, 50), Rgb(58, 54, 52), 0.4 * Unit(Hash(Key, 1)));
			const double R2 = std::sqrt(2.0), R3 = std::sqrt(3.0), R6 = std::sqrt(6.0), Half = 1.2;
			const V3d Axes[3] = { { 1.0 / R2, 1.0 / R6, 1.0 / R3 }, { -1.0 / R2, 1.0 / R6, 1.0 / R3 }, { 0.0, -2.0 / R6, 1.0 / R3 } };
			const V3d C{ 0.0, 0.0, Half / R3 - 0.03 };
			for (const V3d& A : Axes)
			{
				Beam(W, C - A * Half, C + A * Half, 0.12, Rust);
				// (its flange: an angle iron's second leg)
				Beam(W, C - A * Half + V3d{ 0.0, 0.0, 0.05 }, C + A * Half + V3d{ 0.0, 0.0, 0.05 }, 0.05, Varied(Rust, 0.8, 0.0));
			}
			W.Box(C.X, C.Y, C.Z, 0.16, 0.16, 0.16, 0.4, Varied(Rust, 0.7, 0.0));
		}

		/** A garden's fence of old boards, 4.1 m of it along x: two rails on three posts, boards nailed upright, no two of a
		 * height, some gone for firewood, one or two hanging by a nail; weathered grey, dark where the earth keeps them wet. */
		void GardenFence(Writer& W, uint64_t Key, int Lod)
		{
			constexpr double Half = 2.05;
			const Tone Grey = Rgb(152, 143, 128), Brown = Rgb(122, 105, 84), Damp = Rgb(78, 67, 54);
			auto Board = [&](int K) { return Varied(Mixed(Grey, Brown, Unit(Hash(Key, 300u + static_cast<uint64_t>(K)))), 0.78 + 0.36 * Unit(Hash(Key, 340u + static_cast<uint64_t>(K))), 0.0); };
			if (Lod >= 1)
			{
				// (from afar a few boards together, one tone, daylight between them)
				constexpr int Lumps = 10;
				for (int K = 0; K < Lumps; ++K)
				{
					const uint64_t Of = static_cast<uint64_t>(K);
					if (K == 6) continue;
					const double X0 = -Half + 2.0 * Half * K / Lumps, X1 = X0 + 2.0 * Half / Lumps * (0.7 + 0.2 * Unit(Hash(Key, 390u + Of))), High = 0.92 + 0.36 * Unit(Hash(Key, 380u + Of));
					const Tone C = Varied(Mixed(Grey, Brown, Unit(Hash(Key, 400u + Of))), 0.82 + 0.26 * Unit(Hash(Key, 410u + Of)), 0.0);
					for (const double Face : { -1.0, 1.0 })
					{
						const double A = Face < 0.0 ? X0 : X1, B = Face < 0.0 ? X1 : X0;
						const uint32_t Id[4] = { W.Vert(A, 0.01 * Face, -0.15, 0.0, Face, 0.0, Damp), W.Vert(B, 0.01 * Face, -0.15, 0.0, Face, 0.0, Damp), W.Vert(B, 0.01 * Face, High, 0.0, Face, 0.0, C), W.Vert(A, 0.01 * Face, High, 0.0, Face, 0.0, C) };
						W.Tri(Id[0], Id[1], Id[2]);
						W.Tri(Id[0], Id[2], Id[3]);
					}
				}
				return;
			}
			for (int K = 0; K < 3; ++K)
			{
				const double X = -Half + 0.06 + (Half - 0.06) * K, Lean = 0.06 * (Unit(Hash(Key, 10u + static_cast<uint64_t>(K))) - 0.5);
				Beam(W, V3d{ X, 0.05, -0.35 }, V3d{ X + Lean, 0.05 + Lean, 1.12 + 0.1 * Unit(Hash(Key, 14u + static_cast<uint64_t>(K))) }, 0.1, Varied(Brown, 0.86, 0.0));
			}
			for (int K = 0; K < 2; ++K)
			{
				const double Z = 0.34 + 0.56 * K;
				Beam(W, V3d{ -Half, 0.0, Z + 0.03 * (Unit(Hash(Key, 20u + static_cast<uint64_t>(K))) - 0.5) }, V3d{ Half, 0.0, Z + 0.03 * (Unit(Hash(Key, 24u + static_cast<uint64_t>(K))) - 0.5) }, 0.06, Varied(Brown, 0.95, 0.0));
			}
			constexpr int Boards = 27;
			for (int K = 0; K < Boards; ++K)
			{
				const double Dice = Unit(Hash(Key, 30u + static_cast<uint64_t>(K)));
				if (Dice < 0.13) continue;
				const double X = -Half + (K + 0.5) * 2.0 * Half / Boards, Wide = 0.105 + 0.03 * Unit(Hash(Key, 80u + static_cast<uint64_t>(K)));
				const double High = 1.08 + 0.2 * Unit(Hash(Key, 120u + static_cast<uint64_t>(K))), Tip = Dice > 0.94 ? 0.45 * (Unit(Hash(Key, 160u + static_cast<uint64_t>(K))) - 0.5) : 0.05 * (Unit(Hash(Key, 160u + static_cast<uint64_t>(K))) - 0.5);
				const V3d Up{ std::sin(Tip), 0.0, std::cos(Tip) }, U{ std::cos(Tip), 0.0, -std::sin(Tip) };
				const Tone C = Board(K);
				Block(W, V3d{ X, -0.045, 0.0 }, U, V3d{ 0, 1, 0 }, Up, -0.5 * Wide, 0.5 * Wide, -0.011, 0.011, Tip * Tip > 0.004 ? 0.12 : -0.12, High, false, [&](const V3d& P, const V3d&) { return P.Z < 0.2 ? Mixed(C, Damp, 0.7) : C; });
			}
		}

		/** A yard's wall of mud brick, 4.1 m of it along x and a foot and more thick: its head rounded with mud and level but
		 * for the courses fallen out of it brick by brick, its mud plaster gone in patches from the bricks, its foot eaten in
		 * and damp. (A head that ran up and down from point to point read as the hem of a cloth.) */
		void MudWall(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			constexpr double Half = 2.06, Course = 0.105;
			constexpr int Most = 13;
			const int N = Lod >= 1 ? 6 : Most;
			const Tone Mud = Wearing(Varied(P.Face[0], 0.94, 0.02), P.bWorked ? LandField::OfRender : LandField::OfNone), Brick = P.Core, Damp = Varied(P.Core, 0.72, 0.0);
			const auto Along = [N](int K) { return -Half + 2.0 * Half * K / N; };
			// (how many courses are gone over each brick's length: none at the two ends, or a run of walls would show its joints)
			int Gone[Most] = {};
			for (int K = 0; K < N; ++K)
			{
				const double X = 0.5 * (Along(K) + Along(K + 1)), Hole = Noise(X / 0.95, 9.5, Key);
				if (std::fabs(X) < Half - 0.5 && Hole > 0.2) Gone[K] = Hole > 0.5 ? 3 : Hole > 0.34 ? 2 : 1;
			}
			const auto HeadAt = [&](int K, double X) { return 1.2 + 0.016 * Noise(X / 1.3, 0.5, Key) * Smooth(0.0, 0.5, Half - std::fabs(X)) - Course * Gone[K]; };
			const auto BareAt = [&](double X) { return Smooth(-0.1, 0.4, Noise(X / 0.8, 7.5, Key)); };
			// (across it, from one foot over its head to the other: half the thickness, the share of the height)
			constexpr int Cuts = 10;
			constexpr double Cut[Cuts][2] = { { 0.2, -0.3 }, { 0.17, 0.12 }, { 0.215, 0.3 }, { 0.185, 0.86 }, { 0.12, 0.985 }, { -0.12, 0.985 }, { -0.185, 0.86 }, { -0.215, 0.3 }, { -0.17, 0.12 }, { -0.2, -0.3 } };
			const auto PointAt = [&](int K, double X, int J) {
				const double Head = HeadAt(K, X), Share = Cut[J][1];
				// (a brick's own square shoulder where the head has fallen)
				const double Wide = Gone[K] > 0 && (J == 4 || J == 5) ? (J == 4 ? 0.17 : -0.17) : Cut[J][0];
				return V3d{ X, -Wide, Share < 0.0 ? Share : Head * (Gone[K] > 0 && (J == 3 || J == 6) ? 0.93 : Share) };
			};
			for (int K = 0; K < N; ++K)
			{
				const double X0 = Along(K), X1 = Along(K + 1);
				for (int J = 0; J + 1 < Cuts; ++J)
				{
					const V3d Q[4] = { PointAt(K, X0, J), PointAt(K, X1, J), PointAt(K, X1, J + 1), PointAt(K, X0, J + 1) };
					const int Row[4] = { J, J, J + 1, J + 1 };
					const V3d Face = Norm3(Cross3(Q[1] - Q[0], Q[2] - Q[0]));
					const double Side = J < 4 ? 1.0 : -1.0;
					uint32_t Id[4];
					for (int C = 0; C < 4; ++C)
					{
						// (round over the shoulders where the mud is whole)
						const bool bShoulder = Gone[K] == 0 && Row[C] >= 3 && Row[C] <= 6;
						const V3d Nn = bShoulder ? Norm3(V3d{ 0.0, Row[C] == 3 ? -0.8 : Row[C] == 4 ? -0.35 : Row[C] == 5 ? 0.35 : 0.8, Row[C] == 3 || Row[C] == 6 ? 0.45 : 1.0 }) : Face;
						Tone Ink = Varied(Mud, 0.94 + 0.12 * Noise(Q[C].X / 0.7, Q[C].Z / 0.35 + 3.0 * Side, Key), 0.0);
						Ink = Mixed(Ink, Brick, 0.7 * BareAt(Q[C].X) * Smooth(0.95, 0.35, Q[C].Z));
						if (Gone[K] > 0) Ink = Mixed(Ink, Brick, Row[C] >= 3 && Row[C] <= 6 ? 0.95 : 0.35);
						Ink = Mixed(Ink, Damp, 0.75 * Smooth(0.3, 0.0, Q[C].Z));
						Id[C] = W.Vert(Q[C].X, Q[C].Y, Q[C].Z, Nn.X, Nn.Y, Nn.Z, J == 4 ? Varied(Ink, 0.9, 0.0) : Ink);
					}
					W.Tri(Id[0], Id[1], Id[2]);
					W.Tri(Id[0], Id[2], Id[3]);
				}
			}
			// (the broken ends: each brick's over the next one's head where that lies lower, and the wall's own two, where the
			// next length is gone)
			for (int K = 0; K <= N; ++K)
			{
				const double X = Along(K);
				const double Left = K > 0 ? HeadAt(K - 1, X) : -0.3, Right = K < N ? HeadAt(K, X) : -0.3;
				if (std::fabs(Left - Right) < 1e-6) continue;
				const bool bRight = Right > Left; // (the higher one's end looks left)
				const int Of = bRight ? K : K - 1;
				const double Foot = std::min(Left, Right), Sd = bRight ? -1.0 : 1.0;
				std::vector<uint32_t> Id;
				for (int J = 0; J < Cuts; ++J)
				{
					V3d Q = PointAt(Of, X, J);
					Q.Z = std::max(Q.Z, Foot - 0.02);
					Id.push_back(W.Vert(Q.X, Q.Y, Q.Z, Sd, 0.0, 0.0, Mixed(Varied(Brick, 0.9, 0.0), Damp, Q.Z < 0.2 ? 0.6 : 0.0)));
				}
				for (size_t J = 1; J + 1 < Id.size(); ++J) Sd > 0.0 ? W.Tri(Id[0], Id[J], Id[J + 1]) : W.Tri(Id[0], Id[J + 1], Id[J]);
			}
		}

		/** A garden's hut, 2.4 by 2.0 m, its door toward -y: old boards of any width nailed upright under a sheet of tarred
		 * felt that falls to the back, laths over its seams; the door hung crooked, a pane in one side. */
		void GardenHut(Writer& W, uint64_t Key, int Lod)
		{
			constexpr double HX = 1.2, HY = 1.0, Front = 2.15, Back = 1.75;
			const Tone Grey = Rgb(146, 136, 121), Brown = Rgb(118, 100, 79), Damp = Rgb(76, 65, 52), Tar = Rgb(58, 55, 53), Dark = Rgb(26, 24, 22);
			auto Board = [&](uint64_t K) { return Varied(Mixed(Grey, Brown, Unit(Hash(Key, 500u + K))), 0.76 + 0.36 * Unit(Hash(Key, 600u + K)), 0.0); };
			const V3d Up{ 0, 0, 1 };
			// the walls: a foot in the earth, their heads under the roof's fall
			struct Side
			{
				V3d From, Along;
				double Long;
			};
			const Side Sides[4] = { { { -HX, -HY, 0.0 }, { 1, 0, 0 }, 2.0 * HX }, { { HX, -HY, 0.0 }, { 0, 1, 0 }, 2.0 * HY }, { { HX, HY, 0.0 }, { -1, 0, 0 }, 2.0 * HX }, { { -HX, HY, 0.0 }, { 0, -1, 0 }, 2.0 * HY } };
			auto HeadAt = [&](double Y) { return Front + (Back - Front) * (Y + HY) / (2.0 * HY); };
			uint64_t At = 0;
			for (const Side& S : Sides)
			{
				const V3d Out = Cross3(S.Along, Up);
				double Done = 0.0;
				while (Done < S.Long - 1e-6)
				{
					const double Wide = Lod >= 1 ? S.Long : std::min(S.Long - Done, 0.14 + 0.1 * Unit(Hash(Key, 700u + At)));
					const Tone C = Lod >= 1 ? Varied(Mixed(Grey, Brown, 0.5), 0.86, 0.0) : Board(At);
					const double Proud = Lod >= 1 ? 0.0 : 0.012 * Unit(Hash(Key, 800u + At));
					const V3d A = S.From + S.Along * Done + Out * Proud, B = S.From + S.Along * (Done + Wide - (Lod >= 1 ? 0.0 : 0.006)) + Out * Proud;
					uint32_t Id[4] = { W.Vert(A.X, A.Y, -0.3, Out.X, Out.Y, 0.0, Damp), W.Vert(B.X, B.Y, -0.3, Out.X, Out.Y, 0.0, Damp),
					                   W.Vert(B.X, B.Y, HeadAt(B.Y), Out.X, Out.Y, 0.0, C), W.Vert(A.X, A.Y, HeadAt(A.Y), Out.X, Out.Y, 0.0, C) };
					W.Tri(Id[0], Id[1], Id[2]);
					W.Tri(Id[0], Id[2], Id[3]);
					Done += Wide;
					++At;
				}
			}
			// the roof
			const V3d Fall = Norm3(V3d{ 0.0, 2.0 * HY, Back - Front });
			const V3d Above = Norm3(Cross3(V3d{ 1, 0, 0 }, Fall));
			const double Down = std::hypot(2.0 * HY, Back - Front);
			Block(W, V3d{ 0.0, -HY, Front }, V3d{ 1, 0, 0 }, Fall, Above, -HX - 0.16, HX + 0.16, -0.2, Down + 0.16, 0.0, 0.05, true, [&](const V3d&, const V3d& N) { return N.Z > 0.5 ? Tar : Varied(Brown, 0.7, 0.0); });
			if (Lod >= 1) return;
			for (int K = 0; K < 4; ++K)
			{
				const double X = -HX + 0.05 + (2.0 * HX - 0.1) * K / 3.0;
				Block(W, V3d{ X, -HY, Front }, V3d{ 1, 0, 0 }, Fall, Above, -0.02, 0.02, -0.2, Down + 0.16, 0.05, 0.075, false, [&](const V3d&, const V3d&) { return Varied(Grey, 0.8, 0.0); });
			}
			// the door, ajar on a dark inside, and its ledges; the pane
			Block(W, V3d{ -0.15, -HY - 0.02, 0.0 }, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, Up, -0.42, 0.42, -0.005, 0.0, 0.02, 1.82, false, [&](const V3d&, const V3d&) { return Dark; });
			const V3d Hinge{ -0.57, -HY - 0.03, 0.0 }, Leaf = Norm3(V3d{ 0.93, -0.36, 0.0 }), Face = Cross3(Up, Leaf);
			for (int K = 0; K < 5; ++K)
			{
				const Tone C = Board(200u + static_cast<uint64_t>(K));
				Block(W, Hinge, Leaf, Face, Up, 0.165 * K, 0.165 * K + 0.16, -0.012, 0.012, 0.05, 1.8, false, [&](const V3d&, const V3d&) { return C; });
			}
			for (const double Z : { 0.4, 1.35 })
				Block(W, Hinge, Leaf, Face, Up, 0.02, 0.8, -0.035, -0.012, Z, Z + 0.11, true, [&](const V3d&, const V3d&) { return Varied(Brown, 0.9, 0.0); });
			Block(W, V3d{ HX + 0.015, 0.1, 1.05 }, V3d{ 0, 1, 0 }, V3d{ -1, 0, 0 }, Up, -0.25, 0.25, -0.02, 0.0, 0.0, 0.42, false, [&](const V3d&, const V3d&) { return Dark; });
			for (int K = 0; K < 2; ++K)
				Block(W, V3d{ HX + 0.02, 0.1, 1.05 }, V3d{ 0, 1, 0 }, V3d{ -1, 0, 0 }, Up, K == 0 ? -0.28 : -0.015, K == 0 ? 0.28 : 0.015, -0.035, 0.0, K == 0 ? -0.05 : 0.0, K == 0 ? 0.0 : 0.42, false, [&](const V3d&, const V3d&) { return Varied(Grey, 1.05, 0.0); });
		}

		double R0(uint64_t Key, size_t I) { return Unit(Hash(Key, 0x322, static_cast<uint64_t>(I))) - 0.5; }

		/** A coil of barbed wire some 6 m along x, 0.9 m across, on three iron pickets. */
		void WireCoil(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			const Tone Iron = Rgb(60, 58, 56), Barb = Rgb(88, 78, 68);
			if (P.bWorked && Lod == 0)
			{
				// (as it is: wire a pencil's lead thick in loops a man can't step over, barbs on it; iron pickets screwed in)
				const Tone Rust = Mixed(Barb, Rgb(116, 78, 54), 0.5);
				for (int K = 0; K < 3; ++K)
				{
					V3d At[14];
					double Rad[14];
					for (int I = 0; I < 14; ++I)
					{
						// (three eyes in its length for the strands)
						const double Z = -0.3 + 1.5 * I / 13.0, Eye = I % 4 == 3 ? 0.05 : 0.0;
						At[I] = V3d{ -2.6 + 2.6 * K + 0.04 * Z + Eye, 0.03 * Z + (I % 4 == 2 ? 0.03 : 0.0), Z };
						Rad[I] = 0.011;
					}
					Rod(W, At, Rad, 14, 4, Iron);
				}
				constexpr int Loops = 17, Seg = 18;
				std::vector<V3d> At;
				for (int I = 0; I <= Loops * Seg; ++I)
				{
					const double T = static_cast<double>(I) / Seg, A = 2.0 * Pi * T, Sag = 0.86 + 0.24 * Noise(T * 0.7, 0.5, Key ^ 0x31E), Lean = 0.16 * Noise(T * 0.45, 4.5, Key ^ 0x31F);
					const double Ry = 0.47 * Sag * std::cos(A) * (1.0 + 0.12 * Noise(T * 0.6, 9.5, Key ^ 0x320)), Rz = 0.47 * (0.03 + Sag * (1.0 + std::sin(A)));
					At.push_back(V3d{ -3.0 + 6.0 * T / Loops + Lean * std::sin(A) + 0.05 * Noise(T * 2.1, 2.5, Key ^ 0x321), Ry, Rz });
				}
				for (size_t I = 0; I + 1 < At.size(); ++I)
				{
					const V3d Way = Norm3(At[I + 1] - At[I]);
					Wire(W, At[I], At[I + 1], V3d{ 1.0, 0.0, 0.0 }, 0.009, Rust);
					Wire(W, At[I], At[I + 1], Norm3(Cross3(Way, V3d{ 1.0, 0.0, 0.0 })), 0.009, Rust);
					if (I % 2) continue;
					const V3d Mid = (At[I] + At[I + 1]) * 0.5, Prick = Norm3(Cross3(Way, V3d{ R0(Key, I), R0(Key, I + 5000), 0.4 }));
					Wire(W, Mid - Prick * 0.026, Mid + Prick * 0.026, Way, 0.007, Rust);
				}
				return;
			}
			for (int K = 0; K < 3; ++K)
			{
				const double X = -2.6 + 2.6 * K;
				Beam(W, V3d{ X, 0.0, -0.3 }, V3d{ X + 0.05, 0.03, 1.15 }, 0.04, Iron);
			}
			if (Lod >= 2) return;
			// the coil: a helix round x, its loops sagging and crushed here and there
			const int Loops = 16, Seg = 8;
			const double Long = 6.0, Rad = 0.46;
			V3d Last{};
			for (int I = 0; I <= Loops * Seg; ++I)
			{
				const double T = static_cast<double>(I) / Seg;
				const double A = 2.0 * Pi * T;
				const double Sag = 0.85 + 0.25 * Noise(T * 0.7, 0.5, Key ^ 0x31E);
				const V3d Q{ -0.5 * Long + Long * T / Loops, Rad * Sag * std::cos(A), Rad * (0.05 + Sag * (1.0 + std::sin(A))) };
				if (I > 0) Wire(W, Last, Q, V3d{ 1.0, 0.0, 0.0 }, 0.035, Barb);
				Last = Q;
			}
		}

		/** A tram's pole: an iron mast 8.5 m with its bracket arm over the street (along x), its span wire broken and hanging
		 * to the setts; knocked over to lean, its wire trailing. */
		void TramPole(Writer& W, const Paints& P, uint64_t Key, int Lod, bool bLean)
		{
			const Tone Iron = Rgb(60, 62, 62), Copper = Rgb(70, 74, 66);
			const double Tip = bLean ? 0.42 + 0.25 * Unit(Hash(Key, 2)) : 0.0; // (its lean, from upright)
			const double Way = bLean ? (Unit(Hash(Key, 3)) < 0.5 ? 1.0 : -1.0) : 0.0; // (falling along y, either way)
			auto Bend = [&](const V3d& Q) {
				// (the mast turned about its foot by Tip toward Way y)
				const double C = std::cos(Tip), S = std::sin(Tip);
				return V3d{ Q.X, Q.Y * C + Way * Q.Z * S, Q.Z * C - Way * Q.Y * S };
			};
			if (P.bWorked && Lod == 0)
			{
				// (drawn steel, three lengths one within the other, a cap; its bracket and stay round bars)
				const Tone Steel = Mixed(Iron, Rgb(98, 76, 60), 0.3);
				const V3d Mast[8] = { Bend({ 0, 0, -0.3 }), Bend({ 0, 0, 0.45 }), Bend({ 0, 0, 0.5 }), Bend({ 0, 0, 3.4 }), Bend({ 0, 0, 3.46 }), Bend({ 0, 0, 6.0 }), Bend({ 0, 0, 6.06 }), Bend({ 0, 0, 8.5 }) };
				const double MastR[8] = { 0.19, 0.19, 0.125, 0.12, 0.1, 0.095, 0.075, 0.07 };
				Rod(W, Mast, MastR, 8, 8, Steel);
				const V3d Cap[3] = { Bend({ 0, 0, 8.46 }), Bend({ 0, 0, 8.56 }), Bend({ 0, 0, 8.68 }) };
				const double CapR[3] = { 0.1, 0.1, 0.01 };
				Rod(W, Cap, CapR, 3, 8, Steel);
				const V3d Arm[2] = { Bend({ 0, 0, 7.4 }), Bend({ 3.4, 0, 7.6 }) }, Stay[2] = { Bend({ 0, 0, 8.3 }), Bend({ 2.6, 0, 7.56 }) }, Prop[3] = { Bend({ 0, 0, 6.7 }), Bend({ 0.5, 0, 7.15 }), Bend({ 1.1, 0, 7.46 }) };
				Pipe(W, Arm, 2, 0.034, Steel);
				Pipe(W, Stay, 2, 0.012, Steel);
				Pipe(W, Prop, 3, 0.018, Steel);
			}
			else
			{
				Plain(W, -0.24, 0.24, -0.24, 0.24, -0.3, 0.5, Iron, Iron);
				Beam(W, Bend(V3d{ 0, 0, 0.0 }), Bend(V3d{ 0, 0, 3.0 }), 0.24, Iron);
				Beam(W, Bend(V3d{ 0, 0, 3.0 }), Bend(V3d{ 0, 0, 8.5 }), 0.17, Iron);
				Beam(W, Bend(V3d{ 0, 0, 7.4 }), Bend(V3d{ 3.4, 0, 7.6 }), 0.09, Iron);
				Beam(W, Bend(V3d{ 0, 0, 6.6 }), Bend(V3d{ 2.2, 0, 7.5 }), 0.05, Iron);
			}
			if (Lod >= 2) return;
			// the span wire, broken at the arm's end: hanging in a curve to the setts and lying a few metres along them
			const V3d From = Bend(V3d{ 3.4, 0.0, 7.55 });
			const double Down = std::max(0.3, From.Z);
			const int N = 14;
			V3d Last = From;
			// (worked: a wire a finger thick, bent as one length of it bends)
			const bool bRound = P.bWorked && Lod == 0;
			std::vector<V3d> Hangs{ From };
			for (int K = 1; K <= N; ++K)
			{
				const double T = static_cast<double>(K) / N;
				const double Drift = 1.6 * T * T + 0.4 * Unit(Hash(Key, 10u + static_cast<uint64_t>(K))) * T;
				const V3d Q{ From.X + Drift, From.Y + 0.6 * T * (bLean ? Way : 1.0), std::max(0.03, Down * (1.0 - T) * (1.0 - 0.3 * T)) };
				if (bRound) Hangs.push_back(Q);
				else Wire(W, Last, Q, V3d{ 0.0, 1.0, 0.0 }, 0.03, Copper);
				Last = Q;
			}
			for (int K = 1; K <= 6; ++K)
			{
				const double A = 0.9 * K + 0.6 * Unit(Hash(Key, 40u + static_cast<uint64_t>(K)));
				const V3d Q{ Last.X + 0.7 * std::cos(A), Last.Y + 0.7 * std::sin(A), 0.03 };
				if (bRound) Hangs.push_back(Q);
				else Wire(W, Last, Q, V3d{ 0.0, 0.0, 1.0 }, 0.03, Copper);
				Last = Q;
			}
			if (!bRound) return;
			std::vector<V3d> Curve;
			for (size_t K = 0; K + 1 < Hangs.size(); ++K)
			{
				const V3d &A = Hangs[K == 0 ? 0 : K - 1], &B = Hangs[K], &C = Hangs[K + 1], &D = Hangs[std::min(K + 2, Hangs.size() - 1)];
				for (int I = 0; I < 4; ++I)
				{
					const double T = 0.25 * I, T2 = T * T, T3 = T2 * T;
					V3d Q = A * (0.5 * (-T3 + 2.0 * T2 - T)) + B * (0.5 * (3.0 * T3 - 5.0 * T2 + 2.0)) + C * (0.5 * (-3.0 * T3 + 4.0 * T2 + T)) + D * (0.5 * (T3 - T2));
					Q.Z = std::max(Q.Z, 0.02);
					Curve.push_back(Q);
				}
			}
			Curve.push_back(Hangs.back());
			const std::vector<double> Thin(Curve.size(), 0.009);
			Rod(W, Curve.data(), Thin.data(), static_cast<int>(Curve.size()), 4, Copper);
		}

		/** A burnt-out lorry along x, its cab at +x: its cab's shell, its bed's frame with a few charred boards, its
		 * wheels' rims, all rust and soot. */
		void Lorry(Writer& W, uint64_t Key, int Lod)
		{
			const Tone Rust = Rgb(90, 62, 46), Black = Rgb(38, 35, 33), Ash = Rgb(112, 106, 98);
			auto Ink = [&](const V3d& Q, const V3d& N) {
				const double K = 0.5 + 0.5 * Noise(Q.X * 1.1, Q.Y * 1.1 + Q.Z, Key);
				return N.Z > 0.5 ? Mixed(Black, Ash, 0.3 * K) : Mixed(Rust, Black, 0.55 * K);
			};
			const V3d O{}, U{ 1, 0, 0 }, V{ 0, 1, 0 }, Up{ 0, 0, 1 };
			// the chassis, the bonnet, the cab
			Block(W, O, U, V, Up, -3.2, 3.3, -0.55, 0.55, 0.55, 0.8, true, Ink);
			Block(W, O, U, V, Up, 2.2, 3.4, -0.62, 0.62, 0.8, 1.55, false, Ink);
			if (Lod == 0)
			{
				// (the cab's shell: its posts and roof, its glass and doors gone)
				for (int K = 0; K < 4; ++K)
				{
					const double X = K < 2 ? 1.0 : 2.15, Y = K % 2 == 0 ? -1.0 : 1.0;
					Block(W, V3d{ X, Y, 0.0 }, U, V, Up, -0.05, 0.05, -0.05, 0.05, 0.8, 2.35, false, Ink);
				}
				Block(W, O, U, V, Up, 0.95, 2.2, -1.05, 1.05, 2.3, 2.38, true, Ink);
				Block(W, O, U, V, Up, 0.9, 1.0, -1.05, 1.05, 0.8, 1.6, false, Ink);
				// (the bed: its floor half burnt through, a side board hanging, the boards charred)
				Block(W, O, U, V, Up, -3.3, -1.4, -1.15, 1.15, 0.95, 1.02, true, Ink);
				Block(W, O, U, V, Up, -3.3, 0.8, -1.15, -1.08, 1.0, 1.55, true, Ink);
				Block(W, V3d{ 0.0, 1.15, 1.0 }, U, Norm3(V3d{ 0.0, 0.35, -1.0 }), Norm3(V3d{ 0.0, 1.0, 0.35 }), -3.3, 0.5, 0.0, 0.55, 0.0, 0.05, true, Ink);
				for (int K = 0; K < 6; ++K)
				{
					const double X = K < 2 ? 2.7 : K < 4 ? -1.4 : -2.5, Y = K % 2 == 0 ? -0.98 : 0.98;
					W.Box(X, Y, 0.46, 0.46, 0.1, 0.46, 0.0, Black);
				}
			}
			else
			{
				Block(W, O, U, V, Up, 0.95, 2.2, -1.05, 1.05, 0.8, 2.35, false, Ink);
				Block(W, O, U, V, Up, -3.3, 0.8, -1.15, 1.15, 0.8, 1.5, false, Ink);
			}
		}

		/** A burnt-out tram along x, 11 m: its frame and pillars standing, its roof sagging and holed, its seats' iron, on
		 * its trucks. */
		void Tram(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			const Tone Rust = Rgb(96, 66, 50), Black = Rgb(36, 33, 31), Paint = Rgb(122, 104, 70);
			auto Ink = [&](const V3d& Q, const V3d& N) {
				const double K = 0.5 + 0.5 * Noise(Q.X * 0.6, Q.Z * 1.4, Key ^ 0x7A3);
				const Tone Side = Mixed(Mixed(Paint, Rust, 0.5 + 0.4 * K), Black, Smooth(1.6, 2.6, Q.Z) * 0.6);
				return N.Z > 0.5 ? Mixed(Black, P.Dust, 0.25 * K) : N.Z < -0.5 ? Black : Side;
			};
			const V3d O{}, U{ 1, 0, 0 }, V{ 0, 1, 0 }, Up{ 0, 0, 1 };
			const double HL = 5.5, HW = 1.15;
			// the trucks and the floor, the waist panels below the windows
			Block(W, O, U, V, Up, -3.8, -2.2, -0.8, 0.8, 0.1, 0.7, false, [&](const V3d&, const V3d&) { return Black; });
			Block(W, O, U, V, Up, 2.2, 3.8, -0.8, 0.8, 0.1, 0.7, false, [&](const V3d&, const V3d&) { return Black; });
			Block(W, O, U, V, Up, -HL, HL, -HW, HW, 0.7, 0.85, true, Ink);
			Block(W, O, U, V, Up, -HL, HL, -HW, -HW + 0.06, 0.85, 1.75, false, Ink);
			Block(W, O, U, V, Up, -HL, HL, HW - 0.06, HW, 0.85, 1.75, false, Ink);
			if (Lod >= 2)
			{
				Block(W, O, U, V, Up, -HL, HL, -HW, HW, 1.75, 2.9, false, Ink);
				return;
			}
			// its window pillars, a few bent; the ends' frames
			for (int Side = -1; Side <= 1; Side += 2)
				for (int K = 0; K <= 8; ++K)
				{
					const double X = -HL + 0.1 + (2.0 * HL - 0.2) * K / 8.0;
					const double Bow = 0.12 * (Unit(Hash(Key, 300u + static_cast<uint64_t>(K * 2 + (Side > 0 ? 1 : 0)))) - 0.5);
					Beam(W, V3d{ X, Side * (HW - 0.03), 1.75 }, V3d{ X + Bow, Side * (HW - 0.03 - std::fabs(Bow)), 2.8 }, 0.08, Mixed(Rust, Black, 0.5));
				}
			// the roof: sagging in its middle, burnt through in a run of panels
			const int Panels = 8;
			for (int K = 0; K < Panels; ++K)
			{
				if (Unit(Hash(Key, 400u + static_cast<uint64_t>(K))) < 0.35) continue;
				const double X0 = -HL + 2.0 * HL * K / Panels, X1 = -HL + 2.0 * HL * (K + 1) / Panels;
				const double Sag = 0.25 * std::sin(Pi * (K + 0.5) / Panels);
				Block(W, V3d{ 0.0, 0.0, 2.85 - Sag }, U, V, Up, X0, X1, -HW - 0.05, HW + 0.05, 0.0, 0.05, true, Ink);
			}
			// the seats' iron frames, black
			for (int K = 0; K < 6; ++K)
			{
				const double X = -3.6 + 1.45 * K;
				Beam(W, V3d{ X, -0.9, 1.25 }, V3d{ X, 0.9, 1.25 }, 0.05, Black);
			}
			// the trolley pole, snapped and lying back along the roof
			Beam(W, V3d{ 0.0, 0.0, 2.9 }, V3d{ -3.4, 0.3, 3.3 }, 0.06, Black);
		}

		/**
		 * The same as it lies (release 2, "wallwork"): a bowl of dark wet earth, its lip heaved up in humps, thickest to one
		 * side as a shell that came in at a slant throws it, the street's sand and stones thinning out over the setts; the setts
		 * themselves torn out whole, on end and tipped along the lip, strewn beyond it.
		 */
		void TornStreet(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			const bool bNear = Lod == 0;
			const Tone Wet = Rgb(50, 43, 36), Earth = Rgb(96, 83, 67), Sett = Mixed(Rgb(100, 97, 93), P.Rubble[1], 0.25);
			const double Seed = Unit(Hash(Key, 1)) * 90.0, Lean = 2.0 * Pi * Unit(Hash(Key, 2));
			auto Rim = [&](double Th) { return 1.0 + 0.16 * Noise(1.6 * std::cos(Th) + Seed, 1.6 * std::sin(Th), Key ^ 0xE1) + 0.09 * Noise(4.5 * std::cos(Th), 4.5 * std::sin(Th) + Seed, Key ^ 0xE2); };
			auto Rise = [&](double X, double Y) {
				const double Th = std::atan2(Y, X), D = std::hypot(X, Y) / Rim(Th), Side = 1.0 + 0.45 * std::cos(Th - Lean);
				// (the bowl's wall up to its lip at 1.25 m, and the thrown earth's long slope from there)
				const double Up = D < 1.25 ? Smooth(0.45, 1.25, D) : std::pow(Clamp01((2.75 - D) / 1.5), 1.6);
				const double Humps = 0.75 + 0.5 * Noise01(X / 0.55 + Seed, Y / 0.55, Key ^ 0xE3) + (bNear ? 0.22 * Noise(X / 0.2, Y / 0.2 + Seed, Key ^ 0xE4) : 0.0);
				return 0.02 + 0.34 * Side * Up * Humps - 0.05 * Smooth(2.4, 2.75, D);
			};
			auto Facing = [&](double X, double Y, double E) { return Norm3(V3d{ -(Rise(X + E, Y) - Rise(X - E, Y)) / (2.0 * E), -(Rise(X, Y + E) - Rise(X, Y - E)) / (2.0 * E), 1.0 }); };
			auto Skin = [&](double X, double Y, double D) {
				const double Fleck = Noise01(X / 0.4 + Seed, Y / 0.4, Key ^ 0xE5);
				Tone C = Mixed(Varied(Wet, 0.75 + 0.35 * Fleck, 0.0), Varied(Earth, 0.8 + 0.35 * Fleck, 0.0), Smooth(0.5, 1.35, D));
				C = Mixed(C, Varied(P.Dust, 0.66, 0.0), 0.7 * Smooth(1.5, 2.7, D));
				return Wearing(Mixed(C, P.Char, 0.4 * Smooth(0.55, 0.85, Noise01(X / 0.8, Y / 0.8 + Seed, Key ^ 0xE6)) * Smooth(2.6, 1.6, D)), LandField::OfLoose);
			};
			static constexpr double Fine[8] = { 0.35, 0.7, 1.0, 1.25, 1.55, 1.9, 2.3, 2.75 }, Plain[4] = { 0.75, 1.25, 1.9, 2.75 };
			const int NA = bNear ? 26 : 12, NR = bNear ? 8 : 4;
			const double E = bNear ? 0.08 : 0.25;
			std::vector<uint32_t> Ring;
			{
				const V3d N = Facing(0.0, 0.0, E);
				Ring.push_back(W.Vert(0.0, 0.0, Rise(0.0, 0.0), N.X, N.Y, N.Z, Skin(0.0, 0.0, 0.0)));
			}
			for (int R = 0; R < NR; ++R)
				for (int A = 0; A < NA; ++A)
				{
					const double Th = 2.0 * Pi * (A + 0.5 * (R % 2)) / NA, D = bNear ? Fine[R] : Plain[R], X = D * Rim(Th) * std::cos(Th), Y = D * Rim(Th) * std::sin(Th);
					const V3d N = Facing(X, Y, E);
					Ring.push_back(W.Vert(X, Y, Rise(X, Y), N.X, N.Y, N.Z, Skin(X, Y, D)));
				}
			auto At = [&](int R, int A) { return Ring[static_cast<size_t>(1 + R * NA + ((A % NA) + NA) % NA)]; };
			for (int A = 0; A < NA; ++A) W.Tri(Ring[0], At(0, A), At(0, A + 1));
			for (int R = 0; R + 1 < NR; ++R)
				for (int A = 0; A < NA; ++A)
				{
					// (every second ring is turned half a step)
					if (R % 2)
					{
						W.Tri(At(R, A), At(R + 1, A), At(R + 1, A + 1));
						W.Tri(At(R, A), At(R + 1, A + 1), At(R, A + 1));
					}
					else
					{
						W.Tri(At(R, A), At(R + 1, A), At(R, A + 1));
						W.Tri(At(R, A + 1), At(R + 1, A), At(R + 1, A + 1));
					}
				}
			Rng R(Key ^ 0x5E77);
			for (int K = 0; K < (bNear ? 62 : 12); ++K)
			{
				// (thick on the side it was thrown to, on the lip and just beyond, a few far out on the street)
				const double Th = Lean + (R.Next() < 0.6 ? 1.3 : Pi) * (2.0 * R.Next() - 1.0), D = 1.1 + 2.3 * std::pow(R.Next(), 1.6), X = D * Rim(Th) * std::cos(Th), Y = D * Rim(Th) * std::sin(Th);
				const bool bStreet = D > 2.4;
				const double Tip = bStreet ? 0.12 : 0.9, Turn = R.Range(0.0, 2.0 * Pi);
				Lying L;
				L.Up = Norm3((bStreet ? V3d{ 0.0, 0.0, 1.0 } : Facing(X, Y, 0.15)) + V3d{ R.Range(-Tip, Tip), R.Range(-Tip, Tip), 0.0 });
				L.U = Norm3(Cross3(V3d{ -std::sin(Turn), std::cos(Turn), 0.0 }, L.Up));
				L.V = Cross3(L.Up, L.U);
				L.O = V3d{ X, Y, bStreet ? 0.03 : Rise(X, Y) } + L.Up * R.Range(0.0, 0.05);
				const bool bWhole = R.Next() < 0.65;
				Shard(W, L, bWhole ? 0.085 : 0.05, 0.062, 0.055, bWhole ? 0.14 : 0.4, Hash(Key, 0x5E78, static_cast<uint64_t>(K)), Wearing(Mixed(Varied(Sett, R.Range(0.78, 1.16), 0.0), Earth, 0.55 * R.Next()), LandField::OfHewn));
			}
		}

		/** A shell's strike in a paved street: a shallow hole's dark floor, its ragged lip of earth and broken setts, the
		 * setts thrown out round it (some 5 m across in all). */
		void Strike(Writer& W, const Paints& P, uint64_t Key, int Lod)
		{
			if (P.bWorked && Lod <= 1)
			{
				TornStreet(W, P, Key, Lod);
				return;
			}
			const Tone Floor = Rgb(52, 46, 40), Earth = Rgb(98, 86, 72), Sett = Rgb(92, 88, 84);
			const int Round = Lod == 0 ? 16 : 10;
			// the floor: a fan, dark, darkest at its middle (the hole seen from the street reads as its dark)
			const uint32_t Mid = W.Vert(0.0, 0.0, 0.015, 0, 0, 1, Varied(Floor, 0.8, 0.0));
			std::vector<uint32_t> In, Crest, Out;
			for (int K = 0; K < Round; ++K)
			{
				const double A = 2.0 * Pi * K / Round;
				const double Rg = 0.8 + 0.4 * Unit(Hash(Key, 10u + static_cast<uint64_t>(K)));
				const double C = std::cos(A), S = std::sin(A);
				In.push_back(W.Vert(1.0 * Rg * C, 1.0 * Rg * S, 0.03, -0.6 * C, -0.6 * S, 0.8, Floor));
				Crest.push_back(W.Vert(1.35 * Rg * C, 1.35 * Rg * S, 0.16 + 0.12 * Unit(Hash(Key, 30u + static_cast<uint64_t>(K))), 0.0, 0.0, 1.0, Mixed(Earth, P.Dust, 0.3)));
				Out.push_back(W.Vert(2.1 * Rg * C, 2.1 * Rg * S, -0.02, 0.35 * C, 0.35 * S, 0.94, Mixed(Earth, Sett, 0.5)));
			}
			for (int K = 0; K < Round; ++K)
			{
				const size_t A = static_cast<size_t>(K), B = static_cast<size_t>((K + 1) % Round);
				W.Tri(Mid, In[A], In[B]);
				W.Tri(In[A], Crest[B], In[B]);
				W.Tri(In[A], Crest[A], Crest[B]);
				W.Tri(Crest[A], Out[B], Crest[B]);
				W.Tri(Crest[A], Out[A], Out[B]);
			}
			if (Lod >= 2) return;
			// the setts torn up and thrown, thickest at the lip
			for (int K = 0; K < 34; ++K)
			{
				const double A = 2.0 * Pi * Unit(Hash(Key, 100u + static_cast<uint64_t>(K)));
				const double D = 1.2 + 2.0 * Unit(Hash(Key, 140u + static_cast<uint64_t>(K))) * Unit(Hash(Key, 180u + static_cast<uint64_t>(K)));
				const double Z = D < 1.6 ? 0.18 : 0.06;
				W.Box(D * std::cos(A), D * std::sin(A), Z, 0.09, 0.07, 0.06, A * 2.3, Varied(Sett, 0.85 + 0.3 * Unit(Hash(Key, 220u + static_cast<uint64_t>(K))), 0.0));
			}
			for (int K = 0; K < 5; ++K)
			{
				const double A = 2.0 * Pi * Unit(Hash(Key, 300u + static_cast<uint64_t>(K)));
				Lump(W, 1.4 * std::cos(A), 1.4 * std::sin(A), 0.1, 0.16, 0.12, Hash(Key, 320u + static_cast<uint64_t>(K)), Mixed(Earth, P.Dust, 0.2), Varied(Earth, 0.6, 0.0));
			}
		}

		// ------------------------------------------------------------------ the city itself

		/** The city's streets between its blocks: a grid of its own (the core's old quarter on a tighter one, turned), cut
		 * by the rules' avenues and boulevards (its lanes). */
		struct Grid
		{
			double CX = 0.0, CY = 0.0, Axis = 0.0;
			double PU = 84.0, PV = 62.0, Street = 12.0;
			/** The grid's frame at a place: along (U) and across (V), from its origin. */
			void ToGrid(double X, double Y, double& U, double& V) const
			{
				const double C = std::cos(Axis), S = std::sin(Axis), DX = X - CX, DY = Y - CY;
				U = DX * C + DY * S;
				V = -DX * S + DY * C;
			}
			void ToWorld(double U, double V, double& X, double& Y) const
			{
				const double C = std::cos(Axis), S = std::sin(Axis);
				X = CX + U * C - V * S;
				Y = CY + U * S + V * C;
			}
			/** Metres into the nearest street (positive inside it, its middle the most), else negative: the distance to it. */
			double StreetAt(double X, double Y) const
			{
				double U, V;
				ToGrid(X, Y, U, V);
				const double Mu = U - PU * std::floor(U / PU), Mv = V - PV * std::floor(V / PV);
				const double Du = std::min(Mu, PU - Mu), Dv = std::min(Mv, PV - Mv); // (from the street's middle at 0 and PU)
				return 0.5 * Street - std::min(Du, Dv);
			}
		};

		/**
		 * The ground as the country round a city is let see it (on trial, "outskirts"): what it plants and walls comes to
		 * stand outside the city only, in the city's kit slots after its own, and it builds no farm or village (the rules
		 * hold that land for open).
		 */
		class RoundIt final : public Host
		{
		public:
			/** Within: whether a place, or any within so many metres of it, is the city's. */
			RoundIt(Host& InHost, std::function<bool(double, double, double)> InWithin, std::function<LandField::Base(LandField::Base)> InSlot)
				: On(InHost), Within(std::move(InWithin)), SlotFor(std::move(InSlot)) {}
			double Width() const override { return On.Width(); }
			double Depth() const override { return On.Depth(); }
			double Band() const override { return On.Band(); }
			bool Town(double& X, double& Y, double& R) const override { return On.Town(X, Y, R); }
			double Land(double X, double Y) const override { return On.Land(X, Y); }
			double Top(double X, double Y) const override { return On.Top(X, Y); }
			Spot At(double X, double Y) const override
			{
				Spot S = On.At(X, Y);
				// (the gardens are none of its crops: a yard to it, where it plants nothing)
				if (S.Crop == Gardens && (S.Kind == KField || S.Kind == KOpen))
				{
					S.Kind = KYard;
					S.Crop = -1;
				}
				return S;
			}
			bool Free(double X, double Y, double Room, bool bManMay) const override { return !Within(X, Y, Room + 1.5) && On.Free(X, Y, Room, bManMay); }
			void Plant(LandField::Base B, double X, double Y, double Yaw, double Scale, double ScaleZ, LandField::Rgb8 Tone8) override
			{
				if (Within(X, Y, 1.0)) return;
				const LandField::Base Own = SlotFor(B);
				if (Own != LandField::Base::Count) On.Plant(Own, X, Y, Yaw, Scale, ScaleZ, Tone8);
			}
			bool House(LandField::Base, double, double, double, double, double) override { return false; }
			bool Building(double, double, double, double, double, int, int, int, bool, int) override { return false; }
			bool Church(double, double, double, int) override { return false; }
			void Wall(const std::vector<std::pair<double, double>>& Line, double High, double Thick) override
			{
				std::vector<std::pair<double, double>> Part;
				for (const std::pair<double, double>& P : Line)
				{
					if (!Within(P.first, P.second, 6.0))
					{
						Part.push_back(P);
						continue;
					}
					if (Part.size() > 1) On.Wall(Part, High, Thick);
					Part.clear();
				}
				if (Part.size() > 1) On.Wall(Part, High, Thick);
			}
			void Clear(double X, double Y, double R) override
			{
				if (!Within(X, Y, 0.0)) On.Clear(X, Y, R);
			}
			size_t Lanes() const override { return On.Lanes(); }
			const std::vector<std::pair<double, double>>& LaneLine(size_t K) const override { return On.LaneLine(K); }
			double LaneHalf(size_t K) const override { return On.LaneHalf(K); }
			bool HighRoad(size_t K) const override
			{
				// (it reaches the first houses, and 150 m of it or more lie outside them)
				const std::vector<std::pair<double, double>>& P = On.LaneLine(K);
				double Outside = 0.0;
				bool bReaches = false;
				for (size_t I = 1; I < P.size(); ++I)
				{
					if (Within(P[I].first, P[I].second, 30.0)) bReaches = true;
					else Outside += std::hypot(P[I].first - P[I - 1].first, P[I].second - P[I - 1].second);
				}
				return bReaches && Outside > 150.0;
			}
			uint64_t Seed() const override { return On.Seed() ^ 0xC0A5; }
			void Tally(int, int, int) override {}

		private:
			Host& On;
			std::function<bool(double, double, double)> Within;
			std::function<LandField::Base(LandField::Base)> SlotFor;
		};

#include "LandCityAsia.inl"

		class City final : public Region
		{
		public:
			City(const LandField::Field& F, uint64_t S) : Region(F, S)
			{
				const char* C = ClimateOf(F);
				const bool bHot = std::strcmp(C, "desert") == 0 || std::strcmp(C, "drysouth") == 0 || std::strcmp(C, "jungle") == 0 ||
				                  std::strcmp(C, "monsoon") == 0 || std::strcmp(C, "savanna") == 0;
				// (the style: brick and slate in the north and west, plaster and plank east of the Oder, stone and plaster and
				// tile in the south and wherever the climate is hot)
				// (that line is Europe's: America's towns from the prairies east, down to Dallas and Charleston, and Australia's and
				// New Zealand's are red brick with slate)
				const bool bBrick = (F.Lon > -100.0 && F.Lon < -52.0 && F.Lat > 31.0) || (F.Lon > 112.0 && F.Lat < -26.0);
				Sty = bBrick ? North : bHot || F.Lat < 44.5 ? South : (F.Lon >= 15.0 && F.Lat < 62.0) ? East : North;
				// (in East Asia its streets are LandCityAsia.inl's; what is brick and stone at their heart, the works and the station are
				// the north's, as they were built there: inside "wallwork")
				Whose = F.Tried("wallwork") ? EasternAt(F.Lat, F.Lon) : Eastern::No;
				if (Whose != Eastern::No) Sty = North;
				// (nor is all the west of brick: what stands bare is Britain's and Ireland's, the Low Countries' with French Flanders
				// and the Rhine's mouth, the coast's from Bremen to Holstein, and Denmark's. France and the Alps, Germany from the
				// Rhine to the Oder, Norway and Sweden wear plaster or pale stone in front and show their brick at the party walls)
				else if (Sty == North && !bBrick && F.Tried("wallwork"))
				{
					const bool bIsles = F.Lat > 49.7 && F.Lat < 61.0 && F.Lon > -11.0 && F.Lon < 1.95;
					const bool bLow = F.Lat > 50.3 && F.Lat < 53.0 && F.Lon >= 1.95 && F.Lon < 7.4;
					const bool bCoast = F.Lat >= 52.9 && F.Lat < 57.9 && F.Lon >= 4.0 && F.Lon < 12.8;
					if (!bIsles && !bLow && !bCoast) Sty = East;
				}
				Pt = PaintsOf(Sty);
				// (flat roofs, by the country round it: mud brick and palms on the sand, and in the dry lands east of the Caucasus and
				// in Mexico; limewash about the Mediterranean's south and east, on Crete and Malta and at the Strait)
				const Look Round = F.Tried("outskirts") ? CountryOf(F) : Look::City;
				bSand = Round == Look::Desert && F.Tried("deserthouses");
				const bool bWhite = Round == Look::Med && F.Tried("southhouses") && (F.Lat < 36.5 || (F.Lat < 37.5 && F.Lon < 11.5));
				const bool bAdobe = Round == Look::Dry && F.Tried("deserthouses") && (F.Lon < -90.0 || (F.Lon > 44.0 && F.Lat < 42.5));
				if (bSand || bWhite || bAdobe) Flatten(Pt, bSand || bAdobe);
				// (minarets where the call to prayer was: not in Mexico, Spain, Malta or Greece)
				bMinarets = Pt.bFlat && F.Lon > -20.0 && !(F.Lat > 35.95 && F.Lon < -1.0) && !(bWhite && F.Lat > 34.3 && F.Lon > 11.8 && F.Lon < 29.0);
				Pt.bCoursed = F.Tried("citywalls");
				Pt.bWindowsFar = F.Tried("cityfar");
				if (F.Tried("wallwork")) Work(Pt, Sty);
				if (F.Tried("wallwork") && Whose == Eastern::No) RoofsBy(Pt, Sty, F.Lat, F.Lon);
				bWrecks = F.Tried("citywrecks");
				// (the open ground's grass by the climate: a worn green in the temperate north, straw by the Mediterranean, the
				// east's steppe grass, the tropics' lush)
				if (std::strcmp(C, "desert") == 0) Grass = Rgb(176, 156, 116);
				else if (std::strcmp(C, "drysouth") == 0 || std::strcmp(C, "savanna") == 0) Grass = Rgb(146, 134, 92);
				else if (std::strcmp(C, "jungle") == 0 || std::strcmp(C, "monsoon") == 0) Grass = Rgb(84, 104, 60);
				else if (std::strcmp(C, "steppe") == 0 || std::strcmp(C, "prairie") == 0) Grass = Rgb(132, 124, 82);
				else Grass = Rgb(98, 106, 68);
				if (bSand) Grass = Rgb(168, 147, 108);
				else if (F.SeasonMonth() >= 7 && F.SeasonMonth() <= 9) Grass = Mixed(Grass, Rgb(150, 138, 96), 0.25);
				if (!bSand && (F.SeasonMonth() == 11 || F.SeasonMonth() <= 3)) Grass = Mixed(Grass, Rgb(112, 104, 82), 0.35);
				if (F.FilmTrees()) LeavesTurned = TurnedOf(F, Look::City);
				// the town's middle, its grid's turn, and the landmark's kind
				CX = F.bTown ? F.TownX : 0.5 * F.Width();
				CY = F.bTown ? F.TownY : 0.66 * F.Depth();
				const double Turn = 0.5 * Pi * Unit(Hash(S, 0xA415));
				Main.CX = CX;
				Main.CY = CY;
				Main.Axis = Turn;
				Old.CX = CX + 13.0;
				Old.CY = CY - 7.0;
				Old.Axis = Turn + 0.32 + 0.25 * (Unit(Hash(S, 0xA416)) - 0.5);
				Old.PU = 52.0;
				Old.PV = 44.0;
				Old.Street = 8.5;
				Suburb = Main;
				Suburb.PU = 96.0;
				Suburb.PV = 72.0;
				Suburb.Street = 9.0;
				const double Pick = Unit(Hash(S, 0xA417));
				Mark = Sty == South ? (Pick < 0.55 ? KDome : Pick < 0.8 ? KSpire : KStation) : Sty == East ? (Pick < 0.45 ? KSpire : Pick < 0.8 ? KDome : KStation) : (Pick < 0.65 ? KSpire : KStation);
				if (bMinarets) Mark = Pick < 0.85 ? KDome : KStation;
				if (Whose != Eastern::No) Mark = Pick < 0.6 ? KSpire : Pick < 0.75 ? KDome : KStation;
				if (F.Tried("outskirts")) MakeLand(F, S);
				bYards = Land && F.Tried("yards");
			}
			Look Which() const override { return Look::City; }
			Look Country() const override { return Land ? Land->Which() : Look::City; }

			// ---------------------------------------------------------------- the country round it (on trial, "outskirts")

			/** The country the city stands in, laid round it as every other battle there has it: its fields, woods, roadside trees,
			 * walls and crops, by the climate and the month. (A city's battle opens on some 800 metres of open ground, which was
			 * one worn lawn to the woods.) The land of Normandy and England is LandField's own and no region: the open
			 * farmland's in its place. */
			void MakeLand(const LandField::Field& F, uint64_t S)
			{
				const Look L = CountryOf(F);
				Land = LandScape::Make(L == Look::Bocage || L == Look::Steppe || L == Look::City ? Look::Farmland : L, F, S ^ 0x0C7A);
				if (!Land) return;
				// (its kit in the slots after the city's own, but for its houses, which stand in no city's fields)
				static const char* const Homes[] = { "Izba", "IzbaThatch", "Khata", "BurntChimney", "WellSweep", "Farmhouse", "SlimTower", "FlatRoofHouse", "FlatRoofHouseStone", "FlatRoofHouseTwo",
				                                     "DomeHouse", "Sangar", "Yurt", "Ovoo", "SteppeHut", "ChinaHouse", "Farmyard", "ThatchHouse", "TieredTower", "FarmHouse", "RedBarn", "StaveSilo", "Windmill",
				                                     "CornCrib", "MachineShed", "BrickStore", "FrameChurch", "GrainElevator", "GableHouse", "FalseFront", "NorthHouse", "TownWall", "TownWallShort", "WallTower",
				                                     "CaveFront", "StiltHouse", "StiltHouseTin" };
				for (int K = 0; K < LandField::KitSlots; ++K)
				{
					const char* const Name = Land->KitName(K);
					if (!Name || static_cast<int>(LandKit.size()) + KSlots >= LandField::KitSlots) continue;
					if (std::none_of(std::begin(Homes), std::end(Homes), [Name](const char* H) { return std::strcmp(H, Name) == 0; })) LandKit.push_back(K);
				}
				// how far each of the rules' squares lies from the city: a sweep down and one up
				const size_t N = static_cast<size_t>(std::max(0, Fd.Cols)) * static_cast<size_t>(std::max(0, Fd.Rows));
				if (N == 0) return;
				GapOf.assign(N, 1e4f);
				const float Side = static_cast<float>(Fd.Cell), Slant = Side * 1.41421f;
				auto At = [this](int I, int J) -> float& { return GapOf[static_cast<size_t>(J) * static_cast<size_t>(Fd.Cols) + static_cast<size_t>(I)]; };
				auto Less = [&At, this](int I, int J, int A, int B, float Step) {
					if (A >= 0 && B >= 0 && A < Fd.Cols && B < Fd.Rows) At(I, J) = std::min(At(I, J), At(A, B) + Step);
				};
				for (int J = 0; J < Fd.Rows; ++J)
					for (int I = 0; I < Fd.Cols; ++I)
					{
						if (Quarter((I + 0.5) * Fd.Cell, (J + 0.5) * Fd.Cell) > 0) At(I, J) = 0.0f;
						Less(I, J, I - 1, J, Side);
						Less(I, J, I, J - 1, Side);
						Less(I, J, I - 1, J - 1, Slant);
						Less(I, J, I + 1, J - 1, Slant);
					}
				for (int J = Fd.Rows - 1; J >= 0; --J)
					for (int I = Fd.Cols - 1; I >= 0; --I)
					{
						Less(I, J, I + 1, J, Side);
						Less(I, J, I, J + 1, Side);
						Less(I, J, I + 1, J + 1, Slant);
						Less(I, J, I - 1, J + 1, Slant);
					}
			}
			/** Metres from the city's last square to a place, about (0 in it), read between the rules' squares; beyond the field
			 * a street that reaches its end runs on through the band (Quarter), and the metres count from there. */
			double Gap(double X, double Y) const
			{
				if (GapOf.empty()) return 1e4;
				const double Ex = std::clamp(X, 0.0, Fd.Width()), Ey = std::clamp(Y, 0.0, Fd.Depth());
				const double U = std::clamp(Ex / Fd.Cell - 0.5, 0.0, Fd.Cols - 1.0), V = std::clamp(Ey / Fd.Cell - 0.5, 0.0, Fd.Rows - 1.0);
				const int I = std::min(static_cast<int>(U), std::max(0, Fd.Cols - 2)), J = std::min(static_cast<int>(V), std::max(0, Fd.Rows - 2));
				const int I1 = std::min(I + 1, Fd.Cols - 1), J1 = std::min(J + 1, Fd.Rows - 1);
				auto At = [this](int A, int B) { return static_cast<double>(GapOf[static_cast<size_t>(B) * static_cast<size_t>(Fd.Cols) + static_cast<size_t>(A)]); };
				const double Mean = Lerp(Lerp(At(I, J), At(I1, J), U - I), Lerp(At(I, J1), At(I1, J1), U - I), V - J);
				return std::hypot(std::max(0.0, Mean - 0.5 * Fd.Cell), std::max(0.0, std::hypot(X - Ex, Y - Ey) - Band0));
			}
			/** The city's slot for one of its country's things (its own trees and shrubs the frame's); Count for a thing with none. */
			LandField::Base SlotFor(LandField::Base B) const
			{
				const int K = static_cast<int>(B) - static_cast<int>(LandField::Base::Kit0);
				if (K < 0 || K >= LandField::KitSlots) return B;
				for (size_t Q = 0; Q < LandKit.size(); ++Q)
					if (LandKit[Q] == K) return KitOf(KSlots + static_cast<int>(Q));
				return LandField::Base::Count;
			}
			/** The gardens' own things in the slots after the country's kit, where two are left over (a jungle town has none):
			 * 0 a length of board fence, 1 a hut; -1 for any other slot. */
			int PlotThing(int K) const
			{
				const int First = KSlots + static_cast<int>(LandKit.size()), Which = K - First;
				return Land && First + 2 <= LandField::KitSlots && (Which == 0 || Which == 1) ? Which : -1;
			}
			/** Two more shapes of the torn tree (1, 2) in the slots after those, where any are left; 0 for any other slot. */
			int TornMore(int K) const
			{
				const int First = KSlots + static_cast<int>(LandKit.size()) + 2;
				return Land && Pt.bWorked && !bSand && K < LandField::KitSlots && (K == First || K == First + 1) ? K - First + 1 : 0;
			}
			/** A torn tree or a stump at a place: which of its shapes, turned its own way and grown its own height. (An avenue's
			 * all had one shape and one turn, hanging bough and all.) */
			void PlantTorn(Host& H, bool bStump, double X, double Y, double Yaw, double Size) const
			{
				if (!Pt.bWorked || bSand)
				{
					H.Plant(KitOf(bStump ? KStump : KShellTree), X, Y, Yaw, Size, Size, Tint(1.0, 1.0, 1.0));
					return;
				}
				const uint64_t Here = Hash(Hash(Seed ^ 0x7043ull, static_cast<uint64_t>(std::llround(X * 4.0))), static_cast<uint64_t>(std::llround(Y * 4.0)));
				const int Shape = std::min(2, static_cast<int>(3.0 * Unit(Hash(Here, 1)))), More = KSlots + static_cast<int>(LandKit.size()) + 1 + Shape;
				const double Shade = 0.86 + 0.24 * Unit(Hash(Here, 4));
				H.Plant(KitOf(bStump ? KStump : Shape > 0 && TornMore(More) == Shape ? More : KShellTree), X, Y, Yaw + 2.0 * Pi * Unit(Hash(Here, 2)), Size * (0.85 + 0.35 * Unit(Hash(Here, 5))),
					Size * (bStump ? 0.75 + 0.5 * Unit(Hash(Here, 3)) : 0.72 + 0.5 * Unit(Hash(Here, 3))), Tint(Shade, Shade, Shade));
			}
			/** The country's date palm among the city's slots (the sand's towns), or Count. */
			LandField::Base Palm() const
			{
				for (size_t Q = 0; bSand && Q < LandKit.size(); ++Q)
					if (const char* const Name = Land->KitName(LandKit[Q]); Name && std::strcmp(Name, "DatePalm") == 0) return KitOf(KSlots + static_cast<int>(Q));
				return LandField::Base::Count;
			}
			LandField::Base PlotBase(int Which) const { return KitOf(KSlots + static_cast<int>(LandKit.size()) + Which); }
			/** The country's own slot behind one of the city's, or -1. */
			int LandSlot(int K) const { return K >= KSlots && K - KSlots < static_cast<int>(LandKit.size()) ? LandKit[static_cast<size_t>(K - KSlots)] : -1; }
			LandField::Base ClutOf(int K) const { return ClutterAt(K + (Land ? CountryClut : 0)); }
			/** Whether a place is the country's to paint and to plant, and not the city's. */
			bool Afield(const Spot& S) const { return Land && (Quarter(S.X, S.Y) == 0 || (S.bPlain && (S.Kind == KOpen || S.Kind == KField || S.Kind == KRough))); }

			/**
			 * The gardens at the city's edge: the townsfolk's own plots, a dozen metres wide and some thirty long with a trodden
			 * path round each, in two or three beds, each its own crop. A place's plot and bed, the metres to the bed's edge
			 * (negative on a path) and what grows there.
			 */
			struct Plot
			{
				uint64_t Key = 0;
				double Edge = 0.0;
				int Grows = 0; // 0 grass, 1 dug over, 2 potatoes, 3 cabbages, 4 roots and onions, 5 corn or beans
			};
			/**
			 * The yards of the suburbs' houses (on trial, "yards"): each house stands on its own plot, from a board fence along the
			 * dirt street to the middle of the block, where the plot of the house behind it begins. In front and round the
			 * house a trodden yard with grass at its edges; behind it the kitchen garden, in beds that run away from the street,
			 * grown as the gardens outside the city are; one in five left when its people fled, and gone to weeds. In the frame
			 * of its block (metres from the middles of the two streets at its low corner).
			 */
			struct Home
			{
				uint64_t Key = 0;
				double U0 = 0.0, U1 = 0.0, V0 = 0.0, V1 = 0.0;
				/** The side its street runs on, as the blocks are walked: 0 the low V, 1 the high U, 2 the high V, 3 the low U. */
				int Faces = 0;
				/** Along its street, from the plot's corner: the house's two ends and the gate's middle; and how far in from the
				 * fence its back wall stands. */
				double House0 = 0.0, House1 = 0.0, Gate = 0.0, Back = 0.0;
				bool bLeft = false;
				double Wide() const { return Faces % 2 == 0 ? U1 - U0 : V1 - V0; }
				double Long() const { return Faces % 2 == 0 ? V1 - V0 : U1 - U0; }
				bool Holds(double U, double V) const { return U >= U0 && U < U1 && V >= V0 && V < V1; }
				/** A place of the block as metres along the street's fence and in from it, and back. */
				void Into(double U, double V, double& Along, double& Up) const
				{
					Along = Faces == 0 ? U - U0 : Faces == 1 ? V - V0 : Faces == 2 ? U1 - U : V1 - V;
					Up = Faces == 0 ? V - V0 : Faces == 1 ? U1 - U : Faces == 2 ? V1 - V : U - U0;
				}
				void From(double Along, double Up, double& U, double& V) const
				{
					U = Faces == 0 ? U0 + Along : Faces == 1 ? U1 - Up : Faces == 2 ? U1 - Along : U0 + Up;
					V = Faces == 0 ? V0 + Up : Faces == 1 ? V0 + Along : Faces == 2 ? V1 - Up : V1 - Along;
				}
			};
			/** A house as it was set down beside a suburb's street: its block, the side, its middle along that side (metres from the
			 * low corner's street), its length and how far in from the fence its back wall stands. */
			struct Sited
			{
				int I = 0, J = 0, Side = 0;
				double Mid = 0.0, Long = 0.0, Back = 0.0;
			};
			/** Where the fences stand, from the middle of the street. */
			double FenceAt() const { return 0.5 * Suburb.Street + 0.9; }
			static uint64_t BlockKey(int I, int J) { return static_cast<uint64_t>(static_cast<uint32_t>(I)) << 32 | static_cast<uint32_t>(J); }
			void LayYards(const std::vector<Sited>& Houses)
			{
				std::map<std::pair<int, int>, std::vector<Sited>> Blocks;
				for (const Sited& H : Houses) Blocks[{ H.J, H.I }].push_back(H);
				const double PU = Suburb.PU, PV = Suburb.PV, Edge = FenceAt();
				for (std::pair<const std::pair<int, int>, std::vector<Sited>>& Block : Blocks)
				{
					std::vector<Sited>& All = Block.second;
					std::sort(All.begin(), All.end(), [](const Sited& A, const Sited& B) { return A.Side != B.Side ? A.Side < B.Side : A.Mid < B.Mid; });
					const uint64_t Of = Hash(Seed ^ 0x7A2D, BlockKey(Block.first.second, Block.first.first));
					const size_t First = Steads.size();
					// (the houses on the block's short sides first: their plots cut into the corner ones')
					for (const int Side : { 1, 3, 0, 2 })
						for (size_t K = 0; K < All.size(); ++K)
						{
							const Sited& H = All[K];
							if (H.Side != Side) continue;
							Home One;
							One.Key = Hash(Of, static_cast<uint64_t>(K));
							One.Faces = Side;
							const bool bAlongU = Side % 2 == 0;
							const double End = (bAlongU ? PU : PV) - Edge;
							double A0 = std::max(Edge, H.Mid - 13.0), A1 = std::min(End, H.Mid + 13.0);
							if (A0 - Edge < 5.0) A0 = Edge;
							if (End - A1 < 5.0) A1 = End;
							const Sited* const Low = K > 0 && All[K - 1].Side == Side ? &All[K - 1] : nullptr;
							const Sited* const High = K + 1 < All.size() && All[K + 1].Side == Side ? &All[K + 1] : nullptr;
							if (Low && H.Mid - Low->Mid < 34.0) A0 = 0.5 * (H.Mid - 0.5 * H.Long + Low->Mid + 0.5 * Low->Long);
							if (High && High->Mid - H.Mid < 34.0) A1 = 0.5 * (H.Mid + 0.5 * H.Long + High->Mid - 0.5 * High->Long);
							if (bAlongU)
							{
								One.U0 = A0;
								One.U1 = A1;
								One.V0 = Side == 0 ? Edge : 0.5 * PV;
								One.V1 = Side == 0 ? 0.5 * PV : PV - Edge;
							}
							else
							{
								constexpr double Deep = 25.0;
								One.U0 = Side == 3 ? Edge : PU - Edge - Deep;
								One.U1 = Side == 3 ? Edge + Deep : PU - Edge;
								// (never over a long side's house, nor its back step)
								for (const Sited& Long : All)
								{
									if (Long.Side % 2 != 0 || Long.Mid + 0.5 * Long.Long < One.U0 - 1.0 || Long.Mid - 0.5 * Long.Long > One.U1 + 1.0) continue;
									if (Long.Side == 0) A0 = std::max(A0, Edge + Long.Back + 1.6);
									else A1 = std::min(A1, PV - Edge - Long.Back - 1.6);
								}
								if (A1 - A0 < H.Long + 1.0) continue;
								One.V0 = A0;
								One.V1 = A1;
							}
							const bool bTurned = Side == 2 || Side == 3; // (metres along run from the high corner there)
							const double Mid = bTurned ? A1 - H.Mid : H.Mid - A0;
							One.House0 = Mid - 0.5 * H.Long;
							One.House1 = Mid + 0.5 * H.Long;
							One.Back = H.Back;
							// (the gate on the wider side of the house, for a cart)
							One.Gate = One.House0 > One.Wide() - One.House1 ? std::max(2.2, One.House0 - 2.6) : std::min(One.Wide() - 2.2, One.House1 + 2.6);
							One.bLeft = Unit(Hash(One.Key, 5)) < 0.2;
							Steads.push_back(One);
						}
					SteadsOf[BlockKey(Block.first.second, Block.first.first)] = { static_cast<uint32_t>(First), static_cast<uint32_t>(Steads.size()) };
				}
			}
			/** The yard a place lies in, and where in it; null in the street, on waste ground and outside the suburbs. */
			const Home* HomeAt(double X, double Y, double& Along, double& Up) const
			{
				if (!bYards || SteadsOf.empty()) return nullptr;
				double U, V;
				Suburb.ToGrid(X, Y, U, V);
				const double Fu = std::floor(U / Suburb.PU), Fv = std::floor(V / Suburb.PV);
				const auto Of = SteadsOf.find(BlockKey(static_cast<int>(Fu), static_cast<int>(Fv)));
				if (Of == SteadsOf.end()) return nullptr;
				U -= Fu * Suburb.PU;
				V -= Fv * Suburb.PV;
				for (uint32_t K = Of->second.first; K < Of->second.second; ++K)
					if (Steads[K].Holds(U, V))
					{
						Steads[K].Into(U, V, Along, Up);
						return Quarter(X, Y) == 1 ? &Steads[K] : nullptr;
					}
				return nullptr;
			}
			const Home* HomeAt(const Spot& S, double& Along, double& Up) const { return S.Kind == KVillage && S.bLaid ? HomeAt(S.X, S.Y, Along, Up) : nullptr; }
			/** Whether a suburb's dirt street runs here: metres from its middle (less than nothing on its low side), and whether
			 * another meets it. */
			bool CartWay(double X, double Y, double& Off, bool& bMeets) const
			{
				double U, V;
				Suburb.ToGrid(X, Y, U, V);
				const double Du = U - Suburb.PU * std::round(U / Suburb.PU), Dv = V - Suburb.PV * std::round(V / Suburb.PV);
				Off = std::fabs(Du) < std::fabs(Dv) ? Du : Dv;
				bMeets = std::max(std::fabs(Du), std::fabs(Dv)) < 0.5 * Suburb.Street + 0.4;
				return std::fabs(Off) < FenceAt();
			}
			/**
			 * The carts' ruts for the fields' map: metres from the middle of the street (well past its verge: the map's points
			 * are two metres apart, and beside one that knows nothing of the street a second middle would be read), and
			 * half its cart way's width, nothing where no rut nor verge shows. Where two streets meet, the one along the
			 * blocks runs on through and the other's ruts end in the dust before it.
			 */
			void Ruts(double X, double Y, double& Cart, double& Half) const
			{
				double U, V;
				Suburb.ToGrid(X, Y, U, V);
				const double Du = U - Suburb.PU * std::round(U / Suburb.PU), Dv = V - Suburb.PV * std::round(V / Suburb.PV);
				// (no rut within a point of where the one street's metres give way to the other's: between two points that tell of
				// two streets a middle lies that is neither's)
				const bool bAlong = std::fabs(Dv) < 5.0 || std::fabs(Du) >= 7.9;
				Cart = bAlong ? Dv : Du;
				Half = 0.0;
				if (bAlong ? std::fabs(Dv) < (std::fabs(Du) < 3.4 ? 1.8 : std::fabs(Du) < 10.0 ? 3.0 : 5.2) : std::fabs(Du) < 5.2 && std::fabs(Dv) > 7.0) Half = 2.4;
			}
			/** The kitchen garden behind a suburb's house: its bed at a place, its Edge less than nothing where none is. */
			Plot YardBed(const Home& H, double Along, double Up) const
			{
				constexpr double Path = 0.6;
				Plot B;
				const double From = H.Back + 2.4, Deep = H.Long() - From;
				if (Deep < 5.0 || bSand) // (on the sand a yard is a yard: beaten earth inside its walls)
				{
					B.Edge = -9.0;
					return B;
				}
				// (up to four beds side by side, no two of a width)
				const int Beds = std::clamp(static_cast<int>(std::lround(H.Wide() / (5.6 + 3.2 * Unit(Hash(H.Key, 11))))), 1, 4);
				double At = 0.0, Next = 0.0;
				int Which = 0;
				for (; Which < Beds; ++Which)
				{
					At = Next;
					Next = Which + 1 == Beds ? H.Wide() : H.Wide() * (Which + 1.0 + 0.36 * (Unit(Hash(H.Key, 12u + static_cast<uint64_t>(Which))) - 0.5)) / Beds;
					if (Along < Next) break;
				}
				B.Key = Hash(H.Key, 20, static_cast<uint64_t>(std::min(Which, Beds - 1)));
				B.Edge = std::min({ Along - At - Path, Next - Along - Path, Up - From, H.Long() - Up - Path });
				B.Grows = H.bLeft ? 0 : GrowsIn(B.Key);
				if (B.Grows == 5) B.Grows = 2; // (corn is for the fields: behind a house potatoes, the winter's food)
				return B;
			}
			/** Metres of yard that feet have worn: from the gate to the house and round it, 0 (grass) to 1 (bare earth). */
			double Trod(const Home& H, double Along, double Up) const
			{
				const double DA = std::max({ H.House0 - Along, Along - H.House1, 0.0 }), DU = std::max({ H.Back - 9.0 - Up, Up - H.Back, 0.0 });
				const double Round = Smooth(3.4, 0.9, std::hypot(DA, DU));
				// (the way in: from the gate along the house to its back)
				const double Way = Up < H.Back + 2.0 ? Smooth(2.1, 0.9, std::fabs(Along - H.Gate)) : 0.0;
				return (H.bLeft ? 0.45 : 1.0) * std::max(Round, Way);
			}
			/** One family's plot: its key and size, and how far along its width and up its length a place lies. */
			struct Lot
			{
				uint64_t Key = 0;
				double Wide = 12.0, Long = 30.0, Along = 0.0, Up = 0.0;
			};
			Lot LotAt(const Spot& S) const
			{
				Lot L;
				L.Wide = 10.5 + 4.0 * Unit(Hash(S.Key, 0xA1));
				L.Long = 26.0 + 10.0 * Unit(Hash(S.Key, 0xA2));
				const double U = S.Along / L.Wide + 0.31, V = S.Across / L.Long + 0.43, Iu = std::floor(U), Iv = std::floor(V);
				L.Key = Hash(S.Key, static_cast<uint64_t>(static_cast<int64_t>(Iu) + 4096), static_cast<uint64_t>(static_cast<int64_t>(Iv) + 4096));
				L.Along = (U - Iu) * L.Wide;
				L.Up = (V - Iv) * L.Long;
				return L;
			}
			/** What a garden's bed grows this month, by its own number. */
			int GrowsIn(uint64_t Key) const
			{
				const double P = Unit(Hash(Key, 3));
				const int M = std::clamp(Fd.SeasonMonth(), 1, 12);
				// (dug over in autumn and in spring, planted by May, lifted from September on; one plot in six let go to grass)
				if (P < 0.16) return 0;
				if (M >= 11 || M <= 3) return P < 0.3 ? 3 : 1;
				if (M == 4) return P < 0.75 ? 1 : 4;
				if (M == 9 || M == 10) return P < 0.55 ? 1 : P < 0.8 ? 3 : 4;
				return P < 0.26 ? 1 : P < 0.56 ? 2 : P < 0.76 ? 3 : P < 0.9 ? 4 : 5;
			}
			Plot BedAt(const Spot& S) const
			{
				double Along, Up;
				if (const Home* const H = HomeAt(S, Along, Up)) return YardBed(*H, Along, Up);
				constexpr double Path = 0.7;
				const Lot L = LotAt(S);
				const int Beds = 2 + static_cast<int>(2.0 * Unit(Hash(L.Key, 1)));
				const double Deep = L.Long / Beds;
				const int Which = std::min(Beds - 1, static_cast<int>(L.Up / Deep));
				Plot B;
				B.Key = Hash(L.Key, 2, static_cast<uint64_t>(Which));
				B.Edge = std::min({ L.Along - Path, L.Wide - L.Along - Path, L.Up - Which * Deep - Path, (Which + 1.0) * Deep - L.Up - Path });
				B.Grows = GrowsIn(B.Key);
				return B;
			}
			LandField::Lies LiesOfBed(int Grows) const
			{
				using LandField::Lies;
				return Grows == 0 ? Lies::None : Grows == 1 ? Lies::Ploughed : Grows == 5 ? Lies::Standing : RowsStand() ? Lies::Beet : Lies::Planted;
			}
			Tone GardenTone(const Spot& S) const
			{
				const Plot B = BedAt(S);
				const double Own = 0.92 + 0.16 * Unit(Hash(B.Key, 4));
				const Tone Soil = Mixed(Rgb(96, 80, 62), Grass, 0.08), Trodden = Mixed(Rgb(122, 108, 86), Grass, 0.3);
				Tone T = Grass;
				// (what stands in rows is painted as leaf and soil together, as a field of beet is: near the camera the ground's
				// surface makes hoed soil of it, and out of a bed painted too brown that came out wine red)
				if (B.Grows >= 2 && B.Grows <= 4 && RowsStand())
				{
					T = Varied(Mixed(Soil, B.Grows == 2 ? Rgb(90, 112, 56) : B.Grows == 3 ? Rgb(98, 120, 76) : Rgb(98, 118, 60), 0.74), Own, 0.0);
					return S.bFine ? Mixed(T, Trodden, Smooth(0.35, -0.25, B.Edge)) : T;
				}
				switch (B.Grows)
				{
				case 1: T = Soil; break;
				case 2: T = Mixed(Soil, Rgb(66, 88, 44), 0.72); break;
				case 3: T = Mixed(Soil, Rgb(96, 116, 88), Fd.SeasonMonth() >= 11 || Fd.SeasonMonth() <= 3 ? 0.35 : 0.62); break;
				case 4: T = Mixed(Soil, Rgb(92, 116, 56), 0.5); break;
				case 5: T = Fd.SeasonMonth() >= 7 ? Rgb(158, 140, 82) : Rgb(96, 116, 54); break;
				default: T = Varied(Grass, 0.94, 0.02); break;
				}
				T = Varied(T, Own, 0.0);
				// (the paths are a stride wide: only the fields' own picture is fine enough to hold them)
				return S.bFine ? Mixed(T, Trodden, Smooth(0.35, -0.25, B.Edge)) : T;
			}

			// ---------------------------------------------------------------- the rules' cells

			/** The rules' ground at a place (its name), clamped to the field (the band carries the edge's on). */
			const std::string& CellGround(double X, double Y) const
			{
				static const std::string None = "open";
				if (Fd.Cols <= 0 || Fd.Rows <= 0 || Fd.Ground.empty()) return None;
				const int I = std::clamp(static_cast<int>(std::floor(X / Fd.Cell)), 0, Fd.Cols - 1);
				const int J = std::clamp(static_cast<int>(std::floor(Y / Fd.Cell)), 0, Fd.Rows - 1);
				const size_t K = static_cast<size_t>(J) * static_cast<size_t>(Fd.Cols) + static_cast<size_t>(I);
				if (K >= Fd.Ground.size()) return None;
				const int G = Fd.Ground[K];
				return G >= 0 && static_cast<size_t>(G) < Fd.Grounds.size() ? Fd.Grounds[static_cast<size_t>(G)] : None;
			}
			int CellStoreys(double X, double Y) const
			{
				if (Fd.Storeys.empty() || Fd.Cols <= 0) return 0;
				const int I = std::clamp(static_cast<int>(std::floor(X / Fd.Cell)), 0, Fd.Cols - 1);
				const int J = std::clamp(static_cast<int>(std::floor(Y / Fd.Cell)), 0, Fd.Rows - 1);
				const size_t K = static_cast<size_t>(J) * static_cast<size_t>(Fd.Cols) + static_cast<size_t>(I);
				return K < Fd.Storeys.size() ? Fd.Storeys[K] : 0;
			}
			/** What the city is here: 0 none, 1 suburb, 2 terraces and core (buildings), 3 industry, 4 park or square. Beyond
			 * the band nothing; a field with no city cells at all (a recording that names the look) lays the art director's
			 * rings round its town instead. */
			int Quarter(double X, double Y) const
			{
				if (X < -Band0 || Y < -Band0 || X > Fd.Width() + Band0 || Y > Fd.Depth() + Band0) return 0;
				if (bRings)
				{
					// (the rings from the town's middle: core, terraces, suburbs)
					const double D = std::hypot(X - CX, (Y - CY) * 1.25);
					const double R = Fd.bTown ? std::max(Fd.TownR, 200.0) : 400.0;
					const double Wob = 60.0 * Noise(X / 210.0, Y / 210.0, Seed ^ 0xC17);
					// (core and terraces both buildings: StoreysAt tells them apart by the same rings)
					if (D < 1.25 * R + Wob) return 2;
					// (each 25 m cell its own, through a signed whole number: a negative double cast straight to an
					// unsigned one is undefined, and the Mac's ARM and the cloud's x86 answer it differently)
					const uint64_t CellX = static_cast<uint64_t>(static_cast<int64_t>(std::floor(X / 25.0)));
					const uint64_t CellY = static_cast<uint64_t>(static_cast<int64_t>(std::floor(Y / 25.0)));
					if (D < 2.1 * R + Wob) return Unit(Hash(Seed, CellX, CellY)) < 0.75 ? 1 : 0;
					return 0;
				}
				const std::string& G = CellGround(X, Y);
				if (G == "buildings") return 2;
				if (G == "suburb") return 1;
				if (G == "industry") return 3;
				if (G == "park") return 4;
				return 0;
			}
			/** Storeys at a place: the rules' where they give them, else by the ring. */
			int StoreysAt(double X, double Y) const
			{
				const int S = CellStoreys(X, Y);
				if (S > 0) return std::clamp(S, 2, 5);
				const double D = std::hypot(X - CX, Y - CY);
				return D < 220.0 ? 5 : D < 420.0 ? 4 : D < 600.0 ? 3 : 2;
			}
			/** The grid a place is laid on: the old quarter's (four and five storeys in the core), the suburbs', the main. */
			const Grid& GridAt(double X, double Y) const
			{
				const int Q = Quarter(X, Y);
				if (Q == 1) return Suburb;
				if (Q == 2 && StoreysAt(X, Y) >= 4 && std::hypot(X - CX, Y - CY) < 420.0) return Old;
				return Main;
			}
			/** How wild a suburb's garden has grown since the war came, 0 to 1: tussocks in clumps, bare trodden ground between. */
			double Wild(double X, double Y, double N2) const { return Smooth(-0.35, 0.45, Noise(X / 5.5, Y / 5.5, Seed ^ 0x6A7) + 0.25 * N2); }

			/** How ruined the city is about a place, 0 to 1: the core and its edge toward the attack the worst, patchy. */
			double Ruin(double X, double Y) const
			{
				const double Patch = 0.5 + 0.5 * Noise(X / 140.0, Y / 140.0, Seed ^ 0xD4A);
				return Clamp01(0.45 + 0.4 * Patch + 0.15 * Smooth(900.0, 200.0, std::hypot(X - CX, Y - CY)));
			}

			// ---------------------------------------------------------------- the land

			double Relief(double X, double Y, double Z) const override
			{
				// (the city stands on its rules' level ground; outside it, a gentle roll)
				if (Quarter(X, Y)) return Z;
				const double Own = Z + 0.3 * Fbm(X, Y, 260.0, 2, Seed ^ 0xD1);
				if (!Land) return Own;
				// (its hills no steeper toward the city than a long slope, or a town that reaches the field's end has a cliff
				// behind its last houses and its streets climb it as ramps)
				// (but the mountains round a town stand as high as round a village: from a quarter of a mile behind its last house)
				const double Off = Gap(X, Y), Rise = Land->Relief(X, Y, Z) - Own, Most = 0.5 + 0.09 * Off + (Land->RangeHigh() > 0.0 ? std::max(0.0, Off - 400.0) : 0.0);
				return Own + Most * std::tanh(Rise / Most) * Smooth(0.0, 60.0, Off);
			}
			// (streets and squares laid level: LandField lays no rise under a city's squares, whatever the country takes)
			double Rises() const override { return Land ? Land->Rises() : 0.0; }
			double FarHills() const override { return Land ? Land->FarHills() : 0.0; }
			// (a paved street, level with its pavements; out in the country the country's own)
			double LaneDepth(double X, double Y) const override { return Land ? Land->LaneDepth(X, Y) * Smooth(0.0, 40.0, Gap(X, Y)) : 0.0; }
			double LaneHalf(bool bVillage, double U) const override { return (bVillage ? 6.5 : 4.0) + 1.5 * U; } // (avenues and boulevards)
			bool RoadsRunStraight() const override { return Land != nullptr; }
			bool LaneRutted() const override { return Land && Land->LaneRutted(); }
			bool RutsAt(double X, double Y) const override { return Gap(X, Y) > 20.0; }
			double LaneGreen() const override { return Land ? Land->LaneGreen() : Region::LaneGreen(); }
			// (fields smaller near a city than out in its country)
			double PlotMin() const override { return Land ? 0.6 * Land->PlotMin() : 18000.0; }
			double PlotMax() const override { return Land ? 0.6 * Land->PlotMax() : 40000.0; }
			double FarTilled() const override { return Land ? Land->FarTilled() : 0.3; }
			double WoodsEdge() const override { return Land ? Land->WoodsEdge() : 0.4; }
			double WoodsLean(double X, double Y) const override { return Land ? Land->WoodsLean(X, Y) : 0.0; }
			double RangeHigh() const override { return Land ? Land->RangeHigh() : 0.0; }
			double FirsBeyond(double X, double Y) const override { return Land ? Land->FirsBeyond(X, Y) : 0.2; }
			void HillGrowth(const Spot& S, double& Share, double& High) const override
			{
				if (Land) Land->HillGrowth(S, Share, High);
			}
			bool Surveyed() const override { return Land && Land->Surveyed(); }
			bool FarRows() const override { return Land && Land->FarRows(); }
			bool IsCorn(int C) const override { return Land && C != Gardens ? Land->IsCorn(C) : Region::IsCorn(C); }
			LandField::Lies LiesOf(int C) const override { return !Land ? Region::LiesOf(C) : C == Gardens ? LandField::Lies::Planted : Land->LiesOf(C); }
			/** Whether the gardens' plants stand in the rows the ground draws, as beet does in its field ("beetrows", June to
			 * October there and here): else each bed's lie strewn over it. */
			bool RowsStand() const
			{
				const int Season = Fd.SeasonMonth();
				return Land && Fd.Tried("beetrows") && Season >= 6 && Season <= 10;
			}
			bool IsBeet(int C) const override { return Land && (C == Gardens ? RowsStand() : Land->IsBeet(C)); }
			bool BeetAt(const Spot& S) const override
			{
				double Along, Up;
				if (!Land || (S.Crop != Gardens && !HomeAt(S, Along, Up))) return Land && S.Kind != KVillage && Land->BeetAt(S);
				if (!RowsStand() || (S.Kind == KVillage && S.bNear)) return false;
				const Plot B = BedAt(S);
				return B.Grows >= 2 && B.Grows <= 4 && B.Edge > 0.3;
			}
			LandField::Base RowOf(const Spot& S) const override
			{
				if (!Land || (S.Crop != Gardens && S.Kind != KVillage)) return Land ? Land->RowOf(S) : LandField::Base::Beet;
				const int Grows = BedAt(S).Grows;
				return Grows == 2 ? ClutOf(CSpuds) : Grows == 3 ? ClutOf(CHeads) : LandField::Base::Beet;
			}
			bool Yards() const override { return bYards; }
			bool SuburbAt(const Spot& S, Yarded& Out) const override
			{
				if (!bYards || S.Kind != KVillage || !S.bLaid || Quarter(S.X, S.Y) != 1) return false;
				double Along, Up, Off = 0.0;
				bool bMeets = false;
				Ruts(S.X, S.Y, Out.Cart, Out.CartHalf);
				if (const Home* const H = HomeAt(S, Along, Up))
				{
					const Plot B = YardBed(*H, Along, Up);
					Out.Edge = 99.0;
					if (B.Edge > -0.7 && B.Grows > 0 && !S.bNear)
					{
						// (as a strip's, a stride of trodden ground between bed and bed: the path says what lies beside it too, and
						// the surface lets its rows run out toward it)
						Out.Lie = LiesOfBed(B.Grows);
						Out.Angle = Suburb.Axis + (H->Faces % 2 == 0 ? 0.5 * Pi : 0.0);
						Out.Edge = B.Edge + 0.7;
						return true;
					}
					const double Bare = S.bNear ? 1.0 : Trod(*H, Along, Up);
					Out.Cover = (H->bLeft ? 0.8 : 0.42) * (1.0 - Bare);
					Out.Awns = H->bLeft ? 0.4 : 0.1;
					return true;
				}
				if (CartWay(S.X, S.Y, Off, bMeets))
				{
					Out.Cover = bMeets ? 0.0 : 0.2;
					return true;
				}
				// (waste ground between the plots: nobody mows it)
				Out.Cover = 0.75;
				Out.Awns = 0.5;
				return true;
			}
			bool IsGarden(int C) const override { return Land && (C == Gardens || Land->IsGarden(C)); }
			bool LiesInStrips(int C) const override { return Land && (C == Gardens || Land->LiesInStrips(C)); }
			LandField::Lies LiesAt(const Spot& S, double& Angle) const override
			{
				if (!Land) return Region::LiesAt(S, Angle);
				if (S.Crop != Gardens) return Land->LiesAt(S, Angle);
				Angle = S.Angle + 0.5 * Pi; // (the rows run a plot's length; the trodden path between two beds is told by StripEdge)
				return LiesOfBed(BedAt(S).Grows);
			}
			bool Paves() const override { return Pt.bWorked; }
			bool PavedAt(double X, double Y, double LaneHalf, Paving& Out) const override
			{
				// (the rules' avenues and boulevards are paved wherever they run through it, and end a little way out; its own
				// streets not in the suburbs, whose lanes are dirt: as StreetTone)
				const int Q = Quarter(X, Y);
				if (LaneHalf > 0.0 ? !(Land ? Gap(X, Y) < 12.0 : Q > 0) : Q < 2 || (Land && Gap(X, Y) > 0.0)) return false;
				if (LaneHalf <= 0.0)
				{
					const Grid& G = GridAt(X, Y);
					double U, V;
					G.ToGrid(X, Y, U, V);
					const double Mu = U - G.PU * std::floor(U / G.PU), Mv = V - G.PV * std::floor(V / G.PV);
					Out.In = G.StreetAt(X, Y);
					Out.Rows = G.Axis + (std::min(Mu, G.PU - Mu) < std::min(Mv, G.PV - Mv) ? 0.0 : 0.5 * Pi);
				}
				Out.Dust = Clamp01(0.12 + 0.75 * Ruin(X, Y));
				Out.bYard = Q == 2 || Q == 3;
				return true;
			}
			double StripEdge(const Spot& S) const override { return !Land ? Region::StripEdge(S) : S.Crop == Gardens ? BedAt(S).Edge : Land->StripEdge(S); }
			bool BasinAt(const Spot& S, Basin& Out) const override { return Afield(S) && S.Crop != Gardens && Land->BasinAt(S, Out); }
			LandField::LiesOver Over() const override { return Land ? Land->Over() : Region::Over(); }
			double OverAt(const Spot& S) const override
			{
				if (!Land) return Region::OverAt(S);
				return Afield(S) && S.Crop != Gardens ? Land->OverAt(S) : 0.0;
			}
			Tone OverTone() const override { return Land ? Land->OverTone() : Region::OverTone(); }
			bool RunsOn() const override { return Land && Land->RunsOn(); }
			double OverStones() const override { return Land ? Land->OverStones() : 0.0; }
			Bushes OverBushes() const override { return Land ? Land->OverBushes() : Bushes{}; }
			Tone WallStone() const override { return Land ? Land->WallStone() : Region::WallStone(); }
			double WallIvy() const override { return Land ? Land->WallIvy() : Region::WallIvy(); }
			bool WallBroken() const override { return Land && Land->WallBroken(); }
			bool LaysLines() const override { return Land && Land->LaysLines(); }
			void InLines(const Spot& S, double MX, double MY, double Half, std::vector<Lined>& Out) const override
			{
				if (Afield(S) && S.Crop != Gardens) Land->InLines(S, MX, MY, Half, Out);
			}
			bool EarthLumps(LandField::Base B) const override { return Land && B < ClutterAt(CountryClut) && Land->EarthLumps(B); }

			int CropBy(int Crop, int Kind, double X, double Y, uint64_t Key) const override
			{
				if (!Land || (Kind != KOpen && Kind != KField) || Land->RunsOn() || bSand) return Crop; // (the desert comes to the last wall)
				return Unit(Hash(Key, 0x6A2D)) < 0.8 * Smooth(GardensTo, 60.0, Gap(X, Y)) ? Gardens : Crop;
			}
			int CropOf(int Kind, double U) const override
			{
				if (Land) return Land->CropOf(Kind, U);
				if (Kind == KRough) return 3;
				if (Kind == KField) return U < 0.6 ? 1 : 2;
				return U < 0.85 ? 0 : 3;
			}
			const char* CropWord(int C) const override
			{
				if (Land) return C == Gardens ? "gardens" : Land->CropWord(C);
				switch (C)
				{
				case 0: return "waste";
				case 1: return "allotments";
				case 2: return "stubble";
				case 3: return "scrub";
				default: return "";
				}
			}

			// ---------------------------------------------------------------- the paint

			/** The ground of a city street: dark setts in the core, worn flags at its sides, the suburbs' pale dust; masonry
			 * dust lying in drifts (thickest by the ruins), scorched where things burnt. */
			Tone StreetTone(const Spot& S, bool bSuburb) const
			{
				const double N1 = S.N1, Dust = Smooth(-0.2, 0.6, Noise(S.X / 23.0, S.Y / 23.0, Seed ^ 0x5D) + 0.3 * S.N2);
				const Tone Setts = Varied(bSand ? Rgb(124, 112, 94) : Rgb(84, 80, 76), 1.0 + 0.08 * N1, 0.01);
				const Tone Road = Varied(bSand ? Rgb(168, 149, 116) : Rgb(150, 140, 120), 1.0 + 0.05 * N1, 0.02);
				Tone T = bSuburb ? Road : Setts;
				T = Mixed(T, Pt.Dust, (bSuburb ? 0.2 : 0.12) + 0.35 * Dust * Ruin(S.X, S.Y));
				// (scorch: burnt-out patches and a burnt vehicle's black)
				const double Burn = Smooth(0.55, 0.8, Noise(S.X / 31.0, S.Y / 31.0, Seed ^ 0x5E));
				return Mixed(T, Rgb(52, 48, 44), 0.45 * Burn);
			}

			/** A suburb on trial ("yards"): its dirt streets between grassy verges, the yards, their beds, and what lies waste. */
			Tone YardTone(const Spot& S) const
			{
				const Tone Earth = Varied(bSand ? Rgb(158, 137, 103) : Rgb(118, 103, 83), 1.0 + 0.05 * S.N2, 0.0), Green = Varied(Grass, 0.95 + 0.08 * S.N1, 0.0);
				const double Patch = Noise(S.X / 3.1, S.Y / 3.1, Seed ^ 0x6AA), Broad = Noise(S.X / 14.0, S.Y / 14.0, Seed ^ 0x6A9), Dusty = 0.05 + 0.16 * Ruin(S.X, S.Y);
				double Along, Up, Off = 0.0;
				bool bMeets = false;
				Tone T;
				if (const Home* const H = HomeAt(S, Along, Up))
				{
					const Plot B = YardBed(*H, Along, Up);
					if (B.Edge > (S.bFine ? -0.3 : 0.0) && !S.bNear) return Mixed(H->bLeft ? Varied(Mixed(Green, Rgb(138, 128, 82), 0.35 + 0.2 * Patch), 0.92, 0.0) : Varied(GardenTone(S), B.Grows == 2 ? 0.8 : B.Grows == 4 ? 0.88 : 0.96, 0.0), Pt.Dust, 0.4 * Dusty); // (a bed in full leaf is darker than the grass)
					const double Bare = S.bNear ? 1.0 : std::max(Trod(*H, Along, Up), (H->bLeft ? 0.2 : 0.42) * Smooth(0.0, 0.5, Patch + 0.5 * Broad));
					T = Mixed(H->bLeft ? Varied(Green, 0.93, 0.02) : Green, Earth, 0.9 * Bare);
				}
				else if (CartWay(S.X, S.Y, Off, bMeets))
				{
					const double Out = std::fabs(Off);
					T = Mixed(Varied(Earth, 1.1, 0.0), Mixed(Green, Earth, 0.25 + 0.3 * Smooth(0.0, 0.5, Patch)), bMeets ? 0.35 * Smooth(0.0, 0.5, Patch) : Smooth(2.3, 3.0, Out + 0.5 * Patch));
				}
				else T = Mixed(Varied(Green, 0.94, 0.0), Earth, 0.5 * Smooth(0.1, 0.55, Broad + 0.4 * Patch));
				return Mixed(T, Pt.Dust, Dusty);
			}

			Tone Colour(const Spot& S) const override
			{
				if (Afield(S))
				{
					const Tone T = S.Crop == Gardens && (S.Kind == KOpen || S.Kind == KField) ? GardenTone(S) : Land->Colour(S);
					// (a garden's beds are narrower than the tiles' points lie apart: what is trodden off them is in their plain
					// tone too)
					if ((S.bPlain && S.Crop != Gardens) || S.Kind == KWater || S.Kind == KMarsh) return T;
					// (the last strides before the houses trodden bare, their dust and ash thrown out over it; a road's paving
					// ends a little way out)
					const double Out = Gap(S.X, S.Y);
					if (Out > 45.0) return T;
					if (S.Kind == KLane) return Mixed(StreetTone(S, !(Pt.bWorked && Out < 12.0)), T, Smooth(4.0, 40.0, Out));
					const double Near = Smooth(32.0 + 12.0 * S.N1, 2.0, Out);
					return Mixed(T, Mixed(Varied(bSand ? Rgb(158, 138, 105) : Rgb(122, 108, 88), 1.0 + 0.06 * S.N2, 0.0), Pt.Dust, 0.2 + 0.2 * S.N1), Near * (0.45 + 0.35 * Smooth(-0.4, 0.5, S.N1 + 0.3 * S.N2)));
				}
				const int Q = Quarter(S.X, S.Y);
				if (S.Kind == KWater) return Rgb(70, 78, 76);
				if (S.Kind == KMarsh) return Varied(Rgb(96, 100, 76), 1.0 + 0.06 * S.N1, 0.0);
				if (S.Kind == KLane) return StreetTone(S, Q <= 1 && !(S.LaneHalf > 6.0) && !Pt.bWorked);
				if (Q > 0 && S.Kind != KWoods)
				{
					if (S.Drawn == 9) return Mixed(Pt.Dust, Pt.Char, 0.4); // (a building's floor)
					const Grid& G = GridAt(S.X, S.Y);
					const double In = G.StreetAt(S.X, S.Y);
					if (bYards && Q == 1) return YardTone(S);
					if (In > -1.0) return StreetTone(S, Q == 1);
					// (the dust of the ruins lies over everything in the city, thicker where it is most broken)
					const double Lies = 0.1 + 0.3 * Ruin(S.X, S.Y);
					if (Q == 4)
					{
						// a park or square: worn grass, torn and trodden, earth thrown from shell holes
						const double Torn = Smooth(0.0, 0.5, Noise(S.X / 17.0, S.Y / 17.0, Seed ^ 0x9A) + 0.2 * S.N2);
						return Mixed(Mixed(Varied(Grass, 0.95 + 0.08 * S.N1, 0.0), bSand ? Rgb(140, 120, 90) : Rgb(96, 84, 70), 0.55 * Torn), Pt.Dust, 0.8 * Lies);
					}
					if (Q == 1)
					{
						// a suburb's gardens: grass grown long in clumps, beds and paths, bare trodden earth between the clumps
						const double Bed = Smooth(0.2, 0.5, S.N2);
						const double Bare = std::max(1.0 - Wild(S.X, S.Y, S.N2), Smooth(0.05, 0.6, Noise(S.X / 14.0, S.Y / 14.0, Seed ^ 0x6A9)));
						return Mixed(Mixed(Varied(Grass, 0.98 + 0.08 * S.N1, 0.0), bSand ? Rgb(150, 130, 98) : Rgb(104, 90, 72), 0.4 * Bed + 0.35 * Bare), Pt.Dust, 0.7 * Lies);
					}
					// a block's courtyard and the yards behind: trodden earth and ash, the rubble's dust
					const double Ash = Smooth(-0.3, 0.5, S.N1);
					return Mixed(Varied(bSand ? Rgb(148, 130, 100) : Rgb(104, 96, 84), 1.0 + 0.05 * S.N2, 0.0), Mixed(Pt.Dust, Pt.Char, bSand ? 0.35 : 0.5), 0.35 + 0.4 * Ash);
				}
				// the open ground about the city: grass worn by the war, allotments, waste ground and scrub
				switch (S.Kind)
				{
				case KField: return S.Crop == 1 ? Mixed(Varied(Grass, 0.95, 0.03), Rgb(108, 92, 70), 0.45 + 0.15 * S.N2) : Mixed(Grass, Rgb(170, 152, 106), 0.55);
				case KWoods: return Mixed(Mixed(Varied(Grass, 0.72, 0.0), Rgb(70, 62, 50), 0.35), Rgb(126, 92, 54), 0.6 * LeavesTurned);
				case KRough: return Mixed(Varied(Grass, 0.9, 0.02), Rgb(122, 110, 92), 0.35 + 0.2 * S.N1);
				case KWorks: return Mixed(Rgb(116, 102, 84), Grass, 0.25);
				default: break;
				}
				// (trodden and bare in broad patches, a dozen metres and more across)
				const double Worn = Smooth(0.05, 0.6, Noise(S.X / 14.0, S.Y / 14.0, Seed ^ 0x6A9));
				return Mixed(Varied(Grass, 1.0 + 0.07 * S.N1 + 0.03 * S.N2, 0.01 * S.Broad), Rgb(122, 108, 88), 0.15 + 0.15 * Smooth(0.2, 0.7, S.N1) + 0.3 * Worn);
			}

			Tone Far(const Spot& S, bool bWoods, double InGap) const override
			{
				// (the city runs on beyond the field under the haze, as a carpet of roofs and ruins, so it never ends in a hard
				// edge in the middle of a field; fading out a kilometre or two beyond its last built edge)
				const double Ex = std::clamp(S.X, 0.0, Fd.Width()), Ey = std::clamp(S.Y, 0.0, Fd.Depth());
				const double Out = std::hypot(S.X - Ex, S.Y - Ey);
				double Built = 0.0;
				if (Quarter(Ex, Ey) > 0)
				{
					const double Reach = 900.0 + 700.0 * (0.5 + 0.5 * Noise(S.X / 700.0, S.Y / 700.0, Seed ^ 0xF4));
					Built = Smooth(Reach, 0.3 * Reach, Out);
				}
				const Tone Roofs = Mixed(Mixed(Pt.bRoofs ? Mixed(Mixed(Pt.Roofs[0], Pt.Roofs[1], 0.4), Pt.Roofs[2], 0.2) : Pt.Roof, Pt.Face[0], 0.45), Rgb(64, 60, 56), (Pt.bFlat ? 0.6 : 1.0) * (0.25 + 0.25 * (0.5 + 0.5 * S.N1)));
				const Tone Fields = Land ? Land->Far(S, bWoods, InGap) : bWoods ? Mixed(Varied(Grass, 0.65, 0.0), Rgb(58, 62, 44), 0.5) : Varied(Grass, 0.96 + 0.06 * S.Broad, 0.0);
				return Mixed(Fields, Roofs, Built);
			}

			// ---------------------------------------------------------------- round the eye

			/** (on trial, "thickgrass": which of its clutter is grass or corn) */
			LandGrass::Slab SlabOf(int Slot) const override
			{
				using LandGrass::Slab;
				if (Land && Slot < CountryClut) return Land->SlabOf(Slot);
				if (Land) Slot -= CountryClut;
				return Slot == CGrass ? Slab::Tuft : Slot == CWeed ? Slab::Weeds : Slab::None;
			}

			Grown GrowBed(const Plot& B, double Pick) const
			{
				if (B.Edge < 0.05) return Pick < 0.8 ? Grown{ ClutOf(CGrass), 0.9 } : Grown{ ClutOf(CWeed), 0.35 };
				switch (B.Grows)
				{
				case 0: return Pick < 0.75 ? Grown{ ClutOf(CGrass), 2.0 } : Grown{ ClutOf(CWeed), 0.6 };
				case 1: return Pick < 0.93 ? Grown{} : Grown{ ClutOf(CWeed), 0.3 };
				case 5: return Pick < 0.7 ? Grown{ ClutOf(CWeed), 2.0 } : Grown{ ClutOf(CGrass), 0.7 };
				default:
					if (RowsStand()) return Grown{ ClutOf(CWeed), 0.3 }; // (what grows there stands in its rows: RowOf)
					return Pick < 0.92 ? Grown{ ClutOf(CLeaf), 2.0 } : Grown{ ClutOf(CWeed), 0.3 };
				}
			}
			/** What grows in a suburb's yards, along its dirt streets and on its waste ground (on trial, "yards"); the war's
			 * bricks and tiles lie about the houses. */
			Grown GrowYard(const Spot& S, double Pick, double Ru) const
			{
				double Along, Up, Off = 0.0;
				bool bMeets = false;
				const Home* const H = HomeAt(S, Along, Up);
				if (Pick > 0.9) return Grown{ ClutOf(Pick < 0.96 ? CBrick : CTiles), 0.18 * Ru * (S.bNear ? 2.0 : H ? 0.5 : 0.25) };
				Pick /= 0.9;
				if (H)
				{
					const Plot B = YardBed(*H, Along, Up);
					if (B.Edge > 0.05 && !S.bNear) return GrowBed(B, Pick);
					const double Green = 1.0 - (S.bNear ? 0.9 : Trod(*H, Along, Up));
					if (B.Edge > -0.7 && !H->bLeft) return Pick < 0.8 ? Grown{ ClutOf(CGrass), 0.7 * Green } : Grown{ ClutOf(CWeed), 0.3 };
					return Pick < 0.75 ? Grown{ ClutOf(CGrass), (H->bLeft ? 2.0 : 1.5) * Green } : Grown{ ClutOf(CWeed), (H->bLeft ? 1.2 : 0.35) * Green };
				}
				if (CartWay(S.X, S.Y, Off, bMeets))
				{
					const double Out = std::fabs(Off), Verge = bMeets ? 0.15 : Smooth(2.1, 3.1, Out);
					if (Pick < 0.7) return Grown{ ClutOf(CGrass), 1.5 * Verge + (Out < 0.4 && !bMeets ? 0.5 : 0.0) };
					return Grown{ ClutOf(CWeed), 0.5 * Verge };
				}
				const double Clump = Wild(S.X, S.Y, S.N2);
				return Pick < 0.72 ? Grown{ ClutOf(CGrass), 0.7 + 1.3 * Clump } : Grown{ ClutOf(CWeed), 0.3 + 0.8 * Clump };
			}

			Grown Grow(const Spot& S, double Pick) const override
			{
				Grown Of = GrowHere(S, Pick);
				// (on the sand a few dry tufts at a wall's foot, and no grass)
				if (bSand && !Afield(S) && (Of.Kind == ClutOf(CGrass) || Of.Kind == ClutOf(CWeed))) Of.Density *= 0.12;
				return Of;
			}
			Grown GrowHere(const Spot& S, double Pick) const
			{
				if (S.Kind == KWater || S.Drawn == 9 || S.Drawn == 10) return Grown{};
				if (Afield(S))
				{
					if (S.Crop != Gardens || (S.Kind != KOpen && S.Kind != KField)) return Land->Grow(S, Pick);
					return GrowBed(BedAt(S), Pick);
				}
				const int Q = Quarter(S.X, S.Y);
				const double Ru = Ruin(S.X, S.Y);
				if (bYards && Q == 1 && S.Kind == KVillage) return GrowYard(S, Pick, Ru);
				if (S.Kind == KLane)
				{
					// (the avenues swept by the traffic of the war: bricks and shards at their edges)
					const double Edge = Smooth(-2.5, 0.0, S.Lane);
					if (Pick < 0.45) return Grown{ ClutOf(CBrick), (0.15 + 0.55 * Edge) * Ru };
					if (Pick < 0.75) return Grown{ ClutOf(CTiles), (0.1 + 0.5 * Edge) * Ru };
					if (Pick < 0.9) return Grown{ ClutOf(CChunk), (0.04 + 0.2 * Edge) * Ru };
					return Grown{ ClutOf(CTimber), 0.04 * Ru };
				}
				if (Q == 2 || Q == 3)
				{
					// streets and courtyards: rubble thick, more by the walls
					const double Street = GridAt(S.X, S.Y).StreetAt(S.X, S.Y);
					const double ByWall = S.bNear ? 1.0 : Smooth(-1.0, -5.0, Street) * 0.5 + Smooth(2.0, 5.5, -Street) * 0.0;
					if (Pick < 0.38) return Grown{ ClutOf(CBrick), (0.55 + 0.6 * ByWall) * Ru };
					if (Pick < 0.6) return Grown{ ClutOf(CChunk), (0.18 + 0.3 * ByWall) * Ru };
					if (Pick < 0.82) return Grown{ ClutOf(CTiles), (0.4 + 0.4 * ByWall) * Ru };
					if (Pick < 0.92) return Grown{ ClutOf(CTimber), 0.12 * Ru };
					return Grown{ ClutOf(CWeed), 0.08 };
				}
				if (Q == 1 || Q == 4)
				{
					const double Street = GridAt(S.X, S.Y).StreetAt(S.X, S.Y);
					if (Street > -1.0)
					{
						if (Pick < 0.5) return Grown{ ClutOf(CBrick), 0.25 * Ru };
						return Pick < 0.8 ? Grown{ ClutOf(CTiles), 0.2 * Ru } : Grown{ ClutOf(CWeed), 0.12 };
					}
					// (the gardens gone wild: tussocks thick in their clumps, thin between, the long grass gone to seed)
					const double Clump = Wild(S.X, S.Y, S.N2);
					if (Pick < 0.55) return Grown{ ClutOf(CGrass), 0.2 + 1.6 * Clump };
					if (Pick < 0.75) return Grown{ ClutOf(CWeed), 0.08 + 0.7 * Clump };
					if (Pick < 0.9) return Grown{ ClutOf(CBrick), 0.2 * Ru * (S.bNear ? 2.0 : 0.6) };
					return Grown{ ClutOf(CTiles), 0.15 * Ru * (S.bNear ? 2.0 : 0.5) };
				}
				if (S.Kind == KWoods || S.Kind == KMarsh) return Pick < 0.7 ? Grown{ ClutOf(CGrass), 0.8 } : Grown{ ClutOf(CWeed), 0.3 };
				// (the open ground about the city, untended since the war came: its grass in clumps and tussocks, weeds gone
				// to seed, trodden bare between)
				const double Clump = Wild(S.X, S.Y, S.N2);
				if (Pick < 0.7) return Grown{ ClutOf(CGrass), 0.3 + 1.7 * Clump };
				if (Pick < 0.9) return Grown{ ClutOf(CWeed), 0.1 + 0.5 * Clump };
				return Grown{ ClutOf(CChunk), 0.03 };
			}

			bool Dress(LandField::Placed& Pl, const Spot& S, double U4, double U5, double U6, double U7) const override
			{
				const int K = static_cast<int>(Pl.Kind) - static_cast<int>(ClutOf(0));
				if (Land && K < 0) return Land->Dress(Pl, S, U4, U5, U6, U7);
				switch (K)
				{
				case CLeaf:
				{
					// (a cabbage's grey green, a potato's dark: by the bed; its row's things of a size)
					const Plot B = BedAt(S);
					Pl.Scale = static_cast<float>((B.Grows == 4 ? 0.6 : 0.85) + 0.35 * U4);
					Pl.ScaleZ = static_cast<float>((B.Grows == 2 ? 1.15 : B.Grows == 3 ? 0.85 : 0.8) + 0.3 * U5);
					const double Pale = 0.9 + 0.2 * U7;
					Pl.Tint = B.Grows == 3 ? Tint(Pale * 1.12, Pale * 1.12, Pale * 1.3) : B.Grows == 2 ? Tint(Pale * 0.92, Pale, Pale * 0.85) : Tint(Pale * 1.12, Pale * 1.18, Pale * 0.9);
					return true;
				}
				case CBrick:
				case CTiles:
				case CChunk:
				{
					Pl.Scale = static_cast<float>(0.7 + 0.8 * U4 * U4);
					Pl.ScaleZ = static_cast<float>(0.7 + 0.6 * U5);
					const double Pale = 0.88 + 0.22 * U7;
					// (a brick's red, a block's grey stone or plaster, by the pick)
					Pl.Tint = U6 < 0.65 ? Tint(Pale * 1.02, Pale, Pale * 0.97) : Tint(Pale * 1.1, Pale * 1.08, Pale * 1.06);
					return true;
				}
				case CTimber:
				{
					Pl.Scale = static_cast<float>(0.7 + 0.7 * U4);
					Pl.ScaleZ = static_cast<float>(0.8 + 0.4 * U5);
					const double Burnt = U6 < 0.6 ? 0.45 : 1.0;
					Pl.Tint = Tint(Burnt * (0.95 + 0.1 * U7), Burnt * 0.95, Burnt * 0.92);
					return true;
				}
				case CGrass:
				case CWeed:
				{
					// (tussocks of every size, most small, a few big; dry straw in patches, green in others: never a lawn)
					Pl.Scale = static_cast<float>(0.6 + 0.95 * U4 * U4);
					Pl.ScaleZ = static_cast<float>(0.65 + 0.8 * U5 * U5);
					const double Dry = Smooth(-0.1, 0.6, Noise(S.X / 9.0, S.Y / 9.0, Seed ^ 0x6A8) + 0.3 * (U6 - 0.5));
					double TR = Lerp(0.95 + 0.1 * U6, 1.1, Dry), TG = Lerp(0.95 + 0.1 * U7, 1.02, Dry), TB = Lerp(0.93, 0.78, Dry);
					if (bYards && !bSand && S.Kind == KVillage && Fd.SeasonMonth() >= 4 && Fd.SeasonMonth() <= 10)
					{
						// (in the yards and along the dirt streets it is green till the summer has dried it)
						const double Fresh = (Fd.SeasonMonth() <= 7 ? 1.0 : 0.5) * (1.0 - 0.7 * Dry);
						TR *= 1.0 - 0.26 * Fresh;
						TB *= 1.0 - 0.3 * Fresh;
					}
					Pl.Tint = Tint(TR, TG, TB);
					return true;
				}
				default: return false;
				}
			}

			int Clutters() const override { return Land ? CountryClut + CHeads + 1 : 6; }
			bool OwnClutter(LandField::Base B, LandField::BaseMesh& M) const override { return Land && Land->OwnClutter(B, M); }
			/**
			 * A leaf along its spine (Many points, X, Y, Z three by three), folded up its rib: Half its half width at each,
			 * Lift how far its edges stand over the rib. Its upper face in two halves, each lit by its own lean; its underside
			 * lit from above, as light comes through it (LandField's Folded says why).
			 */
			static void Leaf(Writer& W, const double (*At)[3], const double* Half, int Many, double Lift, const Tone& Foot, const Tone& Tip, const Tone& Rib, const Tone& Under)
			{
				double SX = -(At[Many - 1][1] - At[0][1]), SY = At[Many - 1][0] - At[0][0];
				const double Long = std::max(1e-6, std::hypot(SX, SY));
				SX /= Long;
				SY /= Long;
				for (int Side = -1; Side <= 1; ++Side)
				{
					uint32_t Was[2] = { 0, 0 };
					for (int K = 0; K < Many; ++K)
					{
						const int Next = std::min(K + 1, Many - 1), Last = std::max(K - 1, 0);
						const double AX = At[Next][0] - At[Last][0], AY = At[Next][1] - At[Last][1], AZ = At[Next][2] - At[Last][2];
						// (up off the leaf: its side crossed with its run)
						double UX = -SY * AZ, UY = SX * AZ, UZ = SY * AX - SX * AY;
						const double Turn = (UZ < 0.0 ? -1.0 : 1.0) / std::max(1e-6, std::sqrt(UX * UX + UY * UY + UZ * UZ));
						UX *= Turn;
						UY *= Turn;
						UZ *= Turn;
						const Tone Here = Mixed(Foot, Tip, static_cast<double>(K) / (Many - 1));
						const auto Edge = [&](double Way, const Tone& C, double NX, double NY, double NZ) {
							return W.Vert(At[K][0] + (SX * Way + UX * Lift) * Half[K], At[K][1] + (SY * Way + UY * Lift) * Half[K], At[K][2] + UZ * Lift * Half[K], NX, NY, NZ, C);
						};
						uint32_t Now[2];
						if (Side == 0)
						{
							const double NZ = 1.0 - 0.6 * UZ, NL = std::sqrt(0.36 * (UX * UX + UY * UY) + NZ * NZ);
							for (int E = 0; E < 2; ++E) Now[E] = Edge(E == 0 ? -1.0 : 1.0, Under, -0.6 * UX / NL, -0.6 * UY / NL, NZ / NL);
						}
						else
						{
							const double NX = UX - SX * Side * Lift, NY = UY - SY * Side * Lift, NZ = UZ + 0.35, NL = std::sqrt(NX * NX + NY * NY + NZ * NZ);
							Now[0] = W.Vert(At[K][0], At[K][1], At[K][2], NX / NL, NY / NL, NZ / NL, Mixed(Here, Rib, 0.6));
							Now[1] = Edge(Side, Here, NX / NL, NY / NL, NZ / NL);
						}
						if (K > 0)
						{
							// (seen from above the upper halves turn to the left, the underside to the right)
							const bool bFlip = Side != 1;
							const auto Three = [&](uint32_t A, uint32_t B, uint32_t C) { bFlip ? W.Tri(A, C, B) : W.Tri(A, B, C); };
							Three(Was[0], Now[0], Was[1]);
							if (Half[K] > 1e-4) Three(Was[1], Now[0], Now[1]);
						}
						Was[0] = Now[0];
						Was[1] = Now[1];
					}
				}
			}

			/** A potato plant in leaf, a foot and a half high and wide: a bush of leafy stems leaning out of its middle, each a
			 * card of the leaves' picture (T_LandLeaves' oval leaves), and a few low leaves of its own over the ridge, dark
			 * under them. */
			static void Potato(LandField::BaseMesh& M, double X, double Y, double Big, uint64_t Key)
			{
				Writer W(M.Near), Cards(M.Cards);
				const double Turn = 2.0 * Pi * Unit(Hash(Key, 1));
				for (int K = 0; K < 4; ++K)
				{
					const uint64_t H = Hash(Key, 2, static_cast<uint64_t>(K));
					const double A = Turn + 0.5 * Pi * K + 0.6 * (Unit(H) - 0.5), C = std::cos(A), S = std::sin(A), Long = Big * (0.1 + 0.03 * Unit(Hash(H, 1))), Wide = 0.36 * Long;
					const double P[3][3] = { { X + 0.07 * C, Y + 0.07 * S, 0.06 }, { X + (0.07 + 0.55 * Long) * C, Y + (0.07 + 0.55 * Long) * S, 0.09 }, { X + (0.07 + Long) * C, Y + (0.07 + Long) * S, 0.05 } };
					const double Half[3] = { 0.4 * Wide, Wide, 0.35 * Wide };
					Leaf(W, P, Half, 3, 0.3, Rgb(48, 62, 32), Rgb(66, 82, 42), Rgb(84, 98, 56), Rgb(60, 74, 42));
				}
				constexpr int Many = 8;
				for (int K = 0; K < Many; ++K)
				{
					// (five leaning out all round, three nearly upright in the middle; no two of a size)
					const uint64_t H = Hash(Key, 3, static_cast<uint64_t>(K));
					const bool bHeart = K >= 5;
					const double A = Turn + 2.0 * Pi * (bHeart ? (K - 5) / 3.0 + 0.13 : K / 5.0) + 0.7 * (Unit(H) - 0.5), C = std::cos(A), S = std::sin(A);
					const double Out = bHeart ? 0.3 + 0.25 * Unit(Hash(H, 1)) : 0.75 + 0.35 * Unit(Hash(H, 1)); // (how far off the upright, radians)
					const double High = Big * (bHeart ? 0.42 : 0.37) * (0.88 + 0.24 * Unit(Hash(H, 2))), HalfWide = 0.47 * High, Foot = bHeart ? 0.0 : 0.03;
					const double UX = std::sin(Out) * C, UY = std::sin(Out) * S, UZ = std::cos(Out); // (up the stem)
					// (its face: up and out, turned a little about the stem)
					const double Roll = 0.7 * (Unit(Hash(H, 3)) - 0.5), RX = -S * std::cos(Roll), RY = C * std::cos(Roll), RZ = std::sin(Roll);
					const double L = 0.88 + 0.22 * Unit(Hash(H, 4));
					const Tone Low = Varied(Rgb(62, 78, 40), L, 0.0), Top = Varied(bHeart ? Rgb(112, 132, 68) : Rgb(98, 118, 58), L, 0.0);
					const double E = 0.004;
					uint32_t At[4];
					for (int Q = 0; Q < 4; ++Q)
					{
						const double Side = Q == 0 || Q == 3 ? -1.0 : 1.0, Rise = Q < 2 ? 0.0 : 1.0;
						const double PX = X + Foot * C + UX * High * Rise + RX * HalfWide * Side, PY = Y + Foot * S + UY * High * Rise + RY * HalfWide * Side, PZ = 0.01 + UZ * High * Rise + RZ * HalfWide * Side * Rise;
						// (lit as one soft bush: outward from its heart, and up)
						const double NX = (PX - X) * 1.6, NY = (PY - Y) * 1.6, NZ = 0.55 + 1.2 * PZ, NL = std::sqrt(NX * NX + NY * NY + NZ * NZ);
						At[Q] = Cards.Vert(PX, PY, std::max(0.0, PZ), NX / NL, NY / NL, NZ / NL, Rise > 0.5 ? Top : Low);
						M.Cards.Uvs.push_back(static_cast<float>(Side < 0.0 ? 0.5 + E : 1.0 - E));
						M.Cards.Uvs.push_back(static_cast<float>(Rise > 0.5 ? 0.5 + E : 1.0 - E));
					}
					Cards.Tri(At[0], At[1], At[2]);
					Cards.Tri(At[0], At[2], At[3]);
				}
			}

			/** A cabbage: a firm round head a hand and more across, light where its leaves close over each other, two leaves half
			 * open about it, and round it the great outer ones, as broad as they are long, hollow as a dish, their margins up and
			 * wavy, blue green with a pale rib, the lowest on the earth. Loose 0 to 1: how far the head has yet to close. */
			static void Cabbage(Writer& W, double X, double Y, double Big, double Loose, uint64_t Key)
			{
				const double Turn = 2.0 * Pi * Unit(Hash(Key, 1)), R = Big * (0.118 - 0.036 * Loose), Mid = 0.105 * Big;
				const Tone Pale = Mixed(Rgb(136, 152, 100), Rgb(110, 130, 86), Loose), Deep = Rgb(92, 114, 86), Rib = Rgb(152, 164, 126);
				// the head: a ball a little flat, each of its sides a leaf's back with the next one's edge over it
				constexpr int Round = 7;
				uint32_t Was[Round + 1] = {};
				const uint32_t Crown = W.Vert(X, Y, Mid + 0.92 * R, 0.0, 0.0, 1.0, Pale);
				for (int J = 1; J <= 3; ++J)
				{
					uint32_t Now[Round + 1] = {};
					const double Fall = 0.62 * J;
					for (int K = 0; K <= Round; ++K)
					{
						const double A = Turn + 2.0 * Pi * K / Round, C = std::cos(A), S = std::sin(A), Own = 1.0 + 0.1 * (Unit(Hash(Key, 5, static_cast<uint64_t>(K % Round * 4 + J))) - 0.5);
						const double L = (0.98 - 0.13 * J) * (K % 2 ? 1.06 : 0.92);
						Now[K] = W.Vert(X + Own * R * std::sin(Fall) * C, Y + Own * R * std::sin(Fall) * S, Mid + 0.92 * Own * R * std::cos(Fall), std::sin(Fall) * C, std::sin(Fall) * S, std::cos(Fall), Varied(Mixed(Pale, Deep, 0.22 * J), L, 0.0));
					}
					for (int K = 0; K < Round; ++K)
					{
						if (J == 1) W.Tri(Crown, Now[K], Now[K + 1]);
						else
						{
							W.Tri(Was[K], Now[K], Now[K + 1]);
							W.Tri(Was[K], Now[K + 1], Was[K + 1]);
						}
					}
					std::copy(std::begin(Now), std::end(Now), std::begin(Was));
				}
				// the leaves: two that stand half open against the head, then the outer ones, no two lying alike
				constexpr double Side[6] = { -1.0, -0.55, -0.07, 0.07, 0.55, 1.0 };
				for (int K = 0; K < 7; ++K)
				{
					const uint64_t H = Hash(Key, 2, static_cast<uint64_t>(K));
					const bool bNear = K < 2;
					const double A = Turn + (bNear ? 0.6 + Pi * K : 2.0 * Pi * (K - 2) / 5.0) + 0.6 * (Unit(H) - 0.5), C = std::cos(A), S = std::sin(A);
					const double Long = Big * (bNear ? 0.19 : 0.25 + 0.075 * Unit(Hash(H, 1))), Half = Long * (bNear ? 0.62 : 0.5 + 0.1 * Unit(Hash(H, 2)));
					// (how it stands off the head, and how it bends down again)
					double Up = bNear ? 1.35 - 0.3 * Loose : 0.62 + 0.5 * Unit(Hash(H, 3)) + 0.25 * Loose;
					const double Bend = bNear ? 0.42 : 0.4 + 0.24 * Unit(Hash(H, 4)), Wave = 4.0 + 3.0 * Unit(Hash(H, 5)), Dish = bNear ? 0.5 : 0.2 + 0.25 * Unit(Hash(H, 6)), Light = 0.9 + 0.2 * Unit(Hash(H, 7));
					constexpr double Wide[5] = { 0.34, 0.86, 1.04, 0.92, 0.46 }, Step[5] = { 0.0, 0.3, 0.3, 0.24, 0.13 };
					V3d P[5][6];
					double Out = bNear ? 0.55 * R : 0.4 * R, High = 0.03;
					for (int J = 0; J < 5; ++J)
					{
						if (J > 0)
						{
							Out += Step[J] * Long * std::cos(Up);
							High += Step[J] * Long * std::sin(Up);
							Up -= J == 4 ? 0.3 * Bend : 0.75 * Bend;
						}
						for (int I = 0; I < 6; ++I)
						{
							const double U = Side[I], At = Half * Wide[J] * U, Lap = U * U;
							// (the margin wavy and up, the tip round: its corners drawn back)
							const double Edge = Lap * (J == 4 ? 0.5 : 1.0) * (Dish * Half * Wide[J] + 0.014 * Big * std::sin(0.8 * Wave * J + 2.4 * U + 6.0 * Unit(H)));
							const double Reach = Out - (J == 4 ? 0.14 : J == 3 ? 0.05 : 0.0) * Long * Lap - (bNear ? 0.75 * At * At / std::max(0.02, R) : 0.0);
							P[J][I] = V3d{ X + Reach * C - At * S, Y + Reach * S + At * C, std::max(0.012 + 0.01 * std::fabs(U), High + Edge) };
						}
					}
					const Tone Blade = Varied(bNear ? Mixed(Deep, Pale, 0.45) : Deep, Light, 0.0), Back = Varied(Mixed(Blade, Rgb(128, 144, 118), 0.45), 0.86, 0.0);
					for (const bool bUnder : { false, true })
					{
						uint32_t Id[5][6];
						for (int J = 0; J < 5; ++J)
							for (int I = 0; I < 6; ++I)
							{
								const V3d Run = P[std::min(J + 1, 4)][I] - P[std::max(J - 1, 0)][I], Over = P[J][std::min(I + 1, 5)] - P[J][std::max(I - 1, 0)];
								V3d Nn = Norm3(Cross3(Run, Over));
								// (a leaf lets the light through: neither side as dark as a board's)
								Nn = Norm3((bUnder ? V3d{ -Nn.X, -Nn.Y, -Nn.Z } : Nn) + V3d{ 0.0, 0.0, bUnder ? 0.9 : 0.6 });
								const bool bRib = I == 2 || I == 3;
								Tone Ink = bUnder ? Back : bRib ? Mixed(Blade, Rib, 0.75 - 0.12 * J) : Varied(Blade, (std::fabs(Side[I]) > 0.9 ? 1.12 : 0.94) * (J == 0 ? 0.74 : 1.0), 0.0);
								if (bUnder && bRib) Ink = Mixed(Back, Rib, 0.5);
								Id[J][I] = W.Vert(P[J][I].X, P[J][I].Y, P[J][I].Z, Nn.X, Nn.Y, Nn.Z, Ink);
							}
						for (int J = 0; J < 4; ++J)
							for (int I = 0; I < 5; ++I)
							{
								// (the underside in three strips: it shows as an edge turned up, no more)
								if (bUnder && I % 2 == 1) continue;
								const int N = bUnder ? std::min(I + (I == 4 ? 1 : 2), 5) : I + 1;
								if (bUnder)
								{
									W.Tri(Id[J][I], Id[J + 1][N], Id[J + 1][I]);
									W.Tri(Id[J][I], Id[J][N], Id[J + 1][N]);
								}
								else
								{
									W.Tri(Id[J][I], Id[J + 1][I], Id[J + 1][N]);
									W.Tri(Id[J][I], Id[J + 1][N], Id[J][N]);
								}
							}
					}
				}
			}

			void ClutterMesh(int K, LandField::BaseMesh& M) const override
			{
				if (Land && K < CountryClut) return Land->ClutterMesh(K, M);
				if (Land) K -= CountryClut;
				M.Near = LandField::Mesh();
				Writer W(M.Near);
				M.Paint = 0;
				switch (K)
				{
				case CBrick:
				{
					if (Pt.bWorked)
					{
						// (as they fell: whole ones and halves, tipped on one another, crumbs of mortar between)
						Rng R(0xB40);
						for (int B = 0; B < 7; ++B)
						{
							const bool bCrumb = B >= 5;
							const double A = R.Range(0.0, 2.0 * Pi), D = 0.34 * std::sqrt(R.Next()), Turn = R.Range(0.0, 2.0 * Pi), Tip = B % 3 == 1 ? 0.5 : 0.12;
							Lying L;
							L.Up = Norm3(V3d{ R.Range(-Tip, Tip), R.Range(-Tip, Tip), 1.0 });
							L.U = Norm3(Cross3(V3d{ -std::sin(Turn), std::cos(Turn), 0.0 }, L.Up));
							L.V = Cross3(L.Up, L.U);
							L.O = V3d{ D * std::cos(A), D * std::sin(A), bCrumb ? 0.01 : B % 3 == 1 ? 0.05 : 0.026 };
							const Tone C = B == 2 || bCrumb ? Pt.Rubble[1] : Sty == South ? Pt.Rubble[2] : Pt.Core;
							Shard(W, L, bCrumb ? 0.035 : B % 2 ? 0.118 : 0.066, bCrumb ? 0.03 : 0.056, bCrumb ? 0.02 : 0.034, bCrumb ? 0.5 : 0.1, Hash(0xB45, static_cast<uint64_t>(B)), Wearing(Mixed(Varied(C, R.Range(0.82, 1.12), 0.0), Pt.Dust, 0.45 * R.Next()), LandField::OfHewn));
						}
						M.FarFrom = 26.0f;
						break;
					}
					// three to five bricks lying about, whole and broken (a brick 0.22 by 0.1 by 0.065)
					for (int B = 0; B < 5; ++B)
					{
						const double A = 2.0 * Pi * Unit(Hash(0xB41, static_cast<uint64_t>(B))), D = 0.25 * Unit(Hash(0xB42, static_cast<uint64_t>(B)));
						const double Long = Unit(Hash(0xB43, static_cast<uint64_t>(B))) < 0.4 ? 0.11 : 0.22;
						const Tone C = B % 3 == 2 ? Varied(Pt.Rubble[1], 1.0, 0.0) : Varied(Pt.Core, 0.95 + 0.12 * Unit(Hash(0xB44, static_cast<uint64_t>(B))), 0.0);
						W.Box(D * std::cos(A), D * std::sin(A), 0.02, 0.5 * Long, 0.05, 0.034, A * 1.7, C);
					}
					M.FarFrom = 22.0f;
					break;
				}
				case CChunk:
				{
					if (Pt.bWorked)
					{
						// (a lump of the wall and what broke off it)
						Rng R(0xC40);
						for (int B = 0; B < 6; ++B)
						{
							const double Sz = B == 0 ? 0.19 : R.Range(0.035, 0.1), A = R.Range(0.0, 2.0 * Pi), D = B == 0 ? 0.0 : R.Range(0.2, 0.45), Turn = R.Range(0.0, 2.0 * Pi);
							Lying L;
							L.Up = Norm3(V3d{ R.Range(-0.3, 0.3), R.Range(-0.3, 0.3), 1.0 });
							L.U = Norm3(Cross3(V3d{ -std::sin(Turn), std::cos(Turn), 0.0 }, L.Up));
							L.V = Cross3(L.Up, L.U);
							L.O = V3d{ D * std::cos(A), D * std::sin(A), 0.35 * Sz };
							Shard(W, L, Sz, 0.78 * Sz, 0.55 * Sz, 0.38, Hash(0xC41, static_cast<uint64_t>(B)), Wearing(Mixed(Varied(Pt.Rubble[B % 2], R.Range(0.85, 1.1), 0.0), Pt.Dust, 0.3 * R.Next()), LandField::OfHewn));
						}
						M.FarFrom = 40.0f;
						break;
					}
					Lump(W, 0.0, 0.0, 0.0, 0.22, 0.18, 0xC4C7, Varied(Pt.Rubble[1], 1.05, 0.0), Varied(Pt.Rubble[1], 0.65, 0.0));
					Lump(W, 0.3, 0.1, 0.0, 0.12, 0.1, 0xC4C8, Varied(Pt.Rubble[0], 1.05, 0.0), Varied(Pt.Rubble[0], 0.65, 0.0));
					M.FarFrom = 40.0f;
					break;
				}
				case CTiles:
				{
					if (Pt.bWorked)
					{
						// (slates or tiles off the roof, each broken its own way, a few leaning on another)
						Rng R(0x711D);
						for (int B = 0; B < 8; ++B)
						{
							const double A = R.Range(0.0, 2.0 * Pi), D = 0.06 + 0.42 * R.Next(), Turn = R.Range(0.0, 2.0 * Pi), Tip = B % 4 == 1 ? 0.4 : 0.07;
							Lying L;
							L.Up = Norm3(V3d{ R.Range(-Tip, Tip), R.Range(-Tip, Tip), 1.0 });
							L.U = Norm3(Cross3(V3d{ -std::sin(Turn), std::cos(Turn), 0.0 }, L.Up));
							L.V = Cross3(L.Up, L.U);
							L.O = V3d{ D * std::cos(A), D * std::sin(A), B % 4 == 1 ? 0.03 : 0.009 };
							Shard(W, L, R.Range(0.035, 0.11), R.Range(0.03, 0.075), 0.007, 0.42, Hash(0x7122, static_cast<uint64_t>(B)), Wearing(Mixed(Varied(Pt.Roof, R.Range(0.72, 1.08), 0.0), Pt.Dust, 0.15 + 0.45 * R.Next()), LandField::OfHewn));
						}
						M.FarFrom = 20.0f;
						break;
					}
					// shards of slate or tile, lying flat-ish
					for (int B = 0; B < 6; ++B)
					{
						const double A = 2.0 * Pi * Unit(Hash(0x711E, static_cast<uint64_t>(B))), D = 0.3 * Unit(Hash(0x711F, static_cast<uint64_t>(B)));
						const double Sz = 0.04 + 0.06 * Unit(Hash(0x7120, static_cast<uint64_t>(B)));
						W.Box(D * std::cos(A), D * std::sin(A), 0.008, Sz * 1.4, Sz, 0.008, A, Varied(Pt.Roof, 0.9 + 0.2 * Unit(Hash(0x7121, static_cast<uint64_t>(B))), 0.0));
					}
					M.FarFrom = 16.0f;
					break;
				}
				case CTimber:
				{
					Beam(W, V3d{ -0.6, 0.0, 0.04 }, V3d{ 0.6, 0.1, 0.12 }, 0.09, Pt.Timber);
					Beam(W, V3d{ -0.2, -0.3, 0.03 }, V3d{ 0.3, 0.25, 0.05 }, 0.03, Pt.Timber);
					M.FarFrom = 30.0f;
					break;
				}
				case CLeaf:
				{
					// (a potato from May to August, a cabbage the rest of the year: LandCity's beds are asked by the month)
					const bool bSpud = Fd.SeasonMonth() >= 5 && Fd.SeasonMonth() <= 8;
					if (bSpud) Potato(M, 0.0, 0.0, 1.0, 0x1EAF);
					else Cabbage(W, 0.0, 0.0, 1.0, 0.2, 0x1EB0);
					M.Paint = bSpud ? 2 : 0; // (a cabbage doesn't lean in the wind as grass does)
					M.FarFrom = 26.0f;
					break;
				}
				case CSpuds:
				{
					for (int B = 0; B < 3; ++B)
					{
						const uint64_t H = Hash(0x59D5, static_cast<uint64_t>(B));
						Potato(M, (B - 1) / 3.0 + 0.08 * (Unit(H) - 0.5), 0.07 * (Unit(Hash(H, 1)) - 0.5), 0.86 + 0.26 * Unit(Hash(H, 2)), H);
					}
					M.Paint = 2;
					M.FarFrom = 38.0f;
					break;
				}
				case CHeads:
				{
					for (int B = 0; B < 2; ++B)
					{
						const uint64_t H = Hash(0xCAB6, static_cast<uint64_t>(B));
						Cabbage(W, (B - 0.5) * 0.5 + 0.08 * (Unit(H) - 0.5), 0.08 * (Unit(Hash(H, 1)) - 0.5), B == 0 ? 1.08 : 0.86, B == 0 ? 0.05 : 0.75, H);
					}
					M.Paint = 0; // (they don't lean in the wind as grass does)
					M.FarFrom = 38.0f;
					break;
				}
				case CGrass:
				{
					// a worn tuft: some blades, straw at their tips
					const Tone Foot = Varied(Grass, 0.75, 0.0), Tip = Mixed(Grass, Rgb(170, 160, 120), 0.35);
					for (int B = 0; B < 9; ++B)
					{
						const double A = 2.0 * Pi * B / 9.0 + 0.4 * Unit(Hash(0x6A5, static_cast<uint64_t>(B)));
						const double Hgt = 0.18 + 0.18 * Unit(Hash(0x6A6, static_cast<uint64_t>(B)));
						W.Blade(0.03 * std::cos(A), 0.03 * std::sin(A), 0.0, 0.12 * std::cos(A), 0.12 * std::sin(A), Hgt, 0.035, Foot, Tip);
					}
					M.Paint = 2;
					M.FarFrom = 30.0f;
					break;
				}
				case CWeed:
				default:
				{
					// a dry weed of the waste ground, its stalks and seed heads
					const Tone Stalk = Rgb(112, 104, 76), Head = Rgb(150, 136, 104);
					if (Pt.bWorked)
					{
						// (worked: what grows out of rubble, goosefoot and willowherb: thin stems with narrow leaves all the way
						// up, dusty, drying from below. Light as the grass beside them: as thin as they are, a shade darker they read
						// as black scrawls on the ground)
						const Tone Green = Varied(Mixed(Grass, Rgb(116, 122, 84), 0.6), 1.12, 0.0), Dry = Rgb(150, 130, 94);
						for (int B = 0; B < 6; ++B)
						{
							const uint64_t Of = static_cast<uint64_t>(B);
							const double A = 2.0 * Pi * (B + 0.6 * Unit(Hash(0x3EE, Of))) / 6.0, Hgt = 0.26 + 0.38 * Unit(Hash(0x3EF, Of)), Out = Hgt * (0.12 + 0.3 * Unit(Hash(0x3F0, Of)));
							const double Fx = 0.05 * std::cos(A), Fy = 0.05 * std::sin(A);
							W.Blade(Fx, Fy, 0.0, Out * std::cos(A), Out * std::sin(A), Hgt, 0.011, Dry, Mixed(Green, Dry, 0.4));
							for (int L = 0; L < 6; ++L)
							{
								const double T = 0.14 + 0.15 * L, Turn = A + 2.4 * L, Long = 0.09 * (1.15 - 0.8 * T);
								const Tone C = Varied(Mixed(Dry, Green, Smooth(0.0, 0.5, T)), 0.85 + 0.3 * Unit(Hash(0x3F1, Of, static_cast<uint64_t>(L))), 0.0);
								const double Lx = Fx + Out * T * std::cos(A), Ly = Fy + Out * T * std::sin(A), Lz = Hgt * T;
								W.Blade(Lx, Ly, Lz, Lx + Long * std::cos(Turn), Ly + Long * std::sin(Turn), Lz + 0.35 * Long, 0.022, C, C);
							}
						}
						M.Paint = 2;
						M.FarFrom = 34.0f;
						break;
					}
					for (int B = 0; B < 5; ++B)
					{
						const double A = 2.0 * Pi * B / 5.0 + 0.5 * Unit(Hash(0x3EE, static_cast<uint64_t>(B)));
						const double Hgt = 0.45 + 0.35 * Unit(Hash(0x3EF, static_cast<uint64_t>(B)));
						W.Blade(0.0, 0.0, 0.0, 0.15 * std::cos(A), 0.15 * std::sin(A), Hgt, 0.03, Stalk, Stalk);
						W.Bead(0.15 * std::cos(A), 0.15 * std::sin(A), Hgt, 0.03, 0.06, Head, Stalk);
					}
					M.Paint = 2;
					M.FarFrom = 34.0f;
					break;
				}
				}
				M.Far = LandField::Mesh();
			}

			// ---------------------------------------------------------------- the kit (built here, no file)

			/** With the row "citywrecks" the burnt-out cars and the lorry are models of their own (Content/Models/City, made by
			 * tools/city-wrecks out of the game's own vehicles), and some of the cars lie on their side. The country round the
			 * city (the row "outskirts") keeps its own kit's folder. */
			const char* KitFolder(int K) const override { return LandSlot(K) >= 0 ? Land->KitFolder(LandSlot(K)) : bWrecks ? "City" : ""; }
			static bool IsWreck(int K) { return K == KWreck || K == KWreckOver || K == KLorry; }
			const char* KitName(int K) const override
			{
				if (const int Own = LandSlot(K); Own >= 0) return Land->KitName(Own);
				if (const int Thing = PlotThing(K); Thing >= 0) return Thing == 0 ? "GardenFence" : "GardenHut";
				if (const int Torn = TornMore(K); Torn > 0) return Torn == 1 ? "CityShellTreeB" : "CityShellTreeC";
				static const char* const RowNames[16] = { "CityRow2Holed", "CityRow2Gutted", "CityRow2Half", "CityRow2Stump", "CityRow3Holed", "CityRow3Gutted",
				                                          "CityRow3Half", "CityRow3Stump", "CityRow4Holed", "CityRow4Gutted", "CityRow4Half", "CityRow4Stump",
				                                          "CityRow5Holed", "CityRow5Gutted", "CityRow5Half", "CityRow5Stump" };
				if (K >= KRow0 && K < KRow0 + 16) return RowNames[K - KRow0];
				switch (K)
				{
				case KVilla0: return "CityVillaHoled";
				case KVilla0 + 1: return "CityVillaBurnt";
				case KVilla0 + 2: return "CityVillaHalf";
				case KVilla0 + 3: return "CityVillaWhole";
				case KShed: return "CityShed";
				case KChimney: return "CityChimney";
				case KTower: return "CityWaterTower";
				case KWarehouse: return "CityWarehouse";
				case KSpire: return "CitySpire";
				case KDome: return "CityDome";
				case KStation: return "CityStation";
				case KHeap: return "CityHeap";
				case KScatter: return "CityScatter";
				case KLoneWall: return "CityLoneWall";
				case KShellTree: return "CityShellTree";
				case KStump: return "CityTreeStump";
				case KLamp: return "CityLamp";
				case KLampBent: return "CityLampBent";
				case KWreck: return "CityCarWreck";
				case KRowWhole0: return "CityRow2Whole";
				case KRowWhole0 + 1: return "CityRow3Whole";
				case KRowWhole0 + 2: return "CityRow4Whole";
				case KRowWhole0 + 3: return "CityRow5Whole";
				case KBarricade: return "CityBarricade";
				case KHedgehog: return "CityHedgehog";
				case KWire: return "CityWireCoil";
				case KPole: return "CityTramPole";
				case KPoleLean: return "CityTramPoleLean";
				case KLorry: return "CityLorryWreck";
				case KTram: return "CityTramWreck";
				case KStrike: return "CityShellStrike";
				case KVillaB0: return "CityVillaSquareHoled";
				case KVillaB0 + 1: return "CityVillaSquareBurnt";
				case KVillaB0 + 2: return "CityVillaSquareHalf";
				case KVillaB0 + 3: return "CityVillaSquareWhole";
				case KWreckOver: return bWrecks ? "CityCarWreckOver" : nullptr;
				default: return nullptr;
				}
			}
			bool KitBuilt(int K) const override { return LandSlot(K) >= 0 ? Land->KitBuilt(LandSlot(K)) : (K >= 0 && K < KSlots && !(bWrecks && IsWreck(K))) || PlotThing(K) >= 0 || TornMore(K) > 0; }
			bool KitOnPlot(int K) const override { return LandSlot(K) >= 0 ? Land->KitOnPlot(LandSlot(K)) : K < KSlots; }
			bool KitLow(int K) const override { return LandSlot(K) >= 0 ? Land->KitLow(LandSlot(K)) : K == KScatter || K == KStrike; }

			/** Whether a slot is a building (three levels, drawn as a house). */
			static bool IsBuilding(int K) { return (K >= KRow0 && K < KVilla0 + 4) || (K >= KShed && K <= KStation) || K == KLoneWall || (K >= KRowWhole0 && K < KRowWhole0 + 4) || (K >= KVillaB0 && K < KVillaB0 + 4); }

			/** A terrace building's own paints: a third of them brick-faced (in a plaster style, the plaster never put on),
			 * a fifth a darker, older plaster; the rest the street's own. Each slot one building, so the street mixes them. */
			Paints RowPaints(uint64_t Key, bool bPlainest) const
			{
				Paints Q = Whose != Eastern::No ? EasternBlock(Pt, Key) : Pt;
				Q.bPlainest = bPlainest;
				if (Whose != Eastern::No) return Q;
				RoofOwn(Q, Key);
				// (a plastered town's houses each their own old wash, all of them gone gray: stone gray, ochre, umber, a faded rose, cream)
				if (Q.bRoofs && Q.bPlaster)
				{
					const Tone Washes[5] = { Rgb(148, 146, 138), Rgb(158, 140, 112), Rgb(140, 128, 113), Rgb(150, 128, 113), Rgb(166, 158, 140) };
					const Tone& Wash = Washes[std::min(4, static_cast<int>(5.0 * Unit(Hash(Key, 0x3A5E))))];
					for (Tone& C : Q.Face) C = Wearing(Mixed(C, Wash, 0.7), C.Made);
				}
				const double U = Unit(Hash(Key, 0xB21C));
				if (U < 0.33)
				{
					for (int I = 0; I < 3; ++I) Q.Face[I] = Varied(Mixed(Pt.Core, Pt.Rubble[0], 0.3), 0.9 + 0.09 * I, 0.0);
					Q.bPlaster = false;
				}
				else if (U < 0.53)
				{
					for (int I = 0; I < 3; ++I) Q.Face[I] = Varied(Mixed(Q.bRoofs ? Q.Face[I] : Pt.Face[I], Rgb(96, 88, 78), 0.4), 1.0, 0.0);
				}
				return Q;
			}

			/** How many of its leaves a torn tree still carries (0 to 1), and their colour: by the month and how far north. */
			double TornLeaves() const
			{
				const int Month = std::clamp(Fd.SeasonMonth(), 1, 12);
				if (Fd.Snow > 0.0) return 0.0;
				if (std::fabs(Fd.Lat) < 30.0) return 1.0;
				return Month >= 5 && Month <= 9 ? 1.0 : Month == 10 ? 0.55 : Month == 4 ? 0.35 : 0.0;
			}
			Tone TornLeaf() const
			{
				const int Month = std::clamp(Fd.SeasonMonth(), 1, 12);
				return Month == 10 && std::fabs(Fd.Lat) >= 30.0 ? Rgb(134, 104, 52) : Rgb(80, 94, 54);
			}

			/** A slot's levels, built: near, the middle, plain, and (3) a building's plainest. */
			void Make(int K, int Level, LandField::Mesh& Out) const
			{
				const bool bPlainest = Level >= 3;
				const int Lod = std::min(Level, 2);
				Paints Ours = Pt;
				Ours.bPlainest = bPlainest;
				Writer W(Out);
				const uint64_t Key = Hash(Seed ^ 0xC17EC17Eull, static_cast<uint64_t>(K));
				if (const int Thing = PlotThing(K); Thing >= 0)
				{
					if (bSand && Thing == 0) MudWall(W, Ours, Key, Lod >= 2 ? 1 : 0);
					else if (Whose != Eastern::No && Whose != Eastern::Japan && Thing == 0) MudWall(W, EasternPaints(Ours, Whose, Key), Key, Lod >= 2 ? 1 : 0);
					else if (bSand) Shade(W, Ours, V3d{}, 2.6, 2.3, 2.0, Key, Lod >= 2 ? 1 : 0);
					else if (Thing == 0) GardenFence(W, Key, Lod >= 2 ? 1 : 0);
					else GardenHut(W, Key, Lod >= 2 ? 1 : 0);
					return;
				}
				if (TornMore(K) > 0)
				{
					TornTree(W, Key, Lod, false, TornLeaves(), TornLeaf());
					return;
				}
				if (K >= KRow0 && K < KRow0 + 16)
				{
					const int Storeys = 2 + (K - KRow0) / 4, St = (K - KRow0) % 4;
					const bool bShops = Storeys >= 4 && Unit(Hash(Key, 0x5409)) < 0.6;
					if (Whose != Eastern::No && Storeys < 5)
					{
						EasternRow(W, Ours, Whose, Storeys, St, Key, Lod, FrontOf(Storeys), DeepOf(Storeys));
						return;
					}
					const Paints Own = RowPaints(Key, bPlainest);
					if (Lod == 2 && !Own.bWindowsFar) RowFar(W, Own, Storeys, St, Key, FrontOf(Storeys), DeepOf(Storeys));
					else RowHouse(W, Own, Storeys, St, Key, Lod, bShops, FrontOf(Storeys), DeepOf(Storeys));
					return;
				}
				if (K >= KVilla0 && K < KVilla0 + 4)
				{
					if (Whose != Eastern::No) EasternVilla(W, Ours, Whose, K - KVilla0, Key, Lod, 10.4, 8.8);
					else
					{
						RoofOwn(Ours, Key);
						Villa(W, Ours, K - KVilla0, Key, Lod, 10.4, 8.8);
					}
					return;
				}
				if (K >= KVillaB0 && K < KVillaB0 + 4)
				{
					if (Whose != Eastern::No) EasternVilla(W, Ours, Whose, K - KVillaB0, Key, Lod, 9.0, 9.0);
					else
					{
						RoofOwn(Ours, Key);
						Villa(W, Ours, K - KVillaB0, Key, Lod, 9.0, 9.0);
					}
					return;
				}
				if (K >= KRowWhole0 && K < KRowWhole0 + 4)
				{
					const int Storeys = 2 + (K - KRowWhole0);
					const bool bShops = Storeys >= 4 && Unit(Hash(Key, 0x5409)) < 0.6;
					if (Whose != Eastern::No && Storeys < 5)
					{
						EasternRow(W, Ours, Whose, Storeys, SWhole, Key, Lod, FrontOf(Storeys), DeepOf(Storeys));
						return;
					}
					const Paints Own = RowPaints(Key, bPlainest);
					if (Lod == 2 && !Own.bWindowsFar) RowFar(W, Own, Storeys, SWhole, Key, FrontOf(Storeys), DeepOf(Storeys));
					else RowHouse(W, Own, Storeys, SWhole, Key, Lod, bShops, FrontOf(Storeys), DeepOf(Storeys));
					return;
				}
				// (works and stations have iron over them everywhere)
				if (Ours.bFlat && (K == KShed || K == KStation)) Ours.Roof = Rgb(128, 108, 88);
				// (and a great hall's dome is copper gone green or lead, whatever its town's houses wear)
				if (Ours.bRoofs && (K == KShed || K == KStation || K == KWarehouse)) Ours.Roof = Wearing(Rgb(98, 100, 102), Sty == East ? LandField::OfNone : LandField::OfSlate);
				if (Ours.bRoofs && K == KDome) Ours.Roof = Wearing(Sty == East ? Rgb(94, 110, 98) : Rgb(108, 114, 112), LandField::OfNone);
				switch (K)
				{
				case KShed: Shed(W, Ours, Key, Lod, 30.0, 18.0); break;
				case KChimney: Chimney(W, Ours, Key, Lod); break;
				case KTower: Tower(W, Ours, Key, Lod); break;
				case KWarehouse:
					if (Lod == 2 && !Ours.bWindowsFar) RowFar(W, Ours, 5, SGutted, Key, 28.0, 14.0);
					else RowHouse(W, Ours, 5, SGutted, Key, Lod, false, 28.0, 14.0);
					break;
				case KSpire:
					if (bMinarets) Mosque(W, Ours, Key, Lod, false, Fd.Lon < 11.8);
					else if (Whose != Eastern::No) EasternGate(W, Ours, Whose, Key, Lod);
					else Church(W, Ours, Key, Lod);
					break;
				case KDome:
					if (bMinarets) Mosque(W, Ours, Key, Lod, true, Fd.Lon < 11.8);
					else DomeHall(W, Ours, Key, Lod);
					break;
				case KStation: Station(W, Ours, Key, Lod); break;
				case KHeap: Heap(W, 0.0, 0.0, 4.5, 3.4, 1.9, Key, Ours, Lod, 40, 5); break;
				case KScatter: Heap(W, 0.0, 0.0, 2.6, 2.0, 0.22, Key, Ours, Lod == 0 && !Ours.bWorked ? 1 : Lod, Ours.bWorked ? 14 : 0, 0); break;
				case KLoneWall: LoneWall(W, Ours, Key, Lod); break;
				case KShellTree:
				case KStump:
					if (bSand) TornPalm(W, Key, Lod, K == KStump);
					else if (Ours.bWorked) TornTree(W, Key, Lod, K == KStump, TornLeaves(), TornLeaf());
					else ShellTree(W, Key, Lod, K == KStump);
					break;
				case KLamp: Lamp(W, Ours, Lod, false); break;
				case KLampBent: Lamp(W, Ours, Lod, true); break;
				case KWreck:
				case KWreckOver: Wreck(W, Key, Lod); break;
				case KBarricade: Barricade(W, Ours, Key, Lod); break;
				case KHedgehog: Hedgehog(W, Key); break;
				case KWire: WireCoil(W, Ours, Key, Lod); break;
				case KPole: TramPole(W, Ours, Key, Lod, false); break;
				case KPoleLean: TramPole(W, Ours, Key, Lod, true); break;
				case KLorry: Lorry(W, Key, Lod); break;
				case KTram: Tram(W, Ours, Key, Lod); break;
				case KStrike: Strike(W, Ours, Key, Lod); break;
				default: W.Box(0.0, 0.0, 1.0, 1.0, 1.0, 1.0, 0.0, Rgb(150, 146, 136)); break;
				}
			}

			void KitPlain(int K, LandField::BaseMesh& M) const override
			{
				if (const int Own = LandSlot(K); Own >= 0) return Land->KitPlain(Own, M);
				M.Near = LandField::Mesh();
				M.Mid = LandField::Mesh();
				M.Far = LandField::Mesh();
				Make(K, 0, M.Near);
				if (IsBuilding(K))
				{
					Make(K, 1, M.Mid);
					Make(K, 2, M.Far);
					M.Crown = LandField::Mesh();
					if (Pt.bWindowsFar) Make(K, 3, M.Crown);
					// (East Asia's houses, all shops and dark timber, by the light of their own plain level)
					const int Row = K >= KRowWhole0 && K < KRowWhole0 + 4 ? K - KRowWhole0 : K >= KRow0 && K < KRow0 + 16 ? (K - KRow0) / 4 : -1;
					const bool bVilla = (K >= KVilla0 && K < KVilla0 + 4) || (K >= KVillaB0 && K < KVillaB0 + 4);
					if (Whose != Eastern::No && Pt.bWindowsFar && (bVilla || (Row >= 0 && Row < 3)))
						LightAs(M.Crown, M.Far, bVilla ? K != KVilla0 && K != KVilla0 + 3 && K != KVillaB0 && K != KVillaB0 + 3 : K < KVilla0 && (K - KRow0) % 4 != SHoled);
					M.MidFrom = 90.0f;
					// (the battle takes a house's plain level at 2.14 times this at its usual lens, from 300 m at most: with
					// its windows on it, it can stand in from 240 m)
					M.FarFrom = Pt.bWindowsFar ? 112.0f : 300.0f;
					M.Class = LandField::BaseMesh::Draw::House;
				}
				else
				{
					// (the heaps, trees, lamps, wrecks and the street's defences: near, then plain)
					Make(K, 2, M.Far);
					// (a heap's hundred bricks are for the street one stands in)
					if (Pt.bWorked && (K == KHeap || K == KScatter || K == KBarricade || K == KShellTree || K == KStump || TornMore(K) > 0))
					{
						Make(K, 1, M.Mid);
						M.MidFrom = K == KScatter ? 35.0f : 45.0f;
					}
					M.FarFrom = PlotThing(K) == 0 ? 60.0f : PlotThing(K) == 1 ? 80.0f : K == KHeap ? 160.0f : K == KScatter ? 70.0f : K == KStrike ? 90.0f : K == KWire ? 60.0f : K == KBarricade || K == KTram ? 140.0f : 110.0f;
					M.Class = (K == KHeap || K == KShellTree || TornMore(K) > 0 || K == KBarricade || K == KTram || K == KPole || K == KPoleLean) ? LandField::BaseMesh::Draw::Big : LandField::BaseMesh::Draw::Shrub;
				}
			}

			void KitLook(int K, LandField::BaseMesh& M) const override
			{
				if (const int Own = LandSlot(K); Own >= 0) return Land->KitLook(Own, M);
				auto Stands = [&M](float Mid, float Half, float Across, float Trunk) {
					M.bSight = true;
					M.SightMid = Mid;
					M.SightHalf = Half;
					M.SightAcross = Across;
					M.SightTrunk = Trunk;
				};
				if (IsBuilding(K)) Stands(0.5f, 0.5f, 0.7f, 0.0f);
				else if (K == KHeap || K == KBarricade) Stands(0.4f, 0.4f, 0.6f, 0.0f);
				else if (K == KLorry || K == KTram) Stands(0.5f, 0.5f, 0.6f, 0.0f);
				else if (K == KShellTree || K == KStump || TornMore(K) > 0) Stands(0.5f, 0.5f, 0.1f, 0.3f);
				else if (K == KWreck || K == KWreckOver) Stands(0.5f, 0.5f, 0.55f, 0.0f);
				else if (PlotThing(K) == 1) Stands(0.5f, 0.5f, 0.6f, 0.0f);
				// (a wreck read from its file: its middle level, and its few plain blocks only where they are a dozen pixels high)
				if (bWrecks && IsWreck(K) && !M.Mid.Empty())
				{
					M.MidFrom = K == KLorry ? 75.0f : 60.0f;
					M.FarFrom = K == KLorry ? 240.0f : 180.0f;
					M.Class = LandField::BaseMesh::Draw::Big;
				}
			}

			/** With the row, which way a wreck was going (half of them the other way along the street) and which car it is, by
			 * the place alone: what else stands in the city stays where it was. */
			void Vary(int& Kind, double& Yaw, double X, double Y) const
			{
				if (!bWrecks || !IsWreck(Kind)) return;
				const uint64_t Here = Hash(Hash(Seed ^ 0x3EC5ull, static_cast<uint64_t>(std::llround(X * 4.0))), static_cast<uint64_t>(std::llround(Y * 4.0)));
				if (Unit(Hash(Here, 1)) < 0.5) Yaw += Pi;
				if (Kind == KWreck && Unit(Hash(Here, 2)) < 0.35) Kind = KWreckOver;
			}

			// ---------------------------------------------------------------- what stands on it

			/** A state for a building, by how ruined the city is there: no two side by side alike. */
			int StateOf(double Ru, double U) const
			{
				// (now and then one untouched where the city is least broken, its shutters closed and its glass in: one in
				// seven at the quiet edge, none in the worst of it)
				const double Whole = std::clamp(0.36 - 0.42 * Ru, 0.0, 0.18);
				if (U < Whole) return SWhole;
				const double V = (U - Whole) / (1.0 - Whole);
				// (at its worst: a quarter holed, a third shells, a fifth half down, a fifth stumps)
				const double Holed = 0.62 - 0.4 * Ru, Gutted = Holed + 0.18 + 0.15 * Ru, Half = Gutted + 0.1 + 0.1 * Ru;
				return V < Holed ? SHoled : V < Gutted ? SGutted : V < Half ? SHalf : SStump;
			}
			/** A slot for a terrace's or a block's building of so many storeys in a state. */
			static int RowSlot(int Storeys, int St) { return St == SWhole ? KRowWhole0 + (Storeys - 2) : KRow0 + (Storeys - 2) * 4 + St; }

			void Sites(Host& H) override
			{
				// No city cells at all (a recording that names the look on a field of its own): the rings round its town.
				{
					int Cells = 0;
					for (size_t K = 0; K < Fd.Ground.size(); ++K)
					{
						const int G = Fd.Ground[K];
						if (G < 0 || static_cast<size_t>(G) >= Fd.Grounds.size()) continue;
						const std::string& Gn = Fd.Grounds[static_cast<size_t>(G)];
						if (Gn == "buildings" || Gn == "suburb" || Gn == "industry") ++Cells;
					}
					bRings = Cells * 12 < static_cast<int>(std::max<size_t>(1, Fd.Ground.size())) && Fd.bTown;
				}
				Band0 = H.Band() - 20.0;
				Rng R(H.Seed() ^ 0xC17A);
				int Built = 0, Damaged = 0;
				// The landmark first, by the heart: the first place near the town's middle it fits.
				{
					const double Long = Mark == KStation ? 61.0 : Mark == KSpire ? 39.0 : 25.0, Deep = Mark == KStation ? 31.0 : Mark == KSpire ? 14.0 : 25.0;
					bool bDone = false;
					for (int Ring = 0; Ring < 30 && !bDone; ++Ring)
						for (int K = 0; K < 16 && !bDone; ++K)
						{
							const double A = K * 2.0 * Pi / 16.0 + Ring * 0.41, D = 12.0 + Ring * 9.0;
							const double X = CX + D * std::cos(A), Y = CY + D * std::sin(A);
							const double Yaw = Main.Axis + (Ring % 2 ? 0.5 * Pi : 0.0);
							// (the station's centre is its hall's: its tower sticks out in front, so its long side wants more)
							const double Off = Mark == KStation ? -3.5 : Mark == KSpire ? -0.0 : 0.0;
							const double PX = X + Off * std::cos(Yaw), PY = Y + Off * std::sin(Yaw);
							if (H.House(KitOf(Mark), PX, PY, Yaw, Long, Deep))
							{
								++Built;
								++Damaged;
								bDone = true;
								MarkX = PX;
								MarkY = PY;
							}
						}
				}
				// (and the quarters' own mosques about it, their minarets over the roofs)
				if (bMinarets)
				{
					Rng Own(H.Seed() ^ 0x3A7E);
					std::vector<std::pair<double, double>> Ats{ { MarkX, MarkY } };
					for (int K = 0; K < 500 && Ats.size() < 5; ++K)
					{
						const double X = Own.Range(-0.5 * H.Band(), Fd.Width() + 0.5 * H.Band()), Y = Own.Range(-0.5 * H.Band(), Fd.Depth() + 0.5 * H.Band());
						const int Q = Quarter(X, Y);
						if ((Q != 2 && Q != 1) || std::any_of(Ats.begin(), Ats.end(), [&](const std::pair<double, double>& A) { return std::hypot(A.first - X, A.second - Y) < 170.0; })) continue;
						if (!H.House(KitOf(KSpire), X, Y, GridAt(X, Y).Axis + 0.5 * Pi * Own.Below(4), 15.0, 15.0)) continue;
						Ats.push_back({ X, Y });
						++Built;
					}
				}
				// The industry's chimneys and its water tower, before its sheds take the ground: from its own places, two
				// stacks and a tower where there is industry at all (the works seen from across the city).
				{
					std::vector<std::pair<double, double>> Works;
					for (double Y = -H.Band() + 10.0; Y < Fd.Depth() + H.Band(); Y += 20.0)
						for (double X = -H.Band() + 10.0; X < Fd.Width() + H.Band(); X += 20.0)
							if (Quarter(X, Y) == 3) Works.push_back({ X, Y });
					int Stacks = 0, Towers = 0;
					for (int K = 0; K < 120 && !Works.empty() && (Stacks < 2 || Towers < 1); ++K)
					{
						const std::pair<double, double> At = Works[static_cast<size_t>(R.Below(static_cast<int>(Works.size())))];
						const double DX = R.Range(-8.0, 8.0);
						const double DY = R.Range(-8.0, 8.0);
						const double Yaw = R.Range(0.0, 2.0 * Pi);
						const bool bTower = Stacks >= 2 || (Towers < 1 && K % 3 == 2);
						if (H.House(KitOf(bTower ? KTower : KChimney), At.first + DX, At.second + DY, Yaw, bTower ? 11.0 : 5.0, bTower ? 11.0 : 5.0))
						{
							++Built;
							(bTower ? Towers : Stacks) += 1;
						}
					}
				}
				// The blocks: each grid's blocks, walked round their four sides, a building fronting each side's street, wall
				// to wall along it; a suburb's houses each in its garden; the industry's sheds, a chimney, a water tower.
				const double Reach = std::max(Fd.Width(), Fd.Depth()) + 2.0 * H.Band();
				const Grid* Grids[3] = { &Old, &Main, &Suburb };
				int LastSlot = -1, LastVilla = -1;
				std::vector<Sited> Yarders; // (the suburbs' houses, on trial "yards")
				for (int Gi = 0; Gi < 3; ++Gi)
				{
					const Grid& G = *Grids[Gi];
					const int NU = static_cast<int>(Reach / G.PU) + 2, NV = static_cast<int>(Reach / G.PV) + 2;
					for (int J = -NV; J <= NV; ++J)
						for (int I = -NU; I <= NU; ++I)
						{
							// the block between the streets' middles at I*PU and (I+1)*PU: its edge the street's side
							const double U0 = I * G.PU + 0.5 * G.Street + 1.6, U1 = (I + 1) * G.PU - 0.5 * G.Street - 1.6;
							const double V0 = J * G.PV + 0.5 * G.Street + 1.6, V1 = (J + 1) * G.PV - 0.5 * G.Street - 1.6;
							double MX, MY;
							G.ToWorld(0.5 * (U0 + U1), 0.5 * (V0 + V1), MX, MY);
							if (MX < -H.Band() || MY < -H.Band() || MX > Fd.Width() + H.Band() || MY > Fd.Depth() + H.Band()) continue;
							// four sides: (from, to) along the block's edge, its street outward
							const double Cs[4][4] = { { U0, V0, U1, V0 }, { U1, V0, U1, V1 }, { U1, V1, U0, V1 }, { U0, V1, U0, V0 } };
							for (int Sd = 0; Sd < 4; ++Sd)
							{
								double AX, AY, BX, BY;
								G.ToWorld(Cs[Sd][0], Cs[Sd][1], AX, AY);
								G.ToWorld(Cs[Sd][2], Cs[Sd][3], BX, BY);
								const double Len = std::hypot(BX - AX, BY - AY);
								if (Len < 4.0) continue;
								const double TX = (BX - AX) / Len, TY = (BY - AY) / Len;
								// (the street outward: the block's middle on the other side)
								double NX = TY, NY = -TX;
								if ((MX - AX) * NX + (MY - AY) * NY > 0.0)
								{
									NX = -NX;
									NY = -NY;
								}
								double S = 0.0;
								while (S < Len - 3.0)
								{
									const double PX = AX + TX * (S + 2.0), PY = AY + TY * (S + 2.0);
									const int Q = Quarter(PX - NX * 4.0, PY - NY * 4.0);
									const Grid& Want = GridAt(PX - NX * 4.0, PY - NY * 4.0);
									if (Q == 0 || Q == 4 || &Want != &G)
									{
										S += 4.0;
										continue;
									}
									const double Ru = Ruin(PX, PY);
									const double U = R.Next(), U2 = R.Next(), U3 = R.Next();
									if (Q == 1)
									{
										// a suburb's house in its garden: set back, every 20 to 30 m; the long house or the square one,
										// never the same house as the last (its look and its state both)
										const int St = U < 0.32 - 0.12 * Ru ? 3 : U < 0.62 ? 0 : U < 0.85 ? 1 : 2;
										int VillaK = (U3 < 0.5 ? KVilla0 : KVillaB0) + St;
										if (VillaK == LastVilla) VillaK = (VillaK >= KVillaB0 ? KVilla0 : KVillaB0) + St;
										const bool bSquare = VillaK >= KVillaB0;
										const double Long = bSquare ? 9.0 : 10.4, Deep = bSquare ? 9.0 : 8.8, Back = 4.0 + 3.0 * U2;
										if (S + Long > Len - 2.0) break;
										const double CXh = AX + TX * (S + 0.5 * Long) - NX * (Back + 0.5 * Deep), CYh = AY + TY * (S + 0.5 * Long) - NY * (Back + 0.5 * Deep);
										const double Yaw = std::atan2(TY, TX) + (U3 - 0.5) * 0.08;
										if (H.House(KitOf(VillaK), CXh, CYh, Yaw, Long, Deep))
										{
											if (bYards)
											{
												// (along its side from the low corner's street, as its yard is measured)
												const double On = 0.5 * G.Street + 1.6 + S + 0.5 * Long;
												Yarders.push_back({ I, J, Sd, Sd < 2 ? On : (Sd == 2 ? G.PU : G.PV) - On, Long, 0.5 * G.Street + 1.6 + Back + Deep - FenceAt() });
											}
											++Built;
											LastVilla = VillaK;
											if (St != 3) ++Damaged;
											S += Long + 9.0 + 12.0 * U3;
										}
										else S += 3.0;
										continue;
									}
									if (Q == 3)
									{
										// industry: a shed set back from its yard's gate, now and then a warehouse
										const bool bWare = U < 0.3;
										const double Long = bWare ? 28.0 : 30.0, Deep = bWare ? 14.0 : 18.0;
										if (S + Long > Len - 1.0)
										{
											S += 4.0;
											continue;
										}
										const double CXh = AX + TX * (S + 0.5 * Long) - NX * (1.5 + 0.5 * Deep), CYh = AY + TY * (S + 0.5 * Long) - NY * (1.5 + 0.5 * Deep);
										if (H.House(KitOf(bWare ? KWarehouse : KShed), CXh, CYh, std::atan2(TY, TX), Long, Deep))
										{
											++Built;
											++Damaged;
											S += Long + 6.0 + 10.0 * U2;
										}
										else S += 4.0;
										continue;
									}
									// a terrace's or the core's building, wall to wall with the last; one in eight a gap (a heap where it
									// stood), never the same slot twice running
									const int Storeys = StoreysAt(PX - NX * 4.0, PY - NY * 4.0);
									const double Long = FrontOf(Storeys), Deep = DeepOf(Storeys);
									if (S + Long > Len + 0.5) break;
									if (U2 < 0.07 + 0.08 * Ru)
									{
										// (the building gone: its heap in the street before where it stood)
										const double HX = AX + TX * (S + 0.5 * Long) + NX * 2.0, HY = AY + TY * (S + 0.5 * Long) + NY * 2.0;
										const double HeapYaw = std::atan2(TY, TX), HeapSize = 0.9 + 0.5 * U3;
										if (H.Free(HX, HY, 3.0)) H.Plant(KitOf(KHeap), HX, HY, HeapYaw, HeapSize, HeapSize, Tint(1.0, 1.0, 1.0));
										S += Long;
										continue;
									}
									int St = StateOf(Ru, U);
									int SlotK = RowSlot(Storeys, St);
									if (SlotK == LastSlot)
									{
										St = St == SWhole ? SHoled : (St + 1 + static_cast<int>(U3 * 3.0)) % 4;
										SlotK = RowSlot(Storeys, St);
									}
									const double CXh = AX + TX * (S + 0.5 * Long) - NX * 0.5 * Deep, CYh = AY + TY * (S + 0.5 * Long) - NY * 0.5 * Deep;
									// (its front, -y as built, to the street: the yaw that turns -y onto the outward normal)
									const double Yaw = std::atan2(TY, TX);
									if (H.Row(KitOf(SlotK), CXh, CYh, Yaw, Long, Deep))
									{
										++Built;
										if (St != SWhole) ++Damaged;
										LastSlot = SlotK;
										// (a fallen half's or a stump's rubble spills into the street before it)
										if ((St == SHalf || St == SStump) && U3 < 0.7)
										{
											const double HX = AX + TX * (S + 0.5 * Long) + NX * 2.6, HY = AY + TY * (S + 0.5 * Long) + NY * 2.6;
											const double Sz = 0.6 + 0.4 * U3;
											if (H.Free(HX, HY, 2.0)) H.Plant(KitOf(St == SStump ? KHeap : KScatter), HX, HY, Yaw, Sz, Sz, Tint(1.0, 1.0, 1.0));
										}
										S += Long;
									}
									else S += 2.0;
								}
							}
						}
				}
				LayYards(Yarders);
				// Facades standing alone in the core, their buildings gone behind them: a few.
				for (int K = 0; K < 300; ++K)
				{
					const double X = R.Range(0.0, Fd.Width()), Y = R.Range(0.0, Fd.Depth()), Yaw = R.Range(0.0, 2.0 * Pi);
					if (Quarter(X, Y) != 2 || Ruin(X, Y) < 0.7) continue;
					if (H.House(KitOf(KLoneWall), X, Y, Yaw, 12.5, 6.0)) ++Built;
				}
				H.Tally(Built, Damaged, 0);
			}

			void Plants(Host& H) override
			{
				Rng R(H.Seed() ^ 0x9C17);
				const double B = H.Band(), W = Fd.Width() + 2.0 * B, D = Fd.Depth() + 2.0 * B;
				const bool bEast = Sty == East;
				// Woods about the city: the frame's own broadleaf trees (birch in the east), and their undergrowth. (With its
				// country round it, the country's own woods, below.)
				const int Tries = Land ? 0 : static_cast<int>(W * D / 10000.0 * 120.0);
				for (int K = 0; K < Tries; ++K)
				{
					const double X = R.Range(-B, W - B), Y = R.Range(-B, D - B);
					const double Kind = R.Next(), Yaw = R.Range(0.0, 2.0 * Pi), Size = R.Range(0.75, 1.2);
					const Spot S = H.At(X, Y);
					if (S.Kind != KWoods || !H.Free(X, Y, 2.5)) continue;
					const LandField::Base T = bEast ? (Kind < 0.45 ? LandField::Base::Birch : Kind < 0.8 ? LandField::Base::Oak : LandField::Base::Ash)
					                                : (Kind < 0.4 ? LandField::Base::Beech : Kind < 0.75 ? LandField::Base::Oak : LandField::Base::Ash);
					H.Plant(T, X, Y, Yaw, Size * 0.45, Size, Tint(0.96, 1.0, 0.94));
				}
				// The suburbs' gardens: a fruit tree or a shrub behind each house, some torn.
				const int Garden = static_cast<int>(W * D / 10000.0 * 30.0);
				for (int K = 0; K < Garden; ++K)
				{
					const double X = R.Range(-B, W - B), Y = R.Range(-B, D - B);
					const double Kind = R.Next(), Yaw = R.Range(0.0, 2.0 * Pi), Size = R.Range(0.7, 1.1);
					if (Quarter(X, Y) != 1 || GridAt(X, Y).StreetAt(X, Y) > -2.0 || !H.Free(X, Y, 2.0)) continue;
					double Along, Up;
					if (const Home* const In = HomeAt(X, Y, Along, Up); In && (YardBed(*In, Along, Up).Edge > -0.5 ? !In->bLeft : Trod(*In, Along, Up) > 0.2)) continue; // (not in a bed, nor in the way)
					if (bSand)
					{
						if (Kind < 0.3 && Palm() != LandField::Base::Count) H.Plant(Palm(), X, Y, Yaw, Size, Size * (0.85 + Kind), Tint(1.0, 1.0, 1.0));
						else if (Kind > 0.92) H.Plant(KitOf(Kind < 0.97 ? KShellTree : KStump), X, Y, Yaw, 1.0, Size, Tint(1.0, 1.0, 1.0));
						continue;
					}
					if (Kind < 0.35) H.Plant(LandField::Base::Apple, X, Y, Yaw, Size * 0.5, Size, Tint(1.0, 1.0, 1.0));
					else if (Kind < 0.75) H.Plant(Kind < 0.55 ? LandField::Base::ShrubB : LandField::Base::ShrubA, X, Y, Yaw, Size * 0.6, Size * 0.8, Tint(0.95, 1.0, 0.95));
					else PlantTorn(H, Kind >= 0.9, X, Y, Yaw, Size);
				}
				// The parks and squares: their trees torn by the shells, stumps, a few whole.
				const int Park = static_cast<int>(W * D / 10000.0 * 60.0);
				for (int K = 0; K < Park; ++K)
				{
					const double X = R.Range(-B, W - B), Y = R.Range(-B, D - B);
					const double Kind = R.Next(), Yaw = R.Range(0.0, 2.0 * Pi), Size = R.Range(0.8, 1.2);
					if (Quarter(X, Y) != 4 || !H.Free(X, Y, 2.0)) continue;
					if (Kind < 0.8) PlantTorn(H, Kind >= 0.5, X, Y, Yaw, Size);
					else if (bSand)
					{
						if (Palm() != LandField::Base::Count) H.Plant(Palm(), X, Y, Yaw, Size, Size, Tint(1.0, 1.0, 1.0));
					}
					else H.Plant(bEast ? LandField::Base::Birch : LandField::Base::Elm, X, Y, Yaw, Size * 0.4, Size * 0.85, Tint(0.92, 0.95, 0.9));
				}
				// Along the avenues: their trees torn, lamps (some bent), a burnt-out car now and then; the rubble lying low.
				for (size_t L = 0; L < H.Lanes(); ++L)
				{
					const std::vector<std::pair<double, double>>& Ln = H.LaneLine(L);
					const double Half = H.LaneHalf(L);
					double Since = 0.0;
					for (size_t K = 1; K < Ln.size(); ++K)
					{
						const double Dx = Ln[K].first - Ln[K - 1].first, Dy = Ln[K].second - Ln[K - 1].second, Len = std::hypot(Dx, Dy);
						Since += Len;
						if (Since < 14.0 || Len < 1e-6) continue;
						Since = 0.0;
						const double Nx = -Dy / Len, Ny = Dx / Len;
						for (int Side = -1; Side <= 1; Side += 2)
						{
							const double Off = Half + 1.6;
							const double X = Ln[K].first + Nx * Off * Side, Y = Ln[K].second + Ny * Off * Side;
							const int Q = Quarter(X, Y);
							if (Q == 0) continue;
							// (a lamp's or a pole's arm, its +x, over the street: toward the lane's middle)
							const double U = R.Next(), Yaw = std::atan2(Dy, Dx) + (Side > 0 ? -0.5 * Pi : 0.5 * Pi), Size = R.Range(0.85, 1.15);
							if (!H.Free(X, Y, 0.8)) continue;
							if (U < 0.26) H.Plant(KitOf(KLamp), X, Y, Yaw, 1.0, Size, Tint(1.0, 1.0, 1.0));
							else if (U < 0.36) H.Plant(KitOf(KLampBent), X, Y, Yaw + R.Range(-0.6, 0.6), 1.0, 1.0, Tint(1.0, 1.0, 1.0));
							else if (U < 0.56 && Q != 3) PlantTorn(H, U >= 0.46, X, Y, Yaw, Size);
							else if (U < 0.64 && Half > 5.0) H.Plant(KitOf(KPole), X, Y, Yaw, 1.0, 1.0, Tint(1.0, 1.0, 1.0));
							else if (U < 0.66 && Half > 5.0) H.Plant(KitOf(KPoleLean), X, Y, Yaw, 1.0, 1.0, Tint(1.0, 1.0, 1.0));
						}
						const double U2 = R.Next(), Side2 = R.Next() < 0.5 ? -1.0 : 1.0;
						if (U2 < 0.125)
						{
							// (a burnt-out car, now and then a lorry, on the widest a tram)
							int Kind = U2 < 0.07 ? KWreck : U2 < 0.105 || Half < 5.5 ? KLorry : KTram;
							const double In = Kind == KTram ? 2.0 : 1.6;
							const double X = Ln[K].first + Nx * (Half - In) * Side2, Y = Ln[K].second + Ny * (Half - In) * Side2;
							const double Turn = R.Range(-0.4, 0.4);
							double Yaw = std::atan2(Dy, Dx) + (Kind == KTram ? 0.25 * Turn : Turn);
							const double Room = Kind == KWreck ? 2.2 : 3.0;
							Vary(Kind, Yaw, X, Y);
							if (Quarter(X, Y) > 0 && H.Free(X, Y, Room)) H.Plant(KitOf(Kind), X, Y, Yaw, 1.0, 1.0, Tint(1.0, 1.0, 1.0));
						}
						// (a shell's strike in the avenue's setts)
						const double U3 = R.Next();
						if (U3 < 0.14)
						{
							const double Across = R.Range(-0.7, 0.7) * Half;
							const double Turn = R.Range(0.0, 2.0 * Pi);
							const double X = Ln[K].first + Nx * Across, Y = Ln[K].second + Ny * Across;
							if (Quarter(X, Y) > 0 && U3 < 0.14 * Ruin(X, Y) / 0.6 && H.Free(X, Y, 2.0, true)) H.Plant(KitOf(KStrike), X, Y, Turn, 1.0, 1.0, Tint(1.0, 1.0, 1.0));
						}
					}
				}
				// The core's and the works' own streets, between the blocks: lamps and tram poles at their kerbs, some bent or
				// knocked over; burnt-out cars, lorries, now and then a tram; shells' strikes in the setts; and where the city is
				// held, barricades across them at the crossings with wire before them, and steel hedgehogs.
				{
					const Grid* Streets[2] = { &Old, &Main };
					const double Reach = std::max(Fd.Width(), Fd.Depth()) + 2.0 * B;
					for (int Gi = 0; Gi < 2; ++Gi)
					{
						const Grid& G = *Streets[Gi];
						const bool bMain = &G == &Main;
						const int NU = static_cast<int>(Reach / G.PU) + 2, NV = static_cast<int>(Reach / G.PV) + 2;
						const double Kerb = 0.5 * G.Street - 0.7;
						for (int J = -NV; J <= NV; ++J)
							for (int I = -NU; I <= NU; ++I)
							{
								double CXw, CYw;
								G.ToWorld(I * G.PU, J * G.PV, CXw, CYw);
								if (CXw < -B || CYw < -B || CXw > Fd.Width() + B || CYw > Fd.Depth() + B) continue;
								// the crossing's: a barricade across one of its four streets, just out of it, facing out
								{
									const double U = R.Next();
									const double Pick = R.Next();
									const double Out = R.Range(0.5 * G.Street + 2.5, 0.5 * G.Street + 5.0);
									const double Ang = G.Axis + 0.5 * Pi * std::floor(Pick * 4.0);
									const double DX = std::cos(Ang), DY = std::sin(Ang);
									const double X = CXw + DX * Out, Y = CYw + DY * Out;
									const int Q = Quarter(X, Y);
									const double Ru = Q == 2 || Q == 3 ? Ruin(X, Y) : 0.0;
									if (&GridAt(X, Y) == &G && U < 0.11 * Ru && H.Free(X, Y, 3.2))
									{
										// (its -y, the side it faces, out along the street: the yaw that turns -y onto it)
										const double Yaw = std::atan2(DX, -DY);
										const double Fit = std::min(1.0, (G.Street - 0.6) / 9.2);
										H.Plant(KitOf(KBarricade), X, Y, Yaw, Fit, 1.0, Tint(1.0, 1.0, 1.0));
										const double WireU = R.Next();
										const double Ahead = R.Range(3.5, 5.5);
										if (WireU < 0.65)
										{
											const double WX = X + DX * Ahead, WY = Y + DY * Ahead;
											if (H.Free(WX, WY, 1.2, true)) H.Plant(KitOf(KWire), WX, WY, Yaw + 0.15 * (WireU - 0.3), std::min(1.0, (G.Street - 1.0) / 6.0), 1.0, Tint(1.0, 1.0, 1.0));
										}
									}
									else if (U > 1.0 - 0.06 * Ru && &GridAt(X, Y) == &G && bMain)
									{
										// (no barricade here: hedgehogs across the street instead, three to five, a little apart)
										const int N = 3 + static_cast<int>(R.Next() * 3.0);
										const double AX = -DY, AY = DX; // (across the street)
										for (int K = 0; K < N; ++K)
										{
											const double Along = R.Range(-0.8, 0.8);
											const double Turn = R.Range(0.0, 2.0 * Pi);
											const double At = (K - 0.5 * (N - 1)) * 2.4;
											const double HX = X + AX * At + DX * Along, HY = Y + AY * At + DY * Along;
											if (std::fabs(At) < 0.5 * G.Street - 1.0 && H.Free(HX, HY, 1.0)) H.Plant(KitOf(KHedgehog), HX, HY, Turn, 1.0, 1.0, Tint(1.0, 1.0, 1.0));
										}
									}
								}
								// the two streets from this crossing to the next, along the grid's U and along its V
								for (int Ax = 0; Ax < 2; ++Ax)
								{
									const double Len = Ax == 0 ? G.PU : G.PV;
									const double Ang = G.Axis + (Ax == 0 ? 0.0 : 0.5 * Pi);
									const double DX = std::cos(Ang), DY = std::sin(Ang), AX = -DY, AY = DX;
									// (a tram line down one main street in three along the grid's U: its poles at both kerbs, all along)
									const bool bTramLine = bMain && Ax == 0 && ((J % 3) + 3) % 3 == 0;
									for (double T = 0.5 * G.Street + 4.0; T < Len - 0.5 * G.Street - 4.0; T += 15.0)
									{
										const double MX = CXw + DX * T, MY = CYw + DY * T;
										const int Q = Quarter(MX, MY);
										if ((Q != 2 && Q != 3) || &GridAt(MX, MY) != &G) continue;
										const double Ru = Ruin(MX, MY);
										// at the kerbs: lamps, tram poles on the main streets, a few bent or down
										for (int Side = -1; Side <= 1; Side += 2)
										{
											const double U = R.Next();
											const double Shift = R.Range(-3.0, 3.0);
											const double X = MX + AX * Kerb * Side + DX * Shift, Y = MY + AY * Kerb * Side + DY * Shift;
											// (the arm over the street: +x toward its middle)
											const double Yaw = std::atan2(-AY * Side, -AX * Side);
											int Kind = -1;
											if (bTramLine) Kind = U < 0.82 ? KPole : U < 0.95 ? KPoleLean : -1;
											else if (U < 0.22) Kind = KLamp;
											else if (U < 0.29) Kind = KLampBent;
											if (Kind < 0 || !H.Free(X, Y, 0.8)) continue;
											const double Bend = Kind == KLampBent ? R.Range(-0.6, 0.6) : 0.0;
											H.Plant(KitOf(Kind), X, Y, Yaw + Bend, 1.0, 1.0, Tint(1.0, 1.0, 1.0));
										}
										// in the street: a burnt-out car, a lorry, on a main street now and then a tram
										{
											const double U = R.Next();
											const double Across = R.Range(-0.45, 0.45) * G.Street;
											const double Turn = R.Range(-0.35, 0.35);
											const int Kind = U < 0.05 ? KWreck : U < 0.075 ? KLorry : (U < 0.11 && bTramLine && Q == 2) ? KTram : -1;
											const double X = MX + AX * Across, Y = MY + AY * Across;
											if (Kind >= 0 && std::fabs(Across) < 0.5 * G.Street - (Kind == KWreck ? 1.0 : 1.4) && H.Free(X, Y, Kind == KWreck ? 2.2 : 3.0))
											{
												int Which = Kind;
												double Yaw = Ang + (Kind == KTram ? 0.2 * Turn : Turn);
												Vary(Which, Yaw, X, Y);
												H.Plant(KitOf(Which), X, Y, Yaw, 1.0, 1.0, Tint(1.0, 1.0, 1.0));
											}
										}
										// a shell's strike in the setts, more where the city is most broken
										{
											const double U = R.Next();
											const double Across = R.Range(-0.35, 0.35) * G.Street;
											const double Along = R.Range(-6.0, 6.0);
											const double Turn = R.Range(0.0, 2.0 * Pi);
											const double X = MX + AX * Across + DX * Along, Y = MY + AY * Across + DY * Along;
											if (U < 0.3 * Ru && H.Free(X, Y, 2.0, true)) H.Plant(KitOf(KStrike), X, Y, Turn, 1.0, 1.0, Tint(1.0, 1.0, 1.0));
										}
									}
								}
							}
					}
				}
				// Rubble lying low across the core's own streets and courtyards (a man steps over it).
				const int Scatter = static_cast<int>(W * D / 10000.0 * 14.0);
				for (int K = 0; K < Scatter; ++K)
				{
					const double X = R.Range(-B, W - B), Y = R.Range(-B, D - B), Yaw = R.Range(0.0, 2.0 * Pi), Size = R.Range(0.7, 1.3), Keep = R.Next();
					const int Q = Quarter(X, Y);
					if ((Q != 2 && Q != 3) || Keep > Ruin(X, Y) || !H.Free(X, Y, 1.8, true)) continue;
					H.Plant(KitOf(KScatter), X, Y, Yaw, Size, 1.0, Tint(1.0, 1.0, 1.0));
				}
				if (!Land) return;
				RoundIt Round = Outside(H);
				Land->Plants(Round);
				Fences(H);
				if (bYards) YardThings(H);
				// The gardens: a young fruit tree at a plot's end here and there, currants along its path.
				for (double Y = -B + 3.0; Y < D - B; Y += 6.0)
					for (double X = -B + 3.0; X < W - B; X += 6.0)
					{
						if (Gap(X, Y) > GardensTo + 150.0) continue;
						const uint64_t Key = Hash(Seed ^ 0x6A2E, static_cast<uint64_t>(static_cast<int64_t>(X) + 100000), static_cast<uint64_t>(static_cast<int64_t>(Y) + 100000));
						const double Kind = Unit(Hash(Key, 1));
						if (Kind > 0.3) continue;
						const double PX = X + 5.0 * (Unit(Hash(Key, 2)) - 0.5), PY = Y + 5.0 * (Unit(Hash(Key, 3)) - 0.5), Size = Unit(Hash(Key, 4)), Yaw = 2.0 * Pi * Unit(Hash(Key, 5));
						const Spot S = H.At(PX, PY);
						if (S.Crop != Gardens || (S.Kind != KOpen && S.Kind != KField) || S.Lane < 4.0 || std::fabs(BedAt(S).Edge) > 1.3) continue;
						if (!H.Free(PX, PY, 1.0)) continue;
						if (Kind < 0.09)
						{
							const double High = (2.8 + 1.6 * Size) / 5.5;
							H.Plant(LandField::Base::Apple, PX, PY, Yaw, High, High, Tint(1.0, 1.0, 1.0));
						}
						else H.Plant(Kind < 0.2 ? LandField::Base::ShrubB : LandField::Base::ShrubA, PX, PY, Yaw, 0.32 + 0.14 * Size, (0.9 + 0.5 * Size) / 2.8, Tint(0.96, 1.0, 0.94));
					}
			}
			/** The gardens' fences of old boards along a plot's one long side and its foot, two sides in five of them and those
			 * with lengths gone (burnt in somebody's stove), and a hut in the corner of one plot in seven. */
			void Fences(Host& H)
			{
				if (PlotThing(static_cast<int>(PlotBase(0)) - static_cast<int>(LandField::Base::Kit0)) != 0) return;
				constexpr double Panel = 4.1;
				const double B = H.Band(), W = H.Width() + 2.0 * B, D = H.Depth() + 2.0 * B;
				std::set<uint64_t> Seen;
				for (double Y = -B + 2.5; Y < D - B; Y += 5.0)
					for (double X = -B + 2.5; X < W - B; X += 5.0)
					{
						if (Gap(X, Y) > GardensTo + 150.0) continue;
						const Spot S = H.At(X, Y);
						if (S.Crop != Gardens || (S.Kind != KOpen && S.Kind != KField)) continue;
						const Lot L = LotAt(S);
						if (!Seen.insert(L.Key).second) continue;
						const double Ca = std::cos(S.Angle), Sa = std::sin(S.Angle);
						// (a place so far along the plot's width and up its length)
						auto Place = [&](double Along, double Up) {
							const double Da = Along - L.Along, Du = Up - L.Up;
							return std::pair<double, double>(X + Da * Ca - Du * Sa, Y + Da * Sa + Du * Ca);
						};
						auto Mine = [&](double PX, double PY) {
							const Spot At = H.At(PX, PY);
							return At.Crop == Gardens && At.Key == S.Key && (At.Kind == KOpen || At.Kind == KField) && At.Lane > 2.0 && Quarter(PX, PY) == 0;
						};
						for (int Side = 0; Side < 2; ++Side)
						{
							if (Unit(Hash(L.Key, 21u + static_cast<uint64_t>(Side))) > 0.36) continue;
							const double Long = Side == 0 ? L.Long : L.Wide;
							const int N = std::max(1, static_cast<int>(std::lround(Long / Panel)));
							for (int K = 0; K < N; ++K)
							{
								const uint64_t Key = Hash(L.Key, 40u + static_cast<uint64_t>(Side), static_cast<uint64_t>(K));
								if (Unit(Hash(Key, 1)) < 0.24) continue;
								const double Mid = (K + 0.5) * Long / N;
								const std::pair<double, double> P = Side == 0 ? Place(0.0, Mid) : Place(Mid, 0.0);
								if (!Mine(P.first, P.second) || !H.Free(P.first, P.second, 0.8)) continue;
								const double Yaw = S.Angle + (Side == 0 ? 0.5 * Pi : 0.0) + (Unit(Hash(Key, 2)) < 0.5 ? Pi : 0.0) + 0.05 * (Unit(Hash(Key, 3)) - 0.5), Pale = 0.9 + 0.16 * Unit(Hash(Key, 4));
								H.Plant(PlotBase(0), P.first, P.second, Yaw, Long / N / Panel, 0.86 + 0.22 * Unit(Hash(Key, 5)), Tint(Pale, Pale, Pale));
							}
						}
						if (Unit(Hash(L.Key, 31)) > 0.15) continue;
						const std::pair<double, double> P = Place(1.9, L.Long - 2.2);
						if (!Mine(P.first, P.second) || !H.Free(P.first, P.second, 1.7)) continue;
						const double Pale = 0.9 + 0.16 * Unit(Hash(L.Key, 32));
						H.Plant(PlotBase(1), P.first, P.second, S.Angle + (Unit(Hash(L.Key, 33)) < 0.5 ? 0.0 : 0.5 * Pi), 0.95 + 0.15 * Unit(Hash(L.Key, 34)), 1.0, Tint(Pale, Pale, Pale));
						H.Clear(P.first, P.second, 1.7);
					}
			}
			/** The suburbs' yards (on trial, "yards"): their board fences along the street, between neighbour and neighbour and at
			 * the plot's end, with a gate's gap, lengths gone, and more gone where nobody lives; fruit trees down one side of
			 * the garden, a lilac by the gate, a hut at the back. */
			void YardThings(Host& H)
			{
				if (PlotThing(static_cast<int>(PlotBase(0)) - static_cast<int>(LandField::Base::Kit0)) != 0) return;
				constexpr double Panel = 4.1;
				std::vector<std::pair<uint64_t, std::pair<uint32_t, uint32_t>>> Blocks(SteadsOf.begin(), SteadsOf.end());
				std::sort(Blocks.begin(), Blocks.end());
				for (const std::pair<uint64_t, std::pair<uint32_t, uint32_t>>& Block : Blocks)
				{
					const double BU = static_cast<double>(static_cast<int32_t>(static_cast<uint32_t>(Block.first >> 32))) * Suburb.PU;
					const double BV = static_cast<double>(static_cast<int32_t>(static_cast<uint32_t>(Block.first))) * Suburb.PV;
					for (uint32_t K = Block.second.first; K < Block.second.second; ++K)
					{
						const Home& One = Steads[K];
						// (a place so far along the fence and in from it, on the field)
						auto Place = [&](double Along, double Up) {
							double U, V, X, Y;
							One.From(Along, Up, U, V);
							Suburb.ToWorld(BU + U, BV + V, X, Y);
							return std::pair<double, double>(X, Y);
						};
						auto Mine = [&](const std::pair<double, double>& P) {
							double Along, Up;
							return HomeAt(P.first, P.second, Along, Up) == &One;
						};
						auto Next = [&](const std::pair<double, double>& P) {
							double Along, Up;
							return HomeAt(P.first, P.second, Along, Up);
						};
						const double Wide = One.Wide(), Long = One.Long(), Lost = One.bLeft ? 0.5 : 0.16;
						// the fences: the street's, the plot's two sides (one a neighbour's shares is his of the lower number), its end
						struct Run
						{
							double A0, U0, A1, U1, OutA, OutU, Stands;
						};
						const Run Runs[4] = { { 0.0, 0.0, Wide, 0.0, 0.0, -1.0, 0.86 }, { 0.0, 0.0, 0.0, Long, -1.0, 0.0, 0.66 }, { Wide, 0.0, Wide, Long, 1.0, 0.0, 0.66 }, { 0.0, Long, Wide, Long, 0.0, 1.0, 0.6 } };
						for (int Side = 0; Side < 4; ++Side)
						{
							const Run& L = Runs[Side];
							const double Metres = std::hypot(L.A1 - L.A0, L.U1 - L.U0);
							const int N = std::max(1, static_cast<int>(std::lround(Metres / Panel)));
							double AX, AY, BX, BY;
							std::tie(AX, AY) = Place(L.A0, L.U0);
							std::tie(BX, BY) = Place(L.A1, L.U1);
							const double Way = std::atan2(BY - AY, BX - AX);
							for (int P = 0; P < N; ++P)
							{
								const double F = (P + 0.5) / N, Along = L.A0 + F * (L.A1 - L.A0), Up = L.U0 + F * (L.U1 - L.U0);
								const std::pair<double, double> At = Place(Along, Up);
								// (its own place still where a corner plot cuts in; and one fence between two neighbours)
								if (!Mine(Place(Along - 0.5 * L.OutA, Up - 0.5 * L.OutU))) continue;
								const Home* const Beside = Side == 0 ? nullptr : Next(Place(Along + 0.5 * L.OutA, Up + 0.5 * L.OutU));
								if (Beside && Beside < &One) continue;
								const uint64_t Key = Hash(One.Key, 60u + static_cast<uint64_t>(Side), static_cast<uint64_t>(P));
								if (Unit(Hash(One.Key, 50u + static_cast<uint64_t>(Side))) > L.Stands || Unit(Hash(Key, 1)) < Lost) continue;
								if (Side == 0 && std::fabs(Along - One.Gate) < 0.5 * Metres / N + 0.9) continue;
								if (!H.Free(At.first, At.second, 0.8)) continue;
								const double Pale = 0.9 + 0.16 * Unit(Hash(Key, 4));
								H.Plant(PlotBase(0), At.first, At.second, Way + (Unit(Hash(Key, 2)) < 0.5 ? Pi : 0.0) + 0.05 * (Unit(Hash(Key, 3)) - 0.5), Metres / N / Panel, (Side == 0 ? 0.98 : 0.86) + 0.2 * Unit(Hash(Key, 5)), Tint(Pale, Pale, Pale));
							}
						}
						// the hut at the back, in the corner away from the gate
						const double Far = One.Gate > 0.5 * Wide ? 2.1 : Wide - 2.1;
						if (Unit(Hash(One.Key, 31)) < 0.42 && Long > One.Back + 6.0)
						{
							const std::pair<double, double> P = Place(Far, Long - 2.2);
							if (Mine(P) && H.Free(P.first, P.second, 1.7))
							{
								const double Pale = 0.9 + 0.16 * Unit(Hash(One.Key, 32));
								H.Plant(PlotBase(1), P.first, P.second, Suburb.Axis + 0.5 * Pi * std::floor(4.0 * Unit(Hash(One.Key, 33))), 0.95 + 0.15 * Unit(Hash(One.Key, 34)), 1.0, Tint(Pale, Pale, Pale));
								H.Clear(P.first, P.second, 1.7);
							}
						}
						// its fruit trees, on the gate's side of the garden, and the lilacs in front
						if (bSand)
						{
							// (a palm or two over the yard's wall, and nothing that wants a gardener)
							for (int T = 0; T < 2 && Palm() != LandField::Base::Count; ++T)
							{
								const uint64_t Key = Hash(One.Key, 71u + static_cast<uint64_t>(T));
								const std::pair<double, double> P = Place(1.5 + (Wide - 3.0) * Unit(Hash(Key, 2)), One.Back + 2.5 + (Long - One.Back - 4.0) * Unit(Hash(Key, 1)));
								if (Unit(Hash(Key, 5)) > 0.4 || Long < One.Back + 5.0 || !Mine(P) || !H.Free(P.first, P.second, 1.2)) continue;
								const double Size = 0.8 + 0.4 * Unit(Hash(Key, 3));
								H.Plant(Palm(), P.first, P.second, 2.0 * Pi * Unit(Hash(Key, 4)), Size, Size * (0.8 + 0.3 * Unit(Hash(Key, 6))), Tint(1.0, 1.0, 1.0));
							}
							continue;
						}
						const int Trees = static_cast<int>(3.4 * Unit(Hash(One.Key, 70)));
						for (int T = 0; T < Trees; ++T)
						{
							const uint64_t Key = Hash(One.Key, 71u + static_cast<uint64_t>(T));
							const double Up = One.Back + 3.5 + 4.6 * T + 1.2 * Unit(Hash(Key, 1));
							const std::pair<double, double> P = Place((One.Gate > 0.5 * Wide ? Wide - 1.7 : 1.7) + 0.8 * (Unit(Hash(Key, 2)) - 0.5), Up);
							if (Up > Long - 1.0 || !Mine(P) || !H.Free(P.first, P.second, 1.4)) continue;
							const double High = (3.0 + 1.8 * Unit(Hash(Key, 3))) / 5.5;
							H.Plant(LandField::Base::Apple, P.first, P.second, 2.0 * Pi * Unit(Hash(Key, 4)), High, High, Tint(1.0, 1.0, 1.0));
						}
						for (int T = 0; T < 2; ++T)
						{
							const uint64_t Key = Hash(One.Key, 81u + static_cast<uint64_t>(T));
							if (Unit(Hash(Key, 1)) > 0.5) continue;
							const std::pair<double, double> P = Place(1.4 + (Wide - 2.8) * Unit(Hash(Key, 2)), 1.5 + 0.8 * Unit(Hash(Key, 3)));
							double Along, Up;
							if (HomeAt(P.first, P.second, Along, Up) != &One || Trod(One, Along, Up) > 0.2 || !H.Free(P.first, P.second, 1.0)) continue;
							const double Size = Unit(Hash(Key, 4));
							H.Plant(T == 0 ? LandField::Base::ShrubB : LandField::Base::ShrubA, P.first, P.second, 2.0 * Pi * Unit(Hash(Key, 5)), 0.42 + 0.2 * Size, (1.3 + 0.8 * Size) / 2.8, Tint(0.96, 1.0, 0.94));
						}
					}
				}
			}
			/** The ground as its country may plant it: outside the city, in the slots kept for it. */
			RoundIt Outside(Host& H) const
			{
				return RoundIt(H, [this](double X, double Y, double Room) { return Quarter(X, Y) > 0 || (Room > 0.0 && Gap(X, Y) < Room); }, [this](LandField::Base B) { return SlotFor(B); });
			}
			void Walls(Host& H) override
			{
				if (!Land) return;
				RoundIt Round = Outside(H);
				Land->Walls(Round);
			}

			int Fx(const std::string& Ground, int Else) const override
			{
				// (a shell in the city throws masonry: its town word on built ground and its streets)
				if (Ground == "buildings" || Ground == "suburb" || Ground == "industry" || Ground == "road" || Ground == "park") return 1;
				return Land ? Land->Fx(Ground, Else) : Else;
			}
			const char* Earth() const override { return Land ? Land->Earth() : "loam"; }
			int DrawStep() const override { return Land ? std::max(1, Land->DrawStep()) : 1; }

		private:
			std::unique_ptr<Region> Land; // the country round it, on trial "outskirts"; else none
			std::vector<int> LandKit;     // its kit's slots that are laid, in the order of the city's from KSlots on
			std::vector<float> GapOf;     // the metres from the city, a square of the rules' each
			Style Sty = North;
			Eastern Whose = Eastern::No; // (whose streets, in East Asia)
			double LeavesTurned = 0.0; // how far the parks' trees have turned (TurnedOf)
			Paints Pt;
			bool bWrecks = false; // (the row "citywrecks")
			bool bSand = false;     // (it stands on the desert's sand: mud walls, palms, bare yards)
			bool bMinarets = false; // (mosques for its landmarks)
			Tone Grass;
			double CX = 0.0, CY = 0.0;
			Grid Main, Old, Suburb;
			bool bYards = false;     // (the row "yards")
			std::vector<Home> Steads; // the yards, block by block
			std::unordered_map<uint64_t, std::pair<uint32_t, uint32_t>> SteadsOf; // which are a block's: the first, and past the last
			int Mark = KSpire;
			double MarkX = 0.0, MarkY = 0.0;
			bool bRings = false;
			double Band0 = 230.0;
		};
	}

	std::unique_ptr<Region> MakeCity(const LandField::Field& F, uint64_t S) { return std::make_unique<City>(F, S); }

	bool IsCityField(const LandField::Field& F)
	{
		// (a capital's or a city's streets as the rules lay them: its suburbs, industry or parks, or a fifth of the field built)
		size_t Built = 0, Own = 0;
		for (const int G : F.Ground)
		{
			if (G < 0 || static_cast<size_t>(G) >= F.Grounds.size()) continue;
			const std::string& N = F.Grounds[static_cast<size_t>(G)];
			if (N == "suburb" || N == "industry" || N == "park") ++Own;
			if (N == "buildings" || N == "suburb" || N == "industry") ++Built;
		}
		if (Own > 0) return true;
		return !F.Ground.empty() && (F.Terrain == "urban" ? Built * 8 >= F.Ground.size() : Built * 5 >= F.Ground.size());
	}
}
