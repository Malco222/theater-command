#pragma once

#include "Battle/LandTags.h"
#include "Battle/ScreenRest.h"
#include "Battle/SeaAdmiral.h"
#include "Battle/SeaNextTime.h"

#include <algorithm>
#include <array>
#include <deque>
#include <string>
#include <vector>

/**
 * The admiral's desk from inside (Battle/SeaAdmiral.h): what SeaAdmiral.cpp keeps and SeaAdmiralPaint.cpp lays out. For
 * those two files alone, and their test (Tools/sea_admiral), which holds Rule to the rules' own numbers.
 */
namespace SeaAdmiral
{
	/** The rules' own numbers the desk needs to say what a right click would do (data/battle/sea.json; the test compares). */
	namespace Rule
	{
		constexpr double Reach[4] = { 5000.0, 1500.0, 5000.0, 5000.0 };
		constexpr double Speed[4] = { 11.0, 13.0, 13.0, 14.0 };
		constexpr double Gait[3] = { 0.5, 1.0, 1.3 };
		/** (a ship's length: a piece's ships steam three lengths apart from bow to bow) */
		constexpr double Long[4] = { 240.0, 240.0, 180.0, 110.0 };
		constexpr double StrikeFlies = 90.0;
		/** The rules turn a ship back this near the field's edge. */
		constexpr double Rim = 800.0;
	}

	/** Once round, in radians. */
	/** How long the fleets steam on behind the opening card, battle seconds. */
	constexpr double Prologue = 45.0;
	constexpr double Circle = 6.283185307179586;

	/** (the order the tray and "all of a kind" keep: heaviest first) */
	enum class Kind : uint8_t { Battleship, Carrier, Cruiser, Destroyer };
	enum class Being : uint8_t { Steady, Wavering, Routing, Withdrawn, Gone };
	enum class Deed : uint8_t { None, Move, Attack, Hold, Leave, Rescue, Broadside };

	struct Told
	{
		Deed What = Deed::None;
		double X = 0.0, Y = 0.0;
		int Target = -1;
		bool bFleet = false;
	};

	struct Piece
	{
		int Id = -1;
		bool bMine = false;
		Kind What = Kind::Destroyer;
		Being State = Being::Steady;
		/** "Destroyers 4 · 3 of 4", and the same without what she lost. */
		std::string Called, Name;
		/** "battleship ", "battlecruiser " or "carrier " where the campaign knows her by name and hers it is (src/battle/sea/types.ts
		 * SeaExtra.named): said before it in a sentence. Empty where the name says what she is, "Battleship 2". */
		std::string Rank;
		double X = 0.0, Y = 0.0, Face = 0.0, Str = 1.0;
		int Ships0 = 1, Ships = 1, Burnt = 0;
		/** The gun turrets of the ship that takes the blows, and how many of them are out for good (sim.ts gunsOut); 0 while all fire. */
		int Turrets = 0, TurretsOut = 0;
		double Way = 0.0;
		/** 0 slow, 1 cruising, 2 full speed; and the one he asked for that no view has shown yet (-1 none). */
		int Gait = 1, GaitAsked = -1;
		int Foe = -1, Run = -1;
		double CombUntil = -1.0;
		bool bSmoke = false;
		/** The order the rules hold for her, and one he gave that no view has shown yet. */
		Told Order, Asked;
		bool bAsked = false;
		/** (the battle's clock) */
		double AskedAt = 0.0;
		bool bStrike = false, bStrikeReady = false;
		double StrikeIn = 0.0;
		std::string StrikeWhy;
		/** Where the rules have the admiral's orders (Inner::bAdmiral): the battle seconds till the torpedoes at her arrive (below 0:
		 * none are) and the most those were, whether she is turning away from them, or was told to and no view has shown it; and the share of her guns
		 * that bear on the enemy she fires at (below 0: not said). */
		double FishIn = -1.0, FishRun = 0.0, Bears = -1.0, DodgeAt = -99.0;
		bool bDodging = false, bDodgeAsked = false;
		/** In the last view, and (at night) in sight: an enemy nobody of his makes out has no tag, no mark on the plot, and cannot be picked. */
		bool bSeen = false;
		/** By night: she holds her fire. */
		bool bSilent = false;
		int Group = 0;
		/** The desk's own clock: her last hurt, and when she was out. */
		double HurtAt = -99.0, OutAt = -99.0;
		bool bSaidHard = false;
		/** The enemy she was last told to engage (-1 none), with the whole fleet or by herself, and the battle's clock then: who
		 * knocked a ship out is asked when the rules have dropped the order already. */
		int Aim = -1;
		bool bAimFleet = false;
		double AimedAt = -99.0;
		/** Her strength as the guns first met (below 0: not yet), and the quarters of her hull already told of (3, 2, 1; 4 none). */
		double StrMet = -1.0;
		int Quarter = 4;

		// ---- as drawn ----
		bool bShown = false, bAfire = false;
		/** The colours of the water her misses throw up (Stand::Dyes). */
		std::vector<std::string> Dyes;
		double SX = 0.0, SY = 0.0, SFace = 0.0, SLong = 200.0;
		/** In the picture: before the eye, and inside its edges. Shares of the picture: her side at the water, her masthead, her
		 * column's last ship. */
		bool bAhead = false, bOn = false, bTail = false, bFar = false;
		double U = 0.0, V = 0.0, TopU = 0.0, TopV = 0.0, EndU = 0.0, EndV = 0.0, BowU = 0.0, BowV = 0.0, Deep = 0.0;

		bool Live() const { return State != Being::Gone && State != Being::Withdrawn; }
		/** She still answers orders. */
		bool Heeds() const { return State == Being::Steady || State == Being::Wavering; }
		bool Big() const { return What == Kind::Battleship || What == Kind::Carrier; }
		/** The hull of the ship that takes the blows, 1 whole to 0 as she leaves the line (the rules: at half her own). */
		double Hull() const;
		/** Whether her card says how many of her turrets are left: a battleship or a cruiser that has lost one. */
		bool SaysTurrets() const { return Live() && TurretsOut > 0 && (What == Kind::Battleship || What == Kind::Cruiser); }
		double PlaceX() const { return bShown ? SX : X; }
		double PlaceY() const { return bShown ? SY : Y; }
		double Heading() const { return bShown ? SFace : Face; }
	};

	struct Salvo
	{
		int Id = -1, From = -1, At = -1;
		bool bMine = false;
		double X0 = 0.0, Y0 = 0.0, X1 = 0.0, Y1 = 0.0, Fired = 0.0, Until = 0.0;
	};

	struct Slick
	{
		int Id = -1;
		double X = 0.0, Y = 0.0;
		bool bMine = false, bBurning = false;
	};

	/** A night action (the field's `night`, the view's `sea.night`; SEA-LIVE.md): the moon, whose radar works, and what his side
	 * knows of the enemy now. */
	struct NightNow
	{
		bool bOn = false;
		/** The moon: how much of its face is lit, 0 to 1, and how high it stands, degrees (below 0: it has set). */
		double Lit = 0.0, Up = 0.0;
		bool bRadar[2] = { false, false };
		/** Metres: how far a star shell reaches, and how near the enemy comes before silent ships open fire by themselves; seconds it flies. */
		double StarReach = 5400.0, StarFlight = 8.0, Point = 1400.0;
		/** His ships with guns to fire, and how many of them hold their fire; seconds till the next star shell. */
		int Guns = 0, Silent = 0, StarIn = 0;
		/** An enemy near enough for star shell; his side has made out the enemy; the enemy has not made out his; a gun has fired. */
		bool bInReach = false, bSighted = false, bHidden = true, bMet = false;
		/** The nearest enemy in sight, metres (below 0: none). */
		double Metres = -1.0;
		/** HOLD FIRE or OPEN FIRE pressed, and no view has shown it yet. */
		bool bAsked = false, bAskedOn = false;
		double AskedAt = 0.0;
	};

	struct News
	{
		std::string Text;
		/** 1 good for him, -1 bad, 0 neither. */
		int Good = 0;
		int Weight = 1;
		bool bPlace = false;
		double X = 0.0, Y = 0.0;
		/** When it happened, while it waits its turn; when it was said, once it is. */
		double Born = 0.0;
		/** Those of one key are said together ("3 enemy destroyers sunk"), or the newer in place of the older ("hull 4"). */
		std::string Key;
		int Count = 1;
		/** The first of several strikes that came together, as it was told ("Our bombers attack enemy Carrier 2"). */
		std::string First;
	};

	/** The news, so that they are read and not a flood: one line in this many real seconds, and longer before one of no weight. */
	namespace Pressroom
	{
		constexpr double Every = 5.0, EverySlight = 9.0;
		constexpr int Slight = 2;
		/** Of this weight a line waits for nothing: a fleet has broken off. */
		constexpr int AtOnce = 7;
	}

	/** Chase: their fleet has broken off, and he says whether to go after it (as on land: PURSUE or END THE BATTLE). */
	enum class Question : uint8_t { None, AllBreak, Staff, EndChase, Chase };
	enum class Wanted : uint8_t { None, Strike, Main };
	enum class Under : uint8_t { Nothing, Button, Ship, Sea, Plot, Plate };

	/** What lies under a point of the screen. */
	struct Found
	{
		Under What = Under::Nothing;
		int Piece = -1;
		std::string Button;
		bool bOff = false;
		/** The board under it (the sea or the plot). */
		bool bBoard = false;
		double X = 0.0, Y = 0.0;
		bool bCard = false, bPlot = false;
		/** By the one word for a far fleet, which stands for the largest of them: her own name does not come out of it. */
		bool bFleet = false;
	};

	struct Zone
	{
		double X = 0.0, Y = 0.0, W = 0.0, H = 0.0;
		bool Has(double Px, double Py) const { return Px >= X && Py >= Y && Px <= X + W && Py <= Y + H; }
	};

	/** A plot's own eye: the board point in its middle and the metres across its shorter side. */
	struct Chart
	{
		double X = 10000.0, Y = 10000.0, Span = 12000.0;
		Zone At;
		bool bSet = false;
		/** He has set it himself with the wheel. */
		bool bHis = false;
	};

	struct Grip
	{
		bool bDown = false, bDrag = false, bShift = false, bChord = false, bPlot = false, bTwice = false;
		double X0 = 0.0, Y0 = 0.0;
		Found On;
	};

	/** An order sent, till the rules have answered it. */
	struct Sent
	{
		Told What;
		std::vector<int> Units;
		bool bStrike = false;
		bool bDodge = false;
		/** HOLD FIRE and OPEN FIRE, STAR SHELL. */
		bool bSilence = false, bStar = false;
	};

	/** The share of a ship's guns from which it is said that all of them bear, and from which most do. */
	constexpr double GunsAll = 0.9, GunsMost = 0.7;

	struct Fleet
	{
		std::string Nat, Adj;
		std::vector<std::string> Names;
	};

	/** The first five are taught where the rules have no admiral's orders; where they have, the last three alone, each at the
	 * moment it matters (B as the guns come into range, F at an enemy badly hurt, T as torpedoes run); and by night two more
	 * (silent guns while the fleets close, and the moment to open fire). */
	constexpr int TipCount = 10;
	/** How long a new tip keeps the desk from stepping aside (the row "stepback"), real seconds: time to read it. */
	constexpr double TipReading = 9.0;
	constexpr const char* TipNames[TipCount] = { "pick", "engage", "pace", "plot", "film", "broadside", "focus", "dodge", "silence", "openfire" };
	constexpr int TipSide = 5, TipFocus = 6, TipDodge = 7, TipSilence = 8, TipOpen = 9;
	/** From so many pieces of his the tray has a card for each kind of ship instead of one for each piece. */
	constexpr int CrowdFrom = 15;
	/** An enemy's hull below which she is called badly hurt, and the fire of every big gun on her soonest puts her out. */
	constexpr double HurtHull = 0.5;
	/** By night: the range at which a fleet that has not been seen does best to open fire (played in the rules: 2,000 to 2,500 m). */
	constexpr double OpenFrom = 2500.0;

	struct Desk::Inner
	{
		// ---- the battle as the rules last told it -------------------------------------------------------------------------
		bool bBegun = false;
		/** The rules have the admiral's orders (the field's `admiral`): BROADSIDE and the dodge, whose torpedoes they are, how many
		 * guns bear. Without it the screen has none of them. */
		bool bAdmiral = false;
		NightNow Night;
		int Me = 0;
		double FieldSize = 20000.0;
		std::string Title, Date, ZoneName;
		Fleet Sides[2]; // his, the enemy's
		double HeadChance = -1.0;
		double T = 0.0, Limit = 0.0;
		bool bSea = false, bQuiet = false, bContact = false, bOver = false;
		/** The side that has broken off: 0 his, 1 the enemy's, -1 none. */
		int Broken = -1;
		double Near[2] = { 0.0, 0.0 };
		double Chance = -1.0;
		int Minutes = 0;
		bool bWind = false;
		double WindFrom = 0.0;
		std::vector<Piece> Pieces;
		std::vector<Salvo> Salvos;
		std::vector<Slick> Slicks;
		std::vector<std::string> Heard;

		// ---- his hands ---------------------------------------------------------------------------------------------------
		std::vector<int> Hand;
		int Marked = -1;
		Wanted Armed = Wanted::None;
		std::array<std::vector<int>, 10> Groups;
		int LastDigit = -1;
		double LastDigitAt = -99.0;
		Told LastSteer;
		std::vector<int> LastSteered;
		double Mx = 0.0, My = 0.0;
		bool bPointer = false;
		double MovedAt = -99.0;
		Grip Left, Right;
		std::vector<std::string> Out;
		std::deque<Sent> Asked;
		std::vector<std::string> Sounds;

		// ---- the pace ----------------------------------------------------------------------------------------------------
		bool bWaiting = false, bHeld = false, bApproachHand = false, bChaseHand = false, bBeside = false;
		/** A raid going in on either fleet: until when it is watched (Now), and whether he waved it by (x8 all the same). */
		double RaidUntil = -1e9;
		bool bRaidWaved = false;
		int Speed = 1;
		double PaceAt = -99.0;
		bool bSlowedForContact = false;
		/** N: the quiet water is passed over on the plot, to the first gun or the next aircraft. Where he looked from before it
		 * and whether the plot was open; the raid he waves by with it, till that is over; how far the dark lies over the sea. */
		bool bLeap = false, bLeapPlot = false, bLeapRaid = false, bLeapEnd = false, bArrived = false;
		View LeapEye = View::Fleet;
		int LeapRiding = -1;
		double Veil = 0.0;
		/** The opening filmed: whether this battle has one, whether it runs and since when (Now), and that he has broken it off. */
		bool bOpensOnFilm = false, bOpening = false, bCommand = false;
		double OpenedAt = -99.0;
		/** Aircraft are over a fleet in the picture last seen. */
		bool bRaided = false;

		// ---- what stands over the sea --------------------------------------------------------------------------------------
		Question Asking = Question::None;
		double AskedAt = -99.0;
		/** When he is asked whether to pursue (Now; below 0: not). */
		double ChaseAt = -1.0;
		/** Their fleet has broken off, and whether to go after it is still for him to say. */
		bool AsksOfChase() const { return Asking == Question::Chase || ChaseAt >= 0.0; }
		std::string AskOrder;
		std::vector<int> AskUnits;
		View Eye = View::Fleet;
		int Riding = -1, Lock = -1;
		bool bLook = false;
		double LookX = 0.0, LookY = 0.0;
		bool bLow = false;
		bool bLarge = false, bFolded = false;
		Chart Small, Large;
		bool bCardFolded = false;
		std::vector<News> Said;
		/** What has happened and is not said yet; when the last line was; ships lost so far, sunk and burnt out, by side and kind; and
		 * whether the first hit on each side, and its battleships' first salvo, have been told. */
		std::vector<News> ToSay;
		std::vector<std::string> SaidEver;
		double SaidAt = -99.0;
		int OutSoFar[2][2][4] = {};
		bool bFirstHit[2] = { false, false }, bBigGuns[2] = { false, false };
		std::string Toast, Banner;
		double ToastUntil = -99.0, BannerUntil = -99.0;
		int TrayFrom = 0, TrayFits = 99;
		/** In a crowded tray the kind whose own ships stand beside its card (-1 none): while any of them is in hand. */
		int TrayOpen = -1;

		// ---- the end ------------------------------------------------------------------------------------------------------
		bool bEnded = false, bFailed = false, bClosed = false;
		double EndedAt = -99.0;
		std::string EndTitle, EndLevel, EndKicker, EndExpected;
		/** How his ships were handled, for the one lesson on the card of a battle he lost (NEXT TIME, SeaNextTime.h), and when the
		 *  guns met. */
		SeaNextTime::Ledger Deeds;
		double MetAt = -1.0;
		std::string EndNext;
		bool bWon = false, bLosses = false;
		std::vector<std::string> EndLines;
		int Lost[2][4] = { { 0, 0, 0, 0 }, { 0, 0, 0, 0 } };

		// ---- the tips ------------------------------------------------------------------------------------------------------
		bool Learnt[TipCount] = {};
		std::vector<std::string> NewlyLearnt;
		int Tip = -1;
		double TipAt = 0.0, TipRest = -99.0;
		/** Of the last three: how often each has stood its time out unheeded, and since when it may come again; and the enemy the one for F
		 * speaks of. */
		int TipSpent[TipCount] = {};
		double TipAgain[TipCount] = {};
		int TipFoe = -1;

		// ---- the frame ----------------------------------------------------------------------------------------------------
		/** Real seconds since the desk was made. */
		double Now = 0.0, Dt = 0.0;
		double ShownT = 0.0;
		Lens Through;
		double Wide = 1728.0, High = 1080.0, Scale = 1.0;
		/** The scale the words were measured at; 0 no measure yet. */
		double MeasuredAt = 0.0;
		/** The screen's room in the desk's own measure (Wide / Grow), Grow over 1 where Unreal draws words too small to read. */
		double W = 1728.0, H = 1080.0, Grow = 1.0;
		double KnotAt = 0.5;
		/** How far the film view's desk stands in the picture, 0 to 1. */
		double Shown = 1.0;
		/** The row "stepback": his own view's desk steps aside too while he only watches; whether he touched anything since the last frame. */
		bool bStepsAside = false, bHandled = false;
		ScreenRest::Rest Aside;
		/** And the tray with his orders: over the film it comes only to a pointer at the picture's foot. */
		double FootShown = 1.0;
		Sheet Page;
		WordBook Book;
		LandTags::Layout TagRoom;
		std::vector<LandTags::Want> TagWants;
		std::vector<LandTags::Box> TagTaken;
		/** Where each tag, card and plot mark was last painted, for his clicks (the last painted on top). */
		struct Painted { int Piece = -1; Zone At; bool bCard = false; bool bPlot = false; bool bFleet = false; };
		std::vector<Painted> Marks;
		std::vector<Zone> Plates;
		/** Where the headline stands on this page, W 0 where there is none: the ships' names keep clear of it. */
		Zone Headline;
		std::vector<Item> Sorted;
		std::vector<std::string> Cut;
		/** What lay under the pointer as the frame began. */
		Found Over;
		/** Where the pointer came to rest on Over's ship. */
		double RestX = -1e9, RestY = -1e9;
		/** The ships of his in the box he is drawing now: those it would pick. */
		std::vector<int> Boxed;
		/** The enemy's tracks running at his ships now: the piece they reach first, and how many others. */
		int Warned = -1, WarnedMore = 0;

		Inner() { Page.Book = &Book; }

		// SeaAdmiral.cpp
		Piece* Find(int Id);
		const Piece* Find(int Id) const { return const_cast<Inner*>(this)->Find(Id); }
		bool InHand(int Id) const;
		bool InTheBox(int Id) const { return std::find(Boxed.begin(), Boxed.end(), Id) != Boxed.end(); }
		void ReadHead(const Json& Opened);
		void ReadView(const Json& View);
		/** Enters in Deeds what his gun ships did in the view just read, over the seconds since the one before. */
		void NoteDeeds(double Seconds);
		/** His groups as the battle opens, a number for each kind of ship he brought: 1 the battleships, and so on down. */
		void TieFirst();
		void ReadPiece(const Json& U);
		void ReadEvents(const Json& Events);
		void Hear(const Json& E);
		void Report(News N);
		/** What the views show and no event says: the big guns' first salvo, the first hit on each side, a big ship down a quarter. */
		void Watch();
		/** The weightiest of what waits, when its turn has come. */
		void Utter();
		std::string Losses(const News& N) const;
		/** His ship, or his fleet, that was told to go for this enemy; empty: nobody was. */
		std::string WhoseWork(const Piece& E) const;
		void Say(const std::string& Words, double For = 3.6);
		void Announce(const std::string& Words, double For = 3.0);
		void Ring(const char* Sound);
		void RingShip(Kind What);
		void Project();
		Found At(double X, double Y) const;
		bool HullAt(double X, double Y, bool bFoes, int& Id) const;
		bool StillOver(double X, double Y) const;
		std::vector<int> Heeding(const std::vector<int>& Ids) const;
		void Pick(int Id, bool bAdd);
		void Gather(std::vector<int> Ids, bool bAdd);
		std::vector<int> InBox(const Grip& G, double X, double Y) const;
		void KeepHand();
		void MarkFoe(int Id);
		void LookAt(double X, double Y);
		std::vector<int> Trayed() const;
		bool Crowded() const;
		/** All of a kind in hand, and their own cards out: a click on the kind's card, or its number. Again: the cards go in. */
		void TakeKind(int K, bool bAdd);
		void LookAtThem(const std::vector<int>& Ids);
		void Send(const std::string& Command, Sent What);
		void Engage(int Target);
		void Steer(double X, double Y);
		void Form(double X0, double Y0, double X1, double Y1);
		void Strike(int Target);
		void MainEffort(int Target);
		void MakeWay(const std::vector<int>& Units, int To);
		void ToggleFull();
		void HoldThem(Deed What);
		/** B: those in hand, or with nobody in hand his battle line, turn side-on to the enemy, so that every gun bears.
		 *  T: those with torpedoes at them turn away. */
		void SideOn();
		void Dodge();
		/** By night. Z: his whole fleet holds its fire, or opens it. X: star shell over the nearest enemy. */
		void HoldFire();
		void StarShell();
		void AskFirst(Question Q);
		void Answer(bool bYes);
		std::string AskWords() const;
		bool OwnSea(double X, double Y) const;
		bool Chasing() const { return Broken == 1 && !bOver; }
		/** Nothing happens yet: no gun has fired, nor (at night) has his side made out the enemy. */
		bool Calm() const { return bQuiet && !(Night.bOn && Night.bSighted); }
		/** By night, while no gun has fired: he may hold his fire. */
		bool Stealing() const { return Night.bOn && !Night.bMet && Broken < 0 && !bOver && Night.Guns > 0; }
		/** Every ship of his holds her fire (or was just told to). */
		bool Silent() const { return Night.bAsked ? Night.bAskedOn : Night.Guns > 0 && Night.Silent >= Night.Guns; }
		bool Rushing() const;
		double PaceNow() const;
		void SetSpeed(int To);
		void SlowDown(const std::string& Why);
		void TogglePause();
		void Begun(bool bToTheGuns = false);
		/** The opening film is over, by his hand or the battle's: he stands over his fleet. */
		void EndOpening();
		void Leap();
		void EndLeap();
		void ToFilm(bool bOn);
		void ToRide(bool bOn);
		void ToLock(int Id);
		void Next(int By);
		void EscKey();
		void Learn(int Tip);
		void KeepTips();
		/** Whether the moment of one of the last three is now. */
		bool TipDue(int Which);
		/** His own group of a kind's number key, "1"; empty: they are tied otherwise. */
		std::string KeyOf(Kind K) const;
		std::string TipWords() const;
		bool Press(const std::string& Button);
		bool Key(const std::string& Name, bool bDown, bool bShift, bool bChord, bool bRepeat);
		bool Down(int Button, double X, double Y, bool bShift, bool bChord, bool bTwice);
		void Move(double X, double Y);
		bool Up(int Button, double X, double Y);
		void See(double BattleT, double RealSeconds, const std::vector<Stand>& Ships, const Lens& Eye0);
		int Foe() const;
		int FoeAtPointer() const;
		std::string HoverWords(const Found& F) const;
		std::string Doing(const Piece& P) const;
		/** How many of her guns can fire at her enemy: 3 all, 2 most, 1 few; 0 not said. */
		int GunsOf(const Piece& P) const { return !bAdmiral || P.Bears < 0.0 || !P.Heeds() || P.What == Kind::Carrier ? 0 : P.Bears >= GunsAll ? 3 : P.Bears >= GunsMost ? 2 : 1; }
		/** Minutes till her guns reach a place (0: in reach now; -1: never as things are), and the metres to it. */
		int MinutesTo(const Piece& P, const Piece& E, double& Metres) const;
		int CountOf(bool bMine, Kind K, bool bLiveOnly) const;
		Chart& ChartOf(bool bBig) { return bBig ? Large : Small; }
		void PlotToBoard(const Chart& C, double Px, double Py, double& X, double& Y) const;
		void BoardToPlot(const Chart& C, double X, double Y, double& Px, double& Py) const;
		void FitCharts(double Seconds);

		// SeaAdmiralPaint.cpp
		void SizeUp();
		const Sheet& Paint();
	};

	/** The words of a kind: "battleship", "battleships". */
	const char* KindWord(Kind K, bool bMany);
	/** Whose she is and which: "our Battleship 4", "enemy Battleship 4" (bHead: "Our", "Enemy", at the head of a line). Both
	 * fleets number their own ships, so in any line of words a bare name could be either's; on her tag her colour and mark say it. */
	std::string Hers(const Piece& P, bool bHead);
	/** "3 km", "850 m". */
	std::string Far(double Metres);
}
