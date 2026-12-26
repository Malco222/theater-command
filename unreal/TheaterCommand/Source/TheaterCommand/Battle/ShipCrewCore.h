#pragma once

#include "Battle/ShipCrewMen.h"
#include "Battle/ShipCrewStations.h"
#include "Battle/ShipDecks.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

/**
 * A ship's crew at work (the row "deckcrew", Battle/DECK-CREW.md; Brian, 25 December 2026: "What about soldiers on deck",
 * "Should they be jumping off if going down?").
 *
 *   Plan    what one ship's model gives: every man's post, read off the figures her modeller stood on her
 *           (Content/Models/Ships/Crew/<Name>.json, Tools/ship_crew/stations.cpp), the floor her men walk on (her decks'
 *           heights, Battle/ShipDecks), the beats her deck hands walk and the places at her rails.
 *   Crew    one ship's men from frame to frame: at their posts, on their beats, down as something strikes her, off with a
 *           hose to the fire, and, once she is lost, from wherever they are to the rail and over it. With battle stations
 *           (ShipCrewStations) only the watch is at its posts until the gong rings, and then the rest run to theirs.
 *
 * All of it is looks: whether she is struck, how badly, and how many men go into the water are the battle's and SeaShow's.
 * SeaShow keeps the men who go over the side (its Jump) and those in the water; a crew only says which of its men that was
 * (TakeOver), so that the man at the rail and the man who falls are one.
 *
 * Her own frame here is the model files': x ahead of amidships, y to starboard, z up from her waterline, metres; a facing
 * is radians from her bow toward starboard. Plain C++, no Unreal types, the same on every machine from the same seed.
 */
namespace ShipCrew
{
	/** A man's post. */
	struct Post
	{
		Place At;            // under the soles of his feet
		double Facing = 0.0;
		Move Does = Move::Stand;
		Job For = Job::Hand;
		int Group = 0;       // the part of her he stands on: 0 her hull, 1 + 2K a turret's house (ShipFineCore::Mesh::Groups)
		int Gun = 0;         // the light gun he serves, N of her model's socket "aa.N"; 0 none
		int Turns = -1;      // that gun in Plan::Turning, where she turns and he goes with her
		bool bOn = false;    // he sits on her, or stands on her own platform: she carries him round
		std::array<int8_t, 36> Room{}; // else, by how far round from his post he stands, every ten degrees to starboard: how many
		                               // times 15 cm nearer to her he has to step to have room; -1 where he has none
		double DuckX = 0.0, DuckY = 0.0, DuckTurn = 0.0; // where he has room to duck: metres ahead of his post and to its right,
		                               // and how far round to the right he turns there, radians
		bool bDucks = true;  // he has it: else he only hunches there (Move::Hunch), or stays in his seat, unless he is struck down
		uint32_t FirstPoint = 0, Points = 0; // the figure's, in her near form: left out while he is there himself
	};

	/** A light gun of hers that turns (Battle/ShipGunMounts): what she turns about, and the degrees she was built pointing up. */
	struct Turner
	{
		int N = 0;           // Post::Gun
		double X = 0.0, Y = 0.0, Lift = 0.0;
	};
	/** How she lies now: degrees from how she was built, to starboard and up. */
	struct Laid
	{
		int N = 0;
		double Turn = 0.0, Raise = 0.0;
	};

	/** The floor: half-metre cells of a deck or a roof to stand on. */
	struct Floor
	{
		int Cols = 0, Rows = 0;
		double Cell = 0.5, Ahead0 = 0.0, Side0 = 0.0; // the middle of cell (0, 0): columns run aft, rows to port
		std::vector<float> Up;   // Nothing where there is none
		std::vector<int> Room;   // the level stretch a cell belongs to, -1 none; Rooms[k] its cells
		std::vector<int> Rooms;
		std::vector<uint8_t> Tight; // by cells: 1 where her steel leaves nobody room (a gun's shield, a locker, a reel; none: not known)
		static constexpr float Nothing = -1.0e6f;

		bool Good() const { return Cols > 0 && Rows > 0; }
		int At(double X, double Y) const;         // the cell, -1 off her
		int Column(double X) const { return static_cast<int>(std::floor((Ahead0 - X) / Cell + 0.5)); } // (she may have none so far off)
		int RowOf(double Y) const { return static_cast<int>(std::floor((Side0 - Y) / Cell + 0.5)); }
		Place Middle(int Which) const;
		bool Stands(int Which) const { return Which >= 0 && Up[static_cast<size_t>(Which)] > Nothing; }
		bool Open(int Which) const { return Which >= 0 && (Tight.empty() || Tight[static_cast<size_t>(Which)] == 0); }
		/** Whether the straight line between two places keeps clear of the cells her steel leaves nobody room in. */
		bool Open(const Place& A, const Place& B) const;
		/** Whether a man may walk straight from one place to another: a floor all the way, no step over a third of a metre, and
		 * room for his shoulders; not that on a gallery (bNarrow), where he goes along sideways if he must. */
		bool Clear(const Place& A, const Place& B, bool bNarrow = false) const;
		/** Whether that floor is no more than a ledge at her Side: a single cell across, the next one inward higher or none. A rubbing
		 * strake, the shoulder of a bulge, the round of a submarine's hull: nobody stands there. */
		bool Ledge(int Which, int Side) const;
		/** Whether a man who goes over Side (+1 starboard, -1 port) from there falls clear of every deck and roof of hers: past a
		 * ledge, or over the strip of a deck below if he stands high enough over it, but not onto the deck he stands on nor
		 * through another. OutSheer: nothing of hers lies outside him at all, so that a rope from there hangs free. */
		bool Falls(const Place& From, int Side, bool* OutSheer = nullptr) const;
	};
	/** A way from here to there: corners to walk between, or, where one is far over the next, a ladder. */
	using Way = std::vector<Place>;

	/** One place at a rail at her very side: in the first row his hands are on it, and a man who goes over it falls clear of her. */
	struct RailPlace
	{
		Place At;
		int Row = 0;
		int Column = 0; // those behind one another have the same
		double Edge = 0.0; // how far out from her middle her side is there
		bool bSheer = false; // nothing of hers lies outside him (Floor::Falls)
		bool bWire = false;  // a guard rail stands there: his hands are on it
		bool bHigh = false;  // far up over the deck beside her side, as a bridge's wing: nobody leaps from there
		/** (Row 0, where nothing of hers lies outside him) how far out from her middle her plates are under his place, from his feet down,
		 * each PlatesEvery metres, as far as they are known without a step a man would fall from. */
		std::vector<float> Plates;
	};
	constexpr double PlatesEvery = 0.5;

	struct Plan
	{
		std::string Name;
		uint32_t NearPoints = 0;
		double Long = 100.0, Beam = 12.0;
		bool bCarrier = false;
		std::vector<Post> Posts;
		std::vector<Turner> Turning;
		Floor Deck;
		std::vector<Way> Beats;
		std::vector<RailPlace> Rails[2]; // port, starboard, from forward aft
		std::vector<int> Doors;          // cells by a bulkhead, where men come up from below
		std::vector<int> AtGuns;         // by the number of a light gun: how many posts are its
		Stations Gong;                   // where her men are before it rings, and how they come to their posts (none: always there)
	};
	/** From her crew file's text and her decks (ShipDecks::Of her middle form, as the scene has them: her file's words on single
	 * places and cells are for those). False, with the reason, where the file does not read. */
	bool ReadPlan(const std::string& Json, const ShipDecks::Grid& Decks, Plan& Out, std::string& OutError);
	/** Without the posts that something else mans (Stays: by post, 0 for those). */
	void Keep(Plan& Her, const std::vector<uint8_t>& Stays);
	/** Where the man of a post at a gun that turns (Post::Turns) stands once he has come round to her lying so, as Crew::Lay sets him
	 * down at a film's cut. */
	struct Beside
	{
		Place At;
		double Left = 0.0; // the degrees she has gone on without him, where his way is shut
		double Low = 0.0;  // as Man::Low
	};
	Beside StoodBy(const Plan& Her, const Post& P, const Laid& Lies);
	/** A gunner on his feet serves her no farther round from him than this, degrees. */
	constexpr double ServesWithin = 12.0;

	/** A man as he is to be drawn. */
	struct Man
	{
		enum class Is : uint8_t
		{
			AtPost, OnBeat, Down, Going, AtFire, Coming, Leaving, AtRail, OnRope, Dead, Away,
			OnSide, // over the rail of a ship that rolls the other way, and down her plates sitting
			AtEase, // off watch, on deck: before the gong
			Called  // the gong has rung: on his way to his post
		};
		Is State = Is::AtPost;
		Place At;
		double Facing = 0.0;
		int Group = 0;       // as Post::Group while he stands on that part of her; else 0
		Job For = Job::Hand;
		uint32_t Seed = 0;
		float Tall = 1.f;    // his size, about 1
		Move Now = Move::Stand, Was = Move::Stand;
		double Time = 0.0, WasTime = 0.0; // seconds into each
		double Over = 1.0;   // 0 to 1: how far he has gone over from the one to the other
		bool bLadder = false;

		// (his own reckoning)
		int Post = -1, Beat = -1;
		double Until = 0.0, Next = 0.0, Pace = 1.0;
		Way Path;
		size_t Leg = 0;
		int Rail = -1, Side = 0, Team = -1, InTeam = 0;
		Is After = Is::AtPost;
		bool bBusy = false;

		// (at a gun that turns: Post::Turns)
		double Round = 0.0;  // how far round her from his post he stands, degrees to starboard
		double Since = 0.0;  // the same when his Path was laid
		double Owes = 0.0;   // how far she has taken him that his feet have not followed yet, metres to his right
		double Low = 0.0;    // how far down he has gone under her as she points up, 0 to 1
		double Kick = 0.0;   // how far she throws him back as she fires, metres
		double Tuck = 0.0, TuckX = 0.0, TuckY = 0.0, TuckTurn = 0.0; // how far he has gone, 0 to 1, to where he has room to duck: as
		                     // Post::DuckX, but from how he stood as he did (Tucked)
		bool bRounds = false; // he is on his way round to her
		bool bAboard = false; // he is on her (Post::bOn), alive or dead

		// (before the gong and on his way to his post: Plan::Gong)
		int Berth = -1;       // where he is before it
		size_t Stage = 0;     // how much of the way from there lies behind him
		double Clears = -1.0;  // how long he has been on his way over what stands in it, seconds (below 0: he is not)
		Place Took;           // where he began that
		double Waits = 0.0;   // how long he has stood behind another, seconds
		double AsideX = 0.0, AsideY = 0.0; // how far he has stepped out of another's way, metres
		bool bBelow = false;  // (Away) he has not come up yet
		bool bCalled = false; // he is not at his post yet, whatever he is doing
		bool bCap = false;    // his helmet is not on his head yet

		// (OnSide: Next, the seconds since he went for the rail)
		Place Steel { 0.0, 1.0, 0.0 }; // which way out of her the plates he sits on face, a unit long
		double Slips = 0.0;   // how fast he goes down them, metres a second
		bool bScenes = false; // whoever took him over (TakeOver) has a man of his own come up where he goes into the sea
	};

	/** Where he is to be drawn, his place and the way he faces being At and Facing: beside them while he ducks at his post. */
	Place Tucked(const Man& Of, const Place& At, double& Facing);
	/** The two poses he is between and the second's share, for the bank (Body::At). */
	void Shown(const Man& Of, int& OutA, int& OutB, float& OutShare);

	/** A man who has come down her side: into the sea, or over the last of the plates that are known and off her. */
	struct Went
	{
		uint32_t Seed = 0;
		float Tall = 1.f;
		Place At, Goes;      // in her own frame; metres a second
		Place Steel { 0.0, 1.0, 0.0 }; // (Man::Steel)
		bool bScenes = false; // (Man::bScenes)
	};

	/** Where the mouth of a nozzle is on a man who plays a hose (Move::Hose), of the middle size: metres ahead of him, to his right
	 * and over the deck; and how steeply it points up, a metre along for each. */
	constexpr double NozzleAhead = 0.90, NozzleRight = 0.13, NozzleOver = 1.24, NozzleRise = 0.27;
	/** A hose run out: from where it is screwed on, by the men who hold it, to its nozzle, and the water from there. */
	struct Hose
	{
		std::vector<Place> Line;
		std::vector<double> Held; // how high over the deck under his feet a man holds each, 0 where it lies on her: as she leans he
		                          // still stands nearly upright, and it goes with him (Upright)
		Place Nozzle, Onto;
		double NozzleHeld = 0.0;
		double Water = 0.0;  // 0 to 1
	};
	/** A rope over the side: from the rail down to the water (Hangs). */
	struct Rope
	{
		Place Top, Edge;     // where it is made fast on the rail, and where it goes over her side
		int Side = 1;
	};

	class Crew
	{
	public:
		/** Her men at their posts at clock Now (seconds); bCruising: only the watch, where her stations are known (Plan::Gong), and
		 * the others at ease about her deck or below. */
		void Begin(const Plan& Of, uint32_t Seed, double Now, bool bCruising = false);
		bool Begun() const { return Her != nullptr; }
		/** On to clock Now. bFights: her light guns are firing. Up: the world's vertical in her own frame (she lists);
		 * SeaAt: how high the sea stands on her at a place there (her own z), for a man on a rope and one the sea reaches.
		 * Guns: until when each of her light guns fires, by its number (Post::Gun), where the scene knows: then only the men
		 * at one that does serve it, and the others stand ready. Null: all of them while bFights. */
		void Step(double Now, bool bFights, const Place& Up, double (*SeaAt)(const void*, const Place&) = nullptr, const void* With = nullptr, const std::vector<double>* Guns = nullptr);

		/** How her light guns lie (those not named: as built), for every Step from here on. Whoever sits on one or stands on her
		 * platform turns with her, and so does the man at her shoulder rests; the rest walk after her. One that has leapt round
		 * since she was laid last (a film's cut), or is laid the first time, has her men about her at once. */
		void Lay(const std::vector<Laid>& Guns);

		/** The gong: every man to his post. She rings it herself when she is struck or lost, or one of her guns opens fire. */
		void Call();
		/** Whether only the watch is at its posts. */
		bool Cruises() const { return bCruises; }
		/** Whether men are still on their way to their posts. */
		bool Runs() const { return bRuns; }
		/** Whether the door of that number (Stations::Doors) stands open for those who come up: 0 shut, 1 wide open. */
		double Open(size_t Door) const { return Door < Doors.size() ? Doors[Door].Open : 0.0; }

		/** Something struck her Along (a share of her length, plus ahead of amidships) on Side (+1 starboard, -1 port, 0
		 * neither), as hard as Hard (1 a destroyer's shell, 2 a cruiser's, 3 a battleship's or a bomb, 4 a torpedo). */
		void Strike(double Along, int Side, double Hard);
		/** The same on the roof of main turret House: On is where it burst on her as she lies, Own the same place with that turret at rest,
		 * where its own men's places are told from. */
		void StrikeRoof(int House, const Place& On, const Place& Own, double Hard);
		/** A shell that missed: its column of water, High metres high, went up from the sea at Foot beside her (metres, her own frame)
		 * and is down again Falls seconds from now, while she leaves its foot astern at Speed metres a second. Those it comes down
		 * on hunch until it is over, and those it goes up beside for a moment; nobody is hurt, and nobody goes anywhere for it. */
		void Water(const Place& Foot, double High, double Falls, double Speed);
		/** The fire her men fight is out. */
		void FiresOut();
		/** She is lost: her men leave her over Side. bQuick: she goes in under a minute; they go over where they are. */
		void Lose(int Side, bool bQuick);
		/** Her magazine: everyone near Along is gone with it, and most of the rest are down. */
		void BlowUp(double Along);
		bool Leaving() const { return bLost; }
		/** One of her men goes over the side near Along (metres ahead of amidships): the nearest of those with their hands on that
		 * rail is taken off her and where he stood given. Never one who stands behind them, or higher up inside her: he would
		 * fall through the deck. Nor one on a bridge's wing (RailPlace::bHigh). False: nobody stands at the rail within Reach metres of there.
		 * Where she has rolled so far the other way that her side is a slope under that rail, he does not leap: he climbs over and slides
		 * down her plates (Man::Is::OnSide), still one of Men, and OutSlides says so; TakeWent tells when he is in the sea. (Without
		 * OutSlides: he leaps all the same.) */
		bool TakeOver(double Along, int Side, double Reach, Place& OutAt, uint32_t& OutSeed, bool* OutSlides = nullptr);
		/** Her man of that number stands at the rail and climbs over it onto her side, as above. False: her side is no slope there, or he
		 * is not at the rail. */
		bool OverSide(size_t Which);
		/** Those who have come down her side since this was last asked. */
		std::vector<Went> TakeWent() { std::vector<Went> Out; Out.swap(Slid); return Out; }
		/** Her man of that number in Men is off her. */
		void Gone(size_t Which);
		/** So many men still come up from below, once she is lost. */
		void FromBelow(int Many) { Below += Many; }

		const std::vector<Man>& Men() const { return All; }
		/** How many of her men are at their posts by her light gun Gun now; none where she points and her gunner cannot follow. */
		int At(int Gun) const { return Gun > 0 && static_cast<size_t>(Gun) < AtGuns.size() ? AtGuns[static_cast<size_t>(Gun)] : 0; }
		const std::vector<Hose>& Hoses() const { return Lines; }
		/** A fire party of hers, at its fire or on the way there: what it fights, where the man at the nozzle stands, the end of the
		 * clear deck behind him that the hose comes along, how many they are; when it was sent and until when it stays; how much
		 * water plays (0 to 1). */
		struct Fight
		{
			Place Fire, Front, Back;
			int Hands = 0;
			double Since = 0.0, Until = 0.0, Water = 0.0;
		};
		void Fights(std::vector<Fight>& Out) const;
		/** Where the last blow burst on her, when (her men's clock) and how hard. False: none has. */
		bool Struck(Place& OutAt, double& OutWhen, double& OutHard) const { OutAt = BlowAt; OutWhen = BlowWhen; OutHard = BlowHard; return BlowWhen > -1.0e8; }
		const std::vector<Rope>& Ropes() const { return Over; }

	private:
		struct Party
		{
			Place Fire;
			std::vector<int> Members; // the nozzle's man first
			std::vector<Place> Stand;
			Place Tap;
			double Since = 0.0, Until = 0.0;
			bool bAt = false;
		};
		const Plan* Her = nullptr;
		std::vector<Man> All;
		std::vector<Party> Parties;
		std::vector<Hose> Lines;
		std::vector<Rope> Over;
		std::vector<Went> Slid;   // since TakeWent
		Place Vertical { 0.0, 0.0, 1.0 }; // the world's, in her own frame, as of the last Step
		std::vector<Place> Burns; // where she was struck hard
		Place BlowAt;             // where the last blow of any weight burst, and when
		double BlowWhen = -1.0e9, BlowHard = 0.0;
		std::vector<uint8_t> Taken[2];
		std::vector<int> AtGuns; // by light gun: how many are at their posts there
		struct Bearing
		{
			double Turn = 0.0, Raise = 0.0;
			double Was = 0.0;    // Turn, a step ago
			bool bTold = false;  // she is laid by whoever fights her, not as built
		};
		std::vector<Bearing> Lies; // by Plan::Turning
		bool bLaid = false;
		double Clock = 0.0;
		uint32_t Dice = 1;
		bool bLost = false, bHurry = false;
		int GoesTo = 1, Below = 0;
		double LostAt = 0.0, NextUp = 0.0, NextRope = 0.0;
		bool bCruises = false, bRuns = false;
		double RungAt = 0.0;
		struct Doorman
		{
			double From = 0.0, Until = 0.0; // when the first of them comes out, and the last
			double Next = 0.0;              // when the next one can
			double Open = 0.0;
		};
		std::vector<Doorman> Doors; // by Stations::Doors
		std::vector<int> Abroad;    // who is on his way to his post now, from her stern to her bow

		double Roll();
		void Do(Man& M, Move What, double From = 0.0);
		/** Down on bent knees with his arms over his head; where he has no room for it, on his feet, or as he sits. */
		void Ducks(Man& M, double From = 0.0);
		/** Where he has room to duck, if he is at his post. */
		void Shelters(Man& M) const;
		/** His post, where he stands at it now. */
		const Post* StandsAt(const Man& M) const;
		void Fall(Man& M);
		void Leave(Man& M);
		/** Her plates on that side at X and Z: how far out of her middle, and which way out they face. False: not known there. */
		bool PlatesAt(int Side, double X, double Z, double& OutY, Place& OutFaces) const;
		/** On his way over the rail and down her side. */
		void Slides(Man& M, double Dt, double (*SeaAt)(const void*, const Place&), const void* With);
		/** (Strike.) What a burst at At does to her men, to those on the main turret House (-1: none) from Own; and Deck, where it burns for a fire party. */
		void Bursts(const Place& At, const Place& Own, int House, const Place& Deck, double Hard);
		/** The middle of the floor nearest to a place on her, whatever its height; that place itself where she has none. */
		Place FloorBy(const Place& At) const;
		/** He stands behind the others at her side, or found no place there: on to one that has come free nearer the rail. */
		void MoveUp(Man& M);
		bool Walk(Man& M, double Dt, double Speed, Move Gait);
		void Works(Man& M, double Dt, bool bFights, const std::vector<double>* Guns);
		/** Where a man at a gun that turns stands, so far round her from his post. */
		Place Stood(const Post& P, double Round, double Low = 0.0) const;
		/** She has turned under a man who is on her. */
		void Carried(Man& M);
		/** At his post at a gun that turns: with her, or on his way round to her. False: that is all he does for now. */
		bool GoesRound(Man& M, double Dt);
		/** At her shoulder rests: his feet after him, one step at a time. */
		void Sidles(Man& M, double Dt);
		/** She has taken him round since his way from there was laid: back round her to where it begins, not through her. */
		void Around(Man& M);
		void Muster(const Place& Fire, int Many);
		/** Who is not on watch: to his berth. */
		void Cruise(uint32_t Seed);
		/** On deck before the gong: he sits, talks, leans on the rail. */
		void Rests(Man& M, double Dt);
		/** On along the way from his berth to his post. True: he has come to it. */
		bool Runs(Man& M, double Dt, double Slow, Move Gait);
		/** The same over a wall, up onto a ledge or down off one, Left seconds of it. True: it lies behind him. */
		bool Clears(Man& M, double& Left, double Slow, Move Gait);
		/** Off the head of a ladder of hers (Which: Stations::Ladders) from where he hangs at Top onto the deck or over the rim to Off
		 * (Move::Crest, Move::Board), Left seconds of it; bUp false: from Off out onto it. True: it lies behind him. */
		bool Heads(Man& M, double& Left, const Place& Top, const Place& Off, Move How, double Rise, double Fall, bool bUp, int Which);
		/** He comes up to his door, and nobody who waits outside it is in his way: he is out. */
		bool StepsOut(Man& M);
		/** The ladder of hers he is on, by his way to his post (-1: none), and whether he goes up it. */
		int Holds(const Man& M, bool& bOutUp) const;
		/** The next ladder on his way; -1: none. */
		int Next(const Man& M) const;
		/** Whether the next metres of a ladder are free for him at height Z: nobody close before him, and as long as he is not on it (bOn)
		 * nobody who comes the other way. */
		bool Free(const Man& M, int Which, bool bUp, double Z, bool bOn) const;
		/** Whether another who is on his way before him leaves him room: the share of his pace he can go, what he steps aside, and
		 * whether it is the queue before his ladder that holds him up. */
		double Yields(const Man& M, double Heading, double& OutAside, bool& bOutQueues) const;
		/** He is at his post from now on. */
		void Takes(Man& M);
		/** How many are at each light gun. */
		void Count();
	};

	/** The way a rope hangs from the rail on Side when the world's vertical is Up in her own frame, a unit long: straight
	 * down, or down her plates where she has leaned over from under it. */
	Place Hangs(const Place& Up, int Side);
	/** The way up a man's body stands, in her own frame, when the world's vertical there is Up: he keeps his feet on the deck
	 * and his head over them as she leans, as far as his ankles go. A man lying down lies on the deck. */
	Place Upright(const Man& Of, const Place& Up);
	/** What a man on his feet holds so high over the deck at P, in her frame: there it is as she leans (Upright). */
	Place Carried(const Place& P, double Over, const Place& Up);

	/** A piece of water in the air: a thread of a stream, a lump it has broken into, a drop. */
	struct Jet
	{
		Place From, To;
		double Thick = 0.01; // from its middle
		Place Goes;          // metres a second
	};
	/** How a hose's water flies, in her own frame: out of the nozzle by Goes, metres a second, falling by Falls, metres a second
	 * each second, and down after Lasts seconds. */
	struct Flight
	{
		Place From, Goes;
		double Falls = 9.81, Lasts = 1.0;
		Place At(double T) const { return { From.X + Goes.X * T, From.Y + Goes.Y * T, From.Z + (Goes.Z - 0.5 * Falls * T) * T }; }
		Place Way(double T) const { return { Goes.X, Goes.Y, Goes.Z - Falls * T }; }
	};
	Flight FlightOf(const Hose& From);
	/** The water from a hose's nozzle at a moment, in her own frame: whole for a third of its way, then threads that part, then
	 * lumps, and what is thrown up where it lands. No piece thinner than Least. bFilmed: the scene's effects kit lays the spray
	 * about it and what it does where it lands (TheaterFx::Battle::HoseWater), and only its bright heart is here. Adds to Out. */
	void Stream(const Hose& From, double Clock, double Least, std::vector<Jet>& Out, bool bFilmed = false);
}
