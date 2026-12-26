#pragma once

#include "Battle/LandField.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

/**
 * The paddy's single blades only near the eye: tc.Speed.BladesNear, 0 as it comes (Battle/LandBladesNear.cpp). The thread
 * "Improve graphics while cutting waste", 25 December 2026, for Brian's "i dont want to compromise the graphics but finding
 * ways to make it run smoother"; built at the asking of the thread "Fix the land battle bugs", whose rice, grass and
 * carpet these are.
 *
 * What was found. With the thick grass ("thickgrass") a patch of rice (a region's clutter grown as LandGrass's Slab::Rows)
 * is sixteen hills, each a card with the rice's picture and two solid blades that arch out of it: 64 triangles of cards
 * and 320 of blades, on 128 and 512 points (a blade's two faces share no point). The blades go as far as the cards: laid
 * by the carpet to 52 m, drawn to 40. From a soldier's eye in rice country that is 340 to 580 patches in the picture:
 * 109,000 to 186,000 triangles of single blades, up to 24 % of all the view sends, and up to 300,000 points.
 *
 * What cannot be seen. A blade is 13 mm across at its foot and runs to a point: at 25 m its foot is under half a dot of
 * the game's picture wide. Drawn both ways with the land thread's picture maker (Tools/land_field with
 * LAND_FIELD_BLADES_NEAR=1: the game's levels, lamps and surface; June and young rice in May; eyes 1.6, 2.2 and 8 m up;
 * 1600 by 900 dots, four samples a dot): 0.2 to 0.8 % of the dots differ by more than 8 of 255, all of them in the band
 * of the picture 25 to 40 m out, each a single dot where a blade crossed one of a dot's samples; enlarged three times
 * the field, its rows and the water between the hills are the same, and no line shows where the blades end. Not judged
 * in the cloud: the Mac's smoothing over time and the blades' sway.
 *
 * What is done (the land thread's choice of two ways, 25 December 22:47Z: the plainer, with a part the game has). The
 * carpet that lays the clutter round the eye in 16 m squares already keeps the corn's shadows near the eye: a kind has a
 * line (LandCarpet's ShadowTo, the corn's 25 m) and each of its meshes a twin, and a square whose nearest point is inside
 * the line lays its things in the twin. Here a kind that is nothing but cards and many thin solid blades (Bladed) gets
 * for its own mesh a lean one, its cards whole and of its blades the first (Lean: a thing with no solid blade at all is
 * laid by neither the game nor the painter), and for its twin the mesh it has today; its line is To, the corn's own. A
 * square the eye comes toward turns whole at 21 m (the carpet's sway, 4 m) and one it leaves turns lean at 29 m.
 *
 * What it saves and costs. A lean patch is 74 triangles on 144 points for the whole one's 384 on 640. In the six views
 * drawn that leaves out 36,000 to 76,000 of the rice's triangles (19 to 41 % of them) and 57,000 to 121,000 points;
 * nothing from the general's height, where the carpet lays no rice near the lens. All round an eye where the rice
 * stands thickest, which is what the chip is sent if it does not drop single instances outside the picture, 1.3 of 2.4
 * million triangles and 2.1 of 3.9 million points (Tools/land_blades_near). It costs instanced meshes: a kind is nine
 * meshes, one a shade, and its twins nine more, each drawn in two sections, so up to 18 more draws a pass in rice
 * country; and a square that crosses the line moves its patches from one mesh to the other, 45 to 109 more places
 * changed a metre the eye moves than today's 140 to 200. Which weighs more on the MacBook Air only its flights say: the
 * switch's 1 against its 2 in one launch.
 *
 * The corn (25 December, 23:39Z, at the land thread's asking again). A bundle of corn (Base::Wheat with the thick grass)
 * is 24 triangles of cards and five thin solid blades, 50 triangles, drawn to 70 m: too few blades to be worth a twin,
 * but the corn HAS its twin, the shadowed one of the squares within CornShadowTo (25 m) of the eye. So with the switch
 * on its unshadowed meshes, the squares past that line, are made lean (34 triangles on 52 points for 74 on 116) and
 * nothing else changes: no more draws, no more places changed, the same line. With 2 the unshadowed meshes are given
 * the whole mesh back (taken out, changed, put in again: their places stay). Drawn both ways from four eyes in
 * Prokhorovka's wheat (1.6 to 8 m up): 72 to 2,800 dots of 1.44 million differ by more than 8 of 255, and enlarged six
 * times nothing is seen; in those views 40 to 44 % of the corn's triangles go, all round the eye 390,000 of 928,000
 * and 620,000 of 1.45 million points. It does nothing for the corn's dearest part, its cards' see-through-tested dots.
 * Not so for tufts, tall grass and flowers on open ground: there the single blades stand over the tufts as stems
 * against the bare paint, and without them some stems are gone (tried, seen at six times, dropped).
 *
 * Plain C++ (no engine): Tools/land_blades_near checks it in the cloud against the fields of eleven lands.
 */
namespace LandBladesNear
{
	/** How near the eye a bladed kind's patches keep all their blades, metres, by their square's nearest point (the
	 * corn's shadows' own line, LandBattle's CornShadowTo: a square laid again for the one is laid again for the other). */
	constexpr double To = 25.0;
	/** A kind is worth a lean mesh from this many solid triangles on (the paddy's rice has 320; a tuft of grass 24 to
	 * 50, which is not worth nine more meshes). */
	constexpr size_t Least = 100;
	/** A solid part counts as blades while none of its triangles is broader than this, metres (a rice blade's are 13 mm
	 * at most; a paddy bank's earth, which is a slab of grass too, is decimetres). */
	constexpr double Thin = 0.02;

	/** The switch as asked: 0 off, 1 lean past To, 2 made and every patch held whole. (The engine's half,
	 * Battle/LandBladesNear.cpp; the cloud tests do not link it.) */
	int Asked();

	/** A triangle's breadth: its least height (twice its area over its longest side), metres. */
	inline double Breadth(const LandField::Mesh& M, size_t T)
	{
		const float* A = &M.Positions[3 * static_cast<size_t>(M.Triangles[3 * T])];
		const float* B = &M.Positions[3 * static_cast<size_t>(M.Triangles[3 * T + 1])];
		const float* C = &M.Positions[3 * static_cast<size_t>(M.Triangles[3 * T + 2])];
		const double U[3] = { static_cast<double>(B[0]) - A[0], static_cast<double>(B[1]) - A[1], static_cast<double>(B[2]) - A[2] };
		const double V[3] = { static_cast<double>(C[0]) - A[0], static_cast<double>(C[1]) - A[1], static_cast<double>(C[2]) - A[2] };
		const double W[3] = { V[0] - U[0], V[1] - U[1], V[2] - U[2] };
		const double X[3] = { U[1] * V[2] - U[2] * V[1], U[2] * V[0] - U[0] * V[2], U[0] * V[1] - U[1] * V[0] };
		const double Twice = std::sqrt(X[0] * X[0] + X[1] * X[1] + X[2] * X[2]);
		const double Longest = std::sqrt(std::max({ U[0] * U[0] + U[1] * U[1] + U[2] * U[2], V[0] * V[0] + V[1] * V[1] + V[2] * V[2], W[0] * W[0] + W[1] * W[1] + W[2] * W[2] }));
		return Longest > 0.0 ? Twice / Longest : 0.0;
	}

	/** Whether a base is a slab of grass that is cards and nothing else but thin solid blades, however few: the
	 * paddy's rice, a bundle of corn, a tuft. (Not a bank grown over, whose solid part is its earth; nothing that has a
	 * far level of its own.) */
	inline bool ThinBlades(const LandField::BaseMesh& M)
	{
		if (!M.bGrass || M.Cards.Empty() || !M.Far.Empty() || !M.Mid.Empty() || M.Near.Empty())
		{
			return false;
		}
		for (size_t T = 0; T < M.Near.Tris(); ++T)
		{
			if (Breadth(M.Near, T) > Thin)
			{
				return false;
			}
		}
		return true;
	}

	/** Whether a base is worth a lean mesh and a twin of its own: cards and nothing else but MANY thin solid blades,
	 * the paddy's rice. (Not a tuft, a bundle of corn or a drill row: too few blades to be worth nine more meshes. The
	 * corn, which has a twin already, is taken by ThinBlades alone: "The corn" above.) */
	inline bool Bladed(const LandField::BaseMesh& M)
	{
		return M.Near.Tris() >= Least && ThinBlades(M);
	}

	/** How many of a solid mesh's leading triangles hang together by their points, from triangle From on: a ribbon's one
	 * face (LandGrass lays a blade as two, each on points of its own, in order). OutPoints: one past the highest point
	 * they use. 0 where the mesh's points are not laid in such runs. */
	inline size_t Run(const LandField::Mesh& M, size_t From, size_t& OutPoints)
	{
		const size_t First = OutPoints;
		size_t Top = First, Count = 0;
		for (size_t T = From; T < M.Tris(); ++T)
		{
			const uint32_t* P = &M.Triangles[3 * T];
			const size_t Low = std::min({ P[0], P[1], P[2] }), High = std::max({ P[0], P[1], P[2] });
			if (Low < First || (Count > 0 && Low >= Top))
			{
				break;
			}
			Top = std::max(Top, High + 1);
			++Count;
		}
		OutPoints = Top;
		return Count;
	}

	/** A solid mesh of blades cut down to its first blade: its first face, and the second where that lies on the same
	 * places (the blade's other side), with the points they use, the same to the bit and in the same order. The mesh
	 * itself where it is not laid so (nothing saved, nothing changed). */
	inline LandField::Mesh FirstBlade(const LandField::Mesh& M)
	{
		size_t Points = 0;
		size_t Tris = Run(M, 0, Points);
		if (Tris == 0 || Points == 0 || Points > M.Points())
		{
			return M;
		}
		size_t Points2 = Points;
		const size_t Tris2 = Run(M, Tris, Points2);
		if (Tris2 == Tris && Points2 == 2 * Points && Points2 <= M.Points()
			&& std::equal(M.Positions.begin(), M.Positions.begin() + static_cast<std::ptrdiff_t>(3 * Points), M.Positions.begin() + static_cast<std::ptrdiff_t>(3 * Points)))
		{
			Tris += Tris2;
			Points = Points2;
		}
		LandField::Mesh Out;
		Out.Positions.assign(M.Positions.begin(), M.Positions.begin() + static_cast<std::ptrdiff_t>(3 * Points));
		Out.Normals.assign(M.Normals.begin(), M.Normals.begin() + static_cast<std::ptrdiff_t>(std::min(M.Normals.size(), 3 * Points)));
		Out.Colours.assign(M.Colours.begin(), M.Colours.begin() + static_cast<std::ptrdiff_t>(Points));
		Out.Uvs.assign(M.Uvs.begin(), M.Uvs.begin() + static_cast<std::ptrdiff_t>(std::min(M.Uvs.size(), 2 * Points)));
		Out.Marks.assign(M.Marks.begin(), M.Marks.begin() + static_cast<std::ptrdiff_t>(std::min(M.Marks.size(), Points)));
		Out.Triangles.assign(M.Triangles.begin(), M.Triangles.begin() + static_cast<std::ptrdiff_t>(3 * Tris));
		return Out;
	}

	/** A bladed base's lean form: the same thing, its cards whole, with one blade of its solid ones. */
	inline LandField::BaseMesh Lean(const LandField::BaseMesh& M)
	{
		LandField::BaseMesh Out = M;
		Out.Near = FirstBlade(M.Near);
		return Out;
	}
}
