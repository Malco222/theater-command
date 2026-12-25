#pragma once

#include "Battle/LandClothPack.h"
#include "Battle/ShipCrewFleet.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

/**
 * The men of a ship's crew who are near the eye, dressed in real cloth (the rows "deckcrew" and "flyDeckCrew",
 * Battle/DECK-CREW.md; Brian, 25 December 2026: "lets make the sailors look more detailed when up close").
 *
 * A navy's men have a second file, Content/Models/Soldiers/Cloth/soldier_<NAVY>_sailor.json (Tools/battle_units/cloth_men/
 * sailors.py): the same skeleton with a draped jumper and trousers, a sewn life jacket and its tapes, a hat, a helmet and eight
 * faces, at three sizes, with pictures of the weave, the seams and the wear. It is the ground battle's dressed men's kind of
 * file, and its men are drawn with their ink (M_LandCloth, Battle/LandClothChip.inl): a mesh at rest a look and a size, bent on
 * the card by the bones in one line of a picture.
 *
 * Here: a navy's file with every pose of the crews' bank as bones (Clothed), and which men of a frame are drawn so, at what
 * size, on which line, and what the ink is told of each (Wardrobe). Those past its measure, or whose mesh is not made yet, are
 * drawn as before (Battle/ShipCrewMen). Plain C++, no Unreal types; Tools/ship_crew/run.sh checks it in the cloud.
 */
namespace ShipCrew
{
	/** A navy's dressed sailor. */
	class Clothed
	{
	public:
		/** Near, close and middle: the file's A, B and C. */
		static constexpr int Levels = LandMen::Cloth::Levels - 1;

		/** S: the navy's plain sailor file, whose bones they are; kept no longer than the call. */
		bool Make(const LandMen::Soldier& S, const std::string& Text, std::string& OutError);
		const LandMen::Cloth& Of() const { return File; }
		int Bones() const { return Count; }
		/** The faces a level keeps apart from its body; 0 where the head is the body's. */
		int Faces(int Level) const { return static_cast<int>(File.Heads[Level].size()); }
		/** A paint of his on a man of that look, 0xRRGGBB. */
		uint32_t PaintOf(const LookRow& Look, int Paint) const;
		/** What a man of that look has on, a bit a piece (Of().Kits): his helmet or his hat, and his life jacket, which a look
		 * without one paints as his shirt. */
		uint32_t KitOf(const LookRow& Look) const;
		/** His bones as he stands between his two poses, in his own axes. */
		void Pose(const Stance& Man, LandMen::Xform* Out) const;
		/** Whether he holds a thing in either (drawn by the plain body's points: Body::HeldOnly). */
		bool Holds(const Stance& Man) const { return Holding[static_cast<size_t>(Man.A)] || Holding[static_cast<size_t>(Man.B)]; }
		/** Lets the levels' points go, all but what paints them, once the scene has them its own way. */
		void Forget();

	private:
		LandMen::Cloth File;
		int Count = 0;
		std::vector<LandMen::Xform> Bank; // every pose's bones
		std::vector<uint8_t> Holding;
		uint32_t Cap = 0, Helmet = 0, Vest = 0;
	};

	/** A man drawn in cloth this frame. */
	struct InCloth
	{
		Drawn* Man = nullptr;
		int Of = 0, Look = 0; // his kind and which of its looks
		int Level = 0;
		int Face = 0;         // (of those his level keeps apart)
		int Line = 0;         // his line of the bones' picture
		bool bHolds = false;
		float Numbers[LandClothPack::Numbers] = {}; // what his instances carry
	};

	class Wardrobe
	{
	public:
		/** The most men at each level; one past it is drawn at the next, past the last as before. A level's own points are some
		 * 23,000, 8,000 and 2,600 a man: at the most half a million in all, on a deck with the eye among the men. */
		int Most[Clothed::Levels] = { 5, 20, 60 };
		/** Lines of the bones' picture, LandClothPack::Wide texels each. */
		static constexpr int Lines = 96;

		/** What can be drawn: a kind's look at a level, with that face where the level keeps them apart. */
		using May = std::function<bool(int Of, int Look, int Level, int Face)>;
		/** Of a picture's men those to be drawn in cloth, the tallest in the picture first, each marked as such (Drawn::bInCloth).
		 * Navies: a kind's file, null where it has none. OutWanted: what could not be drawn as it should have been, as
		 * May is asked, in that order, each once. Nothing else is changed: it may be asked twice in a frame. */
		struct Want { int Of = 0, Look = 0, Level = 0, Face = 0; };
		void Choose(Picture& Shown, const std::vector<const Clothed*>& Navies, const May& Can, std::vector<InCloth>& Out, std::vector<Want>& OutWanted) const;
		/** Those men posed: their lines written, their numbers filled in. Once a frame, with what Choose gave last. */
		void Dress(const std::vector<const Clothed*>& Navies, const std::vector<Kind>& Kinds, std::vector<InCloth>& Men);
		/** The picture's texels, four floats each, and the lines written since the scene last cleared them. */
		const std::vector<float>& Cells() const { return Texels; }
		std::vector<uint8_t>& Marked() { return New; }
		void Clear();

	private:
		struct Kept
		{
			int Line = 0, Level = 0;
			LandClothPack::Gone Gone;
		};
		std::map<uint32_t, Kept> Known; // by Drawn::Seed
		std::vector<int> Free;
		std::vector<float> Texels;
		std::vector<uint8_t> New;
		uint32_t Frame = 1;
	};
}
