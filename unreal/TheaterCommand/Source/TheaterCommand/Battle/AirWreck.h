#pragma once

#include "Battle/AirHullPack.h"

#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * What falls off an aircraft that breaks up, cut out of the aircraft herself (the row "flyRealWreck", AIR-SCENE.md item
 * 128; 23 December 2026, the Mac's own picture of Bremen: "a flat grey-green board hangs under one burning wing"). A torn
 * wing, a tail and every scrap of a blast were one flat grey box each, up to 14 m long. Now a wing that parts is her own
 * wing, in her own paint with her own star or cross on it; so are her tail and her fuselage; and a scrap is a panel of her
 * skin, a slab of her wing or her nose. Each is torn ragged, scorched at the tear, hollow, with the bare metal of her inside
 * and her broken spars and stringers sticking out.
 *
 * The new B-17 has breaks of her own, made with her sheets (Battle/AirHullTear.h, the row "flyTornOff"): with that row on, her
 * wings, tail and fuselage are that file's and only her scraps are this one's.
 *
 * An aircraft that wears painted sheets (Battle/AirHullPack.h, item 125) is cut out of the mesh that wears them (TakeHull), what
 * is laid over it with it (TakeInk): each point keeps its place on her sheet, so a wing falls in the paint it flew in. A part
 * that takes an engine with it takes its airscrew too, standing still (Screw, item 133).
 *
 * Plain C++ with no Unreal types, so that the cloud's test (Tools/air_show/air_wreck_test.cpp) cuts what the game cuts. In
 * metres, in her own frame: X ahead, Y to starboard, Z up; the faces wound as the shape's are.
 */
namespace AirWreck
{
	struct Vec
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
	};

	struct Mesh
	{
		std::vector<float> Points, Normals; // three numbers a point
		std::vector<uint8_t> Colours;       // red, green, blue a point (sRGB)
		std::vector<int> Triangles;
		/** One that wears sheets: two numbers a point, where on its sheet it reads, and there its colour is laid over the
		 * sheet's; four a point, the way the sheet's right runs and the side of its down; an Ink a triangle; and the place on
		 * sheet B that is one plain white, which everything torn open reads. All empty for one in plain paint. */
		std::vector<float> Sheet, Along;
		std::vector<uint8_t> Inks;
		float Plain[2] = { 0.f, 0.f };
		size_t Count() const { return Points.size() / 3; }
		bool Painted() const { return !Inks.empty(); }
	};

	/** What a triangle of one that wears sheets is drawn in: her two sheets, and the same two under what is laid over her. */
	enum Ink : uint8_t { SkinA, SkinB, LaidA, LaidB };
	inline constexpr int InksAll = 4;

	/** Her skin and fittings at one of her levels added to Into, less her panes (they are blown out), about Middle; and what is
	 * laid over her there, her stars and number and a group's colours, lifted off her as it is drawn. */
	void TakeHull(Mesh& Into, const AirHullPack::Hull& Hull, int Level, const Vec& Middle);
	void TakeInk(Mesh& Into, const AirHullPack::Ink& Laid, int Level, const Vec& Middle);
	/** One mesh for each Ink of it, its points those that ink's triangles use. */
	std::vector<Mesh> ByInk(const Mesh& Painted);

	/** An airscrew standing still: its hub, and its blades about her frame's middle as her shape's own points are. */
	struct Screw
	{
		Vec Hub;
		Mesh Blades;
	};

	/** Her parts, a bit each, as AirShow::PartOf names them. */
	enum Part : int { Body = 1, Starboard = 2, Port = 4, Tail = 8 };
	/** Her scraps: a panel of skin, a slab of wing with both its skins, her nose. */
	enum Scrap : int { Panel, Slab, Nose };

	/** Her size: her span, and how far ahead and astern of the frame's middle she reaches. */
	struct Size
	{
		double Span = 10.0, Ahead = 4.5, Astern = -4.5;
		double Long() const { return Ahead - Astern; }
	};
	Size SizeOf(const Mesh& Whole);

	/** Where a wing parts, metres out from her middle, for one said to part at that share of her span; and where her tail
	 * parts, along X. */
	double WingBreak(const Size& Of, double Share);
	double TailBreak(const Size& Of);

	/** The parts of Mask in one piece, her wings parting at Share of her span; Heart, where its weight is. Points and normals
	 * stay in her frame. Of Screws, those whose hubs are on it come with it, whole. */
	Mesh CutPart(const Mesh& Whole, int Mask, double Share, Vec& Heart, const std::vector<Screw>& Screws = {});

	/** A scrap of her: a few kinds, and as many of each as there are Variants (0 up). */
	inline constexpr int Variants = 4;
	Mesh CutScrap(const Mesh& Whole, int Kind, int Variant, Vec& Heart);
	/** Which scrap a piece of no named part is: by its size over her span and its place among the pieces of one break-up. */
	int ScrapOf(double OverSpan, int Slot);

	/** How a piece has turned, radians, an age in seconds after it parted: about the upright, about her length (starboard side
	 * down), and nose up. Nothing at age 0: it leaves her as it was on her. Spin is the piece's own chance, 0 to 6. */
	struct Swing
	{
		double Round = 0.0, Roll = 0.0, Over = 0.0;
	};
	Swing SwingOf(int Mask, bool bFlutters, double Spin, double Age);
}
