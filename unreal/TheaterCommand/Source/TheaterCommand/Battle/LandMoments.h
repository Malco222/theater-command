#pragma once

#include "Battle/LandFeed.h"

#include <string>
#include <vector>

/**
 * The battle's moments, and the way past its quiet stretches (release 2, the land rule row `nextmoment`; Brian, 24
 * December 2026 12:37Z: "making sure the gameplay during the battles is easy and fun yet realistic like I'm watching a
 * World War II movie"), plain C++: the scene and the screen only do what it says (LandBattleMoments.cpp,
 * LandBattleScreen.cpp). Tools/land_live/moments.sh is its cloud test.
 *
 * Why: over 80 practice battles fought in the cloud on 24 December the first shot fell 100 to 124 battle seconds in, three
 * and a half to four real minutes at x1, and two thirds of the battle lay in stretches of over 25 seconds with nothing new
 * in them; while a unit in trouble ran about 25 seconds after it began to waver, wherever the player was looking.
 *
 * So one key, N: where something is happening, or is about to, the view goes there; where nothing is, the quiet is passed
 * over as a war film passes it, on a map of the field with both armies closing on it, and the battle is back at its own
 * pace just before the next thing happens.
 *
 * Like a football broadcast: no one shows you the bus ride, and when the ball is in play the picture is where the ball is.
 *
 * It tells and shows what the battle's own dispatches tell, never more (they keep the player's sight), and it gives no
 * order: the same battle is fought, second for second, with it or without it.
 */
namespace LandMoments
{
	enum class Kind
	{
		/** Units come into a fight (the guns and mortars, which fire from the first second, are left out). */
		Shots,
		/** One of his units wavers; runs; is hit from the side or behind. */
		Shaken,
		Running,
		Side,
		/** An enemy unit runs. */
		EnemyRuns,
		/** A corps from next door has come up. */
		Help,
		/** One of his units stands where he sent it, with nothing more to do. */
		Arrived,
		/** An army is near breaking, or comes apart; has broken. */
		NearBreak,
		Broken,
		/** The day's last minute. */
		LastMinute,
		/** One of his units' fights has turned against it (the row `fares`; LandFares tells it). */
		Losing
	};

	/** Whether a unit is named for its weapons ("I Corps mortars", "Corps Wodrig machine guns"): several, and so is its verb. */
	bool IsMany(const std::string& Name);
	/** "2nd Panzer Division is", "I Corps mortars are", "Your unit is" where there is none, for the words after it. */
	std::string NameIs(const LandFeed::Block* Unit);

	struct Moment
	{
		double T = 0.0;
		Kind What = Kind::Shots;
		/** The unit it tells of, -1 where it tells of an army or the clock. */
		int Unit = -1;
		bool bMine = false;
		/** As the battle's own dispatch says it ("2nd Panzer Division is wavering."). */
		std::string Words;
		/** He has been taken to it, or was there. */
		bool bSeen = false;
	};

	/** What has happened and, as far as the rules have fought, what is about to. */
	class Book
	{
	public:
		/** Reads what is new in the recording (every frame; nothing where nothing is new). A battle whose men were placed
		 * again is read afresh. */
		void Read(const LandFeed::Recording& Rec);

		const std::vector<Moment>& All() const { return Moments; }
		/** The one to go to at a battle time: it has happened, still stands and he has not been to it; the weightiest, of
		 * two alike the later. -1 none. */
		int Here(const LandFeed::Recording& Rec, double Battle) const;
		/** The first one after a battle time that he has not been to, as far as the rules have fought; else his last minute,
		 * which the clock knows from the start. -1 none yet. */
		int Next(double Battle) const;
		/** The weightiest of those from a moment on within Window battle seconds of it: a dozen units meet the enemy
		 * together, and the view can go to one. The moment itself where none is weightier. */
		int BestFrom(int From, double Window) const;
		/** He is taken to it: it and its unit's others till Until are told. */
		void See(int Which, double Until);
		/** One of his units' fights has turned against it at a battle time (LandFares, the row `fares`): a moment of its own,
		 * unless that unit was told of so within LosingAgain, or any unit of his within LosingApart. */
		void Losing(const LandFeed::Recording& Rec, double T, int Unit);
		/** A unit's fight goes against it no longer at a battle time: its moments of that kind up to then are over, so that
		 * the plate offers nothing that is no longer so. */
		void NotLosing(int Unit, double Battle);
		/** A unit hit from the side holds its own there (LandFares): the same for its moments of that kind. */
		void HoldsItsSide(int Unit, double Battle);
		/** Nothing is happening at a battle time: none of his units but his guns is in a fight, or was within Lull, nothing
		 * is there to go to and nothing the rules know of comes within Soon, told or not. */
		bool IsQuiet(const LandFeed::Recording& Rec, double Battle) const;
		/** While it is quiet, guns or mortars he knows of, on either side, fire from far back (they do from the first seconds
		 * on): ALL QUIET is no word for that. */
		static bool OnlyGuns(const LandFeed::Recording& Rec, double Battle);
		/** His unit that has the hardest of it at a battle time: in a fight, its spirit the lowest; not Not (the one in his
		 * hand, so that asking again goes on to the next). -1 none. */
		int Hardest(const LandFeed::Recording& Rec, double Battle, int Not) const;
		/** Where a moment's unit stands at a battle time, field metres; false where it tells of no unit, or of one his side
		 * does not see. */
		bool PlaceOf(const LandFeed::Recording& Rec, int Which, double Battle, double& OutX, double& OutY) const;

		/** The same book to go on in from here, over a recording that holds only what comes after (Scout). */
		Book Onward() const;

		/** One this near ahead (battle seconds) is gone to and waited for, not skipped to. */
		static constexpr double Soon = 8.0;
		/** A fight is over this long after the last of his units was in one; the next after it is a moment again (battle
		 * seconds). */
		static constexpr double Lull = 8.0;
		/** A unit's losing fight is a moment again only after this; and no two such moments come nearer each other than that
		 * (battle seconds): a line of ten in a hard fight must not ring ten bells. */
		static constexpr double LosingAgain = 40.0, LosingApart = 12.0;

	private:
		std::vector<Moment> Moments;
		size_t EventsRead = 0, ViewsRead = 0;
		double ReadTo = -1.0;
		/** Each of his units: its order at the last view read (a march to a point), and when it was last told as hit from
		 * the side. */
		struct Mine
		{
			int Block = -1;
			bool bMarching = false;
			double ToX = 0.0, ToY = 0.0;
			double SideAt = -1.0e9;
		};
		std::vector<Mine> Own;
		/** The last shots told of, or run into them; and the last view one of his was in a fight in. */
		double ShotsAt = -1.0e9, FoughtAt = -1.0e9;
		/** The last losing fight told of. */
		double LosingAt = -1.0e9;

		Mine& OwnOf(int Block);
		void Add(const Moment& M);
	};

	/**
	 * What the scout reports (release 2, the row `quickpass`; Brian, 25 December 2026 03:47Z, of the wait before an air
	 * battle: "it is just a waste of time"). Nearly all of the rules' work is the drawn men's steps, and under the map nobody
	 * sees them: so a copy of the battle with no men in it is sent ahead (TC.landScout), and its events and views are read
	 * here, beside the recording and never into it, until the next moment is in them.
	 *
	 * Like a rider sent down the road: he comes back and says what lies ahead, and the column has not moved a step.
	 */
	class Scout
	{
	public:
		/** He rides from where the rules stand: Rec read to there, and Of with it. */
		void Begin(const LandFeed::Recording& Rec, const Book& Of);
		/** One piece of his report. False (and why) where it cannot be read. */
		bool Take(const std::string& Piece, std::string& OutWhy);
		void Clear() { *this = Scout(); }

		bool IsOut() const { return bOut; }
		/** The battle time he has seen to. */
		double Seen() const { return Ahead.Fought; }
		/** When the first moment after a battle time comes; -1 while he has not seen one. */
		double Goal(double Battle) const;

	private:
		bool bOut = false;
		LandFeed::Recording Ahead;
		Book Found;
	};

	/** The quiet passed over: a cover over the picture, the battle's clock run fast under it, and the picture back just
	 * before the next moment. The quick way (the row `quickpass`): the clock stands under the cover while the scout finds the
	 * moment and the rules fight on to a little before it with nobody drawn, the map runs over what they fought at its own
	 * pace, and once the men have found their feet the clock goes over all of it in one frame. */
	class Skip
	{
	public:
		/** Real seconds: the cover falls, the least it stays, the view flies to the place under it, it lifts. */
		static constexpr double DownS = 0.45, LeastS = 1.6, ArriveS = 1.2, UpS = 0.6;
		/** Battle seconds a real second under the whole cover (x16 as the pace's buttons count), and at x1. */
		static constexpr double Fast = 8.0, Plain = 0.5;
		/** The fast run ends this many battle seconds before the moment, so that it is seen to happen. */
		static constexpr double Before = 1.8;
		/** From this much cover on nothing of the field shows: the first half of it falls as the dark, the second brings the
		 * map up out of it; his keys reach the battle again below it. */
		static constexpr double Dark = 0.5;
		/** How far ahead of the picture the rules are wanted, battle seconds, while it runs. Little: what he orders once he
		 * is back must wait no longer than it does at any other time (LandBattleLive's LiveLead). */
		static constexpr double Lead = 6.0, LeadAfter = 2.5;
		/** The quick way. Battle seconds the men are drawn again before the picture comes back, so that they stand and move as
		 * ever by then; the least worth passing over so (a shorter way is run fast, as without it). */
		static constexpr double Settle = 5.0, LeastPass = 10.0;
		/** Real seconds: the map's run over it, however long it was; the scout is waited for no longer than this, and the rules
		 * on their way, which cannot be called back, no longer than that. */
		static constexpr double SweepS = 1.9, ScoutS = 3.0, RulesS = 12.0;

		void Start(double Battle, bool bQuickly = false);
		/** He pressed a key: back to the battle as it stands. */
		void Stop();
		void Clear() { *this = Skip(); }

		struct Frame
		{
			/** The battle time to show. */
			double Battle = 0.0;
			/** This frame the fast run ended: the view goes to Which (-1: nowhere, it was stopped or nothing came). */
			bool bArrived = false;
			int Which = -1;
			/** The quick way: the rules are to fight on to this battle time with nobody drawn (told once; below 0 not now). */
			double PassTo = -1.0;
			/** This frame the clock went over the whole quiet at once: nothing in between was seen or heard. */
			bool bJumped = false;
		};
		Frame Step(double Real, double Battle, const LandFeed::Recording& Rec, Book& Of);

		bool IsOn() const { return Now != Phase::Off; }
		/** How far ahead of a battle time the rules are wanted. */
		double AheadOf(double Battle) const;
		/** The cover's strength, 0 to 1. */
		double Cover() const;
		/** The fast run is over and the view is on its way: the map marks the place. */
		bool IsArriving() const { return Now == Phase::Arrive || Now == Phase::Up; }
		/** Real seconds since the fast run ended; 0 before. */
		double Arrived() const { return Now == Phase::Arrive ? Age : Now == Phase::Up && Found >= 0 ? ArriveS + Age : 0.0; }
		/** What it came to (-1 not yet, or nothing). */
		int CameTo() const { return Found; }
		/** The battle time it began at: the ways on the map are drawn from there. */
		double From() const { return Began; }

		/** The quick way: the scout is out, or is to be sent (the scene asks the rules for him); what he found, the battle time
		 * the next moment comes at, or the battle's end. */
		bool WantsScout() const { return bQuick && GoalAt < 0.0 && !bStopped && (Now == Phase::Down || Now == Phase::Under); }
		void Goal(double At);
		/** The battle time the map shows: the clock's, but while it runs over what was fought unseen. */
		double MapAt(double Battle) const { return bPassing && Now == Phase::Under && Sweep > Battle ? Sweep : Battle; }
		/** A key stops it still: not once the rules are on their way, for they do not come back. */
		bool CanStop() const { return !bPassing && (Now == Phase::Down || Now == Phase::Under); }
		/** The rules are on their way past it with nobody drawn, the clock not yet. */
		bool IsPassing() const { return bPassing && (Now == Phase::Down || Now == Phase::Under); }
		/** Real seconds since it began (the log's). */
		double Took() const { return All; }

	private:
		enum class Phase
		{
			Off,
			Down,
			Under,
			Arrive,
			Up
		};
		Phase Now = Phase::Off;
		double Began = 0.0;
		/** Real seconds in this phase; under the cover in all; and since the clock last moved under it. */
		double Age = 0.0, Still = 0.0;
		int Found = -1;
		double FoundAt = -1.0;
		bool bStopped = false;
		/** The quick way: taken; the rules on their way; what the scout found; where the rules stood as they set out, and at the
		 * last look; the map's own time and how long it has run. */
		bool bQuick = false, bPassing = false;
		double GoalAt = -1.0, SetOut = 0.0, LastFought = 0.0;
		double Sweep = 0.0, SweepAge = 0.0, All = 0.0;

		void Quickly(double Real, double Battle, const LandFeed::Recording& Rec, Book& Of, Frame& Out);
	};

	/** The plate's words for a moment, in capitals and with no stop ("2ND PANZER DIVISION IS WAVERING"). */
	std::string Plate(const Moment& M, const LandFeed::Recording* Rec = nullptr);
	/** What the map says over it: while the quiet passes, and once it has come to a moment. */
	std::string Heading(const LandFeed::Recording& Rec, const Book& Of, const Skip& Pass, double Battle);
}
