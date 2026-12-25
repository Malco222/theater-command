#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "Battle/AirHullOwn.h"
#include "Battle/AirHullPack.h"

/**
 * The painted aircraft past 300 m (the row "flyFarPaint", AIR-SCENE.md item 190a; Brian, 25 December 2026: "find ways to make
 * the graphics in the game better but also removing waste").
 *
 * Close to, an aircraft wears painted sheets (AirHullKinds.h). Past 300 m she fell to her model file's far shape in flat paint,
 * mostly of more triangles than the painted level drawn nearer in (a Stuka 11,992 against 4,839), so she looked plainer and
 * cost more at once; and in a raid nearly every aircraft is past 300 m. With the row on she keeps her sheets to the horizon.
 *
 * Content/Models/Hull/Far/<Kind>.hull (tools/plane-skins/far.py) is her own painted skin taken further down, three levels of it,
 * each for a distance: 1,807, 914 and 405 triangles for the Stuka. Her stars, her type's number and her group's colours are laid
 * on each level anew, with bigger pieces the farther it is, and her panes are painted, as they were on the far shape. All of a
 * level is one mesh of at most four parts, drawn as copies, one mesh a shape and level; what is each one's own (how worn, how
 * white her stars) goes with her copy as six numbers.
 *
 * Plain C++: Tools/air_show/air_far_test.cpp runs it on every pack. AirHull.cpp makes the meshes, AirBattleFar.inl draws them.
 */
namespace AirFar
{
	using AirHullPack::V3;

	constexpr int Levels = AirHullPack::Levels;
	/** From how far off each level is drawn, metres, as through the battle's own 55 degree lens: a pixel of a picture 893 lines tall is 0.145, 0.34 and 0.73 m there. */
	constexpr double FromM[Levels] = { 300.0, 700.0, 1500.0 };
	/** Past the last of them an airscrew's haze is under a pixel wide, and is left out, as the light shape always did. */
	constexpr int HazeLevels = 2;

	/** The level she is drawn as, seen as from so many metres, having been drawn as Was (-1: as none): one drawn coarser comes back only nearer than she went. */
	constexpr int LevelAt(double Seen, int Was)
	{
		int Level = 0;
		for (int L = 1; L < Levels; ++L)
		{
			if (Seen > FromM[L] * (Was >= L ? 0.9 : 1.0)) Level = L;
		}
		return Level;
	}

	/** What goes with each copy: M_AirHullFar's numbers 0 to 3, M_AirHullFarInk's 4 and 5. */
	constexpr int Numbers = 6;
	struct Own
	{
		float Of[Numbers] = { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f };
	};
	/** As AAirBattle::HullShade sets them on the inks close to; the marks' whiteness as a share of the one the ink has. */
	inline Own OwnOf(const AirHullOwn::Dirt& Each) { return { { Each.Worn, Each.Lean, Each.Phase, Each.Tone, Each.Marks / AirHullOwn::MarksPainted, Each.Through } }; }

	/** The parts of a level's mesh, each on its own ink: her two sheets, and on the same two what is laid over her. */
	enum Part { SheetA, SheetB, InkA, InkB, Parts };
	/** One of them as the engine's points: metres in her file's own frame, colours as a picture file keeps them. The alpha is on her
	 * sheets her place across (AirHullOwn::Across), on what is laid over them 255, on her panes 0. */
	struct Surface
	{
		std::vector<V3> At, Out;
		std::vector<float> Uv;       // two a point
		std::vector<uint8_t> Colour; // four a point
		std::vector<uint32_t> Corners;
		size_t Triangles() const { return Corners.size() / 3; }
	};
	struct Shape
	{
		Surface Of[Levels][Parts];
		size_t Triangles(int Level) const
		{
			size_t Sum = 0;
			for (const Surface& Each : Of[Level]) Sum += Each.Triangles();
			return Sum;
		}
	};

	/** How paint is laid at each level, metres: how far it may cut across her curve and the longest piece of it, about a tenth of
	 * a pixel and three pixels; how much each coat stands off the one under it, more than two of them cut unlike may bend apart; and how much
	 * farther off her skin may lie than close to, for this skin is cut coarser and let out. */
	constexpr double Bend[Levels] = { 0.012, 0.025, 0.05 }, Edge[Levels] = { 1.0, 2.0, 4.0 }, Coat[Levels] = { 0.015, 0.03, 0.06 }, More[Levels] = { 0.05, 0.10, 0.18 };

	/** A level of her pack, and what is laid over her there. Half: how far she reaches to one side on the slant (AirHullKinds::HalfOf
	 * of her body close to, so that the dirt sways across her as it does there). bTwoSheets: she has a second sheet of her own;
	 * without one, what her pack has on it is read off the first (AirBattleSkins.inl). Colours and Marks: her group's colours, and her
	 * markings bottom coat first with their ways worked out (AirHullPack::WaysOf), Coats how many lie under each triangle of these. */
	inline void Make(const AirHullPack::Hull& Far, int Level, double Half, bool bTwoSheets, const std::vector<AirHullPack::Painted>& Colours,
		const std::vector<AirHullPack::Painted>& Marks, const std::vector<uint8_t>& Coats, Surface (&Into)[Parts])
	{
		const AirHullPack::Group* Body = Far.Find("body");
		if (!Body || Level < 0 || Level >= Levels) return;
		for (int Kind = 0; Kind < AirHullPack::Kinds; ++Kind)
		{
			const AirHullPack::Piece& From = Body->Of[Level][Kind];
			const bool bGlass = Kind == AirHullPack::Glass;
			Surface& To = Into[bGlass ? InkA : Kind == 1 && bTwoSheets ? SheetB : SheetA];
			const uint32_t First = static_cast<uint32_t>(To.At.size());
			for (size_t K = 0; K < From.Points(); ++K)
			{
				To.At.push_back({ From.At[K * 3], From.At[K * 3 + 1], From.At[K * 3 + 2] });
				To.Out.push_back(V3{ From.Out[K * 4] / 32767.0, From.Out[K * 4 + 1] / 32767.0, From.Out[K * 4 + 2] / 32767.0 }.Unit({ 0.0, 0.0, 1.0 }));
				To.Uv.insert(To.Uv.end(), { From.Uv[K * 2], From.Uv[K * 2 + 1] });
				To.Colour.insert(To.Colour.end(), { From.Colour[K * 4], From.Colour[K * 4 + 1], From.Colour[K * 4 + 2],
					bGlass ? static_cast<uint8_t>(0) : AirHullOwn::Across(From.At[K * 3], From.At[K * 3 + 1], Half) });
			}
			for (const uint32_t Corner : From.Corners) To.Corners.push_back(First + Corner);
		}
		if (Colours.empty() && Marks.empty()) return;

		// (paint is laid on the first level of what it is given: this one, by itself)
		AirHullPack::Hull Skinned;
		Skinned.SquaresU = Far.SquaresU;
		Skinned.SquaresV = Far.SquaresV;
		Skinned.White[0] = Far.White[0];
		Skinned.White[1] = Far.White[1];
		AirHullPack::Group& One = Skinned.Groups.emplace_back();
		One.Name = "body";
		std::copy(Body->Low, Body->Low + 3, One.Low);
		std::copy(Body->High, Body->High + 3, One.High);
		for (int Kind = 0; Kind < AirHullPack::Glass; ++Kind) One.Of[0][Kind] = Body->Of[Level][Kind];
		AirHullPack::Skin Skin;
		Skin.Make(Skinned);
		AirHullPack::Ink Ink;
		AirHullPack::Layer Brush(Skinned, Skin, Ink, Bend[Level], Edge[Level], More[Level]);
		for (size_t T = 0; T + 2 < Colours.size(); T += 3) Brush.Lay(Colours[T], Colours[T + 1], Colours[T + 2]);
		const int Under = Colours.empty() ? 0 : 1;
		for (size_t T = 0; T < Coats.size() && T * 3 + 2 < Marks.size(); ++T) Brush.LayMark(Marks[T * 3], Marks[T * 3 + 1], Marks[T * 3 + 2], Under + Coats[T]);
		for (int Kind = 0; Kind < AirHullPack::Glass; ++Kind)
		{
			const AirHullPack::Ink::Laid& From = Ink.Of[Kind];
			Surface& To = Into[Kind == 1 && bTwoSheets ? InkB : InkA];
			const uint32_t First = static_cast<uint32_t>(To.At.size());
			for (size_t K = 0; K < From.At.size(); ++K)
			{
				To.At.push_back(From.At[K] + From.Up[K] * (Bend[Level] * 1.5 + Coat[Level] * From.Over[K]));
				To.Out.push_back(From.Out[K]);
				To.Uv.insert(To.Uv.end(), { From.Uv[K * 2], From.Uv[K * 2 + 1] });
				To.Colour.insert(To.Colour.end(), { From.Colour[K * 3], From.Colour[K * 3 + 1], From.Colour[K * 3 + 2], static_cast<uint8_t>(255) });
			}
			for (const uint32_t Corner : From.Corners) To.Corners.push_back(First + Corner);
		}
	}
}
