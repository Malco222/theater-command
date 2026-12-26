#pragma once

#include "Battle/SeaSailors.h"

#include <cstdint>
#include <string>
#include <vector>

/**
 * The men of a ship's crew as the scene draws them (the row "deckcrew", Battle/DECK-CREW.md; Brian, 25 December 2026: "What
 * about soldiers on deck"): what each does with his body, move by move, on the sailor files' own bones, and a navy's men as
 * meshes whose poses are all worked out once.
 *
 * The sailor files have clips for a man who stands, walks, runs, ducks and falls, and none for one who loads a light gun,
 * keeps a lookout or holds a hose. Those are made here as the ground battle's crews are (Battle/LandHands): a clip for his
 * legs and his back, and his fists brought to what they hold.
 *
 * One set of points a navy and a level: his body, his cap, a steel helmet, and what he may hold (a clip of shells, a drum, a
 * pair of glasses, a nozzle), each folded away to nothing in the poses that do not show it. A look (LookRow) is the same
 * points in other colours with his cap or his helmet left out, so every look shares the navy's poses.
 *
 * Plain C++, no Unreal types. His own axes are the files': x forward, y to his RIGHT, z up, metres, his soles on z = 0.
 * Tools/ship_crew/run.sh checks it in the cloud.
 */
namespace ShipCrew
{
	/** What a man is doing with his body. */
	enum class Move : uint8_t
	{
		Stand,    // easy on his feet, looking about
		Ease,     // his hands behind his back
		Walk,
		Carry,    // walking with a clip of shells before him
		Run, RunB, RunC, RunD, // four men's ways of running
		Look,     // his glasses at his eyes, sweeping the sea
		Aim,      // at a light gun's shoulder rests
		Fire,     // the same as she fires
		Sit,      // in a gun's seat, winding her wheels
		Load,     // a clip from his arms into her breech
		Reach,    // the same into a breech over his head
		Drum,     // a drum lifted onto her
		Pass,     // shells handed along from his left to his right
		Point,    // a hand at his earphone, the other arm out toward what he sees
		Rail,     // his hands on a rail, looking out and down
		Duck,     // hunched, his arms about his head
		Hose,     // the nozzle
		Hold,     // the hose behind the nozzle's man
		Drag,     // running with the hose over his shoulder
		Beckon,   // an arm over his head: this way
		Climb,    // up or down a ladder
		Slide,    // down a rope
		FallBack, // struck, and lies
		FallAhead,
		Drop,     // through the air, feet first
		Plunge,   // into the water and up again (his root on the sea's face, here and in the next two)
		Swim,
		Tread,
		Sidle,    // at the shoulder rests of a gun that turns: a step to his right as he goes round with her (backward: to his left)
		SidleLow, // the same, crouched under a gun that points high, looking up along her
		SitDeck,  // sitting on the deck, off watch
		Rise,     // from there to his feet
		Don,      // his helmet onto his head, and its strap
		Mount,    // up a flight of steps, a tread to a foot, his hands on its rails (once round: two treads)
		Descend,  // down one, his face the way he goes
		Vault,    // over a wall as high as his waist: up onto his hands, one leg over, then the other, and down
		Mantle,   // up onto a ledge as high, by his hands and a knee
		Hop,      // down off one
		Rungs,    // up a ladder, a rung to a foot, his hands on its bars (once round: two rungs; backward: down it)
		Crest,    // off its head onto the deck between its grab bars (backward: out between them and onto it)
		Board,    // off its head over the wall it stands against, by the rim (backward: out over it and onto the ladder)
		Slip,     // down a ship's side as she rolls over: on his seat, leaning back on his hands, his feet before him
		Hunch,    // his arms about his head and his head down, on his feet: where he has no room to Duck
		Count
	};
	constexpr int Moves = static_cast<int>(Move::Count);
	const char* NameOf(Move What);
	/** Seconds of it from its first pose to its last, and whether it goes round. */
	double LongOf(Move What);
	bool Loops(Move What);
	/** How fast it carries him, metres a second (walks and runs); 0 for one who stands. */
	double PaceOf(Move What);
	/** How far aside a man goes in one round of Sidle. */
	constexpr double SidleStep = 0.30;
	/** How high a flight's treads are over one another, and how far each lies ahead of the last: about what they are on every ship. */
	constexpr double TreadRise = 0.275, TreadRun = 0.243;
	/** A ladder's rungs: how far they are apart, and how far before their line he hangs. */
	constexpr double RungRise = 0.30, RungOff = 0.27;
	/** How far under a ladder's head he begins to leave it (Crest, Board: never higher, or he is part of the way through it already),
	 * and how far ahead a Crest sets him down; a Board goes as far as it must. */
	constexpr double CrestRise = 0.90, CrestRun = 0.44, BoardRise = 1.40;
	/** Seconds into Rungs for a man that far under the ladder's head: it runs into the first pose of Crest and of Board there. */
	double RungsAt(double Under);
	/** Where a man is on his way over (Vault, Mantle, Hop, Crest, Board), U of the time through it: the share of the level way behind
	 * him (Far metres of it, and Edge to the wall he goes over or to the ledge's edge), and how high he is over where he began, for one Rise up to the top of it and Fall down behind it. */
	double AcrossAt(Move What, double U, double Far = 0.6, double Edge = 0.3);
	double HighAt(Move What, double U, double Rise, double Fall);
	/** Its poses in the bank: the first, and how many. */
	int FirstPose(Move What);
	int PosesOf(Move What);
	/** Every move's. */
	int AllPoses();
	/** The two poses a man at Time seconds into a move is between, and the second's share. */
	void PosesAt(Move What, double Time, int& OutA, int& OutB, float& OutShare);

	/** How large he stands in the picture: a man near by, one some way off, and one a few pixels tall. */
	enum class Size : uint8_t { Near = 0, Far = 1, Speck = 2 };
	constexpr int Sizes = 3;

	/** What of him a triangle belongs to. */
	enum class Part : uint8_t { Body, Cap, Helmet, Held };

	/** One size of a navy's man at rest. */
	struct Shape
	{
		int Points = 0;
		std::vector<uint8_t> Paint;       // the sailor files' paint numbers; Held's own from HeldPaint on
		std::vector<float> Shade;         // 0 to 1
		std::vector<Part> Of;             // a point's part
		std::vector<uint32_t> Triangles;  // wound as the files' (right-handed: out)
	};
	constexpr int HeldPaint = 100; // brass, a shell's olive, black, the drum's grey
	constexpr int HelmetPaint = 99;

	/** What a man wears: a dress, his helmet's paint or his cap. */
	enum class Job : uint8_t { Gunner, Hand, Lookout, Officer, Deck, Fire };
	struct LookRow
	{
		std::string Name;
		SeaSailors::Dress Colours;
		uint32_t Helmet = 0;  // its paint, 0xRRGGBB; 0: his cap
		Job For = Job::Hand;
		int Share = 1;        // of the men with that job, how many wear this one
		int Same = -1;        // the look he wears once his helmet is on, where this is that one with his cap; else none
	};
	/** A navy's looks. Nation as SeaSailors::ArmyOf takes it, or FRA. bCarrier: her flight deck's men in their coloured jerseys
	 * where the navy had them; bWhites: summer in warm water (SeaSailors::SummerWhites). */
	std::vector<LookRow> LooksOf(const std::string& Nation, bool bCarrier, bool bWhites);
	/** The sailor file and the helmet a navy's men are made with: "USA", "JAP", "UK", "GER", "ITA", "SOV". */
	const char* FileOf(const std::string& Nation);
	const char* HelmetOf(const std::string& Nation);

	/** A pose of the bank as the bones of a sailor's file carry it, OutBones as many as the file has: from his rest to his place
	 * in his own axes, lifted as he is there (Battle/ShipCrewCloth dresses him by them). True where he holds a thing. */
	bool BonesOf(const LandMen::Soldier& S, int Pose, LandMen::Xform* OutBones);

	/** A navy's men. */
	class Body
	{
	public:
		/** From its sailor file, read (S kept no longer than the call), and the helmets' file (Content/Models/Soldiers/
		 * sailor_helmets.json, Tools/ship_crew/helmets.cpp) with the helmet's name. */
		bool Make(const LandMen::Soldier& S, const std::string& Helmets, const std::string& HelmetName, std::string& OutError);
		const Shape& Of(Size How) const { return Shapes[static_cast<int>(How)]; }
		/** Every pose of a size: AllPoses() times Points times 3, the points' places and their facings. */
		const std::vector<float>& At(Size How) const { return Places[static_cast<int>(How)]; }
		const std::vector<float>& Facing(Size How) const { return Facings[static_cast<int>(How)]; }
		/** A look's triangles of a size, and its colours, sRGB, three bytes a point. */
		void Dressed(Size How, const LookRow& Look, std::vector<uint32_t>& OutTriangles, std::vector<uint8_t>& OutRgb) const;

		/** The triangles of what he may hold alone, in the same points and their colours: for a man whose body is drawn otherwise. */
		void HeldOnly(Size How, std::vector<uint32_t>& OutTriangles, std::vector<uint8_t>& OutRgb) const;

		/** Lets the poses go, once they are where the scene draws them from; its shapes and looks stay. */
		void Forget();

	private:
		Shape Shapes[Sizes];
		std::vector<float> Places[Sizes], Facings[Sizes];
	};
}
