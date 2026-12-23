#pragma once

#include "Battle/AirShow.h"

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

/**
 * The crew radio (release 2; the Battle rules card's "Crew radio chatter", FLandLive's rule "flyCrewRadio"). Brian, 15
 * December 2026: "if you get close to a plane can we hear their radio conversation between the men on the plane?";
 * "have different voices for each position on the plane"; "have the bombidear say 2 minutes to bomb run when 2 minutes
 * out. then bomb bay doors open when its time and then bombs away when dropping bombs"; "with the fighters i want to hear
 * inter squaderon chatter"; "actually call out where the fighters are for the bombers not just generic clock numbers",
 * "dont do it all the time but when it makes sense"; "if one of the bombers in their formation go down they call it
 * out. "they windy city is going down. I see 5 chutes" depending if any one bailed out".
 *
 * In plain C++, as the flight core is (no engine types), so the cloud test plays a recorded battle through the very
 * director the game runs (Tools/air_show/air_radio_test). It reads the book (Content/Data/Radio/crew-radio.json, written
 * by Tools/crew_radio/book.py; Tools/crew_radio/CUES.md says what every cue is, when it is said and by whom) and, each
 * frame after the show has advanced, decides which recorded line (take) starts now: for the one aircraft the camera is
 * close to, its crew on their intercom, or a fighter's flight of four on its radio. Nothing here changes the battle or
 * the flight: it only listens.
 *
 * - Whose radio: the aircraft clicked and flown with (the lock), else the close view's, else the nearest to the eye
 *   within PickM (held a little past it, so it does not flicker between two), else none: silence. Heard at full near,
 *   fading to nothing at FarM. A new aircraft's crew is heard from the next line on; the line being said is let finish.
 * - One man speaks at a time, a short natural gap between lines (an answer sooner), each call waiting its turn by its
 *   weight: bailing out, going down and being hit first, then the calls of the fight, the bomb run, the calls of where
 *   the fighters are, the quiet moments last. A call that has waited too long is dropped, never said late (a clock call
 *   a few seconds old is no use to a gunner); each cue has its own rest (Rest) before the same crew says it again.
 * - Spots (a clock and a height from the speaker's own nose) are worked out as they are said, from where the enemy is
 *   then, by the seat the crew's sectors give for it; the plainer picture calls (pos.*) only where they say more than a
 *   clock, at most one for every three clock calls, never the same twice running.
 * - The bomb run from the box's own run: two minutes and one minute from its drop (the box's flight to the target's ring
 *   and its run there, the rules' 45 air seconds, or the run the view gives), the doors as they open and are full open,
 *   the lead's bombs, her own first bomb, her bay clear, the doors shut, the rally. From the doors opening until her own
 *   first bomb, no line is begun that would still be speaking as her bombs are due.
 * - A bomber of the formation going down (her box, or within FormationM): her name where the battle names her
 *   (PlaneOut::NamedArt: named.NNN), else a gunner's "one of ours"; once the chutes the battle gave that loss are out,
 *   the same man counts them (chutes.n, nochutes).
 * - Seeded by the battle: the same frames give the same chatter.
 */
namespace AirRadio
{
	using Vec = AirShow::Vec;

	/** One recorded line of the book: its cue, who says it, its take (/Game/Campaign/Sounds/Radio/<take>), its words and
	 * its length (real seconds). */
	struct Line
	{
		std::string Cue, Seat, Take, Text;
		double Secs = 1.5;
	};

	/** Which seat calls an enemy at these clocks and heights. */
	struct Sector
	{
		std::vector<int> Clocks;
		std::vector<std::string> Heights;
		std::string Seat;
	};

	/** A bomber's crew of a pack: its seats (the first the pilot), which seat mans each gunner's station of the show
	 * (Shape::Stations, and "cockpit"), and its sectors. */
	struct Crew
	{
		std::vector<std::string> Seats;
		std::map<std::string, std::string> Stations;
		std::vector<Sector> Sectors;
		bool Has(const std::string& Seat) const;
		/** The seat that calls an enemy at this clock (1 to 12) and height (hi, lv, lo); empty where no sector says. */
		std::string SectorSeat(int Clock, const std::string& Height) const;
	};

	/** One nation's voices and lines. */
	struct Pack
	{
		std::string Key, Lang, Name;
		std::map<std::string, Crew> Crews; // heavy, medium, light
		std::vector<Line> Lines;
		std::map<std::string, std::vector<int>> ByCue;
		/** The most chutes its lines count (chutes.n). */
		int MostChutes = 0;
		bool Has(const std::string& Cue) const { return ByCue.count(Cue) > 0; }
		/** Whether a line of the cue is said by Seat. */
		bool HasBy(const std::string& Cue, const std::string& Seat) const;
	};

	/** The book (Content/Data/Radio/crew-radio.json): the nations' packs. Read once; shared by every battle. */
	class Book
	{
	public:
		bool Read(const std::string& Text, std::string& OutError);
		/** The pack a nation's crews speak (the rules' nation code); null: silent. */
		const Pack* PackOf(const std::string& Nation) const;
		size_t LineCount() const;
		std::map<std::string, std::string> Nations;
		std::map<std::string, Pack> Packs;
	};

	/** A take to start now, and what it is (for the transcript). */
	struct Say
	{
		std::string Take, Seat, Cue, Text;
		double Secs = 0.0;
		/** How loud (0 to 1): the eye's distance from the aircraft listened to, as the line begins (Director::Gain after). */
		double Gain = 1.0;
		/** The aircraft whose crew or flight it is (the focus), the aircraft the speaker sits in (a spot's clock and
		 * height are from its nose), and what it is about (a spot's or a warning's enemy, a loss's bomber): -1 none. */
		int Plane = -1, From = -1, About = -1;
		/** The air time and the real time it begins. */
		double Air = 0.0, Real = 0.0;
		/** chutes.n and nochutes: how many it says; -1 any other line. */
		int Chutes = -1;
	};

	/** A bomber's crew kind by her engines: 4 heavy, 2 or 3 medium, 1 light. */
	std::string CrewKindOf(const std::string& Model);
	/** The book's name for an aircraft kind (type.K): bf109, fw190, mustang ...; bombers "bomber"; empty unknown. */
	std::string KindOf(const std::string& Model, bool bFighter);
	/** The clock (1 to 12, 12 dead ahead) of At from an aircraft at From heading Heading (degrees clockwise from north),
	 * and its bearing off the nose (degrees, -180 port to 180 starboard). */
	int ClockOf(const Vec& From, double Heading, const Vec& At, double* OutOff = nullptr);
	/** Its height from From: hi or lo past 15 degrees up or down, else lv; and its elevation (degrees). */
	std::string HeightOf(const Vec& From, const Vec& At, double* OutElev = nullptr);
	/** The rest a cue has before the same crew says it again (real seconds; 0 none). */
	double Rest(const std::string& Cue);
	/** An engine's name in the cues (enghit.N): 1 to 4 on a four-engined aircraft, L or R on a twin (and a trimotor's
	 * wings), S a single (and a trimotor's nose). Engine is the model's engine.N, from 1. */
	std::string EngineName(const std::string& Model, bool bFighter, int Engine);
	/** Where on an aircraft a strike is (Aim in its own frame, X forward, Y right, Z up): nose, tail, wingL, wingR, top or
	 * body (hit.P). */
	std::string PartOf(const std::string& Model, bool bFighter, const Vec& Aim);
	/** A point (board metres) in an aircraft's own frame: X forward, Y right, Z up (AirShow::Show::Local's inverse). */
	Vec OwnFrame(const AirShow::PlaneOut& P, const Vec& At);

	class Director
	{
	public:
		Director(std::shared_ptr<const Book> InBook, uint64_t Seed);

		/** The target and its ring (the bomb run's clock), and the way toward the sun (board axes; none: no sun calls). */
		void SetBoard(double InTargetX, double InTargetY, double InTargetR);
		void SetSun(const Vec& Toward);
		/** The events of each view as the show takes them (the chutes of each loss, its way down). */
		void Take(const std::vector<AirShow::Event>& Events);
		/**
		 * Each frame, after the show has advanced and before its effects are played and cleared: the takes to start now.
		 * Locked: the aircraft clicked (-1 none); Close: the close view's (-1 none); RealDt: the real seconds since the
		 * last step (the lines are spoken in real time, whatever pace the battle's clock runs at).
		 */
		std::vector<Say> Step(const AirShow::Show& Show, const std::vector<AirShow::Fx>& Effects, const Vec& Eye, int Locked, int Close, double RealDt);
		/** The aircraft listened to now (-1 none), and how loud a line is heard where the eye is now: while one is said,
		 * by the eye's distance from the aircraft whose crew says it (so a line begun goes on at its own crew's level when
		 * the eye turns to another), else from the one listened to. */
		int Focus() const { return FocusKey; }
		double Gain() const { return Speaking() ? LineGainNow : GainNow; }
		/** Whether a line is still being said. */
		bool Speaking() const { return RealNow < SpeakEnd; }

		/** Whose radio (metres): picked within PickM, held to HoldM; heard full within NearM, nothing past FarM. */
		double PickM = 150.0, HoldM = 195.0, NearM = 60.0, FarM = 250.0;
		/** How far an enemy is called: a bomber's gunners' fighters, a flight's fighters and bombers; and how far a
		 * bomber of the same side going down is called as one of the formation. */
		double ReachM = 1200.0, FighterReachM = 2500.0, BomberReachM = 3500.0, FormationM = 1500.0;
		/** Air seconds before the drop that the two and one minute calls are made; and before her bombs are due, from
		 * which no line is begun that would still be speaking (the bombardier's "bombs away" is never late). */
		double TwoMin = 120.0, OneMin = 60.0, RunQuiet = 1.5;
		/** Real seconds of nothing said before a quiet moment's line (a check round, a lull): between these, by the dice. */
		double QuietLeast = 18.0, QuietMost = 35.0;

		/** Lines said this battle, and of the spots the clock calls and the picture calls (pos.*). */
		int LinesSaid() const { return LineCount; }
		int SpotsSaid() const { return ClockCalls; }
		int PicturesSaid() const { return PictureCalls; }

	private:
		/** A call waiting its turn. */
		struct Call
		{
			std::string Cue;       // the cue ("spot" and "spotb" are worked out as they are said)
			std::string Seat;      // who says it; empty: the line's own seat, any of the crew
			double Rank = 0.0;     // its weight
			double Born = 0.0;     // air time it was asked for (an answer: when the line it follows ends)
			double Life = 2.0;     // air seconds after Born before it is no use
			int About = -1;        // the aircraft it is about
			int From = -1;         // the aircraft its speaker sits in (a flight's man); -1 the focus
			int Parent = 0;        // an answer: the line it follows (said only straight after it)
			bool bTimed = false;   // the bomb run's: given more weight once it has waited a second
			bool bAnySeat = true;  // another of the crew may say it where Seat has no line
			int Chutes = -1;       // chutes.n's count, nochutes 0
			int Loss = -1;         // a loss's first call (named, frienddown): the loss whose watcher its man becomes
			std::vector<Call> Then; // said after it, one after another, each straight after the last
		};
		/** A bomber of the formation gone down, whose chutes are counted by the man who called her. */
		struct Loss
		{
			int Key = -1;
			std::string Watcher;   // the man who called her down (empty until he has)
			int Expect = -1;       // the chutes the battle gave her loss (-1 not known)
			double FellAt = 0.0, CalledAt = -1.0;
			bool bGlide = false, bBlown = false, bCalled = false, bDone = false, bCounting = false;
		};
		/** A loss the battle told (air:lost), waiting for the aircraft that falls for it. */
		struct Lost
		{
			int Unit = -1, Art = -1, Chutes = 0, Models = 1;
			std::string Kind;
			bool bDitch = false;
			bool bTold = false; // matched to one the battle told (else nothing is known of her chutes)
		};
		/** What one crew (a bomber's, by her key) or flight (FlightMemo) has said and seen, kept for the battle. */
		struct Memo
		{
			bool bPrimed = false;
			std::map<std::string, double> Said;         // each cue's last line (real time)
			std::map<std::string, std::vector<std::string>> Recent; // each cue's last takes, the latest last
			std::map<std::string, double> TakeAt;       // each take's last saying (real time)
			std::map<int, double> SpottedAt;            // each enemy's last spot (air time)
			double SpotAt = -1e9, PictureAt = -1e9, QuietAt = -1e9, QuietFor = 25.0;
			// The bomb run
			bool bMeet = false, bFriends = false, bTwoMin = false, bOneMin = false, bYours = false, bDoors = false;
			bool bLeadDrop = false, bAway = false, bBayClear = false, bShut = false, bRally = false;
			double LastBay = 0.0, OpenAt = -1.0, ShutAt = -1.0, InRing = 0.0, LastDist = -1.0, Close = 0.0, LeftNow = -1.0;
			// Her own hits and fall
			bool bStraggle = false, bDown = false, bFeathered = false;
			double OutSince = -1.0;
			std::set<int> Engines;
			std::set<int> Bursts;                       // the bursts that have struck her (or the flight), called
			int Chutes = 0, BailNext = 0;
			std::map<int, double> GunAt;                // each gunner's mount: last fired (air time)
			// A flight's
			bool bTanks = false, bHomeAll = false, bRegroup = true;
			double FoughtAt = -1e9;
			std::map<int, std::string> TaskOf;          // each man's task last frame
			std::map<int, bool> Firing;                 // each man's guns last frame
			std::map<int, double> FiringSince;          // each man's guns quiet since (air time)
			std::set<int> Down;                         // its men called going down
		};

		static int FlightMemo(int Group, int Four) { return -1 - (Group * 64 + Four); }

		Call Make(const std::string& Cue, const std::string& Seat, double Rank, double Life) const;
		const AirShow::Shape& ShapeFor(const std::string& Model, bool bFighter);
		/** The station of a gunner's (Shape::Stations) nearest a point in the aircraft's own frame; empty none within Most. */
		std::string StationNear(const AirShow::PlaneOut& P, const Vec& Own, double Most);
		void Distances(const AirShow::PlaneOut& From);
		void Watch(const AirShow::Show& Show, const std::vector<AirShow::Fx>& Effects);
		void Choose(const Vec& Eye, int Locked, int Close);
		void Prime(const AirShow::Show& Show, const AirShow::PlaneOut& P, Memo& M);
		void ListenBomber(const AirShow::Show& Show, const std::vector<AirShow::Fx>& Effects, const AirShow::PlaneOut& P, Memo& M);
		void ListenFlight(const AirShow::Show& Show, const std::vector<AirShow::Fx>& Effects, const AirShow::PlaneOut& P, Memo& M);
		void Pictures(const AirShow::Show& Show, const AirShow::PlaneOut& B, Memo& M);
		void Ask(const Call& C, const Memo& M);
		bool Speak(const AirShow::Show& Show, Memo& M, std::vector<Say>& Out);
		/** A line of the cue for this crew or flight: by Seat where it has one, else (bAny) by another of them; a take
		 * said lately only where there is no other, and none said by this crew within NoRepeat (real seconds) at all. */
		const Line* LineFor(const std::string& Cue, const std::string& Seat, bool bAny, const Memo& M, bool bFalling = false, double NoRepeat = 0.0);
		/** Whether this crew or flight has a man in Seat who can speak (a flight's slot: flying, or bFalling going down). */
		bool CanSpeak(const std::string& Seat, bool bFalling = false) const;
		int SeatKey(const std::string& Seat) const;
		/** Works a spot out as it is said (its clock and height, or a picture call): false where it is no use now. */
		bool Spot(const AirShow::Show& Show, Call& C, Memo& M);
		std::string PosFor(const AirShow::Show& Show, const AirShow::PlaneOut& B, const AirShow::PlaneOut& E) const;
		bool PosAllowed(const std::string& Pos) const;
		bool Ready(const std::string& Cue, const Memo& M) const;
		const AirShow::PlaneOut* Plane(int Key) const;
		/** The flight's man in slot S, flying (or, bFalling, going down too); null none. */
		const AirShow::PlaneOut* Man(int Slot, bool bFalling = false) const;
		/** The seat of this crew that sees Other (by the crew's sectors) and has a line of Cue; empty none. */
		std::string Watcher(const AirShow::PlaneOut& B, const AirShow::PlaneOut& Other, const std::string& Cue) const;
		double LeftToDrop(const AirShow::Show& Show, const AirShow::PlaneOut& P, Memo& M) const;
		void PlaceFlights(const std::vector<AirShow::PlaneOut>& Planes);

		std::shared_ptr<const Book> Words;
		TheaterFx::Dice Roll;
		double TargetX = 0.0, TargetY = 0.0, TargetR = 6000.0;
		Vec Sun;
		bool bSun = false;
		// The frame
		const std::vector<AirShow::PlaneOut>* Frame = nullptr;
		std::map<int, size_t> Index;
		double AirNow = 0.0, RealNow = 0.0, Pace = 1.0, DAir = 0.0;
		bool bStarted = false;
		// Whose radio
		int FocusKey = -1, MemoKey = 0;
		bool bFresh = false;  // a crew or flight listened to from this frame: its memo is caught up, nothing is called
		int MenKey[4] = { -1, -1, -1, -1 }; // the flight's men by slot (-1 none)
		double FocusAt = -1e9, GainNow = 0.0;
		int LinePlane = -1;       // the aircraft whose crew says the line now (Say::Plane)
		double LineGainNow = 0.0; // and its level where the eye is
		const Pack* Voices = nullptr;
		const Crew* Seats = nullptr; // a bomber's crew; null a fighter's flight
		int FlightGroup = -1, FlightFour = -1;
		// The fighters' places in their flights (four, slot 0 to 3), as first seen
		std::map<int, std::pair<int, int>> Slots;
		std::map<int, int> NextIn;               // each group's next place (four * 4 + slot)
		std::map<std::string, AirShow::Shape> Shapes;
		// The calls and the line being said
		std::vector<Call> Calls;
		double SpeakEnd = -1.0, FreeAt = -1.0, AnswerAt = -1.0;
		int LastLine = 0, LineCount = 0, ClockCalls = 0, PictureCalls = 0;
		std::string LastPos;
		std::map<int, Memo> Memos;
		// The whole battle, watched whoever is listened to
		std::vector<Lost> Told;
		std::map<int, Lost> Fell;              // each aircraft fallen: its loss as the battle told it
		std::set<int> Falling;                 // falling last frame
		std::vector<int> NewFalls;             // begun falling this frame
		std::set<int> Blown;                   // blown apart (Fall explode, Blast)
		std::map<int, int> ChutesOf;           // chutes out of each aircraft
		std::map<int, double> ChuteLast;       // (and when the last came out, air time)
		std::map<int, double> FirstBombAt;     // each bomber's first bomb (air time)
		std::map<int, double> EnemyDist;       // each aircraft's distance from the focus last frame
		std::map<int, double> Closing;         // (and how fast it closes, metres a second)
		std::map<int, double> Nearest;         // (and the nearest it has come)
		std::vector<Loss> Losses;              // this crew's losses being counted
		std::map<std::tuple<std::string, int, int, int>, int> MomentStage; // each moment's stage as last seen
		std::vector<size_t> Changed;           // the moments (Show::Moments) begun or moved on this frame
		std::vector<double> FlakAt;            // bursts near the focus (air time)
		std::map<std::string, double> TakeSaid; // each take's last saying by any crew (real time)
		// Each cue as the listener last heard it, from any crew: the eye that moves from one bomber to the next should not hear
		// "Flak's so thick you could walk on it!" from each in turn (the rest of Rest(), three quarters of it, across crews)
		std::map<std::string, double> HeardAt;
	};
}
