#pragma once

#include "Battle/AirFeed.h"
#include "Battle/AirGrand.h"
#include "Battle/AirHudWords.h"
#include "Battle/AirShow.h"

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

/**
 * The air battle's screen, as words and numbers, in plain C++ so the cloud test reads exactly what the player will
 * (air 3d-handoff.md sections 1, 4, 6 and 8; the UI director's words). It keeps the screen's clock, writes the top bar,
 * the aim slip, the near line and the dispatches, names each group's tag, writes each order as the bridge takes it,
 * and picks what the close camera looks at. AAirBattle and SAirBattleScreen only draw what it says.
 */
namespace AirDesk
{
	/**
	 * The screen's clock. In the 3D scene x1 is real time: the aircraft fly at their own speeds (Brian, 19 November:
	 * "not moving normal"), so a battle second, SKY.scale air seconds, takes that many real seconds. The run-up and the
	 * run home go at x10 of the battle's own pace, as the play version (mark 1); the clock stops while a question stands.
	 * With the slower pace on (SetRealPace, row airRealPace) x1 is half of real time and every button scales from it.
	 */
	class Clock
	{
	public:
		/** 0 (held), 0.5, 1, 2 or 4: the player's. */
		double Speed = 1.0;
		/** The staff's question or BREAK OFF ALL is standing. */
		bool bQuestion = false;
		/** The flyover before the battle is on: the battle runs at x1 under it, whatever the run-up would be. */
		bool bFlyover = false;
		/** The strike is on (AirShow::Show::StrikeOn, set each frame before Step; the realism audit's 4.2): while bombs
		 * or torpedoes are in the air, a stick is still to go or a dive is going down, the run-up or the run home is
		 * held at the player's own pace, and for StrikeHoldS real seconds after; it then eases into x10 over StrikeEaseS. */
		bool bStrike = false;
		double StrikeHoldS = 5.0, StrikeEaseS = 3.0;
		/** The row "flyNextMoment": he passes a quiet stretch over (N), so the clock runs fast as before the formations meet,
		 * for as long as this stands (set each frame before Step). False: never, as it was. */
		bool bPass = false;
		/** (Release 2) The raid has come to the target's lights, by day to its guns (Desk::AtTheLights, set each frame before
		 * Step): the run-up is over as if the formations had met. No fighter may meet it before the bombs, and by night the
		 * searchlights, the flares and the choice between them, by day the flak and those it shoots down, are what he came for. */
		bool bLights = false;
		/** Battle seconds to run for Real seconds; Tag is the field's top-left tag (empty for none). */
		double Step(double Real, const AirFeed::Top& Head, double Scale, std::string& Tag);
		/** The last Step ran fast (past half way from the player's pace to x10): a bomb's rush near the eye, timed for
		 * the battle's own pace, is not played. */
		bool Fast() const { return bFast; }
		/**
		 * The raids' slower pace (the Battle rules card's "Raids fly at the slower, real pace", row airRealPace, AIR-SCENE.md
		 * item 84; Brian, 27 November 2026 01:19:44Z: "the bombers look like they are going to fast past the clouds", and
		 * 01:19:53Z: "lets try making the 1/2 speed the normal speed of their flight"), set once as a battle begins
		 * (AAirBattle::RealPaceRead). On, every button runs at half what it ran: x1 is what x1/2 was (half of real time),
		 * x1/2 a quarter of real time, x2 real time, x4 twice it; the flyover runs at x1 with them. The run-up's and the
		 * run home's x10 is ten battle seconds a real second, the battle's own and not the player's, and stays; a question
		 * and HELD hold as they did. The buttons' words and the top-left tag stay. Off (the default): x1 is real time,
		 * every step exactly as it was. Nothing counted reads it: the same battle seconds are flown, only slower to watch.
		 */
		void SetRealPace(bool bOn) { Pace = bOn ? 0.5 : 1.0; }
		bool RealPace() const { return Pace != 1.0; }
		/** The player's pace is real time (an air second a real second): the falling bomb's rush near the eye, timed for
		 * it, is played only then. Off, at the x1 button; with the slower pace on, at the x2. */
		bool AtRealTime() const { return Speed * Pace == 1.0; }
		/** The air seconds to a real one the player's own pace runs (his button's; 0 held). */
		double AirPace() const { return Speed * Pace; }
		/** The real seconds one battle second lasts at the x1 button: SKY.scale of them, twice that with the slower pace on
		 * (the times on the screen are told in them, Desk::SetSecond). */
		double SecondS(double Scale) const { return (Scale > 0.1 ? Scale : 0.1) / Pace; }
		/** And at the x1 button, whichever is pressed (the row "flyLastShot": the battle over, they fly home at it). */
		double OnePace() const { return Pace; }
		/** The last Step's fast run, for the row "flyTimeCut" (TimeCut): how far it stood into the clock's own x10 (0 at
		 * the player's pace, held, in the flyover or in the fight; up to 1 in the run-up or the run home), whether it was
		 * the run home, and the battle seconds the player's own pace ran in it. Read only: Step runs as it did. */
		double FastShare() const { return FastNow; }
		bool Home() const { return bHomeNow; }
		double PlayerRun() const { return RunNow; }

	private:
		double Pace = 1.0; // (SetRealPace: the share of each button's pace that is run, 1 off, 0.5 on)
		double SinceMet = -1.0; // real seconds since the formations met (-1 before)
		double SinceStrike = 1e9; // real seconds since the strike was last on
		bool bFast = false;
		double FastNow = 0.0, RunNow = 0.0;
		bool bHomeNow = false;
	};

	/**
	 * (Brian, 22 December 2026 17:08Z, watching a raid on his Mac: "the bombers are still flying to fast past the clouds.
	 * i thought we fixed this"; the row "flyTimeCut", "Long flights are cut, not fast-forwarded"; AIR-SCENE.md item 116)
	 * The clock's own fast run, cut as a film cuts. The slower pace (SetRealPace, item 84) halved the player's x1 and left
	 * the clock's x10 alone: until the formations meet, and again once the fight has wound down, the battle ran ten
	 * battle seconds a real second in full view, twenty air seconds at the board's scale 2 and forty times his x1: every
	 * bomber at 1,700 m a real second over the clouds, 23 to 38 real seconds of every raid. Here those seconds are never
	 * seen. When the clock would begin its fast run the picture goes to black over OutS real seconds at the player's own
	 * pace; under the whole black the battle is flown Under times the clock's x10 (the flight core flies any step in
	 * twentieths of an air second, Show::Advance, so nothing of it is coarser); when the clock is back at the player's
	 * pace (the formations meet, a strike begins, a question stands, he holds the clock, the battle is over) the black
	 * lifts over InS. Step takes Clock::Step's battle seconds for the frame, with the clock's FastShare, Home and
	 * PlayerRun, and gives the battle seconds to run. Cover is the black's strength; Says its words, the air minutes
	 * the cut has passed over counted as they pass ("THE FORMATIONS CLOSE · 7 MINUTES LATER"). Looks only: the same
	 * battle seconds are flown and nothing counted reads the clock. Off, or never stepped: nothing of it runs.
	 *
	 * (Brian, 25 December 2026 03:47Z: "i dont like the minute later count down before the battle", "it is just a waste of
	 * time"; the row "flyStraightIn", "Straight into the fight"; SetStraight) The same cut as a blink. It has no title, no
	 * words and no count; the black falls and lifts faster; and under it the battle is not run at a set pace but flown on
	 * as fast as the Mac can (AAirBattle::StraightOn: in steps of HurryStep battle seconds, of HurryNear once
	 * the rules, a battle second ahead, say they meet, HurryS real seconds of them a frame), so that it stands for as long as the reckoning takes and no longer. Once there it is held until the picture
	 * runs again (SettleS real seconds of frames that take under SlowFrame each, never past SettleMost): the first frames
	 * at a new place may be slow ones.
	 */
	class TimeCut
	{
	public:
		double OutS = 0.6, InS = 0.9;
		double Under = 4.0;
		static constexpr double HurryStep = 0.8, HurryNear = 0.2, HurryS = 0.03;
		static constexpr double SettleS = 0.12, SlowFrame = 0.05, SettleMost = 1.0;
		void SetStraight(bool bOn);
		bool Straight() const { return bStraight; }
		/** The row "flyStraightIn", under the whole black with the end of the stretch not reached: the scene flies on. */
		bool Hurries() const { return bStraight && bRunning && Black >= 1.0; }
		/** Battle seconds the scene has flown on by itself under this black. */
		void Flew(double Battle, double Scale);
		double Step(double Asked, double Player, double Share, bool bHome, double Real, double Scale);
		double Cover() const { return Black; }
		const std::string& Says() const { return Words; }
		/** The fast run is on behind it (the black coming down or whole): the screen's top-left tag is its words then. */
		bool Running() const { return bRunning; }
		/** The cut that runs, or the last: the real seconds it took from its first darkening, and the air seconds flown under
		 * its whole black (for the log: how long a live battle's black stood). */
		double Took() const { return RealS; }
		double AirPassed() const { return AirS; }

	private:
		double Black = 0.0;
		double AirS = 0.0; // air seconds flown under the black in this cut
		double RealS = 0.0; // real seconds this cut has run, its darkening too
		double SettledS = 0.0, HeldS = 0.0; // (the row "flyStraightIn": of SettleS and of SettleMost, so far)
		bool bRunning = false;
		bool bStraight = false;
		std::string Words;
	};

	/**
	 * (The row "flyStraightIn") Of the effects a step of the hidden stretch leaves behind, those that belong to its own
	 * moment alone taken out before the next step is flown: rounds, bursts, strikes, the places of trails and falls, and
	 * sounds. What begins or ends something, or stays, is kept (a trail, a fall, a crash, a bomb, a ship struck, a
	 * dispatch), so the frame plays the last moment once and not a minute of flak in one bang.
	 */
	void KeepLasting(std::vector<AirShow::Fx>& Effects);

	/** One group's tag over its formation. */
	struct Tag
	{
		int Id = 0;
		int Side = 0;
		bool bMine = false;
		bool bFighter = true;
		std::string Name;   // the player's own by name; the enemy's with its country word (sim.called)
		std::string Count;  // "12 aircraft"
		int Strength = 0;   // those 12, as a number
		std::string Doing;  // "wavering", "heading home", "landed" or empty
		bool bGone = false;
	};

	/** A line in the dispatches. */
	struct Dispatch
	{
		std::string Text;
		int Side = -1;
		double Age = 0.0;   // real seconds shown
		bool bMine = false;
	};

	/** Everything the screen writes this frame. */
	struct Words
	{
		std::string Kicker;                  // "RAID RESULT · December 1941" (the after card); "THE RAID ON ..." over the field
		std::string Title;                   // "The raid on Pearl Harbor"
		std::string MySide, TheirSide;       // "Japanese", "American"
		std::string Chance;                  // "Card about 37% · now about 40%"
		/** The tug-of-war bar (Brian, 21 November 05:55Z; the UI director's ruling, 14:47Z): where his colour meets the
		 * enemy's, his share from the left (0.5 level), eased on the screen's clock (KnotOf, KnotEase). */
		double Knot = 0.5;
		std::string MyNat, TheirNat;         // the sides' nations for the flags at the bar's ends ("USA", "GER")
		double MyBar = 0.0, TheirBar = 0.0;  // HOW NEAR TO BREAKING OFF
		std::string ClockTag, Clock;         // "×10 UNTIL THE FORMATIONS MEET"; "2:31"
		/** (Release 2, the raid's countdown: RaidClock, the row flyRaidClock) "OVER THE TARGET IN 4:12", "BOMBS AWAY",
		 * "LEAVING THE TARGET AREA IN 1:05"; empty with the row off, or with no bombers of his on a raid. */
		std::string RunLine;
		/** (The plainer screen) The same count for the defender, of the raiders he can see: "BOMBERS ARRIVE IN 4:12", "BOMBS FALL
		 * IN 0:19", "THE BOMBS ARE FALLING"; before the first of them comes in sight, "BOMBERS NOT IN SIGHT YET". */
		std::string TheirLine;
		std::string AimTarget, AimState, AimLost; // the aim slip under THE AIM
		std::string NearLine;                // "Your escort is short of ammunition" (amber, stays; none once it is over or all are going home)
		bool bAllHome = false;               // every squadron of his is out of the fight and on its way home
		std::vector<Tag> Tags;
		std::vector<Dispatch> Dispatches;    // newest last
		/** (Release 2, the plainer screen, the row flyClearHud) The same news gathered, several of a kind in one line
		 * (AirHudWords::Feed). The older screen draws Dispatches. */
		std::vector<AirHudWords::Told> Heard;
		bool bOver = false;
	};

	/** The after card, from TC.battleEnd().after (or the recording's), with his side first. */
	struct Card
	{
		/** Level: the verdict as booked; Stamp: what the card prints in its place, where the rules send it (AirFeed::After). */
		std::string Kicker, Title, Level, Stamp, Reckoning;
		std::vector<std::string> Lines;
		struct Row { std::string Name, Words; bool bMine = false; bool bFighter = true; int Lost = 0; };
		std::vector<Row> Rows;
		/** What each side sent up and lost, fighters and bombers: [0] his, [1] the enemy's. bTally: the groups' own
		 * figures add up to the rules' count of the day, so they may be shown side by side (row flyClearHud). */
		struct Count { int Flew = 0, Lost = 0; };
		Count Fighters[2], Bombers[2];
		bool bTally = false;
	};

	/**
	 * The raid's countdown (release 2, the Battle rules card's "Countdown to the target", row flyRaidClock; Brian,
	 * 11 December 2026: "When the bombers are flying on a raid, it should have a countdown how long until they're over
	 * their target and dropping their bombs"). A line under the clock's tag, reckoned in battle seconds as the clock
	 * counts them, so it runs down at whatever pace the clock runs (x1/2 to x4, the run-up's x10, the slower pace's
	 * halves, held while a question stands), and told in real seconds at x1 (Line; Desk::SetSecond): for his raid's
	 * bombers, as the rules fly them (src/battle/air/sim.ts, the bombing run):
	 *  - "OVER THE TARGET IN 4:12": his first box still to bomb, the time to the target ring (SKY.target.r) on its
	 *    course at its speed;
	 *  - "ON THE BOMB RUN: BOMBS AWAY IN 0:19": inside the ring, the rest of its run (SKY.run, 45 air seconds held
	 *    inside it; the view's run where it gives one, else the time it has held inside the ring, as the rules count it),
	 *    to the view that will bring the word;
	 *  - "BOMBS AWAY": AwayHoldS battle seconds from each box's air:bombs; then the next box's, "NEXT BOX ...";
	 *  (torpedo bombers: "ON THE TORPEDO RUN: TORPEDOES AWAY IN 0:19", "TORPEDOES AWAY")
	 *  - "LEAVING THE TARGET AREA IN 1:05": every box of his has bombed, the last still inside the flak's ring
	 *    (SKY.flakR), the time out of it on its course; then "CLEAR OF THE TARGET AREA" for ClearHoldS.
	 * Nothing for a battle without bombers of his on their way to the target (a defence, a fight for the sky). Fed the
	 * views as the battle shown reaches them (Desk::Read), so it never runs ahead of the picture.
	 */
	class RaidClock
	{
	public:
		/** The rules' own run (book.ts SKY): air seconds held inside the target ring before the drop, and a bomber's
		 * cruise, metres an air second, for a view that gives no speed. */
		static constexpr double RunS = 45.0, CruiseM = 85.0;
		/** The rules' step, battle seconds (core/types.ts DT): a run ends on one. */
		static constexpr double RulesStep = 0.1;
		/** Battle seconds "BOMBS AWAY" stays after a box's drop, and "CLEAR OF THE TARGET AREA" after the last is out. */
		static constexpr double AwayHoldS = 8.0, ClearHoldS = 10.0;
		enum class Part { None, ToTarget, OnRun, BombsAway, Leaving, Clear };
		/** bSeen: the enemy's bombers, of whom only those in the view count (one out of his sight holds no clock). */
		void Begin(const AirFeed::Sky& Board, int MyIndex, bool bSeen = false);
		/** A view, as the battle shown reaches it. */
		void Read(const AirFeed::Frame& View);
		/** The line now: "" for none. Second: the real seconds a battle second lasts, in which it is told; Since: the battle
		 * seconds shown since the last view, so that it runs down between two views too. (1 and 0: battle seconds, a step a
		 * view.) bFalling: what the last box let go is still on its way (Desk::StillFalling), so "BOMBS AWAY" stays until it is
		 * down: "LEAVING THE TARGET AREA IN 1:13" ran over dive bombers still in their dives. */
		std::string Line(double Second = 1.0, double Since = 0.0, bool bFalling = false) const;
		/** The defender's words for a clock begun on the raiders' side (Begin with bSeen): "" once their bombs are gone. */
		std::string TheirLine(double Second = 1.0, double Since = 0.0) const;
		Part Now() const { return What; }
		/** Battle seconds the line counts down (0 where it counts none), and whether it is a later box's (one of his has
		 * bombed already). */
		double Left() const { return LeftS; }
		bool Next() const { return bNext; }
		/** What is left of the raid once no box is still to bomb, for the aim line (AirHudWords::AimAt): the bombs are gone
		 * and the bombers going home, or every box turned back or fell without bombing. A defender's boxes out of his
		 * sight count as still coming. */
		enum class Home { No, Bombed, TurnedBack };
		Home GoingHome() const;
		/** No box of that side has come into the views yet (a raid the defender has still to sight). */
		bool NoneYet() const { return Boxes.empty(); }

	private:
		struct Box
		{
			double X = 0.0, Y = 0.0, Face = 0.0, Speed = 0.0, Run = 0.0, InRing = 0.0, DroppedT = -1.0, SeenT = -1.0;
			bool bAlive = true, bDropped = false, bOut = false, bIn = false, bHold = false, bTorpedo = false;
		};
		double TargetX = 50000.0, TargetY = 70000.0, TargetR = 6000.0, FlakR = 12000.0, Scale = 2.0;
		/** Battle seconds between the views (the rules' word comes in the first view after it is said). */
		double ViewStep = 1.0;
		int Mine = 0;
		std::map<int, Box> Boxes;
		double LastT = -1.0, LastInFlak = -1.0;
		Part What = Part::None;
		double LeftS = 0.0;
		bool bNext = false, bTorpedoes = false, bSeenOnly = false;
		/** Battle seconds to its drop, and to the ring (0 inside it), for a box still to bomb. */
		double ToRing(const Box& B) const;
		double ToDrop(const Box& B) const;
		/** Metres a battle second it flies. */
		double Pace(const Box& B) const;
	};

	/** The amber line that a side of his is near breaking off, by whose mark it is (AirFeed::Near::Of): his escort's while
	 * any of it still fights, his bombers', and none once every bomber has bombed or turned back. "Your raid is near breaking
	 * off: short of ammunition" stood for ten minutes over bombers whose escort had shot its guns empty and gone: they flew
	 * on, bombed and won (a strike off the Bonins, 26 December 2026). bEscort: some of his escort still presses on. */
	std::string NearSays(const AirFeed::Near& Mine, bool bEscort, bool bRaid);

	class Desk
	{
	public:
		void Begin(const AirFeed::Sky& Board, const std::string& Me);
		/** A new view (the bars, the names it calls, the labels), kept until the battle shown reaches its time. */
		void Take(const AirFeed::Frame& View);
		/** The battle shown has reached ShownT: the views up to it are read (the clock and the words follow what is
		 * shown, not the view held in hand ahead of it). */
		void Reach(double ShownT);
		/**
		 * (Release 2) A raid on troops: the column as the show has it now (AirShow::Show::Marks: each piece as the hits
		 * shown on it and the views' words after them leave it) and the organisation cut so far as the show lets it out
		 * (Show::MarksCut), for the aim slip and the top bar; given each frame after Reach. So the words never tell of a
		 * hit before its bomb or rounds land on its piece (the reviewer, 25 November). Nothing where the raid is not on
		 * troops.
		 */
		void Struck(const AirMarks::Column& Shown, double Cut);
		/**
		 * (Release 2, 24 December 2026, the row flyShipStruck: at Midway on the Mac the top of the screen said "Ships hit: 4,
		 * sunk: 3" thirteen seconds before the torpedoes reached the first of them) What the raid's bombs and torpedoes do is
		 * counted by the battle as they are let go. Set, the words keep to what the picture has shown (AirShow::Show::Landed,
		 * given each frame after Reach): the ships hit and sunk one by one, what the bombs count for with them (so who is
		 * ahead, the news that it has turned and the staff's chance), and a line cut or a factory wrecked once half the bombs
		 * are down. The battle's end tells all. Unset, or never given, every word is as it was.
		 */
		void SetLanded(bool bOn) { bLanded = bOn; }
		void Landed(const AirShow::Show::Fallen& Shown);
		/** Something the raid's bombs do is still to be seen (SetLanded): what they are to count for is held back, or they are on
		 * their way down whatever they will do. (Bombs that sank nothing held nothing back: "No ship hit" stood on the screen
		 * while they fell, and the ships were struck ten seconds later.) */
		bool StillFalling() const { return bHeld || bComing; }
		/** A dispatch the show releases (FxKind::Dispatch): kept, at most a few, oldest out. */
		void Say(const std::string& What, const std::string& Text, int Side, int Unit);
		/** Ages the dispatches (real seconds) and writes the words for the groups as shown now. */
		void Write(double Real, const std::map<int, AirShow::Group>& Shown, const std::string& ClockTag, Words& Out);
		/** The after card. Opening: the battle's first view, for the squadrons' names where none has been taken yet (a
		 * recording's card is made as it opens). */
		Card CardOf(const AirFeed::After& After, const AirFeed::Frame* Opening = nullptr) const;

		/** The orders, as TC.battleOrder takes them (handoff section 4). Empty where the order cannot be given. */
		std::string Attack(const std::vector<int>& Units, int Target) const;
		std::string Move(const std::vector<int>& Units, double X, double Y) const;
		std::string Hold(const std::vector<int>& Units) const;
		std::string BreakOff(const std::vector<int>& Units) const;
		std::string BreakOffAll() const;
		std::string Escort(const std::vector<int>& Units, int Box, bool bClose) const;
		std::string Hunt(const std::vector<int>& Units) const;
		std::string Band(const std::vector<int>& Units, int Band) const;
		std::string Jettison(const std::vector<int>& Units) const;
		/**
		 * (Release 2) A raid on troops (Brian, 24 November 2026: "if a bomber group is bombing troops instead of a
		 * factory or town and they get intercepted than i want that playable"): his fighter groups among Units (by the
		 * tags) sent down the column's road on a strafing pass, { do: 'air:strafe', units: [...] }. Empty where none of
		 * them is a fighter group of his, or he may not strafe it (CanStrafe).
		 */
		std::string Strafe(const std::vector<int>& Units, const std::vector<Tag>& Tags) const;
		/**
		 * (Release 2, the row flyNight) A night raid he flies himself: his bomber groups among Units bomb on the target
		 * flares as they lie, or go round once more for the green ({ do: 'air:flares', units: [...], wait: true or false }),
		 * and corkscrew out of a searchlight or away from a night fighter ({ do: 'air:corkscrew', units: [...] }). Empty where
		 * none of them is a bomber group of his, or it is not his raid by night (ByNight).
		 */
		std::string Flares(const std::vector<int>& Units, const std::vector<Tag>& Tags, bool bWait) const;
		std::string Corkscrew(const std::vector<int>& Units, const std::vector<Tag>& Tags) const;
		/** Why a group's crews cannot corkscrew now, in a line for the player; empty: they can. */
		static std::string CorkscrewNotNow(const AirShow::Group& G);
		std::string HandOver() const;
		/** The question HAND IT TO THE STAFF asks, with the staff's chance now. */
		std::string StaffQuestion() const;
		static std::string BreakOffAllQuestion() { return "Break off with every squadron? They all turn for home, bombers let their bombs go where they are, and the battle ends here."; }

		int MySideIndex() const { return MyIndex; }
		/**
		 * (Release 2, the scramble offer; Brian, 24 November 2026 22:21Z: "i want every air battle playable".) The desk
		 * read for the defender. The view's chance (sky.chance, AirSim.staffChance) is the raider's whoever he is, and the
		 * aim slip and the staff's question were written for his own raid. Set, and his side the defence: the top bar's
		 * "now about" and the staff's question give his own chance, the aim slip speaks of the raid as the enemy's, and
		 * HAND IT TO THE STAFF asks of the fight. The scene sets it where the Battle rules card's "Scramble your fighters"
		 * is on (AAirBattle::DefendOn); unset, every word is as it was.
		 */
		void SetDefendRead(bool bOn) { bDefendRead = bOn; }
		/** (Release 2) The raid's countdown under the clock's tag (RaidClock; the Battle rules card's "Countdown to the
		 * target", row flyRaidClock), set as the battle opens. Off, Words::RunLine stays empty and nothing else is read. */
		void SetRaidClock(bool bOn) { bRaidClock = bOn; }
		/**
		 * (Release 2, 26 December 2026, the air playtest's find 47) The tug-of-war bar shows the rules' forecast until
		 * something has counted beside the aircraft lost (KnotToCome). A raid loses aircraft on its way in whatever its
		 * bombs go on to do, so the bar leaned to one flag under "Your chance now" for the other: for 20 real seconds or
		 * more in 92 of 751 raids, and five times out of six it was the bar that was wrong. The scene sets it with the
		 * plainer screen (flyClearHud), where the two stand together; unset, the bar is as it was.
		 */
		void SetChanceBar(bool bOn) { bChanceBar = bOn; }
		/**
		 * (Release 2, 26 December 2026, the air playtest's find 28) The real seconds a battle second lasts at x1
		 * (Clock::SecondS), set as the battle opens: the clock at the top right and the countdown are told in them and run
		 * second by second. They told battle seconds, one a view: with the slower pace on each lasts four real ones, so
		 * "BOMBS AWAY IN 0:22" stood before a minute and a half, and the clock's seconds were four long. At x2 and x4
		 * both run as much faster as the battle does. Never set (1): battle seconds, as they were.
		 */
		void SetSecond(double RealS) { SecondS = RealS > 0.0 ? RealS : 1.0; }
		const RaidClock& Countdown() const { return MyIndex == 0 ? Raid : Against; }
		bool DefendRead() const { return bDefendRead && MyIndex == 1; }
		/**
		 * (The pilots, 11 December 2026; Brian: "After a certain amount of fighters head home, there should be a
		 * notification that they're retreating back to refuel".) The turn for home in plain words: a group the battle
		 * calls spent "is out of ammunition and heading home" (air:spent), one short of fuel "is short of fuel and
		 * turning for home" (air:bingo), and part of a group gone home with its guns empty (the show's air:homeward,
		 * Show::SetGoHome) "Part of II./JG 1 is out of ammunition and heading home to rearm and refuel", each group by
		 * the name the battle calls it (sim.called; his own by its own). The scene sets it from FLandLive's rule
		 * "flyHomeWords"; unset, every word is as it was and air:homeward is not said.
		 */
		void SetHomeWords(bool bOn) { bHomeWords = bOn; }
		bool HomeWords() const { return bHomeWords; }
		const std::map<int, AirFeed::Label>& Labels() const { return LabelsNow; }
		const AirFeed::Top& Head() const { return HeadNow; }
		/** (The row "flyStraightIn") When the formations meet, as soon as a view in hand says so, a battle second before it is
		 * shown; below 0 while none does. */
		double MeetsAt() const { return HeadNow.Contact >= 0.0 || Ahead.empty() ? HeadNow.Contact : Ahead.back().Head.Contact; }
		/** The ships under attack that are hit, and those of them lost, in the latest view the battle shown has reached
		 * (none where the raid is not on ships). */
		int ShipsHit() const { return HitNow; }
		int ShipsSunk() const { return SunkNow; }
		/** Those of the lost whose end is to burn out (the rules' "burn": "is ablaze from end to end and cannot be saved").
		 * The picture leaves such a ship afloat and upright under her fires to the battle's end, so the words count her as
		 * ablaze and not as sunk (the film critic's A7 on the Mac's pictures of 25 December 2026: "Ships hit: 1, sunk: 1" over
		 * a carrier that floats). Never more than ShipsSunk. */
		int ShipsAblaze() const { return AblazeNow; }
		/** One ship, as the counts above have her: 0 not hit, 1 hit, 2 lost. */
		int ShipSeen(int Id) const { const auto Her = ShipsNow.find(Id); return Her == ShipsNow.end() ? 0 : Her->second; }
		/**
		 * (Release 1.5; the playtester's finding 2 on FLY IT YOURSELF, 23 November) The battle's end as its after card
		 * books it. The view's stamp (over.winner) is the battle's own judgement, but the card is the campaign's: a raid
		 * handed to the staff is settled by the staff's dice, and an unopposed fight for the sky is booked a victory the
		 * stamp may not give. So once the card is read, the side its verdict names (his own on a victory, the other on a
		 * defeat) is the winner the bar settles on and the music plays for. A card with no verdict (OVER, NOT BOOKED)
		 * leaves the stamp standing.
		 */
		void SettleFrom(const AirFeed::After& After);
		/** The same, by side ("att" or "def"): the other side's desk of a test reads the one card as its mirror. */
		void Settle(const std::string& Winner) { Settled = Winner == "att" || Winner == "def" ? Winner : std::string(); }
		/** The winner the end shows: the after card's once it is settled, else the view's stamp ("att", "def" or ""). */
		const std::string& Winner() const { return Settled.empty() ? HeadNow.Winner : Settled; }
		const AirFeed::Sky& Board() const { return Sky; }
		/** (Release 2) The raid is on an army's column (place.kind "ground", its pieces given in place.marks): the words
		 * speak of the column, not "the target", and STRAFE THE COLUMN is offered his fighter groups. */
		bool OnTroops() const { return Sky.PlaceKind == "ground" && Sky.Marks.Has(); }
		/** (Release 2) STRAFE THE COLUMN is his to give: a raid on troops, and the column the enemy's (the reviewer, 25
		 * November: a player defending his own column had been offered it). */
		bool CanStrafe() const { return OnTroops() && ColumnTheirs(); }
		/** (Release 2, the row flyNight) It is his own raid, by night: the night's orders are his to give. */
		bool ByNight() const { return Sky.Dark.bGiven && Me == "att"; }
		/**
		 * (The same) The foremost bombers are within LightsM of the target, or the first flares are down; from then on true.
		 * The rules drop the first flares as the leaders come within 12 km (data/battle/air-night.json, flares.lead:
		 * air_night_test holds the two together); a kilometre before that is some 23 real seconds at x1, in which he sees the
		 * searchlights sweep and finds his orders before he has to choose.
		 * By day the same as they come within reach of the target's guns (Sky::FlakR, 12 km), GunsM before it, where no fighter
		 * has met them yet: a raid nobody rises against was black from the film to the bombs, and the bombers the guns shot
		 * down on the way in fell behind it (the air tester, 26 December 2026: 52 of 69 in 13 such raids).
		 */
		static constexpr double LightsM = 13000.0;
		static constexpr double GunsM = 500.0;
		bool AtTheLights() const { return bLightsNear; }

	private:
		AirFeed::Sky Sky;
		AirFeed::Top HeadNow;
		std::string Me = "att";
		int MyIndex = 0;
		std::string Settled;                   // the after card's winner, once read (SettleFrom)
		bool bDefendRead = false;              // (release 2, the scramble offer) read for the defender (SetDefendRead)
		bool bRaidClock = false;               // (release 2) the raid's countdown (SetRaidClock)
		RaidClock Raid;
		RaidClock Against;                     // (the raiders' count, for the side they come for)
		double SecondS = 1.0;                  // (release 2) the real seconds a battle second lasts at x1 (SetSecond)
		double ShownNow = 0.0;                 // the battle second shown (Reach)
		bool bChanceBar = false;               // (the bar shows the forecast until something counts, SetChanceBar)
		bool bHomeWords = false;               // (the pilots: the turn for home in plain words, SetHomeWords)
		bool bStarted = false;
		bool bLightsNear = false;              // (release 2: AtTheLights, by night the lights, by day the guns)
		double KnotShown = 0.5;                // the bar's knot as drawn, eased toward KnotOf
		std::map<int, std::string> Called;     // sim.called: kept, as the view sends only what changed
		std::map<int, AirFeed::Label> LabelsNow;
		std::vector<Dispatch> Said;
		AirHudWords::Feed Heard;               // (release 2, the plainer screen) the same news gathered
		AirHudWords::Swing Turned;             // (and who is ahead, told as it turns)
		int HitNow = 0, SunkNow = 0, AblazeNow = 0; // (ShipsHit, ShipsSunk, ShipsAblaze)
		std::map<int, int> ShipsNow;           // (ShipSeen)
		// (SetLanded) the view as the battle gave it, HeadNow being as far as the picture has come; its ships; those hurt and
		// those down before the fight; what the bombs count for so far, and the staff's chance before they counted for more
		bool bLanded = false, bHeld = false, bComing = false;
		AirFeed::Top HeadRead;
		std::vector<AirFeed::ShipRow> ShipsRead;
		std::set<int> HitBefore, SunkBefore;
		double WorthShown = 0.0, ChanceBefore = 0.0;
		int SunkTold = 0;
		std::map<int, bool> EngagedOnce;       // air:engage shown once for each escort group (UI director, 21:19Z)
		std::vector<AirFeed::Frame> Ahead;     // views taken, not yet reached
		// (release 2, a raid on troops) the column as the show has drawn it struck (Struck): its vehicles and guns
		// wrecked, burning and damaged, the men lost from its blocks, and the organisation cut so far (view.marks.cut)
		int MarksWrecked = 0, MarksBurning = 0, MarksDamaged = 0, MarksMenLost = 0;
		double MarksCutNow = 0.0;
		/** The column is the enemy's (its nation theirs; one of neither side's, or none said, the defender's). */
		bool ColumnTheirs() const;
		/** The column as the words name it: "the British I Corps" (its corps, place.marks.corps), else "the British column". */
		std::string ColumnName() const;
		/** A raid on troops' title, for the screen and the after card: "The raid on the British I Corps near Hampshire". */
		std::string TroopsTitle() const;
		std::string Elapsed(double Seconds) const;
		void Read(const AirFeed::Frame& View);
	};

	/** What the close camera looks at: a fighter on a pass, a bomber under attack, a fall. */
	struct Subject
	{
		int Plane = -1;     // the plane's key to ride with
		int Other = -1;     // the plane it fights (kept in frame), or -1
		double Since = 0.0; // air seconds on this subject
	};
	/** Picks the next subject (every 8 to 12 air seconds, or when the one followed falls): firing fighters first, near Near. */
	Subject Choose(const std::vector<AirShow::PlaneOut>& Planes, const std::vector<int>& Firing, const AirShow::Vec& Near, int Avoid);
	/**
	 * Picks a fighter to ride that is about the fight's business, so what it fights is in the picture with it (Brian,
	 * 20 November 2026, on the Bremen film: "where are the german fighters?"; both rides had followed a Mustang and
	 * the German fighters showed as specks): a fighter within 2.5 km of its quarry, the nearer and the more nearly
	 * pointed at it the better, one firing before one closing, any after a bomber before any after a fighter, and one
	 * coming at a bomber head-on most of all (the German fighters' head-on pass at the B-17 boxes), so the bombers fill
	 * the picture beyond it.
	 * Planes: the side's aircraft to choose among; All: every aircraft up (the quarry is looked for there). With none
	 * such, Choose's pick.
	 */
	Subject ChooseRide(const std::vector<AirShow::PlaneOut>& Planes, const std::vector<AirShow::PlaneOut>& All, const AirShow::Vec& Near, int Avoid);
	/** How nearly a fighter flies straight at the bomber it is after, 0 to 1 (0 when its quarry is a fighter or not up). */
	double HeadOn(const AirShow::PlaneOut& Fighter, const std::vector<AirShow::PlaneOut>& All);

	/**
	 * The chase view (Brian, 21 November 2026 05:52Z: "click on the squadron and then it goes to a view of one of the
	 * planes from behind so you can watch it. you can then move from one plane to the next if you want to see other
	 * planes"). A squadron's line: the aircraft of the group the close view can ride (shown, flying, not falling, not
	 * on the ground), in the order they were put up, which is its leader first and then down the formation.
	 */
	std::vector<int> RideLine(const std::vector<AirShow::PlaneOut>& Planes, int Group);
	/**
	 * The aircraft of a squadron to ride: Step 1 the next along its line after Current, -1 the one before, each going
	 * round from the end to the start; 0 Current while it can still be ridden, else the first. Current need not be in
	 * the line (one gone down: 1 is the next after where it flew). -1 when the squadron has none left to ride.
	 */
	int RideStep(const std::vector<AirShow::PlaneOut>& Planes, int Group, int Current, int Step);
	/**
	 * The squadrons the chase view steps through: each with an aircraft to ride, his own first and then the enemy's;
	 * and the one Step (1 or -1) along them from Current, going round the end (Current not among them: the first, or
	 * the last for -1). -1 when there is none.
	 */
	std::vector<int> RideSquadrons(const std::vector<Tag>& Tags, const std::vector<AirShow::PlaneOut>& Planes);
	int RideSquadronStep(const std::vector<Tag>& Tags, const std::vector<AirShow::PlaneOut>& Planes, int Current, int Step);
	/**
	 * The chase view's count: "Aircraft 3 of 12", Current's place along its squadron's line; "" when not on it. Strength
	 * the squadron's own count (Tag): where fewer of it are drawn, "One of 22 aircraft", never the drawn ones for all it
	 * has (the MacBook Air's pictures of 25 December: "Aircraft 1 of 9" beside the same squadron's "22 aircraft").
	 */
	std::string RideCount(const std::vector<AirShow::PlaneOut>& Planes, int Group, int Current, int Strength = 0);

	/**
	 * Where the strategy camera looks (the Mac's release 2 check: the middle of groups kilometres apart was empty sky,
	 * in all three approach pictures and in Oahu 02 and 04 and Midway 04 and 07): the middle of the thickest crowd of
	 * these groups' aircraft that fly and are drawn, the one with the most of them within Reach metres and those
	 * about it. Held on Anchor (an aircraft's key; -1 none yet) while its crowd keeps at least three quarters of the
	 * best one's, so the eye does not hop between two crowds near the same size. False when none of them flies.
	 */
	bool CrowdOf(const std::vector<AirShow::PlaneOut>& Planes, const std::vector<int>& Groups, double Reach, int& Anchor, AirShow::Vec& Middle);

	/**
	 * The strategy camera's look and framing, flying smooth (AirShow::Show::SetSmooth; Brian, 25 November 13:27Z: "the
	 * bomber is shaking in the video too like the fighter"). Measured (Tools/air_show/air_smooth_probe --shake, the
	 * Hampshire raid's minute about its first contact): the look took the plain middle of the aircraft within 350 m of
	 * the crowd's middle, that middle the plain middle of those within 1200 m of CrowdOf's anchor, and any step of it
	 * under 150 m was the eye's step in that frame; so each time an aircraft crossed one of the rings the whole picture
	 * jumped: by 20 pixels and more beyond its glide 14 to 18 times a real minute at x1 and 52 to 64 at x4 (in the
	 * raid's busiest forty seconds 100 to 120 and 320 to 410), the He 111s shaking 5 to 6 pixels rms on the 1440
	 * picture at x1 and 12 at x4 (14 to 37 in the busy seconds); and the framing took the crowd's middle span, so a
	 * crowd of He 111s and Spitfires flipped the eye between 926 and 459 m. Here:
	 * - every ring is soft, an aircraft's weight in it falling from 1 to 0 over Soft metres either side of it, and an
	 *   aircraft that falls, lands, is hidden or leaves the groups looked at fades out of it over FadeS real seconds
	 *   (one coming in fades in);
	 * - the crowd's middle is held on the crowd it is on while any of it is still about it, each aircraft's weight in
	 *   its ring eased in and out over RingS real seconds: a change of CrowdOf's anchor within the crowd moves it no more
	 *   than the aircraft move, and it goes to another crowd only when the anchor does;
	 * - the look is on a knot of the crowd: the middle of its aircraft about a point, each by how near it is (Near: a
	 *   half at the knot's width, as far as they fly in KnotS real seconds, within Tight and Reach), that point carried
	 *   by their travel and drawn on to that middle over CentreEase real seconds, so that it stays on the knot it is on,
	 *   a few aircraft or one, and goes over to a bigger one near it without a step;
	 * - the look goes with that knot, its aircraft's travel and its middle's own drift up to DriftLeast metres a real
	 *   second and DriftShare of their speed, that speed eased over CarryEase real seconds; the rest of a step (a move to
	 *   another crowd, or the knot's aircraft all gone) is eased, critically damped over about LookEase real seconds, so
	 *   that neither the look nor its speed steps;
	 * - the framing is by the crowd's mean span by weight (TypeAwayOf), eased the same way over AwayEase.
	 * Off (release 1.5's flying), the scene keeps its own camera as it was.
	 */
	class Overview
	{
	public:
		static constexpr double Reach = 1200.0, Tight = 350.0, Soft = 100.0, FadeS = 1.0, RingS = 1.0, LookEase = 1.0, AwayEase = 1.0, CentreEase = 1.5;
		static constexpr double DriftLeast = 50.0, DriftShare = 0.5, KnotS = 2.5, PaceEase = 1.0, CarryEase = 0.13, ZoomEaseS = 0.3, ZoomMost = 1.1;
		struct Aim
		{
			bool bFound = false;     // the groups have aircraft up to look at
			AirShow::Vec Focus;      // where the look would be
			double Span = 0.0;       // the crowd's mean span, metres (0: none)
			double TypeAway = 800.0; // the eye's distance at the player's own 800 m, eased
		};
		/** This frame's aim on the aircraft of the groups Picked, Real seconds after the last; Anchor as CrowdOf's. bCut:
		 * a cut, and the look and the framing start afresh. Framed: the distance to stand at in place of TypeAwayOf's
		 * (the row flyHoldFight, AirHold), eased the same; under 0, TypeAwayOf's. */
		Aim Step(const std::vector<AirShow::PlaneOut>& Planes, const std::vector<int>& Picked, double Real, int& Anchor, bool bCut, double Framed = -1.0);
		/** Where the look is drawn this frame, from where it was (Was): going with the knot Wanted (Step's Focus) is the
		 * middle of, and eased on to it. A look set otherwise since its last (a picture's, a cut's) starts from where it
		 * is. */
		AirShow::Vec Look(const AirShow::Vec& Was, const AirShow::Vec& Wanted, double Real);
		/**
		 * The eye's distance at the player's own 800 m for a crowd of this span (metres): its aircraft about 45 pixels
		 * across at 1920, 70 from 25 m, through the 55 degree lens, as the scene framed them; the 45 eased into the 70
		 * between 24 and 26 m. Within 250 and 1500 m.
		 */
		static double TypeAwayOf(double Span);
		/** An aircraft's weight about the look's knot, Far metres from its point in a knot Radius metres wide: nearly 1
		 * within half of it, a half at it, falling off as the fourth power beyond, never quite 0. */
		static double Near(double Far, double Radius);
		/** The player's zoom (Shown, the scene's distance at his own 800 m, and Vel the speed of its logarithm a second)
		 * eased on to where his wheel or trackpad has asked for it (Want) over Real seconds, critically damped over
		 * ZoomEaseS in the distance's logarithm and never faster than ZoomMost of it a second (under 2% of the distance a
		 * sixtieth of a second): a scroll never steps the picture in one frame, and a notch is about 95% there in under
		 * three quarters of a second (the raid camera's row, AAirBattle::Zoom). True once there: Shown is then Want and
		 * Vel 0. */
		static bool ZoomEase(double& Shown, double& Vel, double Want, double Real);

	private:
		std::map<int, double> Fade;      // each aircraft's share of its weight, 0 to 1
		std::map<int, double> InMid, InClose; // and its weight in the crowd's ring and about the look's knot, eased (RingS)
		std::map<int, double> Weight;    // and its whole weight in the knot, last frame
		std::map<int, AirShow::Vec> Prev; // and where it was last frame
		AirShow::Vec Carry, CarryVel, Centre, LastFocus, LastMid, Off, OffVel, Given;
		bool bStarted = false, bGiven = false, bMid = false, bFocus = false;
		int LastAnchor = -1; // the anchor last frame
		double Away = -1.0, AwayVel = 0.0, Pace = 0.0, Radius = Tight;
	};

	/**
	 * The tug-of-war bar's knot (the air thread's rule, passed by the UI director 21 November 14:47Z): the running form
	 * of the result the battle is judged by. x is the view's sky.score.ratio, (aircraft the defender lost + what the
	 * bombs were worth + 10) / (aircraft the raider lost + 10), and the knot is x / (1 + x) from the raider's flag; a
	 * defending player reads 1 / x, so his knot is the mirror. 0.5 before the first loss. Once the battle is over it
	 * lies at least KnotSettle past the middle on the booked winner's side. Kept within 0.02 and 0.98, as the card's.
	 */
	constexpr double KnotSettle = 0.05;
	constexpr double KnotLag = 1.5;
	double KnotOf(const AirFeed::Top& Head, int MyIndex);
	/** The same, with the winner the end shows given (Desk::Winner: the after card's where it is settled). */
	double KnotOf(const AirFeed::Top& Head, int MyIndex, const std::string& Winner);
	/**
	 * The same with his chance (sky.chance, the raider's) as the knot for as long as the bombs have brought nothing:
	 * no worth counted, no line cut, no factory wrecked. From there on, and once the battle is over, KnotOf. A fight
	 * for the sky without bombers never counts any, so there it is the chance to the end. A view without one: KnotOf.
	 */
	double KnotToCome(const AirFeed::Top& Head, int MyIndex, const std::string& Winner);
	/** The knot as drawn follows KnotOf with about KnotLag real seconds of lag, never a step (a long frame counts as 0.1 s). */
	double KnotEase(double Shown, double Want, double Real);

	/**
	 * The flyover before an air battle (Brian, 19 November 2026, approved: before an air battle starts, a short cinematic
	 * flyover of both formations, like generals surveying the field). Up to three shots on the real clock, with cuts
	 * between them, while the battle runs at x1 under them:
	 *  1. the raid: its biggest bomber formation, from above and just behind its lead three, looking down on them so the
	 *     sea or the cloud deck is behind them, pushing in as the shot runs;
	 *  2. what it comes for: from beyond the target, the far side from the raid, pushing in over it while the look lifts
	 *     from the target toward where the raid comes from (over a harbour the target held in the picture's lower third);
	 *  3. the guard, when the defender has fighters up: the same as the raid's, on its lead three. (Where none of them
	 *     is seen: a squadron of them climbing, or the first one off its field: BeginClimb, the row flyClimbShot.)
	 * Then the scene glides into its strategy view over Glide seconds. A click or a key ends it at once. Eyes and looks
	 * are in the show's metres (X east, Y north, Z up from the sea); the scene keeps the eye over the ground.
	 */
	class Flyover
	{
	public:
		struct Shot
		{
			AirShow::Vec Eye, Look;
			int Index = -1; // 0 the raid, 1 what it comes for, 2 the guard; -1 when the shots are over
			double Wide = 50.0; // this shot's own lens, degrees across (Lens below, but for the grand opening's second)
		};
		static constexpr double RaidLong = 5.0, TargetLong = 4.5, GuardLong = 3.5, Glide = 2.5;
		/** The lens of the shots, degrees across. */
		static constexpr double Lens = 50.0;
		/**
		 * The raid's and the guard's shots (the art director on build 1750, 19 November 2026: the planes were 10 to 15
		 * pixel specks in a white void): each of the guard's lead three about LeadShare of the picture's width (150
		 * pixels of the 2881 pixel picture, her 120 to 180), each of the raid's trailing three about TrailShare (her note
		 * on build 1760: the nearest about 120 pixels, the rest of the raid receding ahead of them), seen from this many
		 * degrees above: the guard's from 13, the raid's from 21 (her note on build 1756: tilted 8 to 10 degrees further
		 * down, so the cloud field fills the lower half).
		 */
		static constexpr double LeadShare = 150.0 / 2881.0, TrailShare = 125.0 / 2881.0, LookDown = 13.0, RaidLookDown = 21.0;
		/** How far the raid's shot looks on from its trailing three toward the raid's middle (0 at them, 1 at it). */
		static constexpr double RaidLookOn = 0.5;
		/**
		 * And how far under the picture's middle, and how far to its side, any of the trailing three may stand in that
		 * shot (degrees): the look is drawn back toward them before one of them would leave the picture. The flyover's
		 * lower bar lies 12.7 degrees under the middle and the picture's sides 25 either way (the pre-check on round 13:
		 * with the trailing element on a flank of the raid the look turned 30 to 49 degrees off the raid's heading and
		 * the three stood outside the picture; over Midway one of them slid under the bar from 3.2 s).
		 */
		static constexpr double RaidLow = 11.0, RaidAside = 20.0;
		/**
		 * And how much of the raid that shot holds (22 December 2026): of a raid of 48 or 60 drawn one to one, stacked
		 * squadron over squadron, half stood over the picture's top. Where less than RaidKept of it would be in the
		 * picture at some moment of the shot after its first second (RaidHigh degrees up and down to the flyover's bars,
		 * half the lens to each side), the eye stands farther back until RaidHolds of it is: the art director's three
		 * quarters, and a little for what drifts in the shot. Never farther than RaidBack times where its trailing three
		 * are TrailShare wide, some 52 pixels of the 2881 then: half of what the set pieces' nearest are in theirs. A raid
		 * already held is framed as before, the set pieces' among them.
		 */
		static constexpr double RaidKept = 0.72, RaidHolds = 0.8, RaidHigh = 12.7, RaidBack = 2.4;
		/** Over a harbour, how far under the picture's middle the target is held while the look lifts (degrees). */
		static constexpr double HarbourLow = 9.5;
		/**
		 * Picks the raid's formation and the guard from the battle's first groups. False if there is no raid to show.
		 * bHarbour: the target is a harbour (its ships under the land's edge), held in the target shot's lower third.
		 */
		bool Begin(const std::map<int, AirShow::Group>& Groups, double InTargetX, double InTargetY, bool bHarbour = false);
		/**
		 * (26 December 2026, the air testers' fifth round) The opening where the raid is not in sight yet. An enemy raid the
		 * player meets (the row flyDefend) is seen by his side only once it is near: in 7 of 9 recorded ones the first view holds
		 * his own squadrons on their fields and no raider, so Begin found no raid, and the battle went from his order to
		 * scramble straight to the first shots: no film, no squadron taking off, and nothing that asked for his first orders
		 * (Battle/AirFirstOrders). After a Begin that gave false: what he defends, from beyond it, the look lifting toward his
		 * own fighters; then those that are up (the guard's shot), or, with none up, BeginClimb's: the first squadron off its
		 * field. False where the raider is in sight, or he has no fighters there.
		 */
		static constexpr double UnseenOff = 20000.0, UnseenHigh = 3000.0; // where the look lifts to, as if the raid stood there
		bool BeginHome(const std::map<int, AirShow::Group>& Groups);
		/** The film is BeginHome's: it has no raid's shot, and tells of none. */
		bool RaidUnseen() const { return bUnseen; }
		/** The shot T real seconds after Begin, on the groups and their planes as they are now. */
		Shot At(double T, const std::map<int, AirShow::Group>& Groups, const std::vector<AirShow::PlaneOut>& Planes) const;
		/** When the shots end (the glide to the strategy view follows). */
		double Length() const { return RaidEnds() + TargetLong + (Guard >= 0 ? GuardLong : 0.0) + (bClimb ? ClimbLong : 0.0); }
		int RaidGroup() const { return Raid; }
		int GuardGroup() const { return Guard; }
		/**
		 * (25 December 2026, Brian: "i want the air battles to be grand and epic feeling", "why is the bomber movie showing only
		 * a few bombers?"; the row flyGrandOpen, AIR-SCENE.md item 183) The raid's own part of the opening in two shots of
		 * Battle/AirGrand in place of the one behind its trailing three: from beside one bomber out to all of them, then
		 * from under them as they come over. The target's shot and the third follow as they were, that much later. After
		 * Begin, once the planes stand; Sun: the way toward it; CloudTop: the top of the day's clouds, metres. False (the
		 * opening as it was) where the raid has fewer than three level bombers up.
		 */
		bool BeginGrand(const std::vector<AirShow::PlaneOut>& Planes, const AirShow::Vec& Sun, double CloudTop);
		bool IsGrand() const { return bGrand; }
		int GrandStar() const { return Grand.StarKey(); }
		/** When the raid's part ends and the target's begins, T as At's (at once where it has none: BeginHome). */
		double RaidEnds() const { return bUnseen ? 0.0 : bGrand ? AirGrand::Opening::Long() : RaidLong; }
		/** The raid's shot stands farther back than its trailing three ask, to hold a big raid (RaidHolds). */
		bool StoodBack() const { const auto It = Stands.find(Raid); return It != Stands.end() && It->second.first > 1.0; }
		/**
		 * (11 December 2026, Brian's item 15: "it shows a clip of the bombers, and then the ground, which is supposed to
		 * show the fighters ascending to go intercept the bombers. However, no fighters are ever shown"; the Battle rules
		 * card's "The defence climbs in the opening", row flyClimbShot; the camera helper) The third shot where no guard
		 * is up to show: in a campaign raid the raider's view hides the defence until it is seen (the rules' view, sim.ts
		 * sees), so Begin finds no guard and the opening was the raid and the target alone. Where the board says the
		 * defender has fighters in the air as the battle opens (place.starts without wait: up at their band, and with
		 * radar climbing at once to meet the raid, sim.ts think), none of them yet seen, this shot shows one of its
		 * squadrons climbing toward the raid from the start nearest the target: ClimbCount aircraft of the defender's
		 * main fighter (place.models) in its nation's formation (FormationOf), ClimbRate metres a second up a path flown
		 * at ClimbSpeed, seen from its right rear quarter (ClimbQuarter) and a little above (ClimbLookDown), their wings and backs
		 * against the cloud or the ground under them; where its band lies just
		 * under the cloud or in it, from just under the cloud's base, so the lead flies up into it. False (no shot,
		 * the opening as it was) where the guard is up, the defender has no fighters, or the board does not say. Where
		 * they are all on the ground, waiting for the raid to come near (Bremen's and Pearl Harbor's): the scramble,
		 * below. A staging: the aircraft are not
		 * the rules' (the raider's view does not hold them), drawn only in this shot (Climbers), never counted.
		 */
		static constexpr double ClimbLong = 3.5;
		static constexpr double ClimbRate = 15.0, ClimbSpeed = 80.0, ClimbLookDown = 10.0, ClimbShare = 0.70, ClimbBelowCloud = 45.0;
		/** The climb's shot seen from this many degrees off the squadron's tail (its right rear quarter): from dead astern
		 * a climbing four is a row of wings edge on, its climb unseen, and from under it, looking up as steeply as it climbs,
		 * the same (the test's drawings of 11 December). */
		static constexpr double ClimbQuarter = 35.0;
		/** Under a cloud (its base over the squadron) the eye may not stand in it: from ClimbLookUnder degrees under the
		 * squadron instead, steeper than its climb so that the wings still show (their undersides), never within ClimbUnderBase
		 * metres of the base, and ClimbUnderBack times farther off (seen from under, its fours lie up the picture too). */
		static constexpr double ClimbLookUnder = 25.0, ClimbUnderBase = 30.0, ClimbUnderBack = 1.3;
		bool BeginClimb(const AirFeed::Sky& Board, const std::map<int, AirShow::Group>& Groups, const std::function<double(double, double)>& Ground = {});
		bool Climbing() const { return bClimb; }
		/** The climbing squadron T real seconds after Begin (the battle runs at x1 under the shots: the aircraft fly at
		 * their own speed), keys from ClimbKey; empty outside the climb's shot. */
		std::vector<AirShow::PlaneOut> Climbers(double T, double Past = 0.0) const;
		static constexpr int ClimbKey = 900000;
		/**
		 * (23 December 2026, Brian: "why does the scramble fighters clip new show the fighters"; the same row.) The
		 * same shot where the defence is still on its fields as the battle opens. A defender with no radar warning waits
		 * on the ground until the raid is within 50 km of its target (sim.ts scramble; place.starts with wait): most
		 * raids, and the set pieces of Bremen and Pearl Harbor, 18 of the 23 recordings. BeginClimb found nobody in the
		 * air to show, so their opening was still the raid and the target alone. There the shot is the first squadron
		 * off its field: its sections (FormationOf's vics or fours, as many as the defence's fighters fill where the
		 * view holds them) in a stream, ScrambleGap seconds apart, the last ScrambleLast seconds off the grass and the
		 * lead a hundred metres up, each flying the same climb-out (ScramblePath: from ScrambleOff m/s level, gaining
		 * ScrambleGain a second to the climb's ClimbSpeed, its climb growing from ScrambleRise by ScrambleRiseGain a
		 * second to ClimbRate), toward the target it defends (the way the flight core takes it off, Show::PilotGround).
		 * Seen from the right rear quarter of its last section (ScrambleQuarter off its tail, ScrambleLookDown above),
		 * each of that section ScrambleShare of the picture's width at the push-in's middle and the sections ahead
		 * rising away across the picture into the sky, the look turned so that the whole squadron lies as far from one
		 * edge of the picture as from the other and as far from the upper bar as from the lower; the eye rides with the
		 * last section. Already off the ground as the shot begins, never rolling on it: the fighters' files have no
		 * undercarriage (a tail wheel alone), and one standing on its field lies on its belly. A staging like the
		 * climb's: drawn only in its shot (Climbers), never counted; the rules' own aircraft stand on the field behind
		 * the eye and are scrambled when the raid comes near, as before. Not where the view holds a fighter of the
		 * defence in the air (the guard's shot, or none), nor where the defence has no fighters.
		 * Ground: the flight core's ground (Show::Ground; none: the sea), kept for the shot: no aircraft of it within
		 * ScrambleClear metres of the ground it flies over, and the eye ScrambleEyeClear over its own.
		 */
		bool Scrambling() const { return bClimb && bScramble; }
		/**
		 * (23 December 2026, the Mac's own pictures of that shot: near black, the ground smeared, no airfield) The
		 * scramble's field, for the scene to build there (Battle/AirField) and to let the sun through to: where the
		 * squadron stood, the way it took off and its fighter, and where the shot's eye is halfway through and what it
		 * looks at. False where the third shot is no scramble. HomeSeen: that shot is on, T real seconds after Begin.
		 */
		struct Field
		{
			AirShow::Vec At, Eye, Look;
			double Heading = 0.0, Span = 11.0;
			std::string Model, Nation;
		};
		bool Home(Field& Out) const;
		/**
		 * A runway laid on the ground the battle is fought over (a stage's: Oahu's Wheeler Field), its middle and heading as
		 * the board's (radians, clockwise from its north), Long metres. A squadron that stands within OnStrip metres of one's
		 * middle takes off along it, by the end nearer the way it means to go, and not straight at the target: Wheeler's lies
		 * 70 degrees by the compass, the harbour at 146. Given before BeginClimb; none, as it was.
		 */
		struct Strip
		{
			double X = 0.0, Y = 0.0, Heading = 0.0, Long = 0.0;
		};
		void SetStrips(const std::vector<Strip>& Given) { Strips = Given; }
		static constexpr double OnStrip = 400.0;
		bool HomeSeen(double T) const { return Scrambling() && Guard < 0 && T >= RaidEnds() + TargetLong && T < RaidEnds() + TargetLong + ClimbLong; }
		/**
		 * The shots' clock, Real seconds on from T. It waits for the take-off's field (AIR-SCENE.md item 143): with one still
		 * being made (bMaking), the target's shot stays on its last picture, its eye come to rest, FieldWait seconds at most.
		 * Waited: how long it has, the scene's to keep, 0 as the flyover begins.
		 */
		static constexpr double FieldWait = 3.0;
		double Clock(double T, double Real, bool bMaking, double& Waited) const;
		static constexpr double ScrambleGapVics = 2.5, ScrambleGapFours = 3.0, ScrambleLast = 3.0, ScrambleRoll = 250.0;
		static constexpr double ScrambleOff = 50.0, ScrambleGain = 3.0, ScrambleRise = 2.5, ScrambleRiseGain = 1.5;
		static constexpr double ScrambleQuarter = 35.0, ScrambleLookDown = 10.0, ScrambleShare = 175.0 / 2881.0;
		static constexpr double ScrambleClear = 8.0, ScrambleEyeClear = 62.0;
		/** A start of the raid's own (BeginClimb: never taken for the defence's): one no more than OwnStartAhead metres
		 * ahead of one of the raider's groups on that group's line in to the target, and within OwnStartAside to
		 * either side of it. The rules start a raid's groups 750 to 1,900 m to the side of their corps' start, level
		 * with it, 69 km from the target; a defender's field 15 to 40 km from the target (book.ts fields). */
		static constexpr double OwnStartAhead = 3000.0, OwnStartAside = 6000.0;
		/** The climb-out Tau seconds after a section left the grass: how far along the ground from where it left it,
		 * how high over the field, and its speed over the ground and up. */
		static void ScramblePath(double Tau, double& Along, double& High, double& Over, double& Rise);
		/** Whether the nation's squadron of that month flies in fours (FormationOf; else in vics of three). */
		static bool InFours(const std::string& Nation, int Year, int Month);
		/** The climb's formation by nation and date, for the shot and its test: the aircraft's slots, metres right, ahead
		 * and up of the leader's, in its sections (vics of three or fours). */
		static std::vector<AirShow::Vec> FormationOf(const std::string& Nation, int Year, int Month, double Span);

	private:
		int Raid = -1, Guard = -1;
		/** The raid is not in sight yet (BeginHome). */
		bool bUnseen = false;
		/** The grand opening (BeginGrand): it remembers where the raid was last seen, as the other shots do (Last). */
		bool bGrand = false;
		mutable AirGrand::Opening Grand;
		/** The climb (BeginClimb): its squadron's model, nation and span, where its leader starts and the way it climbs. */
		bool bClimb = false;
		/** The scramble (BeginClimb where the defence waits on its field): ClimbFrom the field, ClimbHeading the way it
		 * takes off, ClimbSlots its sections of ScramblePer, and the flight core's ground. */
		bool bScramble = false;
		int ScramblePer = 3;
		std::function<double(double, double)> ClimbGround;
		std::vector<Strip> Strips;
		/** The leader of a section of the scramble (0 its lead) Into seconds into the shot, and his speed over the
		 * ground and up. */
		AirShow::Vec ScrambleLeader(int Section, double Into, double* Over = nullptr, double* Rise = nullptr) const;
		/** Where each aircraft of the scramble is Into seconds into the shot, by its slot (Climbers draws them there,
		 * and the shot is aimed by them). */
		std::vector<AirShow::Vec> ScramblePlaces(double Into) const;
		std::string ClimbModel, ClimbNation;
		double ClimbSpan = 11.0, ClimbHeading = 0.0;
		/** The cloud's base over the squadron as it starts (no cloud over it: far above everything). */
		double ClimbCeiling = 1e9;
		AirShow::Vec ClimbFrom;
		std::vector<AirShow::Vec> ClimbSlots;
		double TargetX = 0.0, TargetY = 0.0;
		bool bOverHarbour = false;
		AirShow::Vec RaidAt;   // where the raid was at Begin
		AirShow::Vec Toward;   // level, from the target toward the raid at Begin
		// (the last place each group was seen: a shot whose group has gone keeps its last framing)
		mutable std::map<int, AirShow::Group> Last;
		// (each close shot's three, by plane, chosen as its shot begins: the guard's lead, the raid's trailing element;
		// the planes fly a little behind the slots their group's place gives, and the shot frames the planes)
		mutable std::map<int, std::vector<int>> Leads;
		// (a group's lead planes already seen going down, and how far the aim stands off its flying leads' middle since)
		mutable std::map<int, std::vector<int>> Fallen;
		mutable std::map<int, AirShow::Vec> Shifts;
		// (the raid's middle as its shot begins, ahead, right and up of its group's place: where the raid's shot looks)
		mutable std::map<int, AirShow::Vec> Middles;
		// (and each of the raid's trailing three as its shot begins, ahead, right and up of their own middle)
		mutable std::map<int, std::vector<AirShow::Vec>> Trios;
		// (and how many times farther back than its three alone ask the raid's shot stands, and how far on it looks)
		mutable std::map<int, std::pair<double, double>> Stands;
		/** The side the raid's shot is taken from, kept from its first frame (0 until then). */
		mutable double RaidSide = 0.0;
		const AirShow::Group* Find(const std::map<int, AirShow::Group>& Groups, int Id) const;
	};

	/**
	 * The bomb run, watched (release 2, the Battle rules card's "The camera watches the bomb run", row flyBombEye;
	 * Brian, 11 December 2026: "When the bombers were over their target, I never saw them open the bomb bay doors or
	 * drop their bombs", "it would be fun to be able to see the bombs hitting the ground as well too as they pass").
	 * The strategy camera stood some 800 m off the crowd, 12 degrees down, every bomber on her far shape with no bay,
	 * the ground under the box out of the picture, and nothing ever turned it to the run. Once a battle, as his first
	 * level box's doors start to open (or, a bomber with no bay, its first bomb goes), two parts, then the strategy
	 * camera again:
	 *  1. the run: beside the bomber who leads its drop (AirShow::Show::RunLead: its lead, or the deputy in his place),
	 *     a little ahead of her and under her, looking at her bay: her doors swinging open, her stick first, the box's
	 *     sticks after hers, her doors shut; until ShutHoldS after they are shut (RunMostS at most);
	 *  2. the fall: the eye stops in the sky where the fall begins, behind the box's stick and out to the side, a little
	 *     under it, and watches the stick fall away from it, the box flying on above, then the bursts as they walk
	 *     across the ground (its look on the middle of the falling bombs, then of them and the latest bursts, the lens
	 *     closing as they go further off, so the ground the bursts fall on fills the picture the same); until FallHoldS
	 *     after the last burst (FallMostS at most). A stopped eye keeps the stick and its bursts within a picture: a
	 *     bomb falls behind the bomber that let it go, so from beside her the stick and where it strikes are far apart.
	 * A box of the other side's when he has no level bombers (a defence). The scene uses it only on the strategy camera;
	 * his own camera once it is on (a group picked or let go, the close view, a drag or the wheel) gives it up (GiveUp)
	 * and it is not taken again that battle. Air seconds, from the show's clock.
	 */
	class BombEye
	{
	public:
		enum class Part { None, Run, Fall };
		struct Shot
		{
			Part What = Part::None;
			int Plane = -1;         // the bomber it goes with (drawn at her near shape, bay and doors: the scene's ridden one)
			AirShow::Vec Eye, Look; // board metres
			double Lens = 55.0;     // degrees across
			bool bCut = false;      // a new part, or a new bomber to go with: a cut, no ease from the last
			double OverGround = 60.0; // metres: the scene keeps the eye this high over the ground or the sea
			double Stops = 0.0;       // how much further the lens opens than the battle's own, in stops
		};
		/** The run's eye, in the bomber's spans (at least RunLeastM) ahead of her, out to the side away from her box's
		 * middle and under her, and its lens. */
		static constexpr double RunAhead = 0.9, RunSide = 3.0, RunBelow = 0.9, RunLens = 50.0, RunLeastM = 20.0;
		/** The fall's eye, where it stops as the fall begins: metres behind the middle of the box's stick (along her
		 * heading), out to the side (her side) and under it; its lens, widest and narrowest, and the ground it keeps
		 * across the picture where it looks (metres). */
		static constexpr double FallBackM = 400.0, FallSideM = 150.0, FallBelowM = 50.0;
		static constexpr double FallLens = 45.0, FallLensFar = 32.0, FallAcrossM = 2600.0;
		/** Air seconds: the fall's look eased; held after her doors are shut, or her stick gone where she has no bay
		 * (NoBayHoldS); after the box's last burst; the parts at most. */
		static constexpr double LookEase = 0.8, ShutHoldS = 0.5, NoBayHoldS = 2.5, FallHoldS = 6.0, RunMostS = 40.0, FallMostS = 75.0;
		/** A burst counts as the box's within this of where the fall's eye looks (metres across the ground). */
		static constexpr double BurstNearM = 2500.0;
		/**
		 * The run filmed with her box about her (24 December 2026, AIR-SCENE.md item 169). On the MacBook Air the run was half a
		 * minute of one bomber alone on an empty sky: the eye stood beside her and looked up past her, and her box flies close
		 * behind her, out of the picture; of a box of fifty, one other was in it. With SetCrowd on, the eye stands off her
		 * front quarter, a little under her, on the side, at the height and with the turn that show the most of the others
		 * behind her (PickStand, once for each bomber it goes with), low enough for her doors and high enough for the horizon
		 * and the clouds under them, and drifts round her toward her nose while the run lasts, so
		 * that more of the box and of the flak it has flown through comes into the picture.
		 */
		void SetCrowd(bool bOn) { bCrowd = bOn; }
		bool CrowdOn() const { return bCrowd; }
		/** Toward the sun: from the shaded side a bomber's olive paint is a black shape, so the eye stands on the lit one
		 * unless the other shows some six more of them (none told: by the others alone). */
		void SetSun(const AirShow::Vec& Toward) { Sun = Toward; }
		/** Where it stands: degrees round her from dead ahead (right of her over 0) as its drift ends, degrees under her and spans off; and how
		 * far off the picture's middle she is put to make room for the others (a share of its half width, right over 0). */
		struct Stand
		{
			double Round = 0.0, Under = 0.0, Off = 0.0, Aside = 0.0;
		};
		static constexpr double CrowdDrift = 0.7, CrowdDriftMost = 14.0; // (degrees an air second round her, and in all)
		/** The others in the picture from a stand, Age air seconds on, each by its size there; one before her or close to the
		 * eye counts against it. */
		static double Crowd(const Stand& At, double Age, const AirShow::PlaneOut& Bomber, const std::vector<AirShow::PlaneOut>& Planes, int* InPicture = nullptr);
		static Stand PickStand(const AirShow::PlaneOut& Bomber, const std::vector<AirShow::PlaneOut>& Planes, const AirShow::Vec& Sun = AirShow::Vec());
		static void StandShot(const Stand& At, double Age, const AirShow::PlaneOut& Bomber, AirShow::Vec& Eye, AirShow::Vec& Look);
		/** Each frame once the show has advanced, before its effects are played and cleared (AAirBattle::Tick). */
		void Watch(const AirShow::Show& Show, int MySide);
		const Shot& Now() const { return Out; }
		/**
		 * The bombs ridden down (24 December 2026, AIR-SCENE.md item 163). On the MacBook Air the fall was seventy real
		 * seconds of a town 4 km below with not a bomb to be seen in it, and it ended as the houses caught fire. With SetRide
		 * on, the fall is a shot of its own, in three moves with no cut between them:
		 *  1. with the bombs: close beside and above the last bomb of the lead's own stick, RideOffM from it, looking past it
		 *     down the stick (it hangs one bomb under another as it falls, the lower ones lagging) at the town that grows
		 *     under it. Beside them, not behind: from behind, a bomb is seen end on, a dot a third as long. As the bombs
		 *     draw apart, RideApartM from one to the next at first, it stands off a little more, to RideMost times;
		 *  2. they fall on ahead: over its last RideOffS air seconds the eye draws off back and aside and comes to rest
		 *     EndUpM over the town and EndOffM from the middle of where they will strike (lower as the raid was lower, or
		 *     to get under a deck that would hide it), and watches them burst;
		 *  3. the fires (Burning, told by the scene each frame before Watch): while two or more burn there the eye stays
		 *     until BurnHoldS after the last burst, going slowly round them, and its lens draws in on them. None: it ends
		 *     FallHoldS after the last burst, as before.
		 * A box that bombs together, by day, has all its bombs down some three air seconds after the first. By night every
		 * bomber of the stream aims for herself, and theirs came down for forty: over a minute of one town at x1, in one shot
		 * (the air battle tester, 26 December 2026). So BurstMostS after the first burst the watch goes on to the fires
		 * whatever still falls, the last sticks bursting among them.
		 * The clock (Quicken) runs quicker while there is nothing but the fall or the fires to see, never at the bursts; among
		 * a stream's last ones an air second takes a real one (LateAirS).
		 */
		void SetRide(bool bOn) { bRide = bOn; }
		/** (AIR-SCENE.md item 182, bombs let go higher than the rules' own height: AirHeights::Raise::FallsLonger) While only
		 * they fall the clock runs so many times quicker still; 1: as it was. */
		void SetFar(double Times) { FarFall = std::max(1.0, Times); }
		/**
		 * The day's deck (Over 0: none). A town under a closed deck at noon was near black on the MacBook Air, the bombs
		 * lost against it; as the eye goes down through the hole over the target, from RideOpenM over the deck's top to its
		 * base, the lens opens RideStops, as a cameraman's would who leaves the sun for the shade.
		 */
		void SetDeck(double Base, double Over) { DeckBase = Base; DeckOver = Over; }
		static constexpr double RideStops = 0.9, RideOpenM = 1500.0;
		void Burning(const std::vector<AirShow::Vec>& Fires);
		/** Whether one point is seen from another, no deck between them (none told: always). */
		std::function<bool(const AirShow::Vec&, const AirShow::Vec&)> Seen;
		static constexpr double RideOffM = 12.5, RideDown = 55.0, RideApartM = 8.0, RideMost = 1.2, RideLens = 57.0, RideClearM = 16.0, RideTurn = 16.0; // (RideTurn: degrees an air second)
		static constexpr double RideOffS = 6.0, EndUpM = 1150.0, EndOffM = 1050.0, EndLens = 44.0, EndAcrossM = 720.0;
		static constexpr double BurnHoldS = 16.0, BurnNearM = 1100.0, BurnTurn = 0.4; // (BurnTurn: degrees round them an air second)
		/** The air seconds to a real one the clock runs at while only the bombs fall, and while only the fires burn. */
		static constexpr double FallAirS = 1.5, BurnAirS = 1.3, LateAirS = 1.0;
		/** The bursts watched at most while more bombs fall (air seconds from the first). */
		static constexpr double BurstMostS = 10.0;
		/** How many times the player's own pace the clock runs now, at least 1, eased over Real seconds: AirS the air seconds
		 * to a real one the player's own pace runs (AirDesk::Clock::AirPace). 1 with no ride on. */
		double Quicken(double AirS, double Real);
		/**
		 * Bombs on ships (26 December 2026, AIR-SCENE.md item 149): it goes down with the stick that strikes a ship of all the
		 * box's, the ship worth the most of them, and comes to rest over her. And while they fall it lends the picture for any
		 * ship that is struck meanwhile (Battle/AirShipFilm): Lends says it may be cut away from, Lend, each frame after
		 * Watch, that it is (bAway). Back again it cuts; with none left to fall by then, it is over.
		 */
		bool Lends() const { return bRide && Out.What == Part::Fall; }
		void Lend(bool bAway);
		/** The bombs are down and the eye stays for the fires: the clock is not to run the raid home meanwhile. */
		bool Stays() const { return bRide && Out.What == Part::Fall && LastBurst >= 0.0; }
		/** It has shown enough of a stream's bursts, and left more bombs falling: the clock need not wait for the last of them at the
		 * player's own pace once the fight has wound down. */
		bool Enough() const { return bEnough; }
		/** (For the screen's line: only the bombs falling, or the fires, with the clock run on over them.) */
		bool Quick() const { return Faster > 1.05; }
		/** His own camera: this watch ends, and none is taken again this battle. */
		void GiveUp();
		/** The box watched (-1 none yet), and whether the watch is over (watched or given up). */
		int Box() const { return Watched; }
		bool Over() const { return bOver; }
		/** For the tests: the air seconds each part began and the watch ended (-1 not yet), the bursts it looked at. */
		double RunFrom = -1.0, FallFrom = -1.0, EndAt = -1.0;
		int BurstsSeen = 0;

	private:
		int Watched = -1, Lead = -1;
		double Hand = 1.0;
		bool bCrowd = false;
		Stand Stood;
		AirShow::Vec Sun;
		double StoodAt = 0.0; // (air seconds: when it took that stand)
		bool bOver = false, bHadBay = false;
		double LastAir = -1.0, GoneAt = -1.0, LastBurst = -1.0, FallSeen = -1.0;
		AirShow::Vec LookNow, BurstSum, FallEye;
		bool bLook = false, bFallEye = false;
		double LensNow = FallLens;
		std::vector<AirShow::Vec> Bursts;
		Shot Out;
		void Fall(const AirShow::Show& Show, double Air);
		// (the ride)
		bool bRide = false;
		double FarFall = 1.0;                      // (SetFar)
		double DeckBase = 0.0, DeckOver = 0.0; // (metres; over 0: no deck)
		int Stick = -1, MostFalling = 0;           // whose stick it rides with; the most of the box's bombs seen in the air
		int StillFall = 0;                         // the box's bombs in the air now
		bool bLent = false;                        // (Lend)
		double Faster = 1.0, FirstLands = 1e9;     // the clock's quickening now; the air seconds until the first strikes
		double FirstBurst = -1.0;                  // (air seconds)
		bool bEnough = false;                      // the bursts have been watched for BurstMostS, and more bombs fall
		double High = 0.0, OffFrom = -1.0, OffFor = 1.0, BurnFrom = -1.0, Turned = 0.0; // (High: over the town as it began)
		AirShow::Vec Facing; // (the way it looks, a unit)
		AirShow::Vec Behind, Struck, End, OffAt, OffVel; // the eye's way from its stick, a unit; the middle of where the box's strike; where it comes to rest; where it drew off, and how fast
		std::vector<AirShow::Vec> Alight;
		void Ride(const AirShow::Show& Show, double Air);
		void PickEnd(const AirShow::Show& Show, const std::vector<const AirShow::Thing*>& Bombs, double Up, bool bLeaves);
		/** The eye's place T air seconds after it drew off, and the share of that way done. */
		AirShow::Vec DrawnTo(double T) const;
		double Share(double T) const;
	};
	// ---- The camera (11 December 2026, Brian's items 13, 14 and 25 after his play of a 3D air battle; the camera helper,
	// branch air/camera). Each behind its own row of the Battle rules card, read by AAirBattle as a battle opens. ----

	/**
	 * (item 14: "The planes were skipping around as well too"; the row "flyPaceEase", "The clock eases between its
	 * speeds") The clock's pace eased between its speeds. Clock::Step runs x10 until the formations meet and drops to
	 * the player's own pace in one frame (x10 is 10 battle seconds a real second; x1 at the board's scale 2 is 0.5, so
	 * the picture slowed twentyfold between two frames), and as the fight winds down it jumps back to x10 the same way:
	 * every aircraft's speed across the picture stepped at once, and the strategy camera, eased on its aircraft, swung
	 * on past them (the smooth probe on the game's clock: its bombers 23.8 px off their place at most, against 4.7 at a
	 * steady x1). Step takes Clock::Step's battle seconds for the frame and gives the battle seconds to run: the pace
	 * (battle seconds a real second) follows the asked one no faster than twentyfold in TwentyfoldS real seconds, on a
	 * log scale (x10 to x1 over 1 s, about 5% a frame at 60 frames a second), so it never steps. Held (0) is held at
	 * once, and a clock coming off held takes the asked pace at once (the player's own key). The cost: some 2.5 battle
	 * seconds more pass in the real second after the meeting than at x1 (3.2 against 0.5).
	 */
	class PaceEase
	{
	public:
		static constexpr double TwentyfoldS = 1.0;
		double Step(double Battle, double Real);
		/** The pace now, battle seconds a real second (-1 before the first frame, or after a hold). */
		double Pace() const { return Now; }

	private:
		double Now = -1.0;
	};

	/**
	 * (item 13: "when I was trying to watch one squadron, it would jump to another one randomly"; the row
	 * "flyFollowKeep", "A squadron you follow stays followed") The chase view's next aircraft when the one it rides is
	 * lost (down, falling, landed) or must be cut from (a fuel ball's flash, the camera rules' 13), keeping to the
	 * squadron he chose. Before, a squadron whose next aircraft stood inside a ball's reach, or whose only aircraft left
	 * was the one cut from, was left for any aircraft of his side the fight offered (ChooseRide), its plate still naming
	 * the squadron chosen. Here: the next along its line (RideLine, going round) that stands clear of every ball
	 * (Unclear holds those that do not); with none clear, the one ridden kept if it still flies (bStay: the eye stands
	 * off the ball, as it does for a lone aircraft), else the next all the same. Plane -1: the squadron has none left
	 * to ride.
	 */
	struct RideKept
	{
		int Plane = -1;
		bool bStay = false;
	};
	RideKept KeepRide(const std::vector<AirShow::PlaneOut>& Planes, int Squadron, int Current, bool bLost, const std::vector<int>& Unclear);
	/**
	 * Where to go when a squadron followed has none left in the air: the nearest aircraft to From of another squadron
	 * of the same side and kind (fighters, bombers) that can be ridden, else of the same side, else none (-1, -1). Its
	 * squadron in Group, the aircraft in Plane.
	 */
	struct Nearest
	{
		int Group = -1, Plane = -1;
	};
	Nearest NearestSquadron(const std::vector<AirShow::PlaneOut>& Planes, int Side, bool bFighter, int Except, const AirShow::Vec& From);
	/** "No. 92 Squadron has no aircraft left in the air. Now following No. 222 Squadron." (Next empty: "... The view
	 * follows the fight.") */
	std::string GoneWords(const std::string& Gone, const std::string& Next);

	/**
	 * (item 25: "if you click on a plane it locks on to it and you can follow around it with a 360 view. if you click
	 * off it then you can move around again"; the row "flyLockOn", "Click an aircraft to fly with it") The aircraft
	 * under a click: each drawn aircraft's spot on the picture (its middle, and Radius its half span there, held to at
	 * least PickLeast pixels so a far one can be hit), the click inside the spot nearest its middle for its size, the
	 * nearer the eye on a tie. -1 none.
	 */
	struct Spot
	{
		int Key = -1;
		double X = 0.0, Y = 0.0, Radius = 0.0, Depth = 0.0;
	};
	constexpr double PickLeast = 14.0;
	int PlaneAt(const std::vector<Spot>& Spots, double X, double Y);
	/** The aircraft's type as a reader knows it: the German makers' with a space (Bf 109, He 111, Ju 88, Fw 190), the
	 * American Army's with a stroke (B-17, P-51), the naval codes with their names (A6M Zero, F4F Wildcat). */
	std::string ModelName(const std::string& Model);
	/** The lock's label, its parts joined by a dot and empty ones left out: the type, the squadron, and who flies her
	 * where the battle knows (the group's named ace in its lead, a bomber's name). */
	std::string LockLabel(const std::string& Model, const std::string& Unit, const std::string& Who);
	/**
	 * The locked view's settings for Battle/FreeEye (the boom about the aircraft): its lens the strategy camera's 55
	 * degrees across at the screen's aspect, held still; the boom from AnchorClear out to 3 km; the first framing four
	 * spans behind and 12 degrees above; the eye kept LockClear spans off the aircraft (never inside a wing). A shot-down
	 * aircraft is held LockFallS real seconds, then the lock lets go.
	 */
	constexpr double LockLens = 55.0, LockArmSpans = 4.0, LockLookDown = 12.0, LockClear = 1.2, LockFallS = 4.0, LockGlideS = 0.8;
	double LockFov(double LensAcross, double Aspect);
}
