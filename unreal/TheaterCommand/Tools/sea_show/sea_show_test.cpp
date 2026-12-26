// The sea show's cloud test (the ship behaviour plan's B0, its look items L1 to L7): plays a recorded fleet action
// (Content/Data/SeaBattles/<key>.json, from the rules repo's tools/sea-record) through the very code the game runs
// (Source/TheaterCommand/Battle/SeaShow and SeaFeed), at the game's frame rate, and checks that every ship steamed as a
// ship does and that everything the battle said happened was shown where it happened. It writes a track of the action
// for the check pictures.
//
//   Tools/sea_show/run.sh Content/Data/SeaBattles/samar.json [out-dir]
//
// Plain C++20, no engine: it builds anywhere with g++ or clang++.

#include "Battle/ConvoyLooksCore.h"
#include "Battle/Fates.h"
#include "Battle/SeaFeed.h"
#include "Battle/SeaShow.h"
#include "Battle/ShipTrueSide.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

namespace
{
	using SeaShow::Vec;
	constexpr double Pi = 3.14159265358979323846;

	struct Limit
	{
		const char* Name;
		bool bOk;
		std::string Got;
		const char* Want;
		/** What a check a night may be known to fail reads, against the most its entry in the known failures allows (below
		 * 0: none, and a failure is never known). */
		double Measure = -1.0;
	};

	std::string Num(double V, int Places = 1)
	{
		char Buf[64];
		std::snprintf(Buf, sizeof Buf, "%.*f", Places, V);
		return Buf;
	}

	double Flat(const Vec& V) { return std::hypot(V.X, V.Y); }

	/** A frame's print of what the show drew, FNV-1a over the very bytes of its numbers (the dramatic moments' item 10: the
	 * show that keeps its oil leaks against the show that keeps none, frame for frame). */
	struct Print
	{
		uint64_t H = 1469598103934665603ULL;
		void Bytes(const void* P, size_t N)
		{
			const unsigned char* B = static_cast<const unsigned char*>(P);
			for (size_t K = 0; K < N; ++K)
			{
				H ^= B[K];
				H *= 1099511628211ULL;
			}
		}
		void D(double V) { Bytes(&V, sizeof V); }
		void I(long long V) { Bytes(&V, sizeof V); }
		void S(const std::string& T)
		{
			I(static_cast<long long>(T.size()));
			Bytes(T.data(), T.size());
		}
		void V(const Vec& W)
		{
			D(W.X);
			D(W.Y);
			D(W.Z);
		}
	};

	std::string ReadText(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Buf;
		Buf << In.rdbuf();
		return Buf.str();
	}

	/** The body of the function whose definition starts with Head, to its closing brace (empty if not found). */
	std::string BodyAt(const std::string& Text, const std::string& Head)
	{
		const size_t At = Text.find(Head);
		const size_t Open = At == std::string::npos ? std::string::npos : Text.find('{', At);
		if (Open == std::string::npos) return std::string();
		int Depth = 0;
		for (size_t K = Open; K < Text.size(); ++K)
		{
			Depth += Text[K] == '{' ? 1 : Text[K] == '}' ? -1 : 0;
			if (Depth == 0) return Text.substr(At, K + 1 - At);
		}
		return std::string();
	}

	/** Where a world way lies once turned by an FRotator (degrees: pitch, yaw, roll), as the engine's rotation matrix turns
	 * it (FRotationMatrix's rows: a model's X, Y and Z axes in the world). */
	Vec Turned(double PitchDeg, double YawDeg, double RollDeg, const Vec& Model)
	{
		const double P = PitchDeg * Pi / 180.0, Y = YawDeg * Pi / 180.0, R = RollDeg * Pi / 180.0;
		const double SP = std::sin(P), CP = std::cos(P), SY = std::sin(Y), CY = std::cos(Y), SR = std::sin(R), CR = std::cos(R);
		const Vec AxisX(CP * CY, CP * SY, SP);
		const Vec AxisY(SR * SP * CY - CR * SY, SR * SP * SY + CR * CY, -SR * CP);
		const Vec AxisZ(-(CR * SP * CY + SR * SY), CY * SR - CR * SP * SY, CR * CP);
		return AxisX * Model.X + AxisY * Model.Y + AxisZ * Model.Z;
	}

	/** What the sea scene hands its ships' looks, in turn (the dramatic moments' item 10): a hit (Kind 0: its strike, as
	 * SeaBattle's PlayEffects gives AAirStage::Hit, and the side it struck her on as the stage draws her, StruckSide; 0 none
	 * known), a ship leaving the line (1) and her end (2: its way, SeaBattle's StageWay). */
	struct LookEv
	{
		int Kind = 0;
		int Key = 0;
		std::string Class, What;
		double Side = 0.0;
	};

	/** The sea scene's ships' looks, engine-free, as AAirStage's Hit, Out and Sink drive FShipLooks' (Battle/ShipLooks.cpp):
	 * the game's own picker (Fates::Director) and table, the scene's looks seed (AAirStage::RaiseSea, Seed ^ 0x5EA), the
	 * out looks' own picker (FShipLooks::Begin), each look turned to the side given (ShipTrueSide::Apply) and the side her
	 * end rolls to kept as FShipLooks keeps it (Sides; AAirStage::Sink). The lines of the game's source it mirrors are read
	 * from it where it is checked. bShared and bDialSides are the code before the mends, for the checks' contrast only: the
	 * out look drawn from the hits' picker, and her side kept from a look's side dial only. */
	struct SceneLooks
	{
		Fates::Director Picker, OutPicker;
		bool bTrueSide = false, bLimpLooks = false, bShared = false, bDialSides = false;
		std::map<int, int> Hits;
		std::map<int, double> Sides;
		std::map<int, std::string> LastStrike;
		std::set<int> Ends, Gone;
		std::vector<std::string> Prints; // every hit's and end's look, in turn, all of it
		int Outs = 0;
		// (by ship, for the end's side: the side she was last struck on that a look was drawn for before her end; whether a
		// look drawn for a hit of no known side after it named one; whether any of her looks named one)
		std::map<int, double> LastStruck;
		std::map<int, bool> RolledSide, NamedSide;
		struct EndSide
		{
			int Key = 0;
			double Side = 0.0;
		};
		std::vector<EndSide> EndSides;

		SceneLooks(const Fates::Table& Table, uint64_t SceneSeed)
			: Picker(Table, SceneSeed ^ 0x5EAu), OutPicker(Table, (SceneSeed ^ 0x5EAu) ^ 0x6A09E667F3BCC909ull)
		{
		}

		static std::string FamilyOf(const std::string& Class) { return Class == "ag" ? std::string("bb") : Class; }
		static std::string WeaponOf(const std::string& Strike)
		{
			if (Strike == "shell_heavy" || Strike == "shell_medium" || Strike == "shell_light") return Strike;
			return Strike == "torpedo" ? "torpedo" : Strike == "dive" ? "bomb" : Strike == "level" ? "bomb_heavy" : "bomb";
		}
		static std::string PrintOf(const Fates::Fate& F)
		{
			std::ostringstream O;
			O.precision(17);
			O << F.Key << "|" << F.Aspect;
			for (const Fates::Beat& B : F.Beats) O << ";" << B.T << "," << B.Do << "," << B.At << "," << B.Kind << "," << B.A << "," << B.B << "," << B.C << "," << B.N;
			for (const auto& D : F.Dials) O << "|" << D.first << "=" << D.second;
			return O.str();
		}

		void Play(const LookEv& E)
		{
			if (E.Kind == 0)
			{
				// (AAirStage::Hit, then FShipLooks::Hit)
				const int N = ++Hits[E.Key];
				if (bLimpLooks) LastStrike[E.Key] = E.What;
				const double Side = bTrueSide ? E.Side : 0.0;
				Fates::Blow Blow;
				Blow.Domain = "sea";
				Blow.Family = ConvoyLook::HitLookFamily(FamilyOf(E.Class), WeaponOf(E.What));
				Blow.Weapon = WeaponOf(E.What);
				Blow.Result = "worn";
				Blow.Hurt = std::clamp((N - 1) * 0.25, 0.0, 1.0);
				Blow.Nerve = 0.65;
				Blow.Unit = E.Key;
				Fates::Fate Look = Picker.Choose(Blow);
				if (Look.Key.empty()) return;
				ShipTrueSide::Apply(Look, Side);
				Prints.push_back(PrintOf(Look));
				if (Ends.count(E.Key)) return;
				const bool bNames = Look.Dials.count("side") > 0;
				NamedSide[E.Key] = NamedSide[E.Key] || bNames;
				if (Side != 0.0)
				{
					LastStruck[E.Key] = Side < 0.0 ? -1.0 : 1.0;
					RolledSide[E.Key] = false;
				}
				else if (bNames)
				{
					RolledSide[E.Key] = true;
				}
				if (!bDialSides && Side != 0.0) Sides[E.Key] = Side < 0.0 ? -1.0 : 1.0;
				else if (bNames) Sides[E.Key] = Look.Dial("side", 1.0) < 0.0 ? -1.0 : 1.0;
			}
			else if (E.Kind == 1)
			{
				// (SeaBattle's LeaveLine under -TheaterSeaLimpLooks=1, AAirStage::Out, then FShipLooks::Out)
				if (!bLimpLooks || Gone.count(E.Key) || Ends.count(E.Key)) return;
				const auto Last = LastStrike.find(E.Key);
				const std::string Family = FamilyOf(E.Class);
				Fates::Blow Blow;
				Blow.Domain = "sea";
				Blow.Family = Family == "mv" ? std::string("ap") : Family;
				Blow.Weapon = WeaponOf(Last == LastStrike.end() ? std::string() : Last->second);
				Blow.Result = "out";
				const auto Took = Hits.find(E.Key);
				Blow.Hurt = std::clamp((Took == Hits.end() ? 0 : Took->second) * 0.25, 0.0, 1.0);
				Blow.Nerve = 0.65;
				Blow.Unit = E.Key;
				Fates::Fate Look = (bShared ? Picker : OutPicker).Choose(Blow);
				if (Look.Key.empty()) return;
				const auto Was = Sides.find(E.Key);
				ShipTrueSide::Apply(Look, Was == Sides.end() ? 0.0 : Was->second);
				if (Look.Dials.count("side")) Sides[E.Key] = Look.Dial("side", 1.0) < 0.0 ? -1.0 : 1.0;
				++Outs;
			}
			else
			{
				// (AAirStage::Sink, once, then FShipLooks::Sink: her end's side the side her looks keep, else its own dial's)
				if (!Gone.insert(E.Key).second) return;
				Fates::Blow Blow;
				Blow.Domain = "sea";
				Blow.Family = FamilyOf(E.Class);
				Blow.Weapon = "bomb";
				Blow.Result = "lost";
				Blow.How = E.What;
				Blow.Hurt = 1.0;
				Blow.Nerve = 0.65;
				Blow.Unit = E.Key;
				const Fates::Fate Look = Picker.Choose(Blow);
				if (Look.Key.empty()) return;
				Prints.push_back(PrintOf(Look));
				Ends.insert(E.Key);
				const auto Was = Sides.find(E.Key);
				EndSides.push_back({ E.Key, Was != Sides.end() ? Was->second : (Look.Dial("side", 1.0) < 0.0 ? -1.0 : 1.0) });
			}
		}
	};

	/** A hull as two ends of its middle line and the half beam round it (a capsule, seen from above). */
	struct Capsule
	{
		Vec A, B;
		double R = 0.0;
	};

	Capsule HullOf(const SeaShow::ShipOut& S)
	{
		const double H = S.Heading * Pi / 180.0;
		const Vec Along(std::sin(H), std::cos(H), 0.0);
		const double Half = std::max(0.0, S.Long * 0.5 - S.Beam * 0.5);
		Capsule C;
		C.A = Vec(S.At.X, S.At.Y, 0.0) + Along * Half;
		C.B = Vec(S.At.X, S.At.Y, 0.0) - Along * Half;
		C.R = S.Beam * 0.5;
		return C;
	}

	double PointToSegment(const Vec& P, const Vec& A, const Vec& B)
	{
		const Vec AB(B.X - A.X, B.Y - A.Y, 0.0);
		const double L2 = AB.X * AB.X + AB.Y * AB.Y;
		double U = L2 > 0.0 ? ((P.X - A.X) * AB.X + (P.Y - A.Y) * AB.Y) / L2 : 0.0;
		U = std::clamp(U, 0.0, 1.0);
		return std::hypot(P.X - (A.X + AB.X * U), P.Y - (A.Y + AB.Y * U));
	}

	bool Crosses(const Vec& A, const Vec& B, const Vec& C, const Vec& D)
	{
		auto Side = [](const Vec& P, const Vec& Q, const Vec& R) { return (Q.X - P.X) * (R.Y - P.Y) - (Q.Y - P.Y) * (R.X - P.X); };
		const double D1 = Side(A, B, C), D2 = Side(A, B, D), D3 = Side(C, D, A), D4 = Side(C, D, B);
		return ((D1 > 0) != (D2 > 0)) && ((D3 > 0) != (D4 > 0));
	}

	double SegmentToSegment(const Vec& A, const Vec& B, const Vec& C, const Vec& D)
	{
		if (Crosses(A, B, C, D)) return 0.0;
		return std::min(std::min(PointToSegment(A, C, D), PointToSegment(B, C, D)), std::min(PointToSegment(C, A, B), PointToSegment(D, A, B)));
	}

	/** How far into a hull's outline a point lies (below 0: outside it, by that much). */
	double Inside(const Vec& P, const SeaShow::ShipOut& S)
	{
		const Capsule C = HullOf(S);
		return C.R - PointToSegment(P, C.A, C.B);
	}

	const char* FxName(SeaShow::FxKind K)
	{
		switch (K)
		{
		case SeaShow::FxKind::Salvo: return "salvo";
		case SeaShow::FxKind::Splash: return "splash";
		case SeaShow::FxKind::ShellHit: return "shellhit";
		case SeaShow::FxKind::TorpedoHit: return "torpedohit";
		case SeaShow::FxKind::BombHit: return "bombhit";
		case SeaShow::FxKind::NearMiss: return "nearmiss";
		case SeaShow::FxKind::Sink: return "sink";
		case SeaShow::FxKind::LeaveLine: return "leaveline";
		case SeaShow::FxKind::Fire: return "fire";
		case SeaShow::FxKind::OilFire: return "oilfire";
		case SeaShow::FxKind::ScreenStart: return "screenstart";
		case SeaShow::FxKind::ScreenMove: return "screenmove";
		case SeaShow::FxKind::ScreenStop: return "screenstop";
		case SeaShow::FxKind::TrackStart: return "trackstart";
		case SeaShow::FxKind::TrackMove: return "trackmove";
		case SeaShow::FxKind::TrackStop: return "trackstop";
		case SeaShow::FxKind::Flak: return "flak";
		case SeaShow::FxKind::Launch: return "launch";
		case SeaShow::FxKind::LandOn: return "landon";
		case SeaShow::FxKind::PlaneDown: return "planedown";
		case SeaShow::FxKind::Ditch: return "ditch";
		case SeaShow::FxKind::Line: return "line";
		case SeaShow::FxKind::Sound: return "sound";
		case SeaShow::FxKind::Dispatch: return "dispatch";
		case SeaShow::FxKind::Gun: return "gun";
		case SeaShow::FxKind::GunStop: return "gunstop";
		case SeaShow::FxKind::GunLay: return "gunlay";
		case SeaShow::FxKind::GunOut: return "gunout";
		case SeaShow::FxKind::ShipGun: return "shipgun";
		case SeaShow::FxKind::PlaneHit: return "planehit";
		case SeaShow::FxKind::ChargeDrop: return "chargedrop";
		case SeaShow::FxKind::ChargeBurst: return "chargeburst";
		case SeaShow::FxKind::Dive: return "dive";
		case SeaShow::FxKind::Starshell: return "starshell";
		case SeaShow::FxKind::Rescue: return "rescue";
		case SeaShow::FxKind::Surrender: return "surrender";
		}
		return "?";
	}

	/** What one play of a recording saw. */
	struct Played
	{
		// (the ships the show sent down, each Sink; the slicks it drew, by the ship that laid each: one for each ship sent
		// down, more only for one given up, abandoned or struck still settling, or held afloat a prize, at the end)
		std::set<int> Sank;
		int SlicksDrawn = 0, SlicksForSunk = 0, SlicksSettling = 0, SlicksOdd = 0;
		std::string SlickOddAt;
		std::map<std::string, int> Fx;
		std::map<std::string, int> Sounds;
		double WorstFrameMs = 0.0, TotalMs = 0.0;
		std::vector<double> FrameMs;
		long Frames = 0;
		// the test's own eye on what the show drew
		int SameLineTouching = 0, OtherTouching = 0, TouchingFrames = 0;
		std::string SameLineFirst;
		std::map<std::pair<int, int>, std::pair<double, int>> TouchPairs; // first time, frames
		int SplashOnHull = 0, HitsOff = 0, HitsOnGone = 0, SalvosFromOut = 0;
		int ScreenStray = 0, TrackStray = 0, FireStray = 0;
		double MostPop = 0.0, MostPlanePop = 0.0;
		std::string PlanePopAt;
		int PlanesUnder = 0;
		int MostTorps = 0;
		int LineOff = 0, LineOffEnd = 0;
		std::string LineOffFirst;
		double HeelOut = 0.0;
		double MostPitch[3] = { 0.0, 0.0, 0.0 }, MostHeave[3] = { 0.0, 0.0, 0.0 }; // the ride on the sea: under 145 m, to 215 m, over
		double MostBoatAngle = 0.0, MostBoatKeel = 0.0; // a convoy's boats (ruling 241): their angle and the deepest keel drawn
		int BoatOdd = 0;                                // boat-frames with no state or a keel above the sea
		int BoatSwings = 0;                             // a boat's angle swinging 4 degrees one way or the other (a dive is two: down, level)
		std::map<int, std::pair<double, int>> BoatSwing; // by boat: the last extreme of her angle, which way it is going (+1, -1, 0)
		std::map<int, int> SwingsOf, PieceOf;            // by boat: her swings, and her piece
		// (her angle from one of the show's steps to the next: the most it moved in one, where, and each boat's last angle and
		// when; a steady depth told passed, the most, where, and the way the battle's depth last went, by piece: +1 down)
		double MostAngleStep = 0.0, MostPass = 0.0;
		std::string AngleStepAt, PassAt;
		std::map<int, std::pair<double, double>> LastAngle;
		// (a boat attacked where the battle has her: at each depth charge thrown at her, and each hit booked on her, whose drop
		// the battle laid within its lethal reach of her own place, how far the show draws her from that place, the most and
		// where; and how many were judged)
		int AttacksJudged = 0;
		double MostAttackOff = 0.0;
		std::string AttackOffAt;
		int ChargesOffBoat = 0;                         // depth charges booked on a boat that burst out of her reach
		int ChargesListedOdd = 0, MostChargesListed = 0; // U1 (the view under the water): ChargesDown's list, charges burst or above the sea
		// A boat's deck gun and a merchant's gun (the convoy battle's "gun"): the rounds each class fired; those no view the
		// show had told her gun for, those on another piece than the one told, those of another bore than the one told (or,
		// none told, of no deck gun's); a boat's fired under or awash; the bores each piece fired; the frames a boat's gun
		// was told while she was under or awash (held: no round); the small columns thrown, and those over a deck gun's 140 mm;
		// the shell hits drawn on each piece, and those on a boat under.
		int DeckRounds = 0, MerchantRounds = 0, GunRoundsUntold = 0, GunRoundsOff = 0, GunRoundsOdd = 0, DeckRoundsUnder = 0;
		std::map<int, std::set<long>> GunBores;
		std::map<int, long> GunHeld;
		int SmallSplashes = 0, SmallSplashesOdd = 0, HitsUnder = 0;
		std::map<int, std::vector<double>> ShellHitsAt;
		// (and each such round against its gun's own arc and lay: fired at a bearing outside the arc its mount turns
		// through, or off the bearing its gun was trained to; a merchant's from the other of her two guns than the one that
		// bears; her bow and her stern guns' rounds; the frames a boat's gun was told on a ship in her blind arc while she was
		// up, her casing clear (held: no round); the rounds each piece fired on each piece)
		int GunRoundsOutOfArc = 0, GunRoundsUnlaid = 0, MerchantRoundsWrongGun = 0, MerchantBowRounds = 0, MerchantSternRounds = 0;
		std::map<int, long> GunBlind;
		std::map<std::pair<int, int>, int> GunRoundsOn;
		// (the rounds that carry a hit told, sea:gunHit, fired its flight before it to land as it is told: those whose gun
		// was off its lay or the target outside its arc as they went, fired as it lay because the hit came to be known too
		// late for it to come round; and each piece's rounds, when fired and when each falls, the show's own Until)
		int GunRoundsTold = 0, GunRoundsHasty = 0;
		std::map<int, std::vector<std::tuple<double, double, int>>> RoundsOf; // (fired, falls, on the piece)
		// (whether each piece had a ship hidden from the player, as it changed: no round of hers is shown then)
		std::map<int, std::vector<std::pair<double, bool>>> HiddenAt;
		// (whether each piece had a ship up, afloat in the line and, a boat, her casing clear, as it changed: a gun's hit
		// told on her while she is up is drawn as told)
		std::map<int, std::vector<std::pair<double, bool>>> UpAt;
		// (the looks of the hits on a boat, as the scene keeps them: lit by each hit on her, put out every frame she is told
		// down or under; the boat-frames under with a look lit in the last 140 s still burning on her)
		std::map<int, double> LooksLitAt, LooksOutAt;
		long LooksUnder = 0;
		// Enemy boats the player has not found (SetMine, the views' "me"): what the show hid, and anything of hers out while
		// it did; against the recording's own finds (FindsOf): shown before anything could find her, hidden while held.
		int EnemyBoats = 0;
		long UnseenFrames = 0;
		int Reveals = 0, Hides = 0;
		int WrongHidden = 0, HiddenOut = 0, HiddenMarks = 0; // hidden and not an enemy boat; hidden out of the fight; with a wake or smoke
		int HitsUnseen = 0, GunsUnseen = 0, HeardUnseen = 0; // a blow on her, a gun of hers, a cue of hers, while hidden
		int HeldHidden = 0, ShownUnfound = 0;                // hidden while an escort held her; shown before anything could find her
		int ShownStale = 0;                                  // shown under, with nothing finding her for FoundFor and more
		std::string HeldHiddenFirst, ShownUnfoundFirst, ShownStaleFirst;
		std::map<int, double> UnderSince, BlowAt;            // by key: under since (the show's BoatUnder), and the last blow on her
		std::map<int, bool> WasShown;                        // by key: shown in the frame before
		struct Sighting
		{
			double T = 0.0;
			int Key = 0;
			bool bShown = false;
		};
		std::vector<Sighting> Sightings;                     // each change of a ship's bShown (and a ship first drawn hidden)
		// where ships went down (Brian, 22 November 05:32Z): men in the water and wreckage never inside a ship, no man popping
		int MenInHull = 0, FloatsInHull = 0;
		std::string MenInHullFirst;
		double MostManPop = 0.0;
		std::string ManPopAt;
		int MostMenSeen = 0, MostFloatsSeen = 0;
		// A boat that strikes (sea:surrender): her men on her casing (Show::Hands), off it or under the sea, in another hull or
		// in her own conning tower, the most a man of hers moved in a frame beyond his pace, the farthest one moved going over
		// (his last place on her casing to his first in the water); frames a gun was laid and firing on her once she had
		// struck; a prize's Down moving after she was taken, and a prize gone.
		std::map<int, double> StruckAt;                      // by key: when the show told her striking (FxKind::Surrender)
		std::map<int, std::pair<Vec, int>> LastHand;         // by man: where he was, and the frame
		std::map<int, double> PrizeDown;                     // by key: her Down as she was taken
		int HandFrames = 0, MostHands = 0, HandsOff = 0, HandsUnder = 0, HandsInHull = 0, HandsInTower = 0, HandsAtGun = 0, HandsUp = 0, Swaps = 0;
		int FiredOnStruck = 0, PrizeDownMoved = 0, PrizesGone = 0;
		double MostHandPop = 0.0, HandSwapWorst = 0.0;
		std::string HandsOffFirst, HandPopAt;
		// (her men standing too close to another of hers; a man of her crew first seen off her casing, tower and bridge; any
		// man on her or in her hatches long after she was sent down (her Sink, struck: by key, when); her captor's whaler or
		// a man in it in a hull, and each whaler's first height and when it reached the sea)
		std::map<int, double> SentDownAt;
		// (the dramatic moments, items 10 and 11: each frame's print of what the show drew; the oil leaks it kept; when each
		// ship was seen going down; each hit's side as the show gave it, against the ship it struck as she was drawn; the holes
		// owed, a torpedo's or a heavy shell's that struck; and every salvo of the big guns, for their smoke's count)
		std::vector<uint64_t> Prints;
		std::vector<SeaShow::OilLeak> Leaks;
		std::map<int, double> SankSeen;
		int SidesGiven = 0, SidesNone = 0, SidesNoShip = 0, SidesBent = 0, SidesDrawnOdd = 0, TorpSides = 0, TorpOffSide = 0, TorpNoSide = 0;
		std::map<std::string, int> SidesBy, HolesOwed;
		std::string SideOddAt;
		struct BigSalvo
		{
			double T = 0.0, Calibre = 0.0;
			std::string What;
		};
		std::vector<BigSalvo> BigSalvos;
		double EndShown = 0.0;
		std::vector<LookEv> LookEvs;     // (what the scene hands its ships' looks, in turn)
		std::map<int, std::string> ClassSeen;
		std::map<int, std::string> SinkEnd;                       // by key: each Sink's way and the stage's end for her ("way/end")
		std::set<int> HandSeen;
		std::map<int, std::pair<double, double>> WhalerLowered;  // by whaler: its first Z, the time first seen
		std::map<int, double> WhalerAfloat;                       // by whaler: seconds from first seen to the sea
		int HandsCrowded = 0, HandsFirstOff = 0, HandsLate = 0, WhalerInHull = 0, OarsInHull = 0, WhalersSeen = 0, MostInWhaler = 0;
		// (every man ever on a struck boat's casing or in a captor's whaler; a struck boat's men in the water, and of them any
		// never seen on her first; her captor's party, and of them any first seen out of his whaler without having sat in it;
		// how many were in the whaler the last frame it was drawn)
		std::set<int> HandEver, InWhalerEver, StruckMen, PartySeen;
		int MenNotFromDeck = 0, PartyNotFromWhaler = 0, LastInWhaler = -1;
		std::string NotFromDeckFirst, PartyOffFirst;
		double CrowdLeast = 99.0, HandsLateMost = 0.0, WhalerWorst = -99.0;
		std::string CrowdFirst, FirstOffFirst, WhalerInFirst;
		int SinkingAhead = 0;
		// (a ship going down, by key: where and when she began to, how far she has run since in her first 20 s, whether she is
		// a wreck and has lain still yet; and of those broken in two, blown up or rolled over, the farthest run in lengths of her own)
		struct Going { Vec From; double At = 0.0, Ran = 0.0; bool bWreck = false, bLay = false; };
		std::map<int, Going> GoingDown;
		double RanMost = 0.0;
		std::string RanMostWho;
		int Broken = 0, LateToLie = 0, UpAgain = 0, WaveOnWreck = 0;
		std::map<int, Vec> EndAt;  // each ship afloat at the end, by key
		std::string EndWords;
		SeaShow::Checks Check;
		ShipGuns::Tally Guns;                 // L9: the ships' anti-aircraft guns' own count
		std::set<int> OpenStreams;            // streams fired and not yet stopped
		int StreamsOpenAtEnd = 0, PlanesUpAtEnd = 0;
		int ColumnsPeak = 0, ColumnsMost = 0, ColumnsGiven = 0, ColumnsRefused = 0;
		Vec Wind;
		double SeaState = 0.0;
		double ContactAt = -1.0;
		// Torpedoes and the ships of their own side (Brian, 25 November 12:52Z: "the friendly ships would pass though right in
		// front of torpedoes"). (a) As each track starts, its line from where it starts to where its run ends, as the show
		// fired it (TrackStart's At to its Aim), against every ship of its side drawn then (her hull's capsule; the ship
		// whose tubes it left apart, it starting in her): the tracks checked, the least any line clears a hull by beyond her
		// half beam (and where), and the tracks passing within the show's TrackClear of one (2 m given for the step it was
		// fired on against the moment drawn). (b) Over every track's whole run, its head's nearest pass to each ship of its
		// side (the ship it left apart until its head is 2 m out of her hull): the least (and where), and the passes through a
		// hull as (track, ship) pairs: through a ship of its own piece (the ship it left or her mates: the scene's own, the
		// rules keeping a piece's ships out of other pieces' salvos only); through another piece's ship lying in the salvo's
		// water ahead of its heads as the battle has them (the rules keep her out of it where their switch is on: the rules'
		// side where it is off); through one anywhere else (out of the salvo's water, behind its heads, past its aim before
		// the battle's moment: the scene's own, the rules keeping no ship out of there); and running on past its aim and the
		// battle's moment (the scene's own water). The tracks start out of the hull of the ship whose tubes they left: the
		// least any line as fired clears her own hull by, too.
		int TracksChecked = 0, TracksFoul = 0;
		double LeastLaunch = 1e9, LeastPass = 1e9, LeastOwnLaunch = 1e9;
		std::string LeastLaunchAt, LeastPassAt, ThroughFirst, ThroughFirstOwn, ThroughFirstWater, ThroughFirstScene, ThroughFirstRunOn;
		std::set<std::pair<int, int>> ThroughWater, ThroughScene, ThroughRunOn, ThroughOwn, CloseShips;
		std::set<int> OutOfHer; // tracks whose head has come 2 m clear of the hull of the ship it left
		std::map<int, int> LeftShip; // by track: the ship whose tubes it left (-1: from its salvo's firing point)
		// Each salvo's water as the recording tells it (the naval rules' own-water switch's, Q3): the piece, when told, the
		// run's seconds, the firing point (the event's place, else the piece's between its views), the aim, the leader's
		// half beam there (its piece's ships' class, as its first track starts; below 0 not yet) and their length, the field's
		// torp.radius. By track, its salvo's (the launching piece's last told at or before it starts; -1 none).
		struct Water
		{
			int Piece = -1;
			double T = 0.0, Running = 75.0;
			Vec P, Aim;
			double Half = -1.0, Long = -1.0, Radius = 800.0;
		};
		std::vector<Water> Waters;
		std::map<int, int> TrackWater;
		// Where each track starts: from the ship it left, within StartNear of her hull (her side or her bow tubes); from its
		// salvo's firing point, in that salvo's water and at the point (within PointNear beyond the length of its piece's
		// ships: never put out ahead in the water). The tracks checked so, those starting away from either (and the first),
		// the farthest any started from the hull of the ship it left (metres beyond her half beam), and from its salvo's
		// firing point (metres).
		int StartsChecked = 0, StartsAway = 0, StartsFromPoint = 0;
		double MostStartOff = 0.0, MostPointOff = 0.0;
		std::string StartAwayFirst;
		// (c) Each torpedo hit drawn: the battle's hits in order (their moments, the launching piece and the piece struck, and
		// a third of the run of the salvo each came from: the least its track has run; each drawn once, those at one moment
		// taken as a set, the one of the stopped track's piece and the struck ship's), those drawn ending a running track at her
		// side in the same frame (its TrackStop at the hit), the latest a hit was drawn after its moment, and the farthest a
		// track's head lay from her side the frame before it ended there. Each hit's track: one not running the frame before
		// (begun in the hit's own frame, its jump then from where it started), one of another piece than the battle's hit
		// came from (or of no piece known: the scene would show the wrong ships scoring it), one that had run less than a
		// third of its salvo's run, one whose jump to her side went through a hull of its own side; each jump in order
		// (against the show's own measure of the jump the track as fired at the battle's moment would have made, its shadow),
		// and the youngest a hit's track was.
		struct DueHit
		{
			double T = 0.0, Floor = 0.0;
			int From = -1, Unit = -1;
			bool bDrawn = false;
		};
		std::vector<DueHit> TorpHitsDue;
		size_t TorpHitsDrawn = 0;
		int HitsEndingTrack = 0, HitsTrackNew = 0, HitsTrackYoung = 0, HitPathsFoul = 0, HitsTrackOtherPiece = 0;
		double MostHitLate = 0.0, MostHitJump = 0.0, LeastHitAge = 1e9;
		std::string LeastHitAgeAt, HitFirstOdd;
		std::vector<double> HitJumps;
		std::map<int, Vec> HeadWas;   // by track: its head drawn the frame before
		std::map<int, Vec> TrackFrom; // by track: where it started
		std::map<int, double> TrackBorn; // by track: the moment drawn it started
		std::map<int, int> TrackSide;
		std::map<int, int> TrackPiece; // by track: the piece that fired it (TorpOut's, the first time it is drawn)
	};

	/** How near the hull of the ship whose tubes it left a track starts at the most (metres beyond her half beam: the show
	 * starts it 4 m clear of her side, and a frame's way). */
	constexpr double StartNear = 10.0; // (the check's words say it: keep them as one)

	/** How far from its salvo's firing point a track fired from there starts at the most (metres beyond the length of its
	 * piece's ships: the show starts it at the point, its tubes 4 m apart across its way, or 4 m clear of the side or bow of
	 * a ship of the piece lying at the point, and a frame's way). */
	constexpr double PointNear = 40.0; // (the check's words say it: keep them as one)

	/** Whether a point lies in a salvo's water as the naval rules lay it (Q3: the fan from its firing point, Half wide
	 * there, to the run's radius either side of the aim; Pad metres round it); Along, how far along it lies from the point
	 * toward the aim. */
	bool InSalvoWater(const Played::Water& W, const Vec& Q, double Pad, double& Along)
	{
		const double Half = W.Half >= 0.0 ? W.Half : 5.0, Radius = std::max(W.Radius, Half);
		const Vec Axis(W.Aim.X - W.P.X, W.Aim.Y - W.P.Y, 0.0);
		const double Long = Flat(Axis);
		const Vec D(Q.X - W.P.X, Q.Y - W.P.Y, 0.0);
		if (Long < 1.0)
		{
			Along = 0.0;
			return Flat(D) <= Radius + Pad;
		}
		const double UX = Axis.X / Long, UY = Axis.Y / Long;
		Along = D.X * UX + D.Y * UY;
		const double Across = std::fabs(D.X * UY - D.Y * UX);
		if (Along < -Pad || Along > Long + Pad) return false;
		return Across <= Half + (Radius - Half) * std::clamp(Along / Long, 0.0, 1.0) + Pad;
	}

	/** Whether a ship lies in a salvo's water short of its aim and ahead of its heads as the battle has them at T (a front
	 * across the water from its firing point to the aim in the run's time; her bow, middle or stern, her half beam round
	 * each): where the rules' switch keeps her out until the heads have passed. */
	bool InWaterAhead(const Played::Water& W, const SeaShow::ShipOut& S, double T)
	{
		const double Front = Flat(Vec(W.Aim.X - W.P.X, W.Aim.Y - W.P.Y, 0.0)) * std::clamp((T - W.T) / std::max(1.0, W.Running), 0.0, 1.0);
		const double H = S.Heading * Pi / 180.0;
		const Vec Along(std::sin(H), std::cos(H), 0.0);
		for (const double End : { -0.5, 0.0, 0.5 })
		{
			const Vec Q(S.At.X + Along.X * S.Long * End, S.At.Y + Along.Y * S.Long * End, 0.0);
			double S0 = 0.0;
			if (InSalvoWater(W, Q, S.Beam * 0.5, S0) && S0 >= Front - S.Beam * 0.5) return true;
		}
		return false;
	}

	/** What the battle told that finds each enemy boat of the player (Mine), read from the recording alone, as the rule has
	 * it (SeaShow::Show::SetMine) and not as the show keeps it: when anything could first have found her (a contact, a blow,
	 * aircraft on her, guns laid on her or hers, forced up, given up or gone); the spans an escort of the other side held
	 * her (the views' heard where her view, as the show has it when each event plays, gives it; else each escort's contact
	 * from its gain to its loss, its end or hers, or her view beginning to say heard, however long it goes without an
	 * attack: the battle closes every contact so; only one that has made an ahead-thrown run on her, which sends no loss,
	 * ends FoundFor after its last attack);
	 * every moment the rule may count FoundFor on from (each find, each loss and each span's end, as late as each can come:
	 * aircraft over their run, a booked charge still sinking to her); and when she was given up (in sight to her end). */
	struct Finds
	{
		std::map<int, double> First;                                // by boat piece
		std::map<int, std::vector<std::pair<double, double>>> Held; // by boat piece
		std::map<int, std::vector<double>> Found;                   // by boat piece, in order
		std::map<int, double> Given;                                // by boat piece
	};

	Finds FindsOf(const SeaFeed::Recording& Rec, int Mine)
	{
		Finds Out;
		if (Mine < 0 || Rec.Views.empty()) return Out;
		const double For = SeaShow::Show::FoundFor;
		const SeaShow::Field& Board = Rec.Board;
		std::map<int, int> Sides;
		std::map<int, std::string> Classes;
		for (const SeaFeed::Frame& F : Rec.Views)
		{
			for (const SeaShow::Piece& P : F.Pieces)
			{
				Sides[P.Id] = P.Side;
				Classes[P.Id] = P.Class;
			}
		}
		auto Enemy = [&](int Id) { return Id >= 0 && Classes.count(Id) && Classes[Id] == "ss" && Sides[Id] != Mine; };
		auto Note = [&Out, &Enemy](int Id, double T)
		{
			if (!Enemy(Id)) return;
			auto It = Out.First.find(Id);
			if (It == Out.First.end() || T < It->second) Out.First[Id] = T;
			Out.Found[Id].push_back(T);
		};
		// (a moment the rule may count FoundFor on from that finds nothing first: a loss, the end of a run over her)
		auto Later = [&Out, &Enemy](int Id, double T)
		{
			if (Enemy(Id)) Out.Found[Id].push_back(T);
		};
		struct HeldSpan
		{
			double Since = 0.0, Word = 0.0; // held since, and its last word on her (a gain, or its charges on her)
			bool bAhead = false;            // an ahead-thrown run of its on her since its gain (no loss told after one)
		};
		using Spans = std::map<std::pair<int, int>, HeldSpan>; // (escort, boat)
		Spans Open;
		auto Close = [&Out, &Open](Spans::iterator It, double T)
		{
			Out.Held[It->first.second].push_back({ It->second.Since, T });
			Out.Found[It->first.second].push_back(T);
			return Open.erase(It);
		};
		// (one that has made an ahead-thrown run on her, with no word since its last attack for FoundFor, has held her its
		// while; any other holds her until its loss, its end or hers)
		auto Expire = [&Open, &Close, For](double T)
		{
			for (auto It = Open.begin(); It != Open.end();)
				It = It->second.bAhead && It->second.Word + For < T ? Close(It, It->second.Word + For) : std::next(It);
		};
		std::map<int, std::vector<std::pair<double, double>>> Drops; // escort: its patterns, dropped when and burst by when at the latest
		std::map<int, double> HeardSince;                            // boat: held by her heard since
		std::map<int, bool> HeardWas;                                // by piece: whether its view said heard, as of the view before
		for (const SeaFeed::Frame& F : Rec.Views)
		{
			const double T = F.Head.T;
			std::map<int, const SeaShow::Piece*> Here;
			std::map<int, bool> HeardNow;
			for (const SeaShow::Piece& P : F.Pieces)
			{
				if (P.Ships > 0) Here[P.Id] = &P;
				HeardNow[P.Id] = P.bHeard;
			}
			// (her view as the show has it when an event of this view plays: this view at its own moment, else the one before)
			auto ByHeard = [&HeardNow, &HeardWas, T](const SeaShow::Event& E, int Boat)
			{
				const std::map<int, bool>& As = E.T >= T - 1e-6 ? HeardNow : HeardWas;
				const auto It = As.find(Boat);
				return It != As.end() && It->second;
			};
			for (const SeaShow::Event& E : F.Events)
			{
				Expire(E.T);
				const bool bFoe = Sides.count(E.Unit) && Enemy(E.On) && Sides[E.Unit] != Sides[E.On];
				if (E.What == "sea:depthCharge" && E.Kind != "ahead")
				{
					// (its charges set where the battle says, else as deep as they go; at least 3 m/s over the spread)
					const double Set = E.Set >= 0.0 ? E.Set : Board.CrushKeel;
					const double Sinks = E.Sinking >= 0.0 ? E.Sinking : Set / std::max(0.5, Board.ChargeSink);
					Drops[E.Unit].push_back({ E.T, E.T + (E.Spread > 0.0 ? E.Spread : 120.0) / 3.0 + Sinks });
				}
				if (E.What == "sea:sonar" && E.Kind != "bearing" && bFoe)
				{
					auto It = Open.find(std::make_pair(E.Unit, E.On));
					// (a loss lets go of what this escort's events held, whichever way she is held as it is told)
					if (!E.Lost.empty())
					{
						Later(E.On, E.T);
						if (It != Open.end()) Close(It, E.T);
						continue;
					}
					Note(E.On, E.T);
					if (ByHeard(E, E.On)) continue;
					if (It == Open.end()) Open[std::make_pair(E.Unit, E.On)] = { E.T, E.T, false };
					else It->second = { It->second.Since, E.T, false };
				}
				else if (E.What == "sea:sunk")
				{
					Note(E.Unit, E.T);
					for (auto It = Open.begin(); It != Open.end();)
						It = It->first.first == E.Unit || It->first.second == E.Unit ? Close(It, E.T) : std::next(It);
				}
				else if (E.What == "sea:surrender")
				{
					Note(E.Unit, E.T);
					if (Enemy(E.Unit) && !Out.Given.count(E.Unit)) Out.Given[E.Unit] = E.T;
				}
				else if (E.What == "sea:abandon" || E.What == "sea:torpedoHit")
					Note(E.Unit, E.T);
				else if (E.What == "sea:depthChargeHit")
				{
					Note(E.Unit, E.T);
					// (its blow is the one of that escort's charges bursting nearest: one of a pattern dropped up to two
					// minutes before bursts at its own time, as late as it can sink)
					double Due = E.T;
					const auto Of = Drops.find(E.From);
					if (Of != Drops.end())
					{
						for (const auto& Drop : Of->second)
							if (E.T - Drop.first <= 120.0 + 1e-6) Due = std::max(Due, Drop.second);
					}
					Later(E.Unit, Due);
				}
				else if (E.What == "sea:air")
				{
					// (the aircraft have her over their run as the show flies it, and their blow comes at its end)
					Note(E.Unit, E.T);
					Later(E.Unit, E.T + std::clamp(E.Running > 0.0 ? E.Running : 8.0, 4.0, 60.0));
				}
				else if (E.What == "ability" && E.Key == "strike")
				{
					// (a carrier's strike on her: its blow comes as it lands, its windup on and its run in)
					Note(E.Target, E.T);
					Later(E.Target, E.T + Board.StrikeWindup + 60.0);
				}
				else if (E.What == "sea:gunHit")
				{
					Note(E.Unit, E.T);
					Note(E.From, E.T);
				}
				else if (E.What == "sea:dive" && E.Why == "forced")
					Note(E.Unit, E.T);
				else if (E.What == "sea:depthCharge" && bFoe)
				{
					Note(E.On, E.T);
					// (an escort holding her by its events has word of her in its attack; after an ahead-thrown run its
					// hold ends FoundFor after its last attack, unless it tells more)
					auto It = Open.find(std::make_pair(E.Unit, E.On));
					if (It != Open.end()) It->second = { It->second.Since, E.T, It->second.bAhead || E.Kind == "ahead" };
				}
			}
			Expire(T);
			// (an escort, or the boat, gone from the fight lets the contact go; and her view beginning to say heard lets go
			// of what the escorts' events held, as the show's Hunt does)
			for (auto It = Open.begin(); It != Open.end();)
			{
				const auto Says = HeardNow.find(It->first.second);
				const bool bSays = Says != HeardNow.end() && Says->second;
				It = !Here.count(It->first.first) || !Here.count(It->first.second) || bSays ? Close(It, T) : std::next(It);
			}
			for (const SeaShow::Piece& P : F.Pieces)
			{
				if (P.Engaged >= 0)
				{
					Note(P.Id, T);
					Note(P.Engaged, T);
				}
				// (a deck gun laid: hers on a ship of his, or a ship of his, an escort's or an armed merchant's, on her)
				if (P.GunOn >= 0)
				{
					Note(P.Id, T);
					Note(P.GunOn, T);
				}
				if (!Enemy(P.Id) || !P.bHeard) continue;
				bool bHeld = false;
				for (const int By : P.Heard)
				{
					auto Es = Here.find(By);
					if (Es == Here.end() || Es->second->Side == P.Side) continue;
					if (Es->second->EchoOn == P.Id && Es->second->EchoKind == "bearing") continue;
					bHeld = P.Ships > 0;
					break;
				}
				auto Since = HeardSince.find(P.Id);
				if (bHeld && Since == HeardSince.end())
				{
					HeardSince[P.Id] = T;
					Note(P.Id, T);
				}
				else if (!bHeld && Since != HeardSince.end())
				{
					Out.Held[P.Id].push_back({ Since->second, T });
					Later(P.Id, T);
					HeardSince.erase(Since);
				}
			}
			HeardWas = HeardNow;
		}
		const double EndT = Rec.Views.back().Head.T;
		Expire(EndT);
		for (auto It = Open.begin(); It != Open.end();) It = Close(It, EndT);
		for (const auto& Pair : HeardSince) Out.Held[Pair.first].push_back({ Pair.second, EndT });
		for (auto& Pair : Out.Found) std::sort(Pair.second.begin(), Pair.second.end());
		return Out;
	}

	Played Play(const SeaFeed::Recording& Rec, double Fps, std::ofstream* Track, int Mine, bool bLeaks = true)
	{
		Played Out;
		{
			// (each hit, by its moment, with a third of the run of the salvo it came from: the launching piece's last told at or
			// before it)
			std::vector<std::tuple<double, int, int>> Hits; // (its moment, the launching piece, the piece struck)
			std::vector<std::tuple<double, int, double>> Salvos;
			for (const SeaFeed::Frame& Told : Rec.Views)
				for (const SeaShow::Event& E : Told.Events)
				{
					if (E.What == "sea:torpedoHit") Hits.push_back({ E.T, E.From, E.Unit });
					else if (E.What == "sea:torpedo") Salvos.push_back({ E.T, E.Unit, E.Running > 0.0 ? E.Running : Rec.Board.TorpTravel });
				}
			std::sort(Hits.begin(), Hits.end());
			// (and each salvo's water: from the event's place, else the launching piece's between its views then)
			for (const SeaFeed::Frame& Told : Rec.Views)
				for (const SeaShow::Event& E : Told.Events)
				{
					if (E.What != "sea:torpedo" || E.Unit < 0) continue;
					Played::Water W;
					W.Piece = E.Unit;
					W.T = E.T;
					W.Running = E.Running > 0.0 ? E.Running : Rec.Board.TorpTravel;
					W.Radius = Rec.Board.TorpRadius;
					if (E.bAt) W.P = Vec(E.X, E.Y, 0.0);
					else
					{
						const SeaShow::Piece* A = nullptr;
						const SeaShow::Piece* B = nullptr;
						double TA = 0.0, TB = 0.0;
						for (const SeaFeed::Frame& V : Rec.Views)
						{
							const SeaShow::Piece* Here = nullptr;
							for (const SeaShow::Piece& Q : V.Pieces)
								if (Q.Id == E.Unit) Here = &Q;
							if (!Here) continue;
							if (V.Head.T <= E.T + 1e-9) { A = Here; TA = V.Head.T; }
							else { B = Here; TB = V.Head.T; break; }
						}
						if (!A) continue;
						const double Fr = B && TB > TA ? std::clamp((E.T - TA) / (TB - TA), 0.0, 1.0) : 0.0;
						W.P = Vec(A->X + ((B ? B->X : A->X) - A->X) * Fr, A->Y + ((B ? B->Y : A->Y) - A->Y) * Fr, 0.0);
					}
					W.Aim = E.bAim ? Vec(E.AimX, E.AimY, 0.0) : W.P;
					Out.Waters.push_back(W);
				}
			std::stable_sort(Out.Waters.begin(), Out.Waters.end(), [](const Played::Water& L, const Played::Water& R) { return L.T < R.T; });
			for (const auto& Hit : Hits)
			{
				double Run = Rec.Board.TorpTravel;
				for (const auto& Salvo : Salvos)
					if (std::get<1>(Salvo) == std::get<1>(Hit) && std::get<0>(Salvo) <= std::get<0>(Hit) + 1e-9) Run = std::get<2>(Salvo);
				Played::DueHit Due;
				Due.T = std::get<0>(Hit);
				Due.From = std::get<1>(Hit);
				Due.Unit = std::get<2>(Hit);
				Due.Floor = Run / 3.0;
				Out.TorpHitsDue.push_back(Due);
			}
		}
		SeaShow::Show Show(Rec.Seed ? Rec.Seed : 239);
		Show.bKeepLeaks = bLeaks; // (the dramatic moments' item 10: kept by default, as the game keeps them)
		Show.SetField(Rec.Board);
		// (the player's side as the game takes it, ASeaBattle::OpenOn: an enemy boat drawn only once found)
		Show.SetMine(Mine);
		const Finds Oracle = FindsOf(Rec, Mine);
		const double Mid = Rec.Board.Size * 0.5;
		Show.Eye = Vec(Mid, Mid - 3000.0, 900.0);

		size_t Taken = 0;
		auto TakeNext = [&]()
		{
			const SeaFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
		};
		// The game holds one view in hand ahead of what it shows, so the picture between views has somewhere to go.
		TakeNext();
		if (Taken < Rec.Views.size()) TakeNext();

		std::map<int, Vec> Last;
		std::map<int, double> LastSpeed;
		std::map<int, Vec> LastPlane;
		std::vector<Vec> LastMan;   // by key (the show's men are numbered from 1)
		std::vector<long> LastManFrame;
		std::vector<SeaShow::Swim> LastManDoing;
		double NextWreckLook = 0.0;
		std::set<int> ScreensOpen, TracksOpen;
		const double Dt = 1.0 / Fps;
		double T = Rec.Views.front().Head.T;
		const double EndT = Rec.Views.back().Head.T;
		double NextSample = T;
		size_t Seen = 0; // the last view at or before the shown time
		size_t GunView = 0, GunViewBefore = 0; // the same, and a step before it (a boat's or a merchant's gun, below)
		// (the hits the recording tells of each piece's gun, sea:gunHit: when, and on which piece; a round of hers that falls
		// as one of them is told carries it)
		std::map<int, std::vector<std::pair<double, int>>> HitsBy;
		for (const SeaFeed::Frame& Told : Rec.Views)
			for (const SeaShow::Event& Hit : Told.Events)
				if (Hit.What == "sea:gunHit" && Hit.From >= 0 && Hit.Unit >= 0) HitsBy[Hit.From].push_back({ Hit.T, Hit.Unit });
		// (a boat attacked where the battle has her, the review of 24 November, the second: each sea:depthCharge thrown at her
		// whose drop the battle laid within its lethal reach of her own place, and each sea:depthChargeHit booked on her of
		// such a drop of that escort's; when, her piece, and the battle's place for her then, between its views)
		struct AtBoat
		{
			double T = 0.0;
			int Piece = -1;
			double X = 0.0, Y = 0.0;
			std::string What;
		};
		std::vector<AtBoat> Attacks;
		{
			auto PlaceAt = [&Rec](int Id, double When, double& OutX, double& OutY)
			{
				const SeaShow::Piece* A = nullptr;
				const SeaShow::Piece* B = nullptr;
				double TA = 0.0, TB = 0.0;
				for (const SeaFeed::Frame& V : Rec.Views)
				{
					const SeaShow::Piece* Here = nullptr;
					for (const SeaShow::Piece& Q : V.Pieces)
						if (Q.Id == Id) Here = &Q;
					if (!Here) continue;
					if (V.Head.T <= When + 1e-9) { A = Here; TA = V.Head.T; }
					else { B = Here; TB = V.Head.T; break; }
				}
				if (!A) return false;
				const double Fr = B && TB > TA ? std::clamp((When - TA) / (TB - TA), 0.0, 1.0) : 0.0;
				OutX = A->X + ((B ? B->X : A->X) - A->X) * Fr;
				OutY = A->Y + ((B ? B->Y : A->Y) - A->Y) * Fr;
				return true;
			};
			std::map<std::pair<int, int>, bool> DropAtHer; // (by escort and boat: her last drop on her lay within its reach of her)
			for (const SeaFeed::Frame& V : Rec.Views)
			{
				for (const SeaShow::Event& E : V.Events)
				{
					AtBoat A;
					A.T = E.T;
					if (E.What == "sea:depthCharge" && E.On >= 0 && E.bAt)
					{
						double X = 0.0, Y = 0.0;
						const bool bAtHer = PlaceAt(E.On, E.T, X, Y) && std::hypot(E.X - X, E.Y - Y) <= Rec.Board.ChargeLethal;
						DropAtHer[{ E.Unit, E.On }] = bAtHer;
						if (!bAtHer) continue;
						A.Piece = E.On;
						A.X = X;
						A.Y = Y;
						A.What = E.Kind == "ahead" ? "ahead" : "pattern";
						Attacks.push_back(A);
					}
					else if (E.What == "sea:depthChargeHit" && E.Unit >= 0)
					{
						const auto Drop = DropAtHer.find({ E.From, E.Unit });
						if (Drop == DropAtHer.end() || !Drop->second || !PlaceAt(E.Unit, E.T, A.X, A.Y)) continue;
						A.Piece = E.Unit;
						A.What = "hit";
						Attacks.push_back(A);
					}
				}
			}
			std::sort(Attacks.begin(), Attacks.end(), [](const AtBoat& L, const AtBoat& R) { return L.T < R.T; });
		}
		size_t NextAttack = 0;
		// (each boat's keel as each view tells it, by piece, and the way it last went by then: +1 down, -1 up)
		std::vector<std::map<int, double>> KeelAt(Rec.Views.size());
		std::vector<std::map<int, int>> KeelWay(Rec.Views.size());
		{
			std::map<int, int> Way;
			for (size_t I = 0; I < Rec.Views.size(); ++I)
			{
				for (const SeaShow::Piece& Q : Rec.Views[I].Pieces)
				{
					if (Q.Keel < 0.0) continue;
					KeelAt[I][Q.Id] = Q.Keel;
					if (I == 0) continue;
					const auto Was = KeelAt[I - 1].find(Q.Id);
					if (Was != KeelAt[I - 1].end() && std::fabs(Q.Keel - Was->second) > 1e-9) Way[Q.Id] = Q.Keel > Was->second ? 1 : -1;
				}
				KeelWay[I] = Way;
			}
		}
		while (true)
		{
			const auto F0 = std::chrono::steady_clock::now();
			Show.Advance(T);
			const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - F0).count();
			Out.WorstFrameMs = std::max(Out.WorstFrameMs, Ms);
			Out.TotalMs += Ms;
			Out.FrameMs.push_back(Ms);
			++Out.Frames;
			// U1 (the view under the water): every charge the show lists going down is still to burst, under the sea. (Shown()
			// is the moment drawn, up to one of the show's fixed steps of a twentieth of a second past the steps it bursts them
			// on: SeaShow.h's Fixed, so a charge due inside that step is still listed.)
			{
				std::vector<SeaShow::Show::ChargeDown> Down;
				Show.ChargesDown(Down);
				for (const SeaShow::Show::ChargeDown& D : Down)
					if (D.Bursts <= Show.Shown() - 0.05 - 1e-9 || D.At.Z > 1e-9) ++Out.ChargesListedOdd;
				Out.MostChargesListed = std::max(Out.MostChargesListed, static_cast<int>(Down.size()));
			}

			// The eye follows the fight, as the camera rig will: south of the middle of every piece, above the sea.
			{
				double X = 0.0, Y = 0.0;
				int N = 0;
				for (const auto& Pair : Show.Pieces()) { X += Pair.second.X; Y += Pair.second.Y; ++N; }
				if (N) Show.Eye = Vec(X / N, Y / N - 3000.0, 900.0);
			}

			const std::vector<SeaShow::ShipOut>& Ships = Show.Ships();
			std::map<int, const SeaShow::ShipOut*> ByKey;
			for (const SeaShow::ShipOut& S : Ships) ByKey[S.Key] = &S;
			if (!Show.Effects.empty())
				for (const SeaShow::ShipOut& S : Ships) Out.ClassSeen[S.Key] = S.Class; // (each ship's class, for her end's look)
			// (the ships hidden this frame, and their pieces: nothing of theirs may come out while they are)
			auto Hidden = [&ByKey](int Key) { auto It = ByKey.find(Key); return It != ByKey.end() && !It->second->bShown; };
			std::set<int> HiddenPieces;
			for (const SeaShow::ShipOut& S : Ships)
				if (!S.bShown) HiddenPieces.insert(S.Piece);
			// (whom a piece's gun is on as the show reads it: the view it has, the last at or before its step; its step lies
			// within the show's twentieth of a second before the moment drawn, so a round is told by the view at either)
			while (GunView + 1 < Rec.Views.size() && Rec.Views[GunView + 1].Head.T <= Show.Shown()) ++GunView;
			while (GunViewBefore + 1 < Rec.Views.size() && Rec.Views[GunViewBefore + 1].Head.T <= Show.Shown() - 0.05) ++GunViewBefore;
			auto GunTold = [&Rec](size_t View, int PieceId) -> const SeaShow::Piece*
			{
				for (const SeaShow::Piece& Q : Rec.Views[View].Pieces)
					if (Q.Id == PieceId) return Q.GunOn >= 0 ? &Q : nullptr;
				return nullptr;
			};
			auto PieceIn = [&Rec](size_t View, int PieceId) -> const SeaShow::Piece*
			{
				for (const SeaShow::Piece& Q : Rec.Views[View].Pieces)
					if (Q.Id == PieceId) return &Q;
				return nullptr;
			};

			// (the dramatic moments' item 10: this frame's print of everything the show drew, its ships, its effects, its aircraft,
			// torpedoes, men and slicks, to hold the show with its oil leaks to the show without them, frame for frame)
			{
				Print Pr;
				Pr.D(Show.Shown());
				for (const SeaShow::ShipOut& S : Ships)
				{
					Pr.I(S.Key);
					Pr.V(S.At);
					Pr.D(S.Heading);
					Pr.D(S.Heel);
					Pr.D(S.Pitch);
					Pr.D(S.Heave);
					Pr.D(S.Speed);
					Pr.D(S.Down);
					Pr.I(S.bShown ? 1 : 0);
					Pr.I(S.bBurning ? 1 : 0);
					Pr.S(S.How);
				}
				for (const SeaShow::Fx& E : Show.Effects)
				{
					Pr.I(static_cast<long long>(E.Kind));
					Pr.I(E.Key);
					Pr.V(E.At);
					Pr.V(E.Aim);
					Pr.V(E.Vel);
					Pr.S(E.What);
					Pr.S(E.Text);
					Pr.D(E.Size);
					Pr.D(E.Until);
					Pr.D(E.Since);
					Pr.I(E.Side);
					Pr.V(E.Normal);
				}
				for (const SeaShow::PlaneOut& Q : Show.Planes())
				{
					Pr.I(Q.Key);
					Pr.V(Q.At);
				}
				for (const SeaShow::TorpOut& O : Show.Torpedoes())
				{
					Pr.I(O.Key);
					Pr.V(O.At);
				}
				for (const SeaShow::ManOut& M : Show.Men())
				{
					Pr.I(M.Key);
					Pr.V(M.At);
				}
				for (const SeaShow::SlickOut& Sl : Show.Slicks())
				{
					Pr.I(Sl.Key);
					Pr.V(Sl.At);
				}
				Out.Prints.push_back(Pr.H);
			}

			for (const SeaShow::Fx& E : Show.Effects)
			{
				++Out.Fx[FxName(E.Kind)];
				// (the dramatic moments' item 10: a hit's side struck, as the show gives it, against the ship it struck as she is
				// drawn; and as the scene hands it to the stage, the board's X and Y swapped into the world (ASeaBattle::WorldVector)
				// and her model turned onto her heading, bow toward its own -X (AAirStage::Steer), the side it names there)
				if (E.Kind == SeaShow::FxKind::ShellHit || E.Kind == SeaShow::FxKind::TorpedoHit || E.Kind == SeaShow::FxKind::BombHit)
				{
					const bool bTorpedo = E.Kind == SeaShow::FxKind::TorpedoHit || (E.Kind == SeaShow::FxKind::BombHit && E.What == "torpedo");
					const std::string Kind = E.Kind == SeaShow::FxKind::TorpedoHit ? "torpedo" : E.Kind == SeaShow::FxKind::ShellHit ? "shell" : bTorpedo ? "air torpedo" : "bomb";
					if (bTorpedo) ++Out.HolesOwed["torpedo"];
					const bool bGiven = E.Normal.X != 0.0 || E.Normal.Y != 0.0 || E.Normal.Z != 0.0;
					if (E.Kind == SeaShow::FxKind::ShellHit && E.What == "shell_heavy" && bGiven) ++Out.HolesOwed["shell_heavy"];
					const auto OnIt = ByKey.find(E.Key);
					if (!bGiven)
					{
						++Out.SidesNone;
						if (bTorpedo) ++Out.TorpNoSide;
					}
					else if (OnIt == ByKey.end())
					{
						++Out.SidesNoShip;
					}
					else
					{
						const SeaShow::ShipOut& On = *OnIt->second;
						++Out.SidesGiven;
						++Out.SidesBy[Kind];
						const double H = On.Heading * Pi / 180.0;
						const double AlongIt = E.Normal.X * std::sin(H) + E.Normal.Y * std::cos(H), Across = E.Normal.X * std::cos(H) - E.Normal.Y * std::sin(H);
						const bool bLevel = std::fabs(E.Normal.Z) < 1e-12 && std::fabs(std::hypot(E.Normal.X, E.Normal.Y) - 1.0) < 1e-9 && std::fabs(AlongIt) <= 0.05;
						const double ShowSide = Across > 0.0 ? 1.0 : -1.0;
						const double Drawn = ShipTrueSide::OfWay(On.Heading + 180.0, E.Normal.Y, E.Normal.X);
						const bool bDrawnOk = Drawn == -ShowSide;
						bool bOnItsSide = true;
						if (bTorpedo)
						{
							++Out.TorpSides;
							bOnItsSide = (E.At.X - On.At.X) * E.Normal.X + (E.At.Y - On.At.Y) * E.Normal.Y > 0.0;
							if (!bOnItsSide) ++Out.TorpOffSide;
						}
						if (!bLevel) ++Out.SidesBent;
						if (!bDrawnOk) ++Out.SidesDrawnOdd;
						if ((!bLevel || !bDrawnOk || !bOnItsSide) && Out.SideOddAt.empty())
							Out.SideOddAt = Kind + " on ship " + std::to_string(E.Key) + " at " + Num(Show.Shown(), 1) + " s: normal (" + Num(E.Normal.X, 3) + ", " + Num(E.Normal.Y, 3) +
							                ") on heading " + Num(On.Heading, 1) + ", drawn side " + Num(Drawn, 0);
					}
				}
				// (and what the scene hands her looks: each hit, with the side it struck her on as the stage draws her where the
				// show gives one (SeaBattle's StruckSide); each ship leaving the line; each end, by SeaBattle's StageWay)
				if (E.Kind == SeaShow::FxKind::ShellHit || E.Kind == SeaShow::FxKind::TorpedoHit || E.Kind == SeaShow::FxKind::BombHit)
				{
					const auto OnIt = ByKey.find(E.Key);
					if (OnIt != ByKey.end())
					{
						const SeaShow::ShipOut& On = *OnIt->second;
						const bool bKnown = E.Normal.X != 0.0 || E.Normal.Y != 0.0;
						Out.LookEvs.push_back({ 0, E.Key, On.Class, E.Kind == SeaShow::FxKind::TorpedoHit ? std::string("torpedo") : E.What,
						                        bKnown ? ShipTrueSide::OfWay(On.Heading + 180.0, E.Normal.Y, E.Normal.X) : 0.0 });
					}
				}
				else if ((E.Kind == SeaShow::FxKind::LeaveLine || E.Kind == SeaShow::FxKind::Sink) && Out.ClassSeen.count(E.Key))
				{
					const bool bSink = E.Kind == SeaShow::FxKind::Sink;
					const std::string Way = E.What == "crushed" || E.What == "scuttled" || E.What == "rammed" || E.What == "shelled" ? std::string("sink") : E.What;
					Out.LookEvs.push_back({ bSink ? 2 : 1, E.Key, Out.ClassSeen[E.Key], bSink ? Way : std::string(), 0.0 });
				}
				if (E.Kind == SeaShow::FxKind::Sink && !Out.SankSeen.count(E.Key)) Out.SankSeen[E.Key] = Show.Shown();
				if (E.Kind == SeaShow::FxKind::Salvo && E.What != "ss" && E.What != "mv") Out.BigSalvos.push_back({ Show.Shown(), E.Size, E.What });
				if (E.Kind == SeaShow::FxKind::Surrender && !Out.StruckAt.count(E.Key)) Out.StruckAt[E.Key] = Show.Shown();
				if (E.Kind == SeaShow::FxKind::Sink && Out.StruckAt.count(E.Key) && !Out.SentDownAt.count(E.Key)) Out.SentDownAt[E.Key] = Show.Shown();
				if (E.Kind == SeaShow::FxKind::Sink)
				{
					Out.Sank.insert(E.Key);
					// (as the scene tells the stage: her way, and her end by the stern where she struck and was scuttled)
					const SeaShow::ShipOut* Sent = Show.Ship(E.Key);
					Out.SinkEnd[E.Key] = E.What + "/" + (Sent ? SeaShow::StageEndOf(E.What, Sent->Struck, Sent->Lowered) : std::string("?"));
				}
				switch (E.Kind)
				{
				case SeaShow::FxKind::ShellHit:
				case SeaShow::FxKind::BombHit:
				case SeaShow::FxKind::TorpedoHit:
					if (Hidden(E.Key)) ++Out.HitsUnseen;
					Out.BlowAt[E.Key] = Show.Shown(); // (a blow finds her: the show's own shell, bomb or torpedo on her)
					break;
				case SeaShow::FxKind::ChargeBurst:
					// (a charge the battle booked on a boat, bursting on her: a blow that finds her where it bursts)
					if (E.Size > 0.5)
					{
						for (const SeaShow::ShipOut& S : Ships)
						{
							if (S.Class != "ss" || std::hypot(S.At.X - E.At.X, S.At.Y - E.At.Y) > Rec.Board.ChargeLethal + 2.0) continue;
							Out.BlowAt[S.Key] = Show.Shown();
							// (the blow finds her where it bursts: in sight in the frame it bursts in)
							if (!S.bShown) ++Out.HitsUnseen;
						}
					}
					break;
				case SeaShow::FxKind::Salvo:
				case SeaShow::FxKind::ShipGun:
					if (Hidden(E.Key)) ++Out.GunsUnseen;
					break;
				case SeaShow::FxKind::Gun:
					if (ShipGuns::IsStream(E.Key) && Hidden((E.Key - ShipGuns::StreamBase) / 64)) ++Out.GunsUnseen;
					break;
				case SeaShow::FxKind::Sound:
					// (her own cue keyed to her piece; an escort's asdic finding her is the escort's, and finds her)
					if (E.What != "sea_asdic_ping" && HiddenPieces.count(E.Key)) ++Out.HeardUnseen;
					break;
				default: break;
				}
				switch (E.Kind)
				{
				case SeaShow::FxKind::Sound: ++Out.Sounds[E.What]; break;
				case SeaShow::FxKind::Gun: Out.OpenStreams.insert(E.Key); break;
				case SeaShow::FxKind::GunStop: Out.OpenStreams.erase(E.Key); break;
				case SeaShow::FxKind::Splash:
					// (a boat's deck gun's or a merchant's gun's round: a small column, of a deck gun's bore, 40 to 140 mm as the
					// bores are held below: a Japanese boat's 14 cm the largest)
					if (E.What == "small")
					{
						++Out.SmallSplashes;
						if (E.Size > 140.0) ++Out.SmallSplashesOdd;
					}
					for (const SeaShow::ShipOut& S : Ships)
						if (S.Doing != SeaShow::Fate::Gone && Inside(E.At, S) > -2.0) { ++Out.SplashOnHull; break; }
					break;
				case SeaShow::FxKind::ShellHit:
				case SeaShow::FxKind::BombHit:
				case SeaShow::FxKind::TorpedoHit:
				{
					if (E.Kind == SeaShow::FxKind::TorpedoHit)
					{
						// (c) at the battle's moment, ending a track of the launching piece there: its TrackStop at her side in
						// this frame
						const SeaShow::Fx* Ended = nullptr;
						for (const SeaShow::Fx& X : Show.Effects)
							if (X.Kind == SeaShow::FxKind::TrackStop && Flat(X.At - E.At) <= 1e-6) { Ended = &X; break; }
						const auto PieceOf = Ended ? Out.TrackPiece.find(Ended->Key) : Out.TrackPiece.end();
						const int TrackBy = PieceOf != Out.TrackPiece.end() ? PieceOf->second : -1;
						const auto StruckOf = ByKey.find(E.Key);
						const int StruckPiece = StruckOf != ByKey.end() ? StruckOf->second->Piece : -1;
						// (the battle's hit it draws: of those at the earliest moment not yet drawn, taken as a set, the one on
						// the struck ship's piece from the stopped track's piece, else on hers, else from its piece, else the
						// first)
						Played::DueHit* Due = nullptr;
						{
							size_t First = 0;
							while (First < Out.TorpHitsDue.size() && Out.TorpHitsDue[First].bDrawn) ++First;
							int Most = -1;
							for (size_t K = First; K < Out.TorpHitsDue.size() && Out.TorpHitsDue[K].T <= Out.TorpHitsDue[First].T + 1e-6; ++K)
							{
								Played::DueHit& H = Out.TorpHitsDue[K];
								if (H.bDrawn) continue;
								const int Fit = (StruckPiece >= 0 && H.Unit == StruckPiece ? 2 : 0) + (TrackBy >= 0 && H.From == TrackBy ? 1 : 0);
								if (Fit > Most) { Most = Fit; Due = &H; }
							}
						}
						if (Due)
						{
							Due->bDrawn = true;
							Out.MostHitLate = std::max(Out.MostHitLate, std::fabs(Show.Shown() - Due->T));
						}
						++Out.TorpHitsDrawn;
						if (Ended)
						{
							const SeaShow::Fx& Stop = *Ended;
							++Out.HitsEndingTrack;
							// (running the frame before, its jump from its head then; begun in this frame, from where it started)
							const auto Was = Out.HeadWas.find(Stop.Key);
							const bool bWas = Was != Out.HeadWas.end();
							const auto Born = Out.TrackFrom.find(Stop.Key);
							const Vec From = bWas ? Was->second : Born != Out.TrackFrom.end() ? Born->second : E.At;
							const double Jump = Flat(From - E.At);
							Out.MostHitJump = std::max(Out.MostHitJump, Jump);
							Out.HitJumps.push_back(Jump);
							const auto Start = Out.TrackBorn.find(Stop.Key);
							const double Age = Start != Out.TrackBorn.end() ? Show.Shown() - Start->second : 0.0;
							const double Floor = Due ? Due->Floor : 0.0;
							std::string Odd;
							if (!bWas)
							{
								++Out.HitsTrackNew;
								Odd = "begun in the hit's frame";
							}
							// (of the piece the battle's hit came from: the scene shows the ships that scored it)
							if (!Due || TrackBy < 0 || Due->From != TrackBy)
							{
								++Out.HitsTrackOtherPiece;
								if (Odd.empty())
									Odd = (TrackBy < 0 ? std::string("of no piece known") : "of piece " + std::to_string(TrackBy)) + " for a hit " +
									      (Due ? "from piece " + std::to_string(Due->From) : std::string("the battle never told"));
							}
							if (Age < Floor - 0.1)
							{
								++Out.HitsTrackYoung;
								if (Odd.empty()) Odd = "run " + Num(Age, 1) + " s of the " + Num(Floor, 1) + " s floor";
							}
							if (Age < Out.LeastHitAge)
							{
								Out.LeastHitAge = Age;
								Out.LeastHitAgeAt = "track " + std::to_string(Stop.Key) + " at " + Num(Show.Shown(), 2) + " s";
							}
							// (its jump to her side clear of every hull of its own side)
							const auto SideOf = Out.TrackSide.find(Stop.Key);
							for (const SeaShow::ShipOut& S : Ships)
							{
								if (SideOf == Out.TrackSide.end() || S.Side != SideOf->second || S.Doing == SeaShow::Fate::Gone) continue;
								const Capsule C = HullOf(S);
								if (SegmentToSegment(From, E.At, C.A, C.B) - C.R >= 0.0) continue;
								++Out.HitPathsFoul;
								if (Odd.empty()) Odd = "its jump through ship " + std::to_string(S.Key);
								break;
							}
							if (!Odd.empty() && Out.HitFirstOdd.empty()) Out.HitFirstOdd = "track " + std::to_string(Stop.Key) + " at " + Num(Show.Shown(), 2) + " s: " + Odd;
						}
					}
					auto It = ByKey.find(E.Key);
					if (It == ByKey.end()) { ++Out.HitsOnGone; break; }
					// on her (a torpedo at her side): within her outline and a few metres
					if (Inside(E.At, *It->second) < -(E.Kind == SeaShow::FxKind::TorpedoHit ? 8.0 : 12.0)) ++Out.HitsOff;
					// (a shell's hit: when, on her piece; never on a boat under, whose hull the shell could not reach)
					if (E.Kind == SeaShow::FxKind::ShellHit)
					{
						Out.ShellHitsAt[It->second->Piece].push_back(Show.Shown());
						if (It->second->Class == "ss" && It->second->Dived > 1.0) ++Out.HitsUnder;
					}
					// (a hit on a boat lights her looks: her fires and smoke)
					if (It->second->Class == "ss") Out.LooksLitAt[E.Key] = Show.Shown();
					break;
				}
				case SeaShow::FxKind::Salvo:
				{
					auto It = ByKey.find(E.Key);
					if (It == ByKey.end() || It->second->Doing != SeaShow::Fate::Line) ++Out.SalvosFromOut;
					// A boat's deck gun's round or a merchant's gun's (one gun, one round): told by the view the show has (her
					// piece's "gun"), aimed at a ship of the piece told, of the bore the battle names or else a deck gun's; a
					// boat's only on the surface, her casing clear.
					else if (It->second->Class == "ss" || It->second->Class == "mv")
					{
						const SeaShow::ShipOut& Firer = *It->second;
						++(Firer.Class == "ss" ? Out.DeckRounds : Out.MerchantRounds);
						if (Firer.Class == "ss" && (Firer.Dived > 1.0 || Firer.Dive != "surfaced")) ++Out.DeckRoundsUnder;
						const SeaShow::Piece* Told = GunTold(GunView, Firer.Piece);
						if (!Told) Told = GunTold(GunViewBefore, Firer.Piece);
						// (or the round that carries a hit told of her gun, falling as it is told: the battle says she hit, so she
						// fired; on the piece that hit struck)
						int OnPiece = Told ? Told->GunOn : -1;
						bool bCarries = false;
						const auto Hits = HitsBy.find(Firer.Piece);
						if (Hits != HitsBy.end())
						{
							for (const auto& Hit : Hits->second)
							{
								if (std::fabs(Hit.first - E.Until) > 1e-6) continue;
								bCarries = true;
								OnPiece = Hit.second;
							}
						}
						if (bCarries) ++Out.GunRoundsTold;
						Out.RoundsOf[Firer.Piece].push_back({ Show.Shown(), E.Until, OnPiece });
						const SeaShow::Piece* Hers = Told ? Told : PieceIn(GunView, Firer.Piece);
						if (OnPiece < 0 || !Hers) ++Out.GunRoundsUntold;
						else
						{
							bool bOnTold = false;
							for (const SeaShow::ShipOut& O : Ships)
								if (O.Piece == OnPiece && Flat(O.At - E.Aim) <= 5.0) bOnTold = true;
							if (!bOnTold) ++Out.GunRoundsOff;
							if (Hers->GunMm > 0.0 ? std::fabs(E.Size - Hers->GunMm) > 1e-6 : E.Size < 40.0 || E.Size > 140.0) ++Out.GunRoundsOdd;
							++Out.GunRoundsOn[{ Firer.Piece, OnPiece }];
						}
						Out.GunBores[Firer.Piece].insert(std::lround(E.Size));
						// Its bearing off her bow and her gun's lay: within the arc its mount turns through (a boat's 145 degrees
						// either side of where it lies stowed, an American fleet boat's aft), her gun trained on it within the
						// show's 6 degrees (and half a degree for the moment drawn past the step it was fired in); a merchant's
						// from her stern gun on any target it bears on (from 30 degrees off her bow round her stern), else from
						// her bow gun (a degree's grace at the line between them). A round that carries a hit told and is none of
						// these was fired as its gun lay, the hit known too late for it to come round: counted apart (Hasty).
						const double Rel = std::remainder(std::atan2(E.Aim.X - Firer.At.X, E.Aim.Y - Firer.At.Y) * 180.0 / Pi - Firer.Heading, 360.0);
						const double Fine = 180.0 - SeaShow::Show::MerchantGunArc;
						const bool bOutOfArc = Firer.Class == "ss" && (Firer.Nation == "USA" ? std::fabs(Rel) < 180.0 - SeaShow::Show::DeckGunArc : std::fabs(Rel) > SeaShow::Show::DeckGunArc);
						const bool bUnlaid = std::fabs(std::remainder(Rel - Firer.Train, 360.0)) > 6.5;
						bool bWrongGun = false;
						if (Firer.Class == "mv")
						{
							const double Bow = Firer.Heading * Pi / 180.0;
							const bool bFromAft = (E.At.X - Firer.At.X) * std::sin(Bow) + (E.At.Y - Firer.At.Y) * std::cos(Bow) < 0.0;
							++(bFromAft ? Out.MerchantSternRounds : Out.MerchantBowRounds);
							bWrongGun = bFromAft != Firer.bAftGun || (std::fabs(std::fabs(Rel) - Fine) > 1.0 && bFromAft != (std::fabs(Rel) >= Fine));
						}
						if (bCarries && (bOutOfArc || bUnlaid || bWrongGun)) ++Out.GunRoundsHasty;
						else
						{
							if (bOutOfArc) ++Out.GunRoundsOutOfArc;
							if (bUnlaid) ++Out.GunRoundsUnlaid;
							if (bWrongGun) ++Out.MerchantRoundsWrongGun;
						}
					}
					break;
				}
				case SeaShow::FxKind::ScreenStart:
					if (!ScreensOpen.insert(E.Key).second) ++Out.ScreenStray;
					break;
				case SeaShow::FxKind::ScreenMove:
					if (!ScreensOpen.count(E.Key)) ++Out.ScreenStray;
					break;
				case SeaShow::FxKind::ScreenStop:
					if (!ScreensOpen.erase(E.Key)) ++Out.ScreenStray;
					break;
				case SeaShow::FxKind::TrackStart:
				{
					if (!TracksOpen.insert(E.Key).second) ++Out.TrackStray;
					// (a) its line as fired, clear of every ship of its side (the one it left apart)
					++Out.TracksChecked;
					Out.TrackFrom[E.Key] = E.At;
					Out.TrackBorn[E.Key] = Show.Shown();
					Out.TrackSide[E.Key] = E.Side;
					// (the piece that fired it, as the show lists the track this frame: a track started and stopped in one
					// frame never listed, its piece unknown)
					for (const SeaShow::TorpOut& O : Show.Torpedoes())
						if (O.Key == E.Key) { Out.TrackPiece.emplace(O.Key, O.Piece); break; }
					const int Left = static_cast<int>(std::lround(E.Size));
					Out.LeftShip[E.Key] = Left;
					bool bFoul = false;
					for (const SeaShow::ShipOut& S : Ships)
					{
						if (S.Side != E.Side || S.Doing == SeaShow::Fate::Gone) continue;
						const Capsule C = HullOf(S);
						const double Gap = SegmentToSegment(E.At, E.Aim, C.A, C.B) - C.R;
						if (S.Key == Left)
						{
							// (her own: out of her hull all along, 2 m at the least, a boat's from her bow tubes apart)
							if (S.Class == "ss") continue;
							Out.LeastOwnLaunch = std::min(Out.LeastOwnLaunch, Gap);
							if (Gap < 2.0) bFoul = true;
							continue;
						}
						if (Gap < Out.LeastLaunch)
						{
							Out.LeastLaunch = Gap;
							Out.LeastLaunchAt = "track " + std::to_string(E.Key) + (Left >= 0 ? " from ship " + std::to_string(Left) : std::string(" from its salvo's firing point")) + " by ship " +
							                    std::to_string(S.Key) + " at " + Num(Show.Shown(), 2) + " s";
						}
						if (Gap < SeaShow::Show::TrackClear - 2.0) bFoul = true;
					}
					if (bFoul) ++Out.TracksFoul;
					if (std::getenv("SEA_SHOW_TORPS"))
						std::printf("    track %d fired %.2f s from %s at (%.0f, %.0f) to (%.0f, %.0f), %.1f m/s, ends %.2f s\n", E.Key, Show.Shown(),
						            Left >= 0 ? ("ship " + std::to_string(Left)).c_str() : "its salvo's firing point", E.At.X, E.At.Y, E.Aim.X, E.Aim.Y, Flat(E.Vel), E.Until);
					break;
				}
				case SeaShow::FxKind::TrackMove:
					if (!TracksOpen.count(E.Key)) ++Out.TrackStray;
					break;
				case SeaShow::FxKind::TrackStop:
					if (!TracksOpen.erase(E.Key)) ++Out.TrackStray;
					break;
				case SeaShow::FxKind::Fire:
					if (!ByKey.count(E.Key)) ++Out.FireStray;
					break;
				case SeaShow::FxKind::ChargeBurst:
					// (the blow the battle booked bursts within a charge's lethal reach of a boat, at her depth or near it)
					if (E.Size > 0.5)
					{
						bool bNear = false;
						for (const SeaShow::ShipOut& S : Ships)
							if (S.Class == "ss" && std::hypot(S.At.X - E.At.X, S.At.Y - E.At.Y) <= Rec.Board.ChargeLethal + 2.0 && std::fabs(-E.At.Z - S.Keel) <= 15.0) bNear = true;
						if (!bNear) ++Out.ChargesOffBoat;
					}
					break;
				default: break;
				}
				if (Track && (E.Kind != SeaShow::FxKind::ScreenMove && E.Kind != SeaShow::FxKind::TrackMove && E.Kind != SeaShow::FxKind::Dispatch))
				{
					*Track << Num(Show.Shown(), 2) << ",fx," << E.Key << ",," << E.Side << ",," << FxName(E.Kind) << "," << Num(E.At.X, 0) << "," << Num(E.At.Y, 0) << ","
					       << Num(E.At.Z, 0) << ",,,,," << E.What << "\n";
				}
			}
			Show.Effects.clear();

			// Every ship: no pop beyond her speed, no heel past reason, two hulls never one through the other.
			bool bTouching = false;
			std::map<int, bool> UpNow, HiddenNow;
			for (size_t I = 0; I < Ships.size(); ++I)
			{
				const SeaShow::ShipOut& S = Ships[I];
				{
					bool& bUp = UpNow[S.Piece];
					bUp = bUp || (S.Doing == SeaShow::Fate::Line && (S.Class != "ss" || S.Dived <= 1.0));
					bool& bHid = HiddenNow[S.Piece];
					bHid = bHid || !S.bShown;
				}
				// Whom the player sees (SetMine): only an enemy boat in the fight hidden, with nothing of her on the sea; never
				// shown before the battle told anything that could find her, never hidden while an escort held her.
				{
					const bool bEnemyBoat = Mine >= 0 && S.Class == "ss" && S.Side != Mine;
					if (bEnemyBoat && !Out.WasShown.count(S.Key)) ++Out.EnemyBoats;
					auto Shown = Out.WasShown.find(S.Key);
					if (Shown == Out.WasShown.end() ? !S.bShown : Shown->second != S.bShown)
					{
						Out.Sightings.push_back({ Show.Shown(), S.Key, S.bShown });
						if (Shown != Out.WasShown.end()) ++(S.bShown ? Out.Reveals : Out.Hides);
					}
					Out.WasShown[S.Key] = S.bShown;
					if (!S.bShown)
					{
						++Out.UnseenFrames;
						if (!bEnemyBoat) ++Out.WrongHidden;
						if (S.Doing != SeaShow::Fate::Line) ++Out.HiddenOut;
						if (S.Wake > 0.0 || S.Funnel > 0.0) ++Out.HiddenMarks;
					}
					if (bEnemyBoat && S.Doing == SeaShow::Fate::Line)
					{
						const double Now = Show.Shown();
						const auto First = Oracle.First.find(S.Piece);
						if (S.bShown && (First == Oracle.First.end() || Now < First->second - 0.1))
						{
							if (!Out.ShownUnfound) Out.ShownUnfoundFirst = "ship " + std::to_string(S.Key) + " at " + Num(Now, 2) + " s";
							++Out.ShownUnfound;
						}
						const auto Spans = Oracle.Held.find(S.Piece);
						bool bHeld = false;
						if (Spans != Oracle.Held.end())
							for (const auto& Span : Spans->second)
								if (Now >= Span.first + 0.1 && Now <= Span.second - 0.1) bHeld = true;
						if (bHeld && !S.bShown)
						{
							if (!Out.HeldHidden) Out.HeldHiddenFirst = "ship " + std::to_string(S.Key) + " at " + Num(Now, 2) + " s";
							++Out.HeldHidden;
						}
						// Hidden again once nothing has found her for FoundFor, the rule's other half: under longer than that
						// (every hold of hers on the surface, struck, forced up, a lookout's eye on her, a gun laid, lets her go
						// as she gets under, FoundFor on), in no span held, with no find nor blow on her for as long, and not
						// given up.
						const bool bUnder = S.Keel > S.Long * 0.07 + 1.0 && S.Dive != "surfaced";
						if (!bUnder) Out.UnderSince.erase(S.Key);
						else Out.UnderSince.emplace(S.Key, Now);
						const double Stale = SeaShow::Show::FoundFor + 1.0;
						if (bUnder && S.bShown && Now - Out.UnderSince[S.Key] > Stale)
						{
							double LastFind = -1e18;
							const auto Found = Oracle.Found.find(S.Piece);
							if (Found != Oracle.Found.end())
							{
								const auto Past = std::upper_bound(Found->second.begin(), Found->second.end(), Now + 1e-9);
								if (Past != Found->second.begin()) LastFind = *std::prev(Past);
							}
							const auto Blow = Out.BlowAt.find(S.Key);
							if (Blow != Out.BlowAt.end()) LastFind = std::max(LastFind, Blow->second);
							bool bInSpan = false;
							if (Spans != Oracle.Held.end())
								for (const auto& Span : Spans->second)
									if (Now >= Span.first - 0.1 && Now <= Span.second + 0.1) bInSpan = true;
							const auto Given = Oracle.Given.find(S.Piece);
							const bool bGiven = Given != Oracle.Given.end() && Given->second <= Now + 1e-9;
							if (!bInSpan && !bGiven && Now - LastFind > Stale)
							{
								if (!Out.ShownStale)
									Out.ShownStaleFirst = "ship " + std::to_string(S.Key) + " at " + Num(Now, 2) + " s, under since " + Num(Out.UnderSince[S.Key], 2) + " s, last found " + Num(LastFind, 2) + " s";
								++Out.ShownStale;
							}
						}
					}
				}
				auto Was = Last.find(S.Key);
				if (Was != Last.end() && Out.Frames > 1)
				{
					const double Allowed = (std::max(std::fabs(S.Speed), std::fabs(LastSpeed[S.Key])) * 1.2 + 1.0) * Dt + 0.05; // (her way ahead or astern)
					Out.MostPop = std::max(Out.MostPop, Flat(S.At - Was->second) - Allowed);
				}
				Last[S.Key] = S.At;
				LastSpeed[S.Key] = S.Speed;
				if (S.Doing != SeaShow::Fate::Sinking) Out.HeelOut = std::max(Out.HeelOut, std::fabs(S.Heel));
				// (a boat's pitch is mostly her angle diving or surfacing, and her keel goes far under: her own check, below)
				if (S.Class == "ss")
				{
					Out.MostBoatAngle = std::max(Out.MostBoatAngle, std::fabs(S.Pitch));
					{
						// (her angle diving or surfacing followed, her pitch less the sea's (whose ride has its own check, the ships
						// riding the sea: in a Beaufort 6 a stopped boat pitches 4 degrees each way by herself): a swing counted each
						// time it turns back by 4 degrees from its last extreme)
						const double Angle = S.DiveAngle;
						Out.PieceOf[S.Key] = S.Piece;
						auto Swing = Out.BoatSwing.find(S.Key);
						if (Swing == Out.BoatSwing.end()) Out.BoatSwing[S.Key] = { Angle, 0 };
						else
						{
							double& Ext = Swing->second.first;
							int& Way = Swing->second.second;
							const int SwungBefore = Out.BoatSwings;
							if ((Way >= 0 && Angle > Ext) || (Way < 0 && Angle < Ext)) { if (Way != 0) Ext = Angle; }
							if (Way == 0 && std::fabs(Angle - Ext) > 4.0) { Way = Angle > Ext ? 1 : -1; Ext = Angle; ++Out.BoatSwings; }
							else if (Way > 0 && Ext - Angle > 4.0) { Way = -1; Ext = Angle; ++Out.BoatSwings; }
							else if (Way < 0 && Angle - Ext > 4.0) { Way = 1; Ext = Angle; ++Out.BoatSwings; }
							Out.SwingsOf[S.Key] += Out.BoatSwings - SwungBefore;
						}
						// (and from one of the show's steps to the next, a twentieth of a second: a swing counts a snap level in one
						// step as one swing at most, so it is held here on its own, at 2 degrees a step)
						const auto Last1 = Out.LastAngle.find(S.Key);
						if (Last1 != Out.LastAngle.end())
						{
							const double Steps = std::max(1.0, std::ceil((Show.Shown() - Last1->second.second) / 0.05 - 1e-6));
							const double Step = std::fabs(Angle - Last1->second.first) / Steps;
							if (Step > Out.MostAngleStep)
							{
								Out.MostAngleStep = Step;
								Out.AngleStepAt = "ship " + std::to_string(S.Key) + " at " + Num(Show.Shown(), 2) + " s, " + Num(Last1->second.first, 1) + " to " + Num(Angle, 1) + " deg, keel " +
								                  Num(S.Keel, 2) + " m";
							}
						}
						Out.LastAngle[S.Key] = { Angle, Show.Shown() };
					}
					Out.MostBoatKeel = std::max(Out.MostBoatKeel, S.Keel);
					if (S.Keel < 0.0 || (S.Dive != "surfaced" && S.Dive != "periscope" && S.Dive != "deep")) ++Out.BoatOdd;
					// (her deck gun told while she is under or awash: held, no round, DeckRoundsUnder above)
					if (S.Doing == SeaShow::Fate::Line && (S.Dived > 1.0 || S.Dive != "surfaced") && GunTold(GunView, S.Piece)) ++Out.GunHeld[S.Piece];
					// (and told up, her casing clear, on a ship in the blind arc her tower makes: held at its arc's edge)
					else if (const SeaShow::Piece* Told = S.Doing == SeaShow::Fate::Line ? GunTold(GunView, S.Piece) : nullptr)
					{
						const SeaShow::ShipOut* Target = nullptr;
						for (const SeaShow::ShipOut& O : Ships)
							if (O.Piece == Told->GunOn && O.Doing == SeaShow::Fate::Line && (!Target || Flat(O.At - S.At) < Flat(Target->At - S.At))) Target = &O;
						const double Rel = Target ? std::remainder(std::atan2(Target->At.X - S.At.X, Target->At.Y - S.At.Y) * 180.0 / Pi - S.Heading, 360.0) : 0.0;
						if (Target && (S.Nation == "USA" ? std::fabs(Rel) < 180.0 - SeaShow::Show::DeckGunArc : std::fabs(Rel) > SeaShow::Show::DeckGunArc)) ++Out.GunBlind[S.Piece];
					}
					// (her looks, as the scene keeps them: a look lit on her since they were last put out, under, within 140 s
					// of its hit, is still burning on her under the sea; put out each frame the scene's own rule says, the one
					// it asks before the stage's PutOut, ConvoyLook::PutsOutLooks: so the show's hits are held to the scene's)
					const auto Lit = Out.LooksLitAt.find(S.Key);
					const auto PutOut = Out.LooksOutAt.find(S.Key);
					if (S.Dived > 1.0 && Lit != Out.LooksLitAt.end() && Show.Shown() - Lit->second < 140.0 && (PutOut == Out.LooksOutAt.end() || PutOut->second < Lit->second))
						++Out.LooksUnder;
					if (ConvoyLook::PutsOutLooks(S.Dive, S.Dived)) Out.LooksOutAt[S.Key] = Show.Shown();
				}
				else if (S.Doing != SeaShow::Fate::Sinking)
				{
					const int Band = S.Long < 145.0 ? 0 : S.Long < 215.0 ? 1 : 2;
					Out.MostPitch[Band] = std::max(Out.MostPitch[Band], std::fabs(S.Pitch));
					Out.MostHeave[Band] = std::max(Out.MostHeave[Band], std::fabs(S.Heave));
				}
				if (S.Doing == SeaShow::Fate::Sinking && (S.Down < 0.0 || S.Down > 1.0)) ++Out.SinkingAhead;
				if (S.Doing == SeaShow::Fate::Sinking && S.Class != "ss")
				{
					const bool bNew = Out.GoingDown.find(S.Key) == Out.GoingDown.end();
					auto& Her = Out.GoingDown[S.Key];
					const bool bWreck = S.How == "break" || S.How == "explode" || S.How == "capsize";
					if (bNew || (bWreck && !Her.bWreck)) // (one given up by her men first may break or roll over later)
					{
						Her.From = S.At;
						Her.At = Show.Shown();
						Out.Broken += bWreck ? 1 : 0;
						Her.bWreck = bWreck;
					}
					const double For = Show.Shown() - Her.At;
					if (For <= 20.0) Her.Ran = Flat(S.At - Her.From) / std::max(20.0, S.Long);
					if (bWreck && Her.Ran > Out.RanMost)
					{
						Out.RanMost = Her.Ran;
						Out.RanMostWho = "ship " + std::to_string(S.Key) + " (" + S.How + ")";
					}
					if (Her.bLay && !S.bLies) ++Out.UpAgain;
					Her.bLay = Her.bLay || S.bLies;
					if (!Her.bLay && For > 46.0) ++Out.LateToLie;
					if (bWreck && For > 16.0 && S.Wake > 0.0) ++Out.WaveOnWreck;
				}
				const Capsule CI = HullOf(S);
				for (size_t J = I + 1; J < Ships.size(); ++J)
				{
					const SeaShow::ShipOut& O = Ships[J];
					if (std::fabs(O.At.X - S.At.X) > 300.0 || std::fabs(O.At.Y - S.At.Y) > 300.0) continue;
					// (a boat dived passes under, and is passed over: ruling 241's hunters run over her to drop)
					if (S.Dived > 1.0 || O.Dived > 1.0) continue;
					const Capsule CJ = HullOf(O);
					if (SegmentToSegment(CI.A, CI.B, CJ.A, CJ.B) < CI.R + CJ.R)
					{
						bTouching = true;
						if (O.Piece == S.Piece)
						{
							auto Doing = [](SeaShow::Fate F) { return F == SeaShow::Fate::Line ? "line" : F == SeaShow::Fate::Limping ? "limping" : "sinking"; };
							if (!Out.SameLineTouching)
								Out.SameLineFirst = std::to_string(S.Key) + " (" + Doing(S.Doing) + ") and " + std::to_string(O.Key) + " (" + Doing(O.Doing) + ") at " + Num(Show.Shown()) + " s";
							++Out.SameLineTouching;
						}
						else ++Out.OtherTouching;
						auto& Pair = Out.TouchPairs[{ std::min(S.Key, O.Key), std::max(S.Key, O.Key) }];
						if (!Pair.second) Pair.first = Show.Shown();
						++Pair.second;
					}
				}
			}
			if (bTouching) ++Out.TouchingFrames;
			for (const auto& Up : UpNow)
			{
				std::vector<std::pair<double, bool>>& Seq = Out.UpAt[Up.first];
				if (Seq.empty() || Seq.back().second != Up.second) Seq.emplace_back(Show.Shown(), Up.second);
			}
			for (const auto& Hid : HiddenNow)
			{
				std::vector<std::pair<double, bool>>& Seq = Out.HiddenAt[Hid.first];
				if (Seq.empty() || Seq.back().second != Hid.second) Seq.emplace_back(Show.Shown(), Hid.second);
			}
			// Men in the water: none popping from frame to frame (falling from a deck, or climbing a moving rescuer's side, the
			// most), and twice a second, none inside a ship afloat but a man jumping from her or climbing her side, nor any
			// raft, boat or piece of wreckage.
			{
				const std::vector<SeaShow::ManOut>& Men = Show.Men();
				Out.MostMenSeen = std::max(Out.MostMenSeen, static_cast<int>(Men.size()));
				Out.MostFloatsSeen = std::max(Out.MostFloatsSeen, static_cast<int>(Show.Floats().size()));
				for (const SeaShow::ManOut& M : Men)
				{
					if (M.Key >= static_cast<int>(LastMan.size())) { LastMan.resize(M.Key + 1024); LastManFrame.resize(M.Key + 1024, -9); LastManDoing.resize(M.Key + 1024); }
					if (LastManFrame[M.Key] == Out.Frames - 1)
					{
						const double Pop = (M.At - LastMan[M.Key]).Length() - (17.0 * Dt + 0.8);
						if (Pop > Out.MostManPop)
						{
							Out.MostManPop = Pop;
							Out.ManPopAt = "man " + std::to_string(M.Key) + " of ship " + std::to_string(M.Ship) + " at " + Num(Show.Shown(), 2) + " s, moved " + Num((M.At - LastMan[M.Key]).Length(), 2) + " m, " +
							               std::to_string(static_cast<int>(LastManDoing[M.Key])) + " to " + std::to_string(static_cast<int>(M.Doing)) + (M.On >= 0 ? " on " + std::to_string(M.On) : std::string());
						}
					}
					LastMan[M.Key] = M.At;
					LastManFrame[M.Key] = Out.Frames;
					LastManDoing[M.Key] = M.Doing;
				}
				if (Show.Shown() >= NextWreckLook && (!Men.empty() || !Show.Floats().empty()))
				{
					NextWreckLook = Show.Shown() + 0.5;
					for (const SeaShow::ShipOut& S : Ships)
					{
						if (S.Doing == SeaShow::Fate::Gone || S.Dived > 1.0) continue;
						const double Reach = S.Long * 0.5 + 10.0;
						for (const SeaShow::ManOut& M : Men)
						{
							if (M.Doing == SeaShow::Swim::Jump || M.Doing == SeaShow::Swim::Climb) continue;
							if (std::fabs(M.At.X - S.At.X) > Reach || std::fabs(M.At.Y - S.At.Y) > Reach) continue;
							if (Inside(Vec(M.At.X, M.At.Y, 0.0), S) > 0.3)
							{
								if (!Out.MenInHull) Out.MenInHullFirst = "man " + std::to_string(M.Key) + " of ship " + std::to_string(M.Ship) + " in ship " + std::to_string(S.Key) + " at " + Num(Show.Shown(), 1) + " s";
								++Out.MenInHull;
							}
						}
						for (const SeaShow::FloatOut& Fl : Show.Floats())
						{
							if (std::fabs(Fl.At.X - S.At.X) > Reach || std::fabs(Fl.At.Y - S.At.Y) > Reach) continue;
							if (Inside(Vec(Fl.At.X, Fl.At.Y, 0.0), S) > 0.3) ++Out.FloatsInHull;
						}
					}
				}
			}
			// A boat that strikes: each of her men on her casing (Show::Hands) on it, above the sea but in her hatches, clear of
			// her conning tower and of every other hull, never moving faster than a man runs as she rides; going over, in the
			// water where he left her casing. No gun laid and firing on her five seconds after she struck; a prize held.
			{
				const std::vector<SeaShow::ManOut>& Hands = Show.Hands();
				Out.MostHands = std::max(Out.MostHands, static_cast<int>(Hands.size()));
				if (!Hands.empty()) ++Out.HandFrames;
				std::set<int> HandNow;
				for (const SeaShow::ManOut& M : Hands)
				{
					HandNow.insert(M.Key);
					// (her speed, the fastest of the struck boats, carries him as she rides; he runs at 3 m/s at the most)
					double Fastest = 0.0;
					for (const SeaShow::ShipOut& S : Ships)
						if (Out.StruckAt.count(S.Key)) Fastest = std::max(Fastest, std::fabs(S.Speed));
					const auto Was = Out.LastHand.find(M.Key);
					if (Was != Out.LastHand.end() && Was->second.second == Out.Frames - 1)
					{
						const double Pop = (M.At - Was->second.first).Length() - ((Fastest * 1.2 + 3.5) * std::max(Dt, 0.05) + 0.05);
						if (Pop > Out.MostHandPop)
						{
							Out.MostHandPop = Pop;
							Out.HandPopAt = "man " + std::to_string(M.Key) + " at " + Num(Show.Shown(), 2) + " s, " + std::to_string(static_cast<int>(M.Doing));
						}
					}
					Out.LastHand[M.Key] = { M.At, Out.Frames };
					Out.HandEver.insert(M.Key);
					if (M.Doing == SeaShow::Swim::Boat)
					{
						// (a whaler's oarsman, its coxswain, or one of its party crossing in it)
						Out.InWhalerEver.insert(M.Key);
						continue;
					}
					// (her captor's party, first seen out of the whaler: only as he steps from his seat in it)
					if (!Out.StruckAt.count(M.Ship) && Out.PartySeen.insert(M.Key).second && !Out.InWhalerEver.count(M.Key))
					{
						if (!Out.PartyNotFromWhaler) Out.PartyOffFirst = "man " + std::to_string(M.Key) + " of ship " + std::to_string(M.Ship) + " at " + Num(Show.Shown(), 2) + " s";
						++Out.PartyNotFromWhaler;
					}
					if (M.Doing == SeaShow::Swim::HandsUp) ++Out.HandsUp;
					// (her: the struck boat whose frame he is in)
					const SeaShow::ShipOut* Her = nullptr;
					double Along = 0.0, Across = 0.0;
					for (const SeaShow::ShipOut& S : Ships)
					{
						if (!Out.StruckAt.count(S.Key)) continue;
						const double H = S.Heading * 3.14159265358979323846 / 180.0;
						const Vec Off(M.At.X - S.At.X, M.At.Y - S.At.Y, 0.0);
						const double A = Off.X * std::sin(H) + Off.Y * std::cos(H), C = Off.X * std::cos(H) - Off.Y * std::sin(H);
						if (std::fabs(A) <= 0.5 * S.Long + 1.0 && std::fabs(C) <= 0.5 * S.Beam + 1.5) { Her = &S; Along = A; Across = C; break; }
					}
					auto Off = [&Out, &Show, &M](const char* Why)
					{
						if (!Out.HandsOff) Out.HandsOffFirst = "man " + std::to_string(M.Key) + " at " + Num(Show.Shown(), 2) + " s: " + Why;
						++Out.HandsOff;
					};
					if (!Her) { Off("on no struck boat"); continue; }
					const SeaShow::BoatDeck& Row = SeaShow::DeckOf(Her->Nation);
					// (sent down: every man off her within HurryFor, 5 s, of it, her captor's party into their whaler too)
					const auto Sent = Out.SentDownAt.find(Her->Key);
					if (Sent != Out.SentDownAt.end() && Show.Shown() - Sent->second > 5.0 + 1e-6)
					{
						++Out.HandsLate;
						Out.HandsLateMost = std::max(Out.HandsLateMost, Show.Shown() - Sent->second);
					}
					// (a man of her crew first seen on her: on or under her casing (in a hatch), or on or in her tower, never over
					// either, never beside her)
					if (M.Ship == Her->Key && Out.HandSeen.insert(M.Key).second)
					{
						const double Rad = 3.14159265358979323846 / 180.0;
						const double Over = M.At.Z - (Her->Heave - Her->Dived + Along * std::sin(Her->Pitch * Rad) - Across * std::sin(Her->Heel * Rad));
						const bool bOnCasing = std::fabs(Along) <= 0.5 * Row.Long && std::fabs(Across) <= Row.Edge + 0.05 && Over <= SeaShow::CasingAt(Row, Along, Across) + 0.15;
						const bool bInTower = Along >= Row.TowerAft - 0.1 && Along <= Row.TowerFore + 0.1 && std::fabs(Across) <= Row.TowerHalf + 0.05 && Over <= Row.Bridge + 0.15;
						if (!bOnCasing && !bInTower)
						{
							if (!Out.HandsFirstOff)
								Out.FirstOffFirst = "man " + std::to_string(M.Key) + " at " + Num(Show.Shown(), 2) + " s, " + Num(Along, 2) + " m along, " + Num(Across, 2) + " across, " + Num(Over, 2) + " up";
							++Out.HandsFirstOff;
						}
					}
					// (on her casing, out to its edge; his feet over the sea, but coming up her hatches or her side)
					const bool bDeck = M.Doing != SeaShow::Swim::Hatch;
					if (bDeck && std::fabs(Across) > Row.Edge + 0.01) Off("past her casing's edge");
					if (bDeck && M.At.Z < 0.2) ++Out.HandsUnder;
					if (Along > Row.TowerAft && Along < Row.TowerFore && std::fabs(Across) < Row.TowerHalf) ++Out.HandsInTower;
					// (her deck gun's mount, half a metre across, and its barrel over it: a man's shoulders clear of both)
					if (Along > Row.GunFrom - 0.25 && Along < Row.GunTo + 0.25 && std::fabs(Across) < 0.75) ++Out.HandsAtGun;
					for (const SeaShow::ShipOut& S : Ships)
					{
						if (&S == Her || S.Doing == SeaShow::Fate::Gone || S.Dived > 1.0) continue;
						if (std::fabs(M.At.X - S.At.X) > S.Long || std::fabs(M.At.Y - S.At.Y) > S.Long) continue;
						if (Inside(Vec(M.At.X, M.At.Y, 0.0), S) > 0.0) ++Out.HandsInHull;
					}
				}
				// (her men standing still on her, or with their hands up, each with room of his own: none within 0.45 m of another)
				for (size_t I = 0; I < Hands.size(); ++I)
				{
					const SeaShow::ManOut& A = Hands[I];
					if (A.Doing != SeaShow::Swim::Stand && A.Doing != SeaShow::Swim::HandsUp) continue;
					for (size_t J = I + 1; J < Hands.size(); ++J)
					{
						const SeaShow::ManOut& B = Hands[J];
						if (B.Doing != SeaShow::Swim::Stand && B.Doing != SeaShow::Swim::HandsUp) continue;
						const double Apart = Flat(A.At - B.At);
						if (Apart >= 0.45) continue;
						if (!Out.HandsCrowded) Out.CrowdFirst = "men " + std::to_string(A.Key) + " and " + std::to_string(B.Key) + " at " + Num(Show.Shown(), 2) + " s";
						++Out.HandsCrowded;
						Out.CrowdLeast = std::min(Out.CrowdLeast, Apart);
					}
				}
				// (her captor's whaler, its own length and beam, and every man in it, clear of every hull afloat: round her bow or
				// her stern, never through her or him; lowered from his davits, it reaches the sea in four to six seconds)
				for (const SeaShow::FloatOut& W : Show.Whalers())
				{
					if (!Out.WhalerLowered.count(W.Key))
					{
						Out.WhalerLowered[W.Key] = { W.At.Z, Show.Shown() };
						++Out.WhalersSeen;
					}
					if (W.At.Z <= 1e-6 && !Out.WhalerAfloat.count(W.Key)) Out.WhalerAfloat[W.Key] = Show.Shown() - Out.WhalerLowered[W.Key].second;
					const Vec Long(std::sin(W.Heading), std::cos(W.Heading), 0.0);
					const double Half = std::max(0.0, 0.5 * (W.Long - W.Beam));
					const Vec Fore = Vec(W.At.X, W.At.Y, 0.0) + Long * Half, Aft = Vec(W.At.X, W.At.Y, 0.0) - Long * Half;
					for (const SeaShow::ShipOut& S : Ships)
					{
						if (S.Doing == SeaShow::Fate::Gone || S.Dived > 1.0) continue;
						if (std::fabs(W.At.X - S.At.X) > S.Long + W.Long || std::fabs(W.At.Y - S.At.Y) > S.Long + W.Long) continue;
						const Capsule C = HullOf(S);
						const double Into = C.R + 0.5 * W.Beam - SegmentToSegment(Fore, Aft, C.A, C.B);
						Out.WhalerWorst = std::max(Out.WhalerWorst, Into);
						if (Into > 0.0)
						{
							if (!Out.WhalerInHull) Out.WhalerInFirst = "whaler " + std::to_string(W.Key) + " in ship " + std::to_string(S.Key) + " at " + Num(Show.Shown(), 2) + " s, " + Num(Into, 2) + " m";
							++Out.WhalerInHull;
						}
					}
				}
				int InWhaler = 0;
				for (const SeaShow::ManOut& M : Hands)
				{
					if (M.Doing != SeaShow::Swim::Boat) continue;
					++InWhaler;
					for (const SeaShow::ShipOut& S : Ships)
					{
						if (S.Doing == SeaShow::Fate::Gone || S.Dived > 1.0) continue;
						if (std::fabs(M.At.X - S.At.X) > S.Long || std::fabs(M.At.Y - S.At.Y) > S.Long) continue;
						if (Inside(Vec(M.At.X, M.At.Y, 0.0), S) > 0.0) ++Out.OarsInHull;
					}
				}
				Out.MostInWhaler = std::max(Out.MostInWhaler, InWhaler);
				if (!Show.Whalers().empty()) Out.LastInWhaler = InWhaler;
				// (a struck boat's man in the water: seen on her casing or in her hatches first, never there from nothing)
				for (const SeaShow::ManOut& M : Show.Men())
				{
					if (!Out.StruckAt.count(M.Ship) || !Out.StruckMen.insert(M.Key).second || Out.HandEver.count(M.Key)) continue;
					if (!Out.MenNotFromDeck)
						Out.NotFromDeckFirst = "man " + std::to_string(M.Key) + " of ship " + std::to_string(M.Ship) + " at " + Num(Show.Shown(), 2) + " s, " +
						                       std::to_string(static_cast<int>(M.Doing));
					++Out.MenNotFromDeck;
				}
				// (gone over: his first place in the water against his last on her casing)
				for (const SeaShow::ManOut& M : Show.Men())
				{
					const auto Was = Out.LastHand.find(M.Key);
					if (Was == Out.LastHand.end() || HandNow.count(M.Key)) continue;
					if (Was->second.second == Out.Frames - 1)
					{
						Out.HandSwapWorst = std::max(Out.HandSwapWorst, (M.At - Was->second.first).Length());
						++Out.Swaps;
					}
					Out.LastHand.erase(Was);
				}
				for (const SeaShow::ShipOut& S : Ships)
				{
					if (S.bFiring && S.Aim >= 0)
					{
						const auto On = Out.StruckAt.find(S.Aim);
						if (On != Out.StruckAt.end() && Show.Shown() > On->second + 5.0) ++Out.FiredOnStruck;
					}
					if (!S.bPrize) continue;
					const auto Held = Out.PrizeDown.find(S.Key);
					if (Held == Out.PrizeDown.end()) Out.PrizeDown[S.Key] = S.Down;
					else if (std::fabs(S.Down - Held->second) > 1e-6) ++Out.PrizeDownMoved;
				}
			}
			for (const SeaShow::PlaneOut& P : Show.Planes())
			{
				auto Was = LastPlane.find(P.Key);
				if (Was != LastPlane.end())
				{
					const double Pop = (P.At - Was->second).Length() - (P.Speed * 1.5 + 30.0) * Dt;
					if (Pop > Out.MostPlanePop)
					{
						Out.MostPlanePop = Pop;
						Out.PlanePopAt = "aircraft " + std::to_string(P.Key) + " (" + P.Model + ", " + P.Role + (P.bFalling ? ", falling" : "") + ") at " + Num(Show.Shown(), 2) + " s, " +
						                 Num(P.Speed, 0) + " m/s, " + Num(P.At.Z, 0) + " m up, moved " + Num((P.At - Was->second).Length(), 1) + " m";
					}
				}
				LastPlane[P.Key] = P.At;
				if (!P.bFalling && P.At.Z < -1.0) ++Out.PlanesUnder;
			}
			Out.MostTorps = std::max(Out.MostTorps, static_cast<int>(Show.Torpedoes().size()));
			// (b) each track's head against every ship of its side (the one it left apart until its head is 2 m out of her)
			Out.HeadWas.clear();
			for (const SeaShow::TorpOut& O : Show.Torpedoes())
			{
				Out.HeadWas[O.Key] = O.At;
				Out.TrackPiece.emplace(O.Key, O.Piece);
				auto Salvo = Out.TrackWater.find(O.Key);
				if (Salvo == Out.TrackWater.end())
				{
					// (first seen, as it starts: its salvo, the launching piece's last told at or before then, its water as wide
					// at the firing point as the piece's ships' half beam)
					const auto Born = Out.TrackBorn.find(O.Key);
					const double Started = Born != Out.TrackBorn.end() ? Born->second : Show.Shown();
					int Which = -1;
					for (size_t K = 0; K < Out.Waters.size(); ++K)
						if (Out.Waters[K].Piece == O.Piece && Out.Waters[K].T <= Started + 1e-6) Which = static_cast<int>(K);
					Salvo = Out.TrackWater.emplace(O.Key, Which).first;
					if (Which >= 0 && Out.Waters[static_cast<size_t>(Which)].Half < 0.0)
						for (const SeaShow::ShipOut& S : Ships)
							if (S.Piece == O.Piece)
							{
								Out.Waters[static_cast<size_t>(Which)].Half = S.Beam * 0.5;
								Out.Waters[static_cast<size_t>(Which)].Long = S.Long;
								break;
							}
					// (where it starts: at the side of the ship it left, or in its salvo's water from the firing point)
					++Out.StartsChecked;
					std::string Away;
					if (O.bFromPoint)
					{
						++Out.StartsFromPoint;
						double Along = 0.0;
						if (Which < 0 || !InSalvoWater(Out.Waters[static_cast<size_t>(Which)], O.From, 0.5, Along)) Away = "from its salvo's firing point, out of its water";
						else
						{
							// (and at the point: never put out ahead in the water)
							const Played::Water& W = Out.Waters[static_cast<size_t>(Which)];
							const double Off = Flat(Vec(O.From.X - W.P.X, O.From.Y - W.P.Y, 0.0));
							Out.MostPointOff = std::max(Out.MostPointOff, Off);
							if (Off > std::max(0.0, W.Long) + PointNear) Away = Num(Off, 0) + " m from its salvo's firing point";
						}
					}
					else if (O.Ship >= 0)
					{
						const SeaShow::ShipOut* Her = nullptr;
						for (const SeaShow::ShipOut& S : Ships)
							if (S.Key == O.Ship) Her = &S;
						const double Off = Her ? -Inside(O.From, *Her) : 1e9;
						if (Her) Out.MostStartOff = std::max(Out.MostStartOff, Off);
						if (Off > StartNear) Away = Her ? Num(Off, 0) + " m from ship " + std::to_string(O.Ship) + "'s side" : "from ship " + std::to_string(O.Ship) + ", not drawn";
					}
					else Away = "from no ship nor its salvo's firing point";
					if (!Away.empty())
					{
						++Out.StartsAway;
						if (Out.StartAwayFirst.empty()) Out.StartAwayFirst = "track " + std::to_string(O.Key) + " at " + Num(Show.Shown(), 2) + " s, " + Away;
					}
				}
				const Played::Water* InSalvo = Salvo->second >= 0 ? &Out.Waters[static_cast<size_t>(Salvo->second)] : nullptr;
				for (const SeaShow::ShipOut& S : Ships)
				{
					if (S.Side != O.Side || S.Doing == SeaShow::Fate::Gone) continue;
					if (std::fabs(S.At.X - O.At.X) > S.Long + 100.0 || std::fabs(S.At.Y - O.At.Y) > S.Long + 100.0) continue;
					const Capsule C = HullOf(S);
					const double Gap = PointToSegment(O.At, C.A, C.B) - C.R;
					if (S.Key == O.Ship && !Out.OutOfHer.count(O.Key))
					{
						// (out of her once 2 m clear of her hull, (a)'s own bound: a boat's head leaving her bow tubes too)
						if (Gap < 2.0) continue;
						Out.OutOfHer.insert(O.Key);
					}
					if (Gap < Out.LeastPass)
					{
						Out.LeastPass = Gap;
						Out.LeastPassAt = "track " + std::to_string(O.Key) + " by ship " + std::to_string(S.Key) + " at " + Num(Show.Shown(), 2) + " s" + (O.bRunOn ? ", running on" : "");
					}
					if (Gap < SeaShow::Show::TrackClear) Out.CloseShips.insert({ O.Key, S.Key });
					if (Gap < 0.0)
					{
						// (another piece's ship: in the salvo's water ahead of its heads, or anywhere else)
						const bool bOwn = !O.bRunOn && S.Piece == O.Piece;
						const bool bWater = !O.bRunOn && !bOwn && InSalvo && InWaterAhead(*InSalvo, S, Show.Shown());
						std::set<std::pair<int, int>>& Into = O.bRunOn ? Out.ThroughRunOn : bOwn ? Out.ThroughOwn : bWater ? Out.ThroughWater : Out.ThroughScene;
						const bool bNew = Into.insert({ O.Key, S.Key }).second;
						const char* Where = O.bRunOn ? ", running on" : bOwn ? ", her own piece's" : bWater ? ", in the salvo's water ahead of its heads" : ", out of the salvo's water ahead of its heads";
						if (bNew && std::getenv("SEA_SHOW_TORPS"))
							std::printf("    track %d through ship %d (piece %d) at %.2f s, its head at (%.0f, %.0f), she at (%.0f, %.0f) heading %.0f%s\n", O.Key, S.Key, S.Piece, Show.Shown(), O.At.X, O.At.Y,
							            S.At.X, S.At.Y, S.Heading, Where);
						if (bNew)
						{
							const std::string Said = "track " + std::to_string(O.Key) + " through ship " + std::to_string(S.Key) + " (piece " + std::to_string(S.Piece) + ") at " + Num(Show.Shown(), 2) + " s" + Where;
							std::string& First = O.bRunOn ? Out.ThroughFirstRunOn : bOwn ? Out.ThroughFirstOwn : bWater ? Out.ThroughFirstWater : Out.ThroughFirstScene;
							if (First.empty()) First = Said;
							if (Out.ThroughFirst.empty()) Out.ThroughFirst = Said;
						}
					}
				}
			}

			// The ships in each piece's line: never more than the view before says, nor fewer than the view after.
			while (Seen + 1 < Rec.Views.size() && Rec.Views[Seen + 1].Head.T <= Show.Shown() + 1e-9) ++Seen;
			if (Seen + 1 < Rec.Views.size() || Show.Shown() >= EndT - 1e-9)
			{
				std::map<int, int> InLine;
				for (const SeaShow::ShipOut& S : Ships)
					if (S.Doing == SeaShow::Fate::Line) ++InLine[S.Piece];
				const SeaFeed::Frame& A = Rec.Views[Seen];
				const SeaFeed::Frame& B = Rec.Views[std::min(Seen + 1, Rec.Views.size() - 1)];
				std::map<int, int> After;
				for (const SeaShow::Piece& P : B.Pieces) After[P.Id] = P.Ships;
				for (const SeaShow::Piece& P : A.Pieces)
				{
					const int Hi = P.Ships, Lo = After.count(P.Id) ? std::min(P.Ships, After[P.Id]) : P.Ships;
					const int Has = InLine.count(P.Id) ? InLine[P.Id] : 0;
					if (Has < Lo || Has > Hi)
					{
						if (!Out.LineOff) Out.LineOffFirst = "piece " + std::to_string(P.Id) + " at " + Num(Show.Shown()) + " s: " + std::to_string(Has) + " in line, the battle " + std::to_string(Lo) + " to " + std::to_string(Hi);
						++Out.LineOff;
						if (Show.Shown() >= EndT - 1e-9) ++Out.LineOffEnd;
					}
				}
			}
			// A boat attacked where the battle has her, drawn there: within 30 m of it as the charges go in and as the blow lands
			// (the battle lays each drop within 5 m of its boat; drawn 120 m and more off it, a pattern burst far from her while a
			// lone burst struck her, and an ahead ring fell 124 m from its bombs' bursts: the review of 24 November, the second)
			while (NextAttack < Attacks.size() && Attacks[NextAttack].T <= Show.Shown() + 1e-9)
			{
				const AtBoat& A = Attacks[NextAttack++];
				double Off = -1.0;
				for (const SeaShow::ShipOut& S : Ships)
					if (S.Piece == A.Piece && S.Class == "ss" && (Off < 0.0 || std::hypot(S.At.X - A.X, S.At.Y - A.Y) < Off)) Off = std::hypot(S.At.X - A.X, S.At.Y - A.Y);
				if (Off < 0.0) continue;
				++Out.AttacksJudged;
				if (Off > Out.MostAttackOff)
				{
					Out.MostAttackOff = Off;
					Out.AttackOffAt = A.What + " on piece " + std::to_string(A.Piece) + " at " + Num(A.T, 1) + " s";
				}
			}
			// A boat in her line whose depth the battle tells steady now (the view before and the view after alike): never past it
			// the way it last went, coming down or coming up to it (the review of 24 November, the second: 1.25 m past 68 m).
			{
				const size_t After = std::min(Seen + 1, Rec.Views.size() - 1);
				for (const SeaShow::ShipOut& S : Ships)
				{
					if (S.Class != "ss" || S.Doing != SeaShow::Fate::Line) continue;
					const auto KA = KeelAt[Seen].find(S.Piece), KB = KeelAt[After].find(S.Piece);
					if (KA == KeelAt[Seen].end() || KB == KeelAt[After].end() || std::fabs(KA->second - KB->second) > 1e-9) continue;
					const auto Way = KeelWay[Seen].find(S.Piece);
					if (Way == KeelWay[Seen].end()) continue;
					const double Pass = Way->second > 0 ? S.Keel - KA->second : KA->second - S.Keel;
					if (Pass > Out.MostPass)
					{
						Out.MostPass = Pass;
						Out.PassAt = "ship " + std::to_string(S.Key) + " at " + Num(Show.Shown(), 2) + " s, " + Num(S.Keel, 2) + " m against " + Num(KA->second, 2) + " told";
					}
				}
			}

			if (Track && Show.Shown() >= NextSample - 1e-9)
			{
				NextSample += 1.0;
				for (const SeaShow::ShipOut& S : Ships)
				{
					const char* Doing = S.Doing == SeaShow::Fate::Line ? "line" : S.Doing == SeaShow::Fate::Limping ? "limping" : S.Doing == SeaShow::Fate::Sinking ? "sinking" : "gone";
					*Track << Num(Show.Shown(), 2) << ",ship," << S.Key << "," << S.Piece << "," << S.Side << "," << S.Class << "," << S.Nation << "," << Num(S.At.X, 1) << ","
					       << Num(S.At.Y, 1) << "," << Num(S.At.Z, 1) << "," << Num(S.Heading, 1) << "," << Num(S.Heel, 2) << "," << Num(S.Speed, 1) << "," << Doing << ","
					       << (S.bFiring ? "fire" : "") << (S.bScreen ? " smoke" : "") << (S.Doing == SeaShow::Fate::Sinking ? " " + S.How : std::string()) << (S.bShown ? "" : " unseen") << "\n";
				}
				for (const SeaShow::PlaneOut& P : Show.Planes())
				{
					*Track << Num(Show.Shown(), 2) << ",plane," << P.Key << ",," << P.Side << "," << P.Role << "," << P.Model << "," << Num(P.At.X, 0) << "," << Num(P.At.Y, 0) << ","
					       << Num(P.At.Z, 0) << "," << Num(P.Heading, 0) << "," << Num(P.Bank, 0) << "," << Num(P.Speed, 0) << "," << (P.bFalling ? "falling" : "") << ",\n";
				}
				for (const SeaShow::TorpOut& O : Show.Torpedoes())
				{
					*Track << Num(Show.Shown(), 2) << ",torp," << O.Key << ",," << O.Side << ",,," << Num(O.At.X, 0) << "," << Num(O.At.Y, 0) << ",0," << Num(O.Heading * 180.0 / Pi, 0)
					       << ",," << Num(O.Speed, 0) << ",,\n";
				}
			}

			if (T >= EndT - 1e-9) break;
			T = std::min(EndT, T + Dt);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
		}

		for (const SeaShow::ShipOut& S : Show.Ships())
			if (S.Doing != SeaShow::Fate::Sinking) Out.EndAt[S.Key] = S.At;
		// The slicks drawn (Show::Slicks, as the looks have them), counted by the ship that laid each against the ships sent
		// down: hers for every one, one each, and more only for a ship given up, abandoned or struck that is still settling
		// or held afloat a prize at the end (her slick laid as she was left). The review of 24 November, the second.
		{
			std::map<int, int> SlickBy;
			for (const SeaShow::SlickOut& Sl : Show.Slicks()) ++SlickBy[Sl.Ship];
			for (const int Key : Out.Sank)
			{
				if (SlickBy.count(Key)) ++Out.SlicksForSunk;
				else if (Out.SlickOddAt.empty()) Out.SlickOddAt = "ship " + std::to_string(Key) + " went down with none";
			}
			for (const auto& Laid : SlickBy)
			{
				Out.SlicksDrawn += Laid.second;
				const SeaShow::ShipOut* Left = Show.Ship(Laid.first);
				const bool bSettling = Left && (Left->Doing == SeaShow::Fate::Sinking || Left->bPrize || Left->Struck >= 0.0);
				if (Laid.second == 1 && (Out.Sank.count(Laid.first) || bSettling))
				{
					Out.SlicksSettling += Out.Sank.count(Laid.first) ? 0 : 1;
					continue;
				}
				++Out.SlicksOdd;
				if (Out.SlickOddAt.empty())
					Out.SlickOddAt = "ship " + std::to_string(Laid.first) + ": " + std::to_string(Laid.second) + (Laid.second == 1 ? " slick, neither gone down nor settling" : " slicks");
			}
		}
		for (const auto& Held : Out.PrizeDown)
		{
			const SeaShow::ShipOut* Prize = Show.Ship(Held.first);
			if (!Prize || Prize->Doing == SeaShow::Fate::Gone || !Prize->bPrize) ++Out.PrizesGone;
		}
		Out.EndWords = Show.Describe();
		Out.Check = Show.Checked();
		Out.Guns = Show.Guns();
		Out.Check.DodgesOpen = Show.OpenDodges();
		Out.StreamsOpenAtEnd = static_cast<int>(Out.OpenStreams.size());
		Out.PlanesUpAtEnd = static_cast<int>(Show.Planes().size());
		Out.ColumnsPeak = Show.Columns.Peak;
		Out.ColumnsMost = Show.Columns.Most;
		Out.ColumnsGiven = Show.Columns.Given;
		Out.ColumnsRefused = Show.Columns.Refused;
		Out.Wind = Show.Wind();
		Out.SeaState = Show.SeaState();
		Out.ContactAt = Show.ContactAt();
		Out.Leaks = Show.OilLeaks();
		Out.EndShown = Show.Shown();
		return Out;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::fprintf(stderr, "usage: sea_show_test <recording.json> [out-dir] [frames-per-second]\n");
		return 2;
	}
	const std::string Path = Argv[1];
	const std::string OutDir = Argc > 2 ? Argv[2] : ".";
	const double Fps = Argc > 3 ? std::atof(Argv[3]) : 60.0;

	std::ifstream In(Path, std::ios::binary);
	if (!In)
	{
		std::fprintf(stderr, "cannot read %s\n", Path.c_str());
		return 2;
	}
	std::stringstream Buffer;
	Buffer << In.rdbuf();
	SeaFeed::Recording Rec;
	std::string Error;
	const auto Read0 = std::chrono::steady_clock::now();
	if (!SeaFeed::ReadRecording(Buffer.str(), Rec, Error))
	{
		std::fprintf(stderr, "%s: %s\n", Path.c_str(), Error.c_str());
		return 2;
	}
	const double ReadMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Read0).count();

	// What the battle said, for the show to be held to.
	int Events = 0, Told = 0, LineTurns = 0, Sunk = 0, Burning = 0, TorpSalvos = 0, TorpFull = 0, TorpHits = 0, Strikes = 0, StrikesLanded = 0, Raids = 0;
	int DiveEvents = 0, ChargeEvents = 0, ChargeHits = 0, Starshells = 0, Rescues = 0, Boats = 0; // a convoy's night (ruling 241)
	int MenTold = 0, OilTold = 0, AbandonTold = 0; // the naval rules' sailor events (22 November)
	std::map<int, int> DivesOf;                    // (the dives told of each boat, by piece)
	bool bGunfire = false;
	// (a boat's deck gun and a merchant's gun, the convoy battle's: told on some view, their actions told, the hits each piece
	// was told it took of them, one entry a hit)
	bool bDeckGunTold = false, bMerchantGunTold = false;
	int GunActionsTold = 0, GunHitEventsTold = 0, GunHitsTold = 0;
	std::map<int, std::vector<double>> GunHitsOn;
	// (and each hit event told of a gun, by when, the piece that fired it and the piece it struck: one round each)
	std::vector<std::tuple<double, int, int>> GunHitsFrom;
	std::map<int, std::string> ClassOf;
	std::set<int> Pieces;
	for (const SeaFeed::Frame& F : Rec.Views)
	{
		for (const SeaShow::Piece& P : F.Pieces)
		{
			Pieces.insert(P.Id);
			ClassOf[P.Id] = P.Class;
			if (P.Engaged >= 0) bGunfire = true;
			if (P.GunOn >= 0 && P.Class == "ss") bDeckGunTold = true;
			if (P.GunOn >= 0 && P.Class == "mv") bMerchantGunTold = true;
		}
		for (const SeaShow::Event& E : F.Events)
		{
			++Events;
			if (!E.Text.empty()) ++Told;
			if (E.What == "sea:sunk") ++Sunk;
			else if (E.What == "sea:burning") ++Burning;
			else if (E.What == "sea:torpedo") { ++TorpSalvos; if (!E.bShare || E.Share > 0.0) ++TorpFull; }
			else if (E.What == "sea:torpedoHit") ++TorpHits;
			else if (E.What == "ability" && E.Key == "strike") ++Strikes;
			else if (E.What == "sea:strike" && E.Landed > 0.0) ++StrikesLanded;
			else if (E.What == "sea:air") ++Raids;
			else if (E.What == "sea:line") ++LineTurns;
			else if (E.What == "sea:dive")
			{
				++DiveEvents;
				++DivesOf[E.Unit];
			}
			else if (E.What == "sea:depthCharge") ++ChargeEvents;
			else if (E.What == "sea:depthChargeHit") ++ChargeHits;
			else if (E.What == "sea:starshell") ++Starshells;
			else if (E.What == "sea:rescue") ++Rescues;
			else if (E.What == "sea:men") ++MenTold;
			else if (E.What == "sea:oil") ++OilTold;
			else if (E.What == "sea:abandon") ++AbandonTold;
			else if (E.What == "sea:gun") ++GunActionsTold;
			else if (E.What == "sea:gunHit")
			{
				++GunHitEventsTold;
				for (int K = 0; K < std::max(1, E.N); ++K)
				{
					++GunHitsTold;
					GunHitsOn[E.Unit].push_back(E.T);
				}
				if (E.From >= 0 && E.Unit >= 0) GunHitsFrom.push_back({ E.T, E.From, E.Unit });
			}
		}
	}
	const SeaFeed::Frame& Last = Rec.Views.back();
	std::map<int, int> EndShips;
	for (const SeaShow::Piece& P : Last.Pieces) EndShips[P.Id] = P.Ships;
	int ShipsAtStart = 0;
	for (const SeaShow::Piece& P : Rec.Views.front().Pieces)
	{
		ShipsAtStart += P.Ships;
		if (P.Class == "ss") Boats += P.Ships;
	}

	std::printf("%s: %s (%s), %zu views, %.0f battle s, %zu pieces, %d ships; %d events: %d sunk, %d burning, %d torpedo salvos (%d with tracks, %d hits), %d strikes (%d landed), %d raids\n",
	            Rec.Key.c_str(), Rec.Board.Title.c_str(), Rec.Board.Date.c_str(), Rec.Views.size(), Last.Head.T - Rec.Views.front().Head.T, Pieces.size(), ShipsAtStart, Events, Sunk, Burning,
	            TorpSalvos, TorpFull, TorpHits, Strikes, StrikesLanded, Raids);
	std::printf("  read in %.0f ms; the winner %s (%s)\n", ReadMs, Rec.Card.Winner.c_str(), Rec.Card.Level.c_str());
	// (the naval rules' switch for their own torpedoes' water, Brian 25 November 12:52Z: there the rules keep own ships out
	// of a running salvo's water until its heads have passed, and a track's head through one is a failure. Without it, own
	// ships may steer into running tracks: the rules' side, reported. A recording made with it on says so in its field,
	// ownWater true (from 27 November the rules' recorder and TC.seaStart write it on every own-water battle, the naval
	// rules' c1027cae3; a stand-in may too), or is named in the list run.sh gives, SEA_SHOW_OWN_WATER
	// (Tools/sea_show/own_water.txt: a line each, the recording's name without .json; before 27 November the rules' recorder
	// wrote no mark of it, and the list stays for anything recorded then). The field's own reading is kept apart,
	// bOwnWaterByField, whatever the list says)
	const std::string Night = [&Path]() {
		std::string Name = Path.substr(Path.find_last_of("/\\") == std::string::npos ? 0 : Path.find_last_of("/\\") + 1);
		if (Name.size() > 5 && Name.compare(Name.size() - 5, 5, ".json") == 0) Name.resize(Name.size() - 5);
		return Name;
	}();
	bool bOwnWater = false, bOwnWaterByField = false;
	std::string OwnWaterBy;
	{
		const std::string& Text = Buffer.str();
		const size_t FieldAt = Text.find("\"field\""), ViewsAt = Text.find("\"views\"");
		const size_t Key = FieldAt == std::string::npos ? std::string::npos : Text.find("\"ownWater\"", FieldAt);
		if (Key != std::string::npos && (ViewsAt == std::string::npos || Key < ViewsAt))
		{
			const size_t Value = Text.find_first_not_of(" \t\r\n:", Key + 10);
			bOwnWater = Value != std::string::npos && Text.compare(Value, 4, "true") == 0;
			if (bOwnWater) OwnWaterBy = "its field";
			bOwnWaterByField = bOwnWater;
		}
		if (const char* ListPath = std::getenv("SEA_SHOW_OWN_WATER"))
		{
			std::ifstream ListIn(ListPath);
			std::string Row;
			while (std::getline(ListIn, Row))
			{
				while (!Row.empty() && (Row.back() == '\r' || Row.back() == ' ' || Row.back() == '\t')) Row.pop_back();
				if (Row.empty() || Row[0] == '#' || Row != Night) continue;
				bOwnWater = true;
				OwnWaterBy = "the own-water list";
			}
		}
	}

	// (by the recording's file name: two recordings of one battle, before and after a rules change, keep a track each)
	std::ofstream Track(OutDir + "/" + Night + "-sea-track.csv");
	Track << "t,kind,key,piece,side,class,nation,x,y,z,heading,heel,speed,doing,extra\n";
	// (the player's side as the game takes it, the first view's "me": an enemy boat drawn only once found, SetMine)
	const int Player = SeaFeed::SideOf(Rec.Views.front().Head.Me);
	// A boat that strikes (sea:surrender, the naval rules behind their subSurrender switch): each told, how she ends (sunk
	// scuttled after it; or taken, none), the rescues sent to her men, and anything of the fight on her after it (a hit, a
	// pattern, a gun's action or a line engaged on her piece, a view's gun on it): the rules cease fire on her.
	int SurrenderTold = 0, CapturedTold = 0, ScuttledStruck = 0, RescueOnStruck = 0, FoughtOnStruck = 0;
	{
		std::map<int, std::pair<double, std::string>> StruckOf;
		std::set<int> SunkAfter;
		for (const SeaFeed::Frame& F : Rec.Views)
			for (const SeaShow::Event& E : F.Events)
				if (E.What == "sea:surrender" && !StruckOf.count(E.Unit))
				{
					++SurrenderTold;
					StruckOf[E.Unit] = { E.T, E.How };
				}
		auto After = [&StruckOf](int Unit, double T) { const auto It = StruckOf.find(Unit); return It != StruckOf.end() && T > It->second.first + 1e-9; };
		for (const SeaFeed::Frame& F : Rec.Views)
		{
			for (const SeaShow::Piece& Pc : F.Pieces)
				if ((Pc.Engaged >= 0 && After(Pc.Engaged, F.Head.T)) || (Pc.GunOn >= 0 && After(Pc.GunOn, F.Head.T))) ++FoughtOnStruck;
			for (const SeaShow::Event& E : F.Events)
			{
				if (E.What == "sea:sunk" && After(E.Unit, E.T - 1e-6))
				{
					SunkAfter.insert(E.Unit);
					if (E.How == "scuttled") ++ScuttledStruck;
				}
				if (E.What == "sea:rescue" && (After(E.WreckOf, E.T) || After(E.On, E.T))) ++RescueOnStruck;
				if (((E.What == "sea:gunHit" || E.What == "sea:depthChargeHit" || E.What == "sea:torpedoHit") && After(E.Unit, E.T)) ||
				    ((E.What == "sea:depthCharge" || (E.What == "sea:gun" && E.Why != "cease")) && After(E.On, E.T)))
					++FoughtOnStruck;
			}
		}
		for (const auto& Pair : StruckOf)
			if (Pair.second.second == "captured" && !SunkAfter.count(Pair.first)) ++CapturedTold;
	}
	const Played P = Play(Rec, Fps, &Track, Player);
	const Played Again = Play(Rec, Fps, nullptr, Player);
	const Played Half = Play(Rec, Fps * 0.5, nullptr, Player);
	// (the dramatic moments' item 10: the show keeping none of its oil leaks, Show::bKeepLeaks, to hold it frame for frame to
	// the show that keeps them)
	const Played Dry = Play(Rec, Fps, nullptr, Player, false);
	const SeaShow::Checks& C = P.Check;
	// B4's come-back, forced (the pre-check, 21 November 19:24Z): no strike flown after the battle's first 150 s, so each
	// ship that dodged has quiet water to come back to her place in, and every dodge is judged before the end.
	SeaShow::Checks Quiet;
	if (StrikesLanded > 0)
	{
		SeaFeed::Recording Cut = Rec;
		const double From = Rec.Views.front().Head.T + 150.0;
		for (SeaFeed::Frame& F : Cut.Views)
		{
			F.Events.erase(std::remove_if(F.Events.begin(), F.Events.end(), [From](const SeaShow::Event& E) { return E.T > From && E.What == "ability" && E.Key == "strike"; }),
			               F.Events.end());
		}
		Quiet = Play(Cut, Fps, nullptr, Player).Check;
	}

	std::printf("  effects:");
	for (const auto& Pair : P.Fx) std::printf(" %s %d", Pair.first.c_str(), Pair.second);
	std::printf("\n  sounds:");
	for (const auto& Pair : P.Sounds) std::printf(" %s %d", Pair.first.c_str(), Pair.second);
	std::printf("\n  ways down:");
	for (const auto& Pair : C.SinksBy) std::printf(" %s %d", Pair.first.c_str(), Pair.second);
	const double WindFrom = std::fmod(std::atan2(-P.Wind.X, -P.Wind.Y) + 2.0 * Pi, 2.0 * Pi);
	std::printf("\n  wind from %.0f deg at %.1f m/s, sea state %.0f; contact at %.0f s; columns given %d, refused %d, %d at once at the most\n", WindFrom * 180.0 / Pi,
	            Flat(P.Wind), P.SeaState, P.ContactAt, P.ColumnsGiven, P.ColumnsRefused, P.ColumnsPeak);
	std::printf("  hits owed by gunfire %.1f, left unshown %.1f; screens %d (%d at once), tracks %d (%d at once), aircraft up %d at the most, cover up %d\n", C.OwedAll, C.OwedLeft,
	            C.Screens, C.MostScreens, C.TracksRun, C.MostTracks, C.MostPlanes, C.CoverUp);
	std::printf("  followers giving way to their own line crossing ahead: %.1f s; ships keeping clear of others: %d, %.1f ship-seconds altered\n", C.GaveWay, C.ClearShips, C.KeptClear);
	// (c)'s jumps against the show's own measure of the jump the track as fired at the battle's moment would have made (its
	// shadow, the same hit), and the most a hit's track's jump passed it by
	double MostJumpOver = 0.0;
	std::string MostJumpOverAt;
	for (size_t K = 0; K < P.HitJumps.size() && K < C.HitShadowGap.size(); ++K)
	{
		if (C.HitShadowGap[K] < 0.0) continue;
		if (P.HitJumps[K] - C.HitShadowGap[K] > MostJumpOver)
		{
			MostJumpOver = P.HitJumps[K] - C.HitShadowGap[K];
			MostJumpOverAt = "hit " + std::to_string(K + 1) + ": " + Num(P.HitJumps[K], 0) + " m against " + Num(C.HitShadowGap[K], 0) + " m";
		}
	}
	// (each salvo the battle fired with tubes: one track drawn of it at the least)
	int SalvosUndrawn = 0;
	std::string SalvoUndrawnAt;
	for (size_t K = 0; K < C.SalvoTubes.size() && K < C.SalvoTracks.size(); ++K)
		if (C.SalvoTubes[K] > 0 && C.SalvoTracks[K] == 0)
		{
			++SalvosUndrawn;
			if (SalvoUndrawnAt.empty()) SalvoUndrawnAt = "salvo " + std::to_string(K + 1) + ", " + std::to_string(C.SalvoTubes[K]) + " tubes";
		}
	const int DroppedElse = C.TracksDropped - C.TracksDroppedOwn - C.TracksDroppedWater;
	if (TorpSalvos > 0)
	{
		// Torpedoes and the ships of their own side (Brian, 25 November 12:52Z): (a) at each start, (b) over each run, (c) the hits.
		std::printf("  torpedoes and their own side%s: %d tracks fired (%d held for an own ship in their way, the longest %.1f s; %d of them from the salvo's firing point; %d never drawn); "
		            "%d stopped at the aim for an own ship in their run on, %d stopped running on as one came across; %d tubes fired at a hit\n",
		            bOwnWater ? (" (recorded with the rules' own-water switch, by " + OwnWaterBy + ")").c_str() : "", C.TracksRun, C.TracksHeld, C.MostHold, C.TracksMoved, C.TracksDropped,
		            C.TracksCut, C.TracksStopped, C.TubesAtHit);
		if (C.TracksDropped > 0)
			std::printf("    never drawn: %d; %d of them for her own piece's ships alone in her ways, %d for other pieces' ships in her salvo's water ahead of its heads (the rules' side), "
			            "%d the scene's own otherwise\n",
			            C.TracksDropped, C.TracksDroppedOwn, C.TracksDroppedWater, DroppedElse);
		std::printf("    by salvo: %zu told with tubes, %d with none of them drawn%s\n", C.SalvoTubes.size(), SalvosUndrawn, SalvoUndrawnAt.empty() ? "" : (" (first " + SalvoUndrawnAt + ")").c_str());
		std::printf("    (a) at each start: %d lines, the least clear of another own hull %s m beyond her half beam (%s; the show's own %s m), of her own hull %s m; %d foul; %d starts, %d from the "
		            "salvo's firing point (%s m from it at the most), %d away from the ship it left (%s m beyond her half beam at the most) or from its salvo's firing point%s\n",
		            P.TracksChecked, P.LeastLaunch < 1e8 ? Num(P.LeastLaunch, 1).c_str() : "-", P.LeastLaunchAt.empty() ? "no own ship near" : P.LeastLaunchAt.c_str(),
		            C.LeastTrackGap < 1e8 ? Num(C.LeastTrackGap, 1).c_str() : "-", P.LeastOwnLaunch < 1e8 ? Num(P.LeastOwnLaunch, 1).c_str() : "-", P.TracksFoul, P.StartsChecked, P.StartsFromPoint,
		            Num(P.MostPointOff, 1).c_str(), P.StartsAway, Num(P.MostStartOff, 1).c_str(), P.StartAwayFirst.empty() ? "" : (" (first " + P.StartAwayFirst + ")").c_str());
		std::printf("    (b) over each run: the nearest pass of a head to an own hull %s m (%s); %zu track-ship pairs within %.0f m; through a hull: %zu of its own piece, %zu of another piece in the salvo's "
		            "water ahead of its heads%s, %zu of another piece anywhere else (the scene's own), %zu running on%s\n",
		            P.LeastPass < 1e8 ? Num(P.LeastPass, 1).c_str() : "-", P.LeastPassAt.empty() ? "none near" : P.LeastPassAt.c_str(), P.CloseShips.size(), SeaShow::Show::TrackClear,
		            P.ThroughOwn.size(), P.ThroughWater.size(), P.ThroughWater.empty() ? "" : bOwnWater ? " (the rules keep them out here: a failure)" : " (recorded without the rules' switch: ships steering into running tracks, the rules' side)",
		            P.ThroughScene.size(), P.ThroughRunOn.size(), P.ThroughFirst.empty() ? "" : (" (first " + P.ThroughFirst + ")").c_str());
		std::printf("    (c) the hits: %d of %d drawn ending a track at her side, at most %.3f s from the battle's moment, the head %.0f m from her side the frame before at the most (%.0f m past the "
		            "battle's moment's own%s); the youngest track a hit ended %s; %d begun in the hit's frame, %d of another piece than the one the hit came from (or of none known), "
		            "%d run less than a third of the run, %d jumping through an own hull%s\n",
		            P.HitsEndingTrack, TorpHits, P.MostHitLate, P.MostHitJump, MostJumpOver, MostJumpOverAt.empty() ? "" : (", " + MostJumpOverAt).c_str(),
		            P.LeastHitAge < 1e8 ? (Num(P.LeastHitAge, 1) + " s old (" + P.LeastHitAgeAt + ")").c_str() : "-", P.HitsTrackNew, P.HitsTrackOtherPiece, P.HitsTrackYoung, P.HitPathsFoul,
		            P.HitFirstOdd.empty() ? "" : (" (first " + P.HitFirstOdd + ")").c_str());
	}
	std::printf("  where ships went down: %d (%d with men in the water of %d due); men in the water %d in truth, %d shown (%.0f%%), %d at once at the most (%d drawn), %d dead, %d picked up, "
	            "%d pushed aside by a ship, %d dead gone under for room; %d floats (%d rafts, %d boats), %d slicks (%d alight)\n",
	            C.Wrecks, C.WrecksManned, C.WrecksDue, C.MenReal, C.MenKept, C.MenReal ? 100.0 * C.MenKept / C.MenReal : 100.0, C.MostMen, P.MostMenSeen, C.MenDead, C.MenPicked,
	            C.MenSwept, C.MenUnder, C.Floats, C.Rafts, C.Boats, C.Slicks, C.SlicksAlight);
	// (ships the battle's own count took out of her line with no word of how by then: given up, as one abandoned, Show::Untold)
	if (C.LeftUntold > 0) std::printf("  ships out of the fight by the battle's count alone, given up untold: %d\n", C.LeftUntold);
	if (SurrenderTold > 0)
		std::printf("  boats struck: %d of %d told (%d unmatched); %d men out on their casings (%d at once at the most, %d man-frames with hands up), %d over from them of %d, "
		            "%d prisoners, %d prizes (%d boarders below); worst hand step %.2f m beyond his pace (%s), over the side %.2f m (%d)\n",
		            C.Struck, SurrenderTold, C.StruckUnmatched, C.HandsOut, P.MostHands, P.HandsUp, C.OverFromDeck, C.MenOfStruck, C.Prisoners, C.Prizes, C.BoardersBelow,
		            P.MostHandPop, P.HandPopAt.empty() ? "none" : P.HandPopAt.c_str(), P.HandSwapWorst, P.Swaps);
	std::printf("  worst turn: %s; rudder: %s; heel: %s; lead: %s; off the track: %s; stations kept up to %.0f m off the battle's place\n", C.TurnWorst.c_str(),
	            C.RudderWorst.c_str(), C.HeelWorst.c_str(), C.LeadWorst.c_str(), C.GapWorst.c_str(), C.MostKeep);
	if (P.MostPlanePop > 0.0) std::printf("  worst aircraft step: %s\n", P.PlanePopAt.c_str());
	if (!C.OwedBy.empty())
	{
		std::printf("  hits owed at the end:");
		for (const auto& Pair : C.OwedBy) std::printf(" piece %d %.1f", Pair.first, Pair.second);
		std::printf("\n");
	}
	if (!P.TouchPairs.empty())
	{
		std::printf("  hulls touching (%zu pairs, %d frames):", P.TouchPairs.size(), P.TouchingFrames);
		int Shown = 0;
		for (const auto& Pair : P.TouchPairs)
		{
			if (++Shown > 8) { std::printf(" ..."); break; }
			std::printf(" %d/%d (%.0f s, %d)", Pair.first.first, Pair.first.second, Pair.second.first, Pair.second.second);
		}
		std::printf("\n");
	}
	if (std::getenv("SEA_SHOW_TRACE")) std::printf("%s", P.EndWords.c_str());

	// The same battle at half the frame rate: every ship afloat at the end in the same place, near enough.
	double MostDrift = 0.0;
	int Missing = 0;
	for (const auto& Pair : P.EndAt)
	{
		auto It = Half.EndAt.find(Pair.first);
		if (It == Half.EndAt.end()) { ++Missing; continue; }
		MostDrift = std::max(MostDrift, Flat(It->second - Pair.second));
	}

	std::vector<Limit> Limits;
	// L1: the line ahead, steamed as ships steam.
	Limits.push_back({ "every ship's bow on her way (slip)", C.MostSlip <= 2.0, Num(C.MostSlip, 2) + " deg", "2 deg or less" });
	Limits.push_back({ "no ship turns tighter than her class", C.MostTurn <= 1.01, Num(C.MostTurn, 3) + " of the limit", "1 or less" });
	Limits.push_back({ "no rudder thrown over faster than a ship answers", C.MostRudder <= 1.05, Num(C.MostRudder, 3) + " of the limit", "1.05 or less" });
	Limits.push_back({ "each leader on his station (the battle's place, the zig-zag, keeping clear)", C.MostLead <= 500.0,
	                   Num(C.MostLead, 0) + " m two minutes after keeping clear of a ship, " + Num(C.MostLeadClearing, 0) + " m at any time", "500 m or less" });
	// (turning in succession, a ship astern cut inside or swung outside her leader's turn by a third of her length or so)
	Limits.push_back({ "followers in their leader's wake (once closed up)", C.MostGap <= 40.0, Num(C.MostGap, 1) + " m off his track", "40 m or less" });
	Limits.push_back({ "no ship pops (the show's own count)", C.MostJump <= 0.5, Num(C.MostJump, 2) + " m", "0.5 m or less" });
	Limits.push_back({ "no ship pops (the test's own eye, every ship)", P.MostPop <= 0.5, Num(P.MostPop, 2) + " m", "0.5 m or less" });
	// (one broken in two, blown up or rolled over stops where it happened, within about her own length or two: slid on for
	// hundreds of metres, she left her own fire, steam and smoke behind her on the Mac, 24 December)
	Limits.push_back({ "a wreck stops by her own fire (broken, blown up, rolled over)", P.RanMost <= 2.0 && P.WaveOnWreck == 0,
	                   std::to_string(P.Broken) + " wrecks, the farthest " + Num(P.RanMost, 2) + " lengths in 20 s " + P.RanMostWho + ", a bow wave on one in " + std::to_string(P.WaveOnWreck) + " frames",
	                   "2 lengths or less, no bow wave" });
	Limits.push_back({ "each ship going down lies still once, for her oil to burn there", P.LateToLie == 0 && P.UpAgain == 0,
	                   std::to_string(P.GoingDown.size()) + " going down, " + std::to_string(P.LateToLie) + " frames late, " + std::to_string(P.UpAgain) + " under way again", "0 and 0" });
	// (a destroyer hard over at her best speed heeled 10 to 12 degrees, and rolled 5 or so more on a fresh sea)
	Limits.push_back({ "heel in a turn and on the swell, afloat", P.HeelOut <= 18.0 && C.MostHeel <= 18.0, Num(std::max(P.HeelOut, C.MostHeel), 1) + " deg", "18 deg or less" });
	// (the art director's table, 21 November 23:44Z: a destroyer pitched 3 to 5 degrees and rose and fell some 1.3 m at
	// Beaufort 6; the show's three swells sum to about 1.05 of the table's figure at their most)
	{
		const double U = Flat(P.Wind), Force = std::pow(U / 0.836, 2.0 / 3.0);
		char Ride[200];
		std::snprintf(Ride, sizeof Ride, "B%.1f: small %.1f deg %.2f m, middle %.1f deg %.2f m, big %.1f deg %.2f m", Force, P.MostPitch[0], P.MostHeave[0],
		              P.MostPitch[1], P.MostHeave[1], P.MostPitch[2], P.MostHeave[2]);
		const bool bRides = P.MostPitch[0] <= 4.4 && P.MostPitch[1] <= 2.2 && P.MostPitch[2] <= 1.4 && P.MostHeave[0] <= 0.23 * 0.021 * U * U + 0.01
		                    && P.MostPitch[0] >= P.MostPitch[2];
		Limits.push_back({ "ships ride the sea by their size and the wind (pitch, heave)", bRides, Ride, "the table's at the most, small ships the most" });
	}
	Limits.push_back({ "no two ships of a line one through the other", P.SameLineTouching == 0,
	                   P.SameLineTouching ? std::to_string(P.SameLineTouching) + " pair-frames (first " + P.SameLineFirst + ")" : "0", "0" });
	// (Brian, 22 November 05:31Z: "the ships are turning into each other and going over each other": every ship keeps
	// clear of every other, of any piece; a collision is the battle's to tell, and none is told here)
	Limits.push_back({ "no two ships of different pieces one through the other", P.OtherTouching == 0,
	                   P.OtherTouching ? std::to_string(P.OtherTouching) + " pair-frames, " + std::to_string(P.TouchPairs.size()) + " pairs" : "0", "0" });
	Limits.push_back({ "the line's ships as many as the battle's", P.LineOff == 0, P.LineOff ? std::to_string(P.LineOff) + " frames off (" + P.LineOffFirst + ")" : "always",
	                   "always between the view before and after" });
	Limits.back().Measure = static_cast<double>(P.LineOff); // (frames off)
	Limits.push_back({ "salvos only from ships in the line", (!bGunfire || C.Salvos > 0) && P.SalvosFromOut == 0,
	                   std::to_string(C.Salvos) + " salvos, " + std::to_string(P.SalvosFromOut) + " from out", "some where the guns met, none from out" });
	Limits.push_back({ "every splash in the sea, clear of the hulls", P.SplashOnHull == 0, std::to_string(P.SplashOnHull) + " on a hull", "0" });
	Limits.push_back({ "every hit on the ship it strikes", P.HitsOff == 0 && P.HitsOnGone == 0, std::to_string(P.HitsOff) + " off, " + std::to_string(P.HitsOnGone) + " on none", "0" });
	double MostOwed = 0.0;
	for (const auto& Pair : C.OwedBy) MostOwed = std::max(MostOwed, Pair.second);
	Limits.push_back({ "the hull the battle took shown as hits", MostOwed < 1.5,
	                   Num(C.OwedLeft, 1) + " of " + Num(C.OwedAll, 1) + " left, " + Num(MostOwed, 1) + " on one piece", "under 1.5 on any piece at the end" });
	Limits.push_back({ "the columns of water within the kit's room", P.ColumnsPeak <= P.ColumnsMost, std::to_string(P.ColumnsPeak), "the room's most or fewer" });
	// L3, L4: the losses, where the battle has them.
	Limits.push_back({ "every ship sunk goes down", C.Sinks == Sunk && C.SunkEvents == Sunk && C.SunkUnmatched == 0,
	                   std::to_string(C.Sinks) + " of " + std::to_string(Sunk) + " (" + std::to_string(C.SunkUnmatched) + " unmatched)", "all" });
	Limits.push_back({ "every ship burning leaves her line and limps", C.Leaves == Burning && C.BurningUnmatched == 0,
	                   std::to_string(C.Leaves) + " of " + std::to_string(Burning) + " (" + std::to_string(C.BurningUnmatched) + " unmatched)", "all" });
	// (and each salvo told with tubes draws one of them at the least: a ship's tubes may be held, so the total no longer
	// shows each salvo had its own)
	Limits.push_back({ "every torpedo salvo with tracks runs them", C.TorpedoEvents == TorpSalvos && (TorpFull == 0 || C.TracksRun >= TorpFull) && SalvosUndrawn == 0,
	                   std::to_string(C.TracksRun) + " tracks for " + std::to_string(TorpFull) + " salvos, " + std::to_string(SalvosUndrawn) + " of them with none drawn" +
	                       (SalvoUndrawnAt.empty() ? std::string() : " (first " + SalvoUndrawnAt + ")"),
	                   "one or more each" });
	Limits.push_back({ "every torpedo hit ends a track at the ship's side", C.TorpedoHits == TorpHits && C.TorpedoHitUnmatched == 0,
	                   std::to_string(C.TorpedoHits) + " of " + std::to_string(TorpHits), "all" });
	Limits.push_back({ "torpedo tracks within the room", P.MostTorps <= SeaShow::Show::TrackRoom && P.TrackStray == 0, std::to_string(P.MostTorps) + " at once, " + std::to_string(P.TrackStray) + " stray", "the room or fewer, 0 stray" });
	// (Brian, 25 November 12:52Z: "the friendly ships would pass though right in front of torpedoes. have more awareness to
	// avoid friendly fire": (a) no track fired through a ship of its own side, its own mates included; (b) none running
	// through one past its aim, where the water is the scene's own, nor in its salvo's water where the rules keep own ships
	// out of it (their switch on: the own-water list, or field.ownWater); (c) every hit still ends a track at her side at the
	// battle's moment)
	Limits.push_back({ "every torpedo's line clear of its own side as it is fired", P.TracksFoul == 0 && (C.TracksRun == 0 || C.LeastTrackGap >= SeaShow::Show::TrackClear),
	                   std::to_string(P.TracksChecked) + " lines, " + std::to_string(P.TracksFoul) + " foul, the least " + (P.LeastLaunch < 1e8 ? Num(P.LeastLaunch, 1) + " m" : std::string("-")) +
	                       " (the show's own " + (C.LeastTrackGap < 1e8 ? Num(C.LeastTrackGap, 1) + " m" : std::string("-")) + "), of her own hull " + (P.LeastOwnLaunch < 1e8 ? Num(P.LeastOwnLaunch, 1) + " m" : std::string("-")),
	                   "start to end the show's margin clear of every other own hull (2 m given for the frame), 2 m of her own" });
	// (a ship's tubes held no later than two thirds of the run, the last a track may be fired and still run the third of it a
	// hit's track has; from a third of it (before it where her own place's tracks would not come into the rules' water within
	// the look ahead), from the salvo's firing point instead.
	// Every torpedo the battle fired is drawn: a night that cannot is listed in the known failures, its count its bound, with
	// why (other pieces' ships in its salvo's water, recorded without the rules' switch: the rules' side). None is ever given
	// up for her own piece's ships alone in her ways, nor for any other cause of the scene's own: not listed)
	Limits.push_back({ "every torpedo the battle fired drawn (held tubes fired once clear)", C.TracksDropped == 0,
	                   std::to_string(C.TracksDropped) + " never drawn (" + std::to_string(C.TracksDroppedWater) + " for other pieces' ships in her salvo's water ahead of its heads), " +
	                       std::to_string(C.TracksHeld) + " held (" + Num(C.MostHold, 1) + " s at the most), " + std::to_string(C.TracksMoved) + " from the salvo's firing point",
	                   "none", static_cast<double>(C.TracksDropped) });
	// (and none begun away from a firing point: each at the side of the ship whose tubes it left, or at the salvo's firing
	// point the battle told it from, in the rules' water there; never put out ahead in the sea)
	Limits.push_back({ "every torpedo starts at her side or in its salvo's water", P.StartsAway == 0,
	                   std::to_string(P.StartsChecked) + " starts, " + std::to_string(P.StartsFromPoint) + " from the salvo's firing point (" + Num(P.MostPointOff, 1) + " m from it at the most), " +
	                       std::to_string(P.StartsAway) + " away (" + Num(P.MostStartOff, 1) + " m from her side at the most" + (P.StartAwayFirst.empty() ? std::string() : "; first " + P.StartAwayFirst) + ")",
	                   "within 10 m of her side, or at the firing point in its water (within 40 m beyond her length)" });
	Limits.push_back({ "no torpedo left undrawn for the scene's own cause", C.TracksDroppedOwn == 0 && DroppedElse == 0,
	                   std::to_string(C.TracksDroppedOwn) + " for her own piece's ships alone in her ways, " + std::to_string(DroppedElse) + " otherwise the scene's own (of " + std::to_string(C.TracksDropped) +
	                       " never drawn)",
	                   "none" });
	Limits.push_back({ "no torpedo runs through a ship of its own piece", P.ThroughOwn.empty(), std::to_string(P.ThroughOwn.size()) + " track-ship pairs" + (P.ThroughOwn.empty() ? std::string() : " (first " + P.ThroughFirstOwn + ")"), "0" });
	Limits.push_back({ "no torpedo runs through an own ship past its aim", P.ThroughRunOn.empty(), std::to_string(P.ThroughRunOn.size()) + " track-ship pairs (" + std::to_string(C.TracksCut) + " stopped at the aim, " +
	                   std::to_string(C.TracksStopped) + " stopped running on" + (P.ThroughRunOn.empty() ? std::string() : "; first " + P.ThroughFirstRunOn) + ")", "0" });
	Limits.push_back({ "no torpedo runs through an own ship in its water (rules' switch on)", !bOwnWater || P.ThroughWater.empty(),
	                   std::to_string(P.ThroughWater.size()) + " track-ship pairs" + (P.ThroughWater.empty() ? std::string() : bOwnWater ? " (first " + P.ThroughFirstWater + ")" : std::string(" (made without the switch: the rules' side)")),
	                   "0 where the recording has the rules' switch on" });
	// (a naval own-water recording, in an own-water-r2 folder anywhere along its path: on by its field itself, ownWater true,
	// as this test reads it from the text and as the game reads it (SeaFeed, the field's bOwnWater), whatever the own-water
	// list says: from 27 November the rules' recorder writes it on every own-water battle (the naval rules' c1027cae3), and
	// the files of recordings/own-water-r2 carry it; one there made before the field fails here, the list or not)
	{
		std::string Along = "/" + Path;
		std::replace(Along.begin(), Along.end(), '\\', '/');
		if (Along.find("/own-water-r2/") != std::string::npos)
		{
			Limits.push_back({ "an own-water-r2 recording on by its field, not the list", bOwnWaterByField && Rec.Board.bOwnWater,
			                   std::string("its field's ownWater ") + (bOwnWaterByField ? "true" : "not true") + " (the game reading the field " + (Rec.Board.bOwnWater ? "on" : "off") + "); " +
			                       (OwnWaterBy == "the own-water list" ? "on the own-water list" : "not on the own-water list"),
			                   "ownWater true in its field, read so by the game too" });
		}
	}
	// (and anywhere the rules keep no ship out, the scene's own on every recording: out of the salvo's water, behind its
	// heads as the battle has them, or past its aim before the battle's moment)
	Limits.push_back({ "no torpedo runs through an own ship out of its salvo's water ahead of its heads", P.ThroughScene.empty(),
	                   std::to_string(P.ThroughScene.size()) + " track-ship pairs" + (P.ThroughScene.empty() ? std::string() : " (first " + P.ThroughFirstScene + ")"), "0" });
	Limits.push_back({ "every torpedo hit ends a track at her side at the battle's moment", P.TorpHitsDrawn == static_cast<size_t>(TorpHits) && P.HitsEndingTrack == TorpHits && P.MostHitLate <= 0.1,
	                   std::to_string(P.HitsEndingTrack) + " of " + std::to_string(TorpHits) + " ending a track, " + Num(P.MostHitLate, 3) + " s off at the most", "all, within 0.1 s" });
	// (the track a hit ends ran there: running the frame before, of the piece the battle's hit came from (the scene shows
	// the ships that scored it), a third of its salvo's run or more, its jump to her side through no hull of its side; and no
	// tube is fired at the hit itself to end there)
	Limits.push_back({ "every torpedo hit's track ran to her", P.HitsTrackNew == 0 && P.HitsTrackOtherPiece == 0 && P.HitsTrackYoung == 0 && P.HitPathsFoul == 0 && C.TubesAtHit == 0,
	                   std::to_string(P.HitsTrackNew) + " begun in the hit's frame, " + std::to_string(P.HitsTrackOtherPiece) + " of another piece than the hit's (or none known), " +
	                       std::to_string(P.HitsTrackYoung) + " run less than a third of the run (the youngest " + (P.LeastHitAge < 1e8 ? Num(P.LeastHitAge, 1) + " s" : std::string("-")) +
	                       "), " + std::to_string(P.HitPathsFoul) + " jumping through an own hull; " + std::to_string(C.TubesAtHit) + " tubes fired at a hit" +
	                       (P.HitFirstOdd.empty() ? std::string() : " (first " + P.HitFirstOdd + ")"),
	                   "each running the frame before, of the launching piece, a third of its run or more, its jump clear; none fired at a hit" });
	// (and its jump to her side no longer than the battle's moment's own track's would have been, the same hit, by more than
	// HitJumpOver: a night whose tracks that ran to her were kept from her by the rules' own ships, in the salvo's water with
	// their switch off, is listed in the known failures, its excess its bound)
	constexpr double HitJumpOver = 150.0;
	Limits.push_back({ "every torpedo hit's jump no longer than the battle's own", MostJumpOver <= HitJumpOver,
	                   "the jump " + Num(P.MostHitJump, 0) + " m at the most, " + Num(MostJumpOver, 1) + " m past the battle's moment's own" + (MostJumpOverAt.empty() ? std::string() : " (" + MostJumpOverAt + ")"),
	                   "within 150 m of the battle's moment's own", MostJumpOver });
	// L2: the carriers' strikes.
	Limits.push_back({ "every strike flies off its carrier", Strikes == 0 || (C.StrikeEvents == Strikes && C.Launches >= 4 * Strikes),
	                   std::to_string(C.Launches) + " launched for " + std::to_string(Strikes), "4 or more a strike" });
	Limits.push_back({ "every strike that lands hits", StrikesLanded == 0 || C.BombHits >= StrikesLanded, std::to_string(C.BombHits) + " hits for " + std::to_string(StrikesLanded) + " landed",
	                   "one or more each" });
	Limits.push_back({ "the strikes fly home and land on", Strikes == 0 || C.Landings > 0, std::to_string(C.Landings) + " landed on", "some" });
	// L9: the ships' anti-aircraft guns (Battle/ShipGuns, shared with the air scene).
	{
		const ShipGuns::Tally& G = P.Guns;
		const double OnShare = G.StreamFrames > 0 ? static_cast<double>(G.StreamOn) / static_cast<double>(G.StreamFrames) : 0.0;
		Limits.push_back({ "the ships' guns fire at the strikes (streams, heavy rounds, their bursts)", StrikesLanded == 0 || (G.StreamFrames > 0 && G.Rounds > 0 && G.Bursts > 0),
		                   std::to_string(G.StreamFrames) + " stream-frames, " + std::to_string(G.Rounds) + " rounds, " + std::to_string(G.Bursts) + " bursts, " + std::to_string(G.Splashes) + " splashes",
		                   "all three, where strikes land" });
		Limits.push_back({ "no gun laid on a friend, a held aircraft or one past its reach", G.OutOfReach == 0, std::to_string(G.OutOfReach) + " (" + std::to_string(G.Held) + " frames held for a fighter)", "0" });
		Limits.push_back({ "the guns' streams within the kit's room", G.MostStreams <= 64, std::to_string(G.MostStreams) + " at once", "64 or fewer" });
		Limits.push_back({ "most of a stream passes its aircraft (on it now and then)", G.StreamFrames == 0 || (OnShare > 0.0 && OnShare < 0.4),
		                   Num(OnShare * 100.0, 1) + "% of stream-frames on it, " + std::to_string(G.Hits) + " rounds seen striking", "some, under 40%" });
		Limits.push_back({ "every stream stopped once no aircraft is up", P.StreamsOpenAtEnd == 0 || P.PlanesUpAtEnd > 0,
		                   std::to_string(P.StreamsOpenAtEnd) + " open at the end, " + std::to_string(P.PlanesUpAtEnd) + " aircraft up", "0 with none up" });
		std::string Fits;
		for (const auto& Pair : G.Kits) { if (Fits.size() < 160) Fits += (Fits.empty() ? "" : "; ") + Pair.first + ": " + Pair.second; }
		std::printf("  ship guns: %d of %d aircraft down shown under them (%d light, %d heavy); fits: %s\n", G.Kills + G.KillsHeavy, C.PlanesDown, G.Kills, G.KillsHeavy, Fits.c_str());
	}
	// B4 and B5.4 (naval-battles/ship-air-defence.md): the ships under the strikes dodge, comb and come back to their
	// places; the dive bombers' hits come with near misses close aboard.
	Limits.push_back({ "ships under a strike dodge it (big ships hard over, every ship combs a drop)", StrikesLanded == 0 || C.Dodges + C.Combs > 0,
	                   std::to_string(C.Dodges) + " dodged, " + std::to_string(C.Combs) + " combed", "some, where strikes land" });
	Limits.push_back({ "every ship that dodged back in her place three minutes on", C.MostDodgeOff <= 60.0,
	                   std::to_string(C.DodgesBack) + " back, the worst still " + Num(C.MostDodgeOff, 0) + " m off, " + std::to_string(C.DodgesOpen) + " still under attack at the end, " +
	                       std::to_string(C.DodgesClosing) + " judged later as they closed at their best speed, " + std::to_string(C.DodgesClearing) + " later as they kept clear of another ship, " + std::to_string(C.FellAstern) + " fell in astern of the next, " +
	                       std::to_string(C.HandedOver) + " leaders handed over the lead, " + std::to_string(C.DodgesUnturned) + " ended before the helm bit (not judged)",
	                   "60 m or less" });
	Limits.push_back({ "no ship strays far from her place dodging", C.MostStray <= 900.0, Num(C.MostStray, 0) + " m at the most", "900 m or less" });
	Limits.push_back({ "with no strike after 150 s, every ship that dodged back in her place, each leader on his station",
	                   StrikesLanded == 0 || (Quiet.Dodges + Quiet.Combs > 0 && Quiet.DodgesOpen == 0 && Quiet.MostDodgeOff <= 60.0 && Quiet.MostLead <= 500.0),
	                   std::to_string(Quiet.Dodges) + " dodged, " + std::to_string(Quiet.Combs) + " combed, " + std::to_string(Quiet.DodgesBack) + " back, " + std::to_string(Quiet.DodgesOpen) +
	                       " unjudged, the worst " + Num(Quiet.MostDodgeOff, 0) + " m off, the leaders " + Num(Quiet.MostLead, 0) + " m, " + Num(Quiet.MostStray, 0) + " m strayed",
	                   "some, all judged and back (60 m), 500 m" });
	Limits.push_back({ "near misses close aboard beside the bomb hits", C.BombHits == 0 || C.WingBombs > 0,
	                   std::to_string(C.NearMisses) + " near misses (" + std::to_string(C.WingBombs) + " wing bombs) for " + std::to_string(C.BombHits) + " hits", "some beside the hits" });
	Limits.push_back({ "no aircraft under the sea or popping", P.PlanesUnder == 0 && P.MostPlanePop <= 1.0,
	                   std::to_string(P.PlanesUnder) + " under, " + Num(P.MostPlanePop, 1) + " m pop", "0 under, 1 m or less" });
	// L5, L6, L7: smoke, wind and the zig-zag.
	Limits.push_back({ "smoke screens start, move and stop in order", P.ScreenStray == 0 && P.FireStray == 0, std::to_string(P.ScreenStray + P.FireStray) + " stray", "0" });
	if (Rec.Board.WindSpeed >= 0.0)
	{
		const double Off = std::fabs(std::remainder(WindFrom - Rec.Board.WindFrom, 2.0 * Pi)) * 180.0 / Pi;
		// (a calm has no bearing)
		Limits.push_back({ "the battle's own wind", (Off < 0.5 || Rec.Board.WindSpeed < 0.05) && std::fabs(Flat(P.Wind) - Rec.Board.WindSpeed) < 0.05,
		                   Num(WindFrom * 180.0 / Pi, 0) + " deg at " + Num(Flat(P.Wind), 1) + " (the field: " + Num(Rec.Board.WindFrom * 180.0 / Pi, 0) + " at " + Num(Rec.Board.WindSpeed, 1) + ")",
		                   "the field's" });
	}
	Limits.push_back({ "the zig-zag steadied a minute after contact", C.MostZigAfter <= 1.0, Num(C.MostZigAfter, 2) + " m", "1 m or less" });
	// Where ships went down (Brian, 22 November 05:32Z to 05:33Z): her men in the water, her wreckage and her oil.
	// (the slicks as drawn, Show::Slicks, by the ship that laid each: one for every ship sent down (each Sink), and more only
	// for ships given up, abandoned or struck still settling or held a prize at the end; and the show's own count of those
	// laid, one a wreck, agreeing with what is drawn. The review of 24 November, the second)
	Limits.push_back({ "every ship gone down leaves her oil, and her men in the water where her way down leaves any",
	                   P.SlicksForSunk == static_cast<int>(P.Sank.size()) && static_cast<int>(P.Sank.size()) == C.Sinks && P.SlicksOdd == 0 &&
	                       P.SlicksDrawn == C.Slicks && C.Slicks == C.Wrecks && C.WrecksManned == C.WrecksDue,
	                   std::to_string(P.SlicksDrawn) + " slicks drawn (" + std::to_string(C.Slicks) + " laid, " + std::to_string(C.Wrecks) + " wrecks): " +
	                       std::to_string(P.SlicksForSunk) + " for " + std::to_string(P.Sank.size()) + " gone down (" + std::to_string(C.Sinks) + " sunk), " +
	                       std::to_string(P.SlicksSettling) + " of ships still settling or held" + (P.SlicksOdd ? ", " + std::to_string(P.SlicksOdd) + " odd (" + P.SlickOddAt + ")" : std::string()) +
	                       (P.SlicksForSunk < static_cast<int>(P.Sank.size()) ? " (" + P.SlickOddAt + ")" : std::string()) + ", " +
	                       std::to_string(C.WrecksManned) + " of " + std::to_string(C.WrecksDue) + " with men",
	                   "one each gone down, extras only settling or held; all with men" });
	Limits.push_back({ "no man in the water nor any wreckage inside a ship", P.MenInHull == 0 && P.FloatsInHull == 0,
	                   std::to_string(P.MenInHull) + " man-looks, " + std::to_string(P.FloatsInHull) + " float-looks" + (P.MenInHull ? " (first " + P.MenInHullFirst + ")" : std::string()), "0" });
	Limits.push_back({ "no man in the water pops", P.MostManPop <= 0.0, P.MostManPop > 0.0 ? Num(P.MostManPop, 2) + " m over (" + P.ManPopAt + ")" : "none", "none" });
	Limits.push_back({ "the men in the water within the show's room", C.MostMen <= Rec.Board.MenMost, std::to_string(C.MostMen) + " (room " + std::to_string(Rec.Board.MenMost) + ")",
	                   "the room or fewer" });
	// The men in the water as the naval rules count them (22 November). Where the recording has none of it, each holds.
	if (MenTold + OilTold + AbandonTold > 0)
	{
		Limits.push_back({ "every ship abandoned leaves her line, and every count of her men and her oil finds her wreck",
		                   C.Abandons == AbandonTold && C.AbandonEvents == AbandonTold && C.MenMatched == MenTold && C.MenEvents == MenTold && C.OilMatched == OilTold && C.OilEvents == OilTold,
		                   std::to_string(C.Abandons) + " of " + std::to_string(AbandonTold) + " abandoned, " + std::to_string(C.MenMatched) + " of " + std::to_string(MenTold) + " men, " +
		                       std::to_string(C.OilMatched) + " of " + std::to_string(OilTold) + " oil",
		                   "all" });
		Limits.push_back({ "no more men drawn picked up than the battle's count of them", C.PickedOver == 0, std::to_string(C.PickedOver) + " over", "0" });
	}
	// A boat that strikes (sea:surrender). Where the recording tells none, nothing here is asked.
	if (SurrenderTold > 0)
	{
		const auto Scuttled = C.SinksBy.find("scuttled");
		const int ScuttledShown = Scuttled != C.SinksBy.end() ? Scuttled->second : 0;
		Limits.push_back({ "every boat that strikes shown struck, her crew out on her casing", C.Struck == SurrenderTold && C.SurrenderEvents == SurrenderTold && C.StruckUnmatched == 0 && C.HandsOut > 0,
		                   std::to_string(C.Struck) + " of " + std::to_string(SurrenderTold) + " (" + std::to_string(C.StruckUnmatched) + " unmatched), " + std::to_string(C.HandsOut) + " men out",
		                   "all, men out" });
		Limits.push_back({ "a struck boat's men on her casing: on it and over the sea, in no other hull, never in her tower",
		                   P.HandsOff == 0 && P.HandsUnder == 0 && P.HandsInHull == 0 && P.HandsInTower == 0,
		                   std::to_string(P.HandsOff) + " off her" + (P.HandsOff ? " (first " + P.HandsOffFirst + ")" : std::string()) + ", " + std::to_string(P.HandsUnder) + " under the sea, " +
		                       std::to_string(P.HandsInHull) + " in another hull, " + std::to_string(P.HandsInTower) + " in her tower",
		                   "0, 0, 0, 0" });
		Limits.push_back({ "a struck boat's men clear of her deck gun's mount and barrel", P.HandsAtGun == 0, std::to_string(P.HandsAtGun) + " man-frames in it", "0" });
		Limits.push_back({ "a struck boat's men standing on her each with room of his own (none within 0.45 m of another)", P.HandsCrowded == 0,
		                   std::to_string(P.HandsCrowded) + " pairs" + (P.HandsCrowded ? " (first " + P.CrowdFirst + ", " + Num(P.CrowdLeast, 2) + " m)" : std::string()), "0" });
		Limits.push_back({ "a struck boat's crew first seen on or in her: her casing or a hatch, her tower or her bridge", P.HandsFirstOff == 0,
		                   std::to_string(P.HandsFirstOff) + " not" + (P.HandsFirstOff ? " (first " + P.FirstOffFirst + ")" : std::string()), "0" });
		Limits.push_back({ "a struck boat's men in the water each seen on her first: up a hatch and over her side, none there from nothing", P.MenNotFromDeck == 0 && !P.StruckMen.empty(),
		                   std::to_string(P.MenNotFromDeck) + " of " + std::to_string(P.StruckMen.size()) + " never on her" +
		                       (P.MenNotFromDeck ? " (first " + P.NotFromDeckFirst + ")" : std::string()),
		                   "0 of some" });
		Limits.push_back({ "a captor's boarding party crosses in his whaler: each first seen in it, and out of it only from his seat", P.PartyNotFromWhaler == 0,
		                   std::to_string(P.PartyNotFromWhaler) + " of " + std::to_string(P.PartySeen.size()) + " not" +
		                       (P.PartyNotFromWhaler ? " (first " + P.PartyOffFirst + ")" : std::string()),
		                   "0" });
		Limits.push_back({ "a struck boat sent down: no man on her or in her hatches more than 5 s after (HurryFor)", P.HandsLate == 0,
		                   std::to_string(P.HandsLate) + " man-frames" + (P.HandsLate ? " (up to " + Num(P.HandsLateMost, 2) + " s after)" : std::string()) + ", " +
		                       std::to_string(P.SentDownAt.size()) + " sent down",
		                   "0" });
		bool bLowered = true;
		std::string LoweredWords;
		for (const auto& Lowered : P.WhalerLowered)
		{
			const auto Afloat = P.WhalerAfloat.find(Lowered.first);
			const double Took = Afloat != P.WhalerAfloat.end() ? Afloat->second : -1.0;
			bLowered = bLowered && Lowered.second.first >= 1.0 && Took >= 4.0 && Took <= 6.0;
			LoweredWords += (LoweredWords.empty() ? "" : "; ") + Num(Lowered.second.first, 2) + " m, " + Num(Took, 2) + " s";
		}
		Limits.push_back({ "a captor's whaler lowered from his davits to the sea in 4 to 6 s", bLowered, LoweredWords.empty() ? std::string("none") : LoweredWords, "1 m up or more; 4 to 6 s" });
		Limits.push_back({ "a captor's whaler and every man in it clear of every hull afloat (round her bow or stern, never through)", P.WhalerInHull == 0 && P.OarsInHull == 0,
		                   std::to_string(P.WhalerInHull) + " whaler-frames in a hull" + (P.WhalerInHull ? " (first " + P.WhalerInFirst + ")" : std::string()) + ", " +
		                       std::to_string(P.OarsInHull) + " man-frames; nearest " + Num(-P.WhalerWorst, 2) + " m clear",
		                   "0, 0" });
		Limits.push_back({ "a struck boat's men never jump (a man's pace as she rides; over the side from where he stood)", P.MostHandPop <= 0.0 && P.HandSwapWorst <= 0.5,
		                   Num(P.MostHandPop, 2) + " m beyond his pace" + (P.MostHandPop > 0.0 ? " (" + P.HandPopAt + ")" : std::string()) + ", " + Num(P.HandSwapWorst, 2) + " m going over",
		                   "none, 0.5 m or less" });
		Limits.push_back({ "every man of a struck boat goes over from her casing", C.OverFromDeck == C.MenOfStruck && C.MenOfStruck > 0 && P.Swaps > 0,
		                   std::to_string(C.OverFromDeck) + " of " + std::to_string(C.MenOfStruck) + " (" + std::to_string(P.Swaps) + " seen going)", "all, some" });
		Limits.push_back({ "nothing of the fight on a boat once she has struck: no gun laid on her, nothing told on her", P.FiredOnStruck == 0 && FoughtOnStruck == 0,
		                   std::to_string(P.FiredOnStruck) + " frames a gun fired on her, " + std::to_string(FoughtOnStruck) + " told", "0, 0" });
		Limits.push_back({ "a struck boat the battle scuttles goes down scuttled; one taken stays afloat a prize, held as taken",
		                   ScuttledShown >= ScuttledStruck && C.Prizes == CapturedTold && P.PrizeDownMoved == 0 && P.PrizesGone == 0,
		                   std::to_string(ScuttledShown) + " scuttled (" + std::to_string(ScuttledStruck) + " told after striking), " + std::to_string(C.Prizes) + " of " +
		                       std::to_string(CapturedTold) + " prizes (" + std::to_string(C.BoardersBelow) + " boarders below), " + std::to_string(P.PrizeDownMoved) + " frames moved, " +
		                       std::to_string(P.PrizesGone) + " gone",
		                   "all; all, 0, 0" });
		Limits.push_back({ "a struck boat's men picked up by the other side where the battle sends a rescue to them", RescueOnStruck == 0 || C.Prisoners > 0,
		                   std::to_string(C.Prisoners) + " prisoners (" + std::to_string(RescueOnStruck) + " rescues told)", "some where told" });
	}
	// A boat's deck gun and a merchant's gun (the convoy battle's "gun"): their rounds only where the battle says, as the
	// show counts them; their misses small columns; every hit told of them drawn on the ship struck, soon. Where the
	// recording tells none of it, each holds at nothing (no round, no small column).
	{
		const int Rounds = P.DeckRounds + P.MerchantRounds;
		Limits.push_back({ "a boat's deck gun fires only where the battle says, on the surface", (P.DeckRounds > 0) == bDeckGunTold && P.DeckRoundsUnder == 0,
		                   std::to_string(P.DeckRounds) + " rounds (" + (bDeckGunTold ? "told" : "none told") + "), " + std::to_string(P.DeckRoundsUnder) + " under or awash",
		                   "some where told, none where not; 0 under" });
		Limits.push_back({ "a merchant's gun fires only where the battle says", (P.MerchantRounds > 0) == bMerchantGunTold,
		                   std::to_string(P.MerchantRounds) + " rounds (" + (bMerchantGunTold ? "told" : "none told") + ")", "some where told, none where not" });
		Limits.push_back({ "every such round told by the view, on the piece told, of its bore", P.GunRoundsUntold == 0 && P.GunRoundsOff == 0 && P.GunRoundsOdd == 0,
		                   std::to_string(P.GunRoundsUntold) + " untold, " + std::to_string(P.GunRoundsOff) + " on another, " + std::to_string(P.GunRoundsOdd) + " of another bore",
		                   "0, 0, 0 (the bore told, else a deck gun's 40 to 140 mm)" });
		Limits.push_back({ "the show's own count of them the rounds drawn", C.DeckRounds == P.DeckRounds && C.MerchantRounds == P.MerchantRounds,
		                   std::to_string(C.DeckRounds) + " and " + std::to_string(C.MerchantRounds) + " counted, " + std::to_string(P.DeckRounds) + " and " +
		                       std::to_string(P.MerchantRounds) + " drawn",
		                   "the same" });
		Limits.push_back({ "their misses fall as small columns", (Rounds == 0 ? P.SmallSplashes == 0 : P.SmallSplashes > 0 && P.SmallSplashes <= Rounds) && P.SmallSplashesOdd == 0,
		                   std::to_string(P.SmallSplashes) + " small for " + std::to_string(Rounds) + " rounds, " + std::to_string(P.SmallSplashesOdd) + " over a deck gun's 140 mm",
		                   "some, one a round at most; none with no round" });
		// (each hit told matched, in order, to the first shell hit drawn on her piece at or after it and not matched before)
		// (those told on a piece up when told, by the last frame drawn before it, held to a frame or two: a merchant's last
		// hits told with her sinking at the same moment among them)
		int Undrawn = 0, UpHits = 0, UpLate = 0;
		double Lag = 0.0, UpLag = 0.0;
		for (const auto& Struck : GunHitsOn)
		{
			std::vector<double> Times = Struck.second;
			std::sort(Times.begin(), Times.end());
			const auto Drawn = P.ShellHitsAt.find(Struck.first);
			const auto Ups = P.UpAt.find(Struck.first);
			size_t Next = 0;
			for (const double When : Times)
			{
				bool bUp = false;
				if (Ups != P.UpAt.end())
					for (const auto& Was : Ups->second)
						if (Was.first < When - 1e-9) bUp = Was.second;
				if (bUp) ++UpHits;
				while (Drawn != P.ShellHitsAt.end() && Next < Drawn->second.size() && Drawn->second[Next] < When - 1e-6) ++Next;
				if (Drawn == P.ShellHitsAt.end() || Next >= Drawn->second.size())
				{
					++Undrawn;
					if (bUp) ++UpLate;
					continue;
				}
				Lag = std::max(Lag, Drawn->second[Next] - When);
				if (bUp)
				{
					UpLag = std::max(UpLag, Drawn->second[Next] - When);
					if (Drawn->second[Next] - When > 0.1) ++UpLate;
				}
				++Next;
			}
		}
		Limits.push_back({ "every gun hit told drawn on the ship struck within 30 s",
		                   Undrawn == 0 && Lag <= 30.0 && C.GunHitEvents == GunHitEventsTold && C.GunHitsTold == GunHitsTold,
		                   std::to_string(GunHitsTold - Undrawn) + " of " + std::to_string(GunHitsTold) + " drawn (" + std::to_string(C.GunHitEvents) + " of " +
		                       std::to_string(GunHitEventsTold) + " told), at most " + Num(Lag, 1) + " s after",
		                   "all, 30 s or less" });
		// (seconds late, each drawn and each told counted: one undrawn or uncounted is never a known lateness)
		Limits.back().Measure = Undrawn == 0 && C.GunHitEvents == GunHitEventsTold && C.GunHitsTold == GunHitsTold ? Lag : 1e9;
		// (a ship up, afloat and her casing clear, shows a hit as it is told, the reel the player reads at that moment)
		Limits.push_back({ "every gun hit told on a ship up drawn as told", UpLate == 0 && UpLag <= 0.1,
		                   std::to_string(UpHits - UpLate) + " of " + std::to_string(UpHits) + " drawn in time, at most " + Num(UpLag, 2) + " s after", "all, 0.1 s or less" });
		Limits.push_back({ "every gun action told counted", C.GunEvents == GunActionsTold, std::to_string(C.GunEvents) + " of " + std::to_string(GunActionsTold), "all" });
		// Every hit told of a boat's or a merchant's gun has its round (the review of 23 November: a merchant struck by a gun
		// that had not fired): one of the piece that fired it, on the piece it struck, fired at or before the hit and falling
		// no more than a second before it by the round's own flight (the show's Until: the round that carries it falls as it
		// is told; one of hers in the air as the hit came to be known is the one that strikes, a moment later than its own
		// flight would have it). Else only where she was hidden from the player as it was told (SetMine: no gun of a boat he
		// has not found is shown; the hit finds her as it lands).
		auto RoundsFor = [&GunHitsFrom, &ClassOf](const Played& Of, int& Unseen)
		{
			int Without = 0;
			Unseen = 0;
			for (const auto& Hit : GunHitsFrom)
			{
				const double When = std::get<0>(Hit);
				const int By = std::get<1>(Hit), Struck = std::get<2>(Hit);
				const auto Cls = ClassOf.find(By);
				if (Cls == ClassOf.end() || (Cls->second != "ss" && Cls->second != "mv")) continue;
				bool bRound = false;
				const auto Fired = Of.RoundsOf.find(By);
				if (Fired != Of.RoundsOf.end())
				{
					for (const auto& Round : Fired->second)
						bRound = bRound || (std::get<2>(Round) == Struck && std::get<0>(Round) <= When + 1e-6 && When <= std::get<1>(Round) + 1.0 + 1e-6);
				}
				if (bRound) continue;
				bool bHidden = false;
				const auto Hid = Of.HiddenAt.find(By);
				if (Hid != Of.HiddenAt.end())
				{
					for (const auto& Was : Hid->second)
						if (Was.first < When - 1e-9) bHidden = Was.second;
				}
				++(bHidden ? Unseen : Without);
			}
			return Without;
		};
		int Unseen = 0;
		const int Roundless = RoundsFor(P, Unseen);
		Limits.push_back({ "every gun hit told has its round, fired before it and falling with it", Roundless == 0,
		                   std::to_string(Roundless) + " without one; " + std::to_string(Unseen) + " of a boat the player had not found (no round of hers shown); " +
		                       std::to_string(C.GunHitRounds) + " rounds carried them",
		                   "0 (each with a round of the gun that fired it, but a boat's not yet found)" });
		// (each round from the mount the rule names, inside the arc it turns through and off the bearing it was laid on by
		// no more than the show's own fire gate, 6 degrees, with half a degree for the frame between; a round that carries a
		// hit told, fired its flight before it whatever the cadence, may go as its gun lies where the hit came to be known too
		// late for it to come round (Hasty): only those the show counts so)
		Limits.push_back({ "every such round inside its mount's arc, laid on it, from the gun that bears",
		                   P.GunRoundsOutOfArc == 0 && P.GunRoundsUnlaid == 0 && P.MerchantRoundsWrongGun == 0 && P.GunRoundsHasty <= C.GunHitRoundsHasty,
		                   std::to_string(P.GunRoundsOutOfArc) + " outside the arc, " + std::to_string(P.GunRoundsUnlaid) + " off the lay, " +
		                       std::to_string(P.MerchantRoundsWrongGun) + " from a merchant's other gun; " + std::to_string(P.GunRoundsHasty) + " of a hit told fired as its gun lay (" +
		                       std::to_string(C.GunHitRoundsHasty) + " so by the show)",
		                   "0, 0, 0 (a boat's within her mount's arc of where it stows, a merchant's bow gun only fine on her bow); a hit's, the show's own at most" });
		Limits.push_back({ "no hit's look left burning on a boat under", P.LooksUnder == 0, std::to_string(P.LooksUnder) + " boat-frames", "0 (put out as she goes down)" });
		Limits.push_back({ "no shell hit drawn on a boat under", P.HitsUnder == 0, std::to_string(P.HitsUnder), "0" });
		// The stand-in's own (convoy_night.py): Boat C's gun a Type IX's 105 mm as the battle names it; Merchant 3's gunners'
		// and Merchant 12's a British merchant's 4-inch and Boat D's a German boat's 88, by the show's table; Boat A's told as
		// she comes up from 80 m, before her casing is clear, and held until it is, and Boat C's told on until 242, past her
		// dive at 240 (theirs the only guns held: the pin was hers alone, Boat A's, until the review of 23 November gave Boat C's
		// those two seconds); Boat A's told, up, on Escort 2 dead astern, in the blind arc her tower makes, and held there (no
		// round of hers on him, the only gun so held); Merchant 12's bow gun on Boat A fine on her bow and Merchant 3's stern
		// gun on Boat C abeam, both fired.
		if (Rec.Key == "convoy-night" || Rec.Key == "convoy-night-air")
		{
			const bool bAir = Rec.Key == "convoy-night-air";
			auto BoresOf = [&P](int PieceId)
			{
				const auto It = P.GunBores.find(PieceId);
				std::string Said;
				if (It != P.GunBores.end())
					for (const long Mm : It->second) Said += (Said.empty() ? "" : "/") + std::to_string(Mm);
				return Said.empty() ? std::string("none") : Said;
			};
			auto CountOf = [](const std::map<int, long>& Of, int PieceId)
			{
				const auto It = Of.find(PieceId);
				return It == Of.end() ? 0L : It->second;
			};
			const long HeldFrames = CountOf(P.GunHeld, 30), HeldC = CountOf(P.GunHeld, 32), BlindA = CountOf(P.GunBlind, 30);
			const auto OnEscort = P.GunRoundsOn.find({ 30, 21 });
			const int RoundsOnEscort = OnEscort == P.GunRoundsOn.end() ? 0 : OnEscort->second;
			const bool bOk = BoresOf(32) == "105" && BoresOf(3) == "102" && BoresOf(12) == "102" && BoresOf(33) == (bAir ? "88" : "none") && HeldFrames > 0 && HeldC > 0 &&
			                 P.GunHeld.size() == 2 && BlindA > 0 && P.GunBlind.size() == 1 && RoundsOnEscort == 0 && P.MerchantBowRounds > 0 && P.MerchantSternRounds > 0;
			Limits.push_back({ "the stand-in's guns: their bores, held as the boats come up and go down, held in the blind arc, both a merchant's guns", bOk,
			                   "Boat C " + BoresOf(32) + " mm, Merchants 3 and 12 " + BoresOf(3) + " and " + BoresOf(12) + ", Boat D " + BoresOf(33) + "; Boat A held " +
			                       std::to_string(HeldFrames) + " frames, Boat C " + std::to_string(HeldC) + ", " + std::to_string(P.GunHeld.size()) + " guns held; Boat A held astern " +
			                       std::to_string(BlindA) + " frames (" + std::to_string(P.GunBlind.size()) + " guns), " + std::to_string(RoundsOnEscort) + " rounds on Escort 2; " +
			                       std::to_string(P.MerchantBowRounds) + " bow and " + std::to_string(P.MerchantSternRounds) + " stern rounds",
			                   bAir ? "105, 102 and 102, 88; some frames each, theirs alone; some frames, hers alone, none; some of each"
			                        : "105, 102 and 102, none; some frames each, theirs alone; some frames, hers alone, none; some of each" });
			// Each hit told with its round (the review of 23 November): every one but Boat C's first on Merchant 3 at 63.8,
			// told before the view that says her gun is on and before anything finds her (no round of hers is shown, the hit
			// finds her); Boat D's first on Merchant 13 at 26, told 6 s after her gun, as it comes round to him, its round fired
			// as her gun lies (the hit known a view ahead, too late to lay for it), the only one so.
			const int CarriedRounds = bAir ? 7 : 4, HastyRounds = bAir ? 1 : 0;
			Limits.push_back({ "the stand-in's gun hits each with its round, one of a boat not yet found, one fired as her gun lay",
			                   Unseen == 1 && C.GunHitRounds == CarriedRounds && C.GunHitRoundsHasty == HastyRounds && P.GunRoundsHasty == HastyRounds,
			                   std::to_string(Unseen) + " unseen, " + std::to_string(C.GunHitRounds) + " rounds carried hits, " + std::to_string(C.GunHitRoundsHasty) + " (" +
			                       std::to_string(P.GunRoundsHasty) + " drawn) fired as the gun lay",
			                   bAir ? "1, 7, 1 (1)" : "1, 4, 0 (0)" });
			// The straggler a deck gun finishes, left by her men (the review of 23 November: a gun told on a ship out of her
			// line fired nothing, and its hits were owed for ever): Merchant 13 abandoned at 12, before Boat D's gun is told on
			// her at 20. Boat D's rounds go on her where she lies settling, every hit told on her is drawn as told on her with
			// its round, and nothing is owed.
			if (bAir)
			{
				SeaFeed::Recording Left = Rec;
				int Side13 = -1;
				for (const SeaShow::Piece& Q : Rec.Views.front().Pieces)
					if (Q.Id == 13) Side13 = Q.Side;
				for (SeaFeed::Frame& F : Left.Views)
				{
					if (F.Head.T < 12.0 - 1e-9) continue;
					SeaShow::Event Abandon;
					Abandon.T = 12.0;
					Abandon.What = "sea:abandon";
					Abandon.Unit = 13;
					Abandon.Side = Side13;
					Abandon.Text = "Merchant 13's crew abandon her.";
					F.Events.push_back(Abandon);
					break;
				}
				const Played Q = Play(Left, Fps, nullptr, Player);
				const auto OnHer = Q.GunRoundsOn.find({ 33, 13 });
				const int RoundsOnHer = OnHer == Q.GunRoundsOn.end() ? 0 : OnHer->second;
				std::vector<double> Told13 = GunHitsOn[13], Drawn13;
				const auto Drawn = Q.ShellHitsAt.find(13);
				if (Drawn != Q.ShellHitsAt.end()) Drawn13 = Drawn->second;
				std::sort(Told13.begin(), Told13.end());
				bool bAsTold = !Told13.empty() && Told13.size() == Drawn13.size();
				for (size_t K = 0; bAsTold && K < Told13.size(); ++K) bAsTold = Drawn13[K] >= Told13[K] - 1e-6 && Drawn13[K] - Told13[K] <= 0.1;
				int UnseenLeft = 0;
				const int RoundlessLeft = RoundsFor(Q, UnseenLeft);
				const auto Owed13 = Q.Check.OwedBy.find(13);
				const double OwedHer = Owed13 == Q.Check.OwedBy.end() ? 0.0 : Owed13->second;
				Limits.push_back({ "a gun told on a ship her men have left fires on her, each hit told drawn on her as told, nothing owed",
				                   Q.Check.Abandons == 1 && RoundsOnHer > 0 && bAsTold && RoundlessLeft == 0 && UnseenLeft == 1 && OwedHer < 0.5,
				                   std::to_string(Q.Check.Abandons) + " abandoned; " + std::to_string(RoundsOnHer) + " rounds on her, " + std::to_string(Drawn13.size()) + " hits drawn of " +
				                       std::to_string(Told13.size()) + (bAsTold ? " as told" : " (not as told)") + ", " + std::to_string(RoundlessLeft) + " without a round, " +
				                       Num(OwedHer, 2) + " owed",
				                   "1; some rounds, all hits as told, 0 without a round (but Boat C's unseen), 0 owed" });
			}
		}
	}
	// A convoy's night (ruling 241: the submarine scene). Where the recording has none of it, each holds at nothing.
	if (Boats > 0 || DiveEvents + ChargeEvents + ChargeHits + Starshells + Rescues > 0)
	{
		Limits.push_back({ "every boat drawn with her state, her keel under the sea and above her crush depth", P.BoatOdd == 0 && P.MostBoatKeel <= Rec.Board.CrushKeel,
		                   std::to_string(P.BoatOdd) + " odd boat-frames, the deepest " + Num(P.MostBoatKeel, 0) + " m (crush " + Num(Rec.Board.CrushKeel, 0) + ")", "0, the crush depth or less" });
		Limits.push_back({ "a boat's angle diving or surfacing within reason", P.MostBoatAngle <= 15.0, Num(P.MostBoatAngle, 1) + " deg", "15 deg or less" });
		// (a depth told as it changes, a view at a time, followed without a nod at each: the pre-check, 22 November; each boat
		// against her own dives, not the night's, so one nodding is not hidden by the others' room: the review of 24 November)
		{
			int Over = 0, Allowed = 0;
			std::string Worst;
			int WorstLeft = 1 << 30;
			for (const auto& [Key, N] : P.SwingsOf)
			{
				const auto Piece = P.PieceOf.find(Key);
				const auto Dives = Piece == P.PieceOf.end() ? DivesOf.end() : DivesOf.find(Piece->second);
				const int Hers = 2 * (Dives == DivesOf.end() ? 0 : Dives->second) + 2;
				Allowed += Hers;
				if (N > Hers) ++Over;
				if (Hers - N < WorstLeft)
				{
					WorstLeft = Hers - N;
					Worst = "boat " + std::to_string(Key) + " " + std::to_string(N) + " of " + std::to_string(Hers);
				}
			}
			Limits.push_back({ "a boat's angle goes over and comes back once a dive, no nodding", Over == 0,
			                   std::to_string(P.BoatSwings) + " swings of 4 degrees (" + std::to_string(Allowed) + " allowed in all), " + std::to_string(Over) + " boats over" +
			                       (Worst.empty() ? std::string() : ", the nearest " + Worst),
			                   "two a dive told of hers and two, each boat" });
		}
		Limits.push_back({ "a boat's angle never snaps (from one step of the show to the next)", P.MostAngleStep <= 2.0,
		                   Num(P.MostAngleStep, 2) + " deg" + (P.AngleStepAt.empty() ? std::string() : " (" + P.AngleStepAt + ")"), "2 deg a step (a twentieth of a second) or less" });
		Limits.push_back({ "a boat attacked where the battle has her is drawn there (each drop at her and each hit of it)", P.MostAttackOff <= 30.0,
		                   std::to_string(P.AttacksJudged) + " judged, the farthest " + Num(P.MostAttackOff, 1) + " m" + (P.AttackOffAt.empty() ? std::string() : " (" + P.AttackOffAt + ")"),
		                   "30 m or less" });
		Limits.push_back({ "no boat passes a steady depth told", P.MostPass <= 0.5, Num(P.MostPass, 2) + " m" + (P.PassAt.empty() ? std::string() : " (" + P.PassAt + ")"),
		                   "0.5 m or less, the way she came" });
		Limits.push_back({ "every dive told shown going", C.Dives == DiveEvents && C.DiveEvents == DiveEvents, std::to_string(C.Dives) + " of " + std::to_string(DiveEvents), "all" });
		Limits.push_back({ "every depth-charge attack goes in", C.ChargeDrops == ChargeEvents && C.ChargeEvents == ChargeEvents,
		                   std::to_string(C.ChargeDrops) + " of " + std::to_string(ChargeEvents) + ", " + std::to_string(C.ChargeBursts) + " charges burst", "all" });
		Limits.push_back({ "every depth-charge hit the battle booked bursts on the boat", C.ChargeBurstsBooked == ChargeHits && C.ChargeHitUnmatched == 0 && P.ChargesOffBoat == 0,
		                   std::to_string(C.ChargeBurstsBooked) + " of " + std::to_string(ChargeHits) + ", " + std::to_string(C.ChargeHitUnmatched) + " with no attack before it, " +
		                       std::to_string(C.ChargeHitLate) + " matched to the pattern laid on her that burst before it (within " + Num(SeaShow::LateHitWithin, 0) + " s), " +
		                       std::to_string(P.ChargesOffBoat) + " out of her reach",
		                   "all, on her" });
		Limits.push_back({ "every charge listed going down (for the view under the water) still to burst, under the sea", P.ChargesListedOdd == 0,
		                   std::to_string(P.ChargesListedOdd) + " odd, " + std::to_string(P.MostChargesListed) + " at once at the most", "0" });
		Limits.push_back({ "every aircraft told on a boat seen, letting go on her before she goes", C.AirOnBoats == 0 || (C.AirBlowsOnBoats == C.AirOnBoats && C.MostPlanes > 0),
		                   std::to_string(C.AirBlowsOnBoats) + " of " + std::to_string(C.AirOnBoats) + " let go on her, aircraft up " + std::to_string(C.MostPlanes) + " at the most", "all, seen" });
		Limits.push_back({ "every star shell and rescue shown", C.Starshells == Starshells && C.Rescues == Rescues,
		                   std::to_string(C.Starshells) + " of " + std::to_string(Starshells) + " star shells, " + std::to_string(C.Rescues) + " of " + std::to_string(Rescues) + " rescues", "all" });
	}
	// A depth-charge blow told after the pattern laid on her burst (SeaShow::LateHitWithin, the lead's ruling of 12:40Z,
	// 27 November): matched to that pattern only on a hand-made stand-in (Tools/sea_show/stand-ins), whose blows are told
	// 5-8 s after the rules' moment; every other recording (the real nights of Tools/sea_show/recordings, the fleet actions
	// of Content/Data/SeaBattles, any other) tells its blows at the rules' moment itself, and is held to none. Asked of every
	// recording, the count printed each time.
	{
		const size_t Slash = Path.find_last_of("/\\");
		const std::string Folder = Slash == std::string::npos ? std::string() : Path.substr(0, Slash);
		const size_t Up = Folder.find_last_of("/\\");
		const bool bStandIn = (Up == std::string::npos ? Folder : Folder.substr(Up + 1)) == "stand-ins";
		Limits.push_back({ "no depth-charge blow matched to its pattern after the pattern burst, but on a stand-in", bStandIn || C.ChargeHitLate == 0,
		                   std::to_string(C.ChargeHitLate) + " matched so (within " + Num(SeaShow::LateHitWithin, 0) + " s after the burst; " +
		                       (bStandIn ? "a stand-in: counted" : "not a stand-in: held to none") + ")",
		                   "0, but on a stand-in (Tools/sea_show/stand-ins)" });
	}
	// Enemy boats unseen until found (SetMine, the views' "me"): drawn only once the battle has told what finds her, and
	// nothing of her out while she is not. Where the player's side has no enemy boat but there are boats (a hunt of his own
	// boats, as D1's), the recording is played again as the other side's, so the rule is held there too.
	{
		auto SameSightings = [](const Played& A, const Played& B, double Slack)
		{
			if (A.Sightings.size() != B.Sightings.size()) return false;
			for (size_t K = 0; K < A.Sightings.size(); ++K)
			{
				const Played::Sighting& X = A.Sightings[K];
				const Played::Sighting& Y = B.Sightings[K];
				if (X.Key != Y.Key || X.bShown != Y.bShown || std::fabs(X.T - Y.T) > Slack) return false;
			}
			return true;
		};
		auto HideLimits = [&Limits, &SameSightings, Fps](const Played& Q, const Played& QAgain, const Played& QHalf, bool bFlip)
		{
			const SeaShow::Checks& QC = Q.Check;
			std::string Seen;
			for (size_t K = 0; K < Q.Sightings.size() && K < 16; ++K)
				Seen += (K ? ", " : "") + Num(Q.Sightings[K].T, 1) + " s " + std::to_string(Q.Sightings[K].Key) + (Q.Sightings[K].bShown ? " found" : " hidden");
			std::printf("  enemy boats unseen%s: %d boats, %ld ship-frames hidden, %d found, %d lost again (%s%s); contacts %d gained, %d lost (%d odd), %d radio bearings\n",
			            bFlip ? " (played as the other side)" : "", Q.EnemyBoats, Q.UnseenFrames, Q.Reveals, Q.Hides, Seen.c_str(), Q.Sightings.size() > 16 ? ", ..." : "", QC.Contacts,
			            QC.ContactsLost, QC.ContactsOdd, QC.Bearings);
			Limits.push_back({ bFlip ? "as the other side: only an enemy boat in the fight hidden" : "only an enemy boat in the fight is ever hidden", Q.WrongHidden == 0 && Q.HiddenOut == 0,
			                   std::to_string(Q.WrongHidden) + " not an enemy boat, " + std::to_string(Q.HiddenOut) + " out of the fight", "0, 0" });
			Limits.push_back({ bFlip ? "as the other side: nothing of a hidden boat on the sea" : "nothing of a hidden boat on the sea: no wake, no smoke", Q.HiddenMarks == 0,
			                   std::to_string(Q.HiddenMarks) + " ship-frames with a wake or smoke", "0" });
			Limits.push_back({ bFlip ? "as the other side: no blow, gun or cue of hers while hidden" : "no blow on her, gun of hers or cue of hers while she is hidden",
			                   Q.HitsUnseen == 0 && Q.GunsUnseen == 0 && Q.HeardUnseen == 0,
			                   std::to_string(Q.HitsUnseen) + " blows, " + std::to_string(Q.GunsUnseen) + " guns, " + std::to_string(Q.HeardUnseen) + " cues", "0" });
			Limits.push_back({ bFlip ? "as the other side: hidden until found, shown while held" : "an enemy boat hidden until found, and shown while an escort holds her",
			                   Q.ShownUnfound == 0 && Q.HeldHidden == 0,
			                   std::to_string(Q.ShownUnfound) + " frames shown unfound" + (Q.ShownUnfound ? " (first " + Q.ShownUnfoundFirst + ")" : std::string()) + ", " +
			                       std::to_string(Q.HeldHidden) + " hidden while held" + (Q.HeldHidden ? " (first " + Q.HeldHiddenFirst + ")" : std::string()),
			                   "0, 0" });
			Limits.push_back({ bFlip ? "as the other side: hidden again once nothing has found her for FoundFor" : "an enemy boat hidden again once nothing has found her for FoundFor",
			                   Q.ShownStale == 0, std::to_string(Q.ShownStale) + " frames shown so" + (Q.ShownStale ? " (first " + Q.ShownStaleFirst + ")" : std::string()), "0" });
			Limits.push_back({ bFlip ? "as the other side: every contact lost was one held" : "every contact lost was one held", QC.ContactsOdd == 0,
			                   std::to_string(QC.ContactsLost) + " lost, " + std::to_string(QC.ContactsOdd) + " never held", "0 never held" });
			const bool bSame = SameSightings(Q, QAgain, 1e-9), bHalf = SameSightings(Q, QHalf, 1.0 / (Fps * 0.5) + 1e-6);
			Limits.push_back({ bFlip ? "as the other side: the same sightings every time, at half the rate" : "the same sightings every time and at half the frame rate",
			                   bSame && bHalf, std::string(bSame ? "same" : "different") + ", " + (bHalf ? "same" : "different") + " at half the rate (" + std::to_string(Q.Sightings.size()) + ")",
			                   "same, same within a frame" });
		};
		if (P.EnemyBoats > 0 || P.UnseenFrames > 0)
		{
			HideLimits(P, Again, Half, false);
			// The stand-in's own, each sighting pinned: Boat A (1920) found by radar at 58 s and lost diving at 70, out of sight
			// from 160, found again by asdic at 300, to her end (forced up, given up, scuttled). Boat B (1984) found at 130 by an
			// asdic contact held a hundred seconds with no attack on her and lost at 230, found again by asdic at 280 to its loss
			// close at 335, kept in sight by the blow the battle booked on her at 358 to FoundFor after it, found again at 456 for
			// the ahead-thrown run, to her end. Boat C (2048, her views' heard and no sea:sonar) found at 63.8 by her deck gun's
			// hit on Merchant 3, before the view that says her gun is on, held by her heard from 100 to 130 and kept by the guns
			// laid each way (hers on him, his on her, to her dive) and his lookouts while she stays up within the night's seeing,
			// out of sight FoundFor after she is under (dived at 240); held by her heard again from 472 deep, out of sight
			// FoundFor after it lets her go at 500. The night with an aircraft over it (convoy-night-air) the same, and Boat D
			// (2112) found at 20 by her deck gun laid on Merchant 3 (before the aircraft run in on her at 30, over Boat C not yet
			// found: Boat C's guns quiet, the check above), out of sight FoundFor after she is under (dived at 76).
			auto Pin = [](const std::vector<Played::Sighting>& Got, const std::vector<Played::Sighting>& Want, std::string& Words)
			{
				bool bSame = Got.size() == Want.size();
				std::string Seen, Wanted;
				for (size_t K = 0; K < std::max(Got.size(), Want.size()); ++K)
				{
					if (K < Got.size()) Seen += (K ? ", " : "") + Num(Got[K].T, 2) + " " + std::to_string(Got[K].Key) + (Got[K].bShown ? " found" : " hidden");
					if (K < Want.size()) Wanted += (K ? ", " : "") + Num(Want[K].T, 2) + " " + std::to_string(Want[K].Key) + (Want[K].bShown ? " found" : " hidden");
					if (K < Got.size() && K < Want.size())
						bSame = bSame && Got[K].Key == Want[K].Key && Got[K].bShown == Want[K].bShown && std::fabs(Got[K].T - Want[K].T) <= 0.1;
				}
				Words = Seen + (bSame ? std::string() : " against " + Wanted);
				return bSame;
			};
			if (Rec.Key == "convoy-night" || Rec.Key == "convoy-night-air")
			{
				const bool bAir = Rec.Key == "convoy-night-air";
				const int Reveals = bAir ? 7 : 6, Hides = bAir ? 5 : 4;
				Limits.push_back({ "the stand-in's boats found when its events say", P.Reveals == Reveals && P.Hides == Hides && P.UnseenFrames > 0,
				                   std::to_string(P.Reveals) + " found, " + std::to_string(P.Hides) + " lost again",
				                   bAir ? "7 found, 5 lost again" : "6 found, 4 lost again" });
				std::vector<Played::Sighting> Pinned = {
					{ 0.0, 1920, false }, { 0.0, 1984, false }, { 0.0, 2048, false }, { 58.0, 1920, true }, { 63.8, 2048, true }, { 130.0, 1984, true },
					{ 160.05, 1920, false }, { 300.0, 1920, true }, { 334.95, 2048, false }, { 448.05, 1984, false }, { 456.0, 1984, true }, { 472.0, 2048, true },
					{ 590.05, 2048, false } };
				if (bAir)
				{
					Pinned.insert(Pinned.begin() + 3, { { 0.0, 2112, false }, { 20.0, 2112, true } });
					Pinned.insert(Pinned.begin() + 9, Played::Sighting{ 171.0, 2112, false });
				}
				std::string Said;
				const bool bPinned = Pin(P.Sightings, Pinned, Said);
				Limits.push_back({ "the stand-in's boats found and lost again each when its events say", bPinned, Said, "each as pinned here, within 0.1 s" });
			}
			if (Rec.Key == "convoy-night")
			{
				// The rules the night does not show by themselves, each on the night changed for it: Escort 1's contact on
				// Boat B closed by an ahead-thrown run of its at 150 (no loss told after one: she is let go FoundFor after the
				// run) and its loss told only at 250, after that (in sight FoundFor from the loss, as from any); and Boat C given
				// up at 200 on the surface (in sight to her end, whatever she does after: struck, she stays up through the dive
				// told at 240, her colours down). The recording's own reading of each (FindsOf) holds there too.
				SeaFeed::Recording Changed = Rec;
				for (SeaFeed::Frame& F : Changed.Views)
				{
					F.Events.erase(std::remove_if(F.Events.begin(), F.Events.end(),
					                              [](const SeaShow::Event& E) { return E.What == "sea:sonar" && E.Unit == 20 && E.On == 31 && !E.Lost.empty(); }),
					               F.Events.end());
				}
				auto Tell = [&Changed](double T, const char* What, int Unit, int Side, int On, const char* Kind, const char* Lost)
				{
					SeaShow::Event E;
					E.T = T;
					E.What = What;
					E.Unit = Unit;
					E.Side = Side;
					E.On = On;
					E.Kind = Kind;
					E.Lost = Lost;
					for (SeaFeed::Frame& F : Changed.Views)
					{
						if (F.Head.T < T - 1e-9) continue;
						F.Events.push_back(E);
						break;
					}
				};
				Tell(150.0, "sea:depthCharge", 20, 1, 31, "ahead", "");
				Tell(200.0, "sea:surrender", 32, 0, -1, "", "");
				Tell(250.0, "sea:sonar", 20, 1, 31, "asdic", "faded");
				const Played Q = Play(Changed, Fps, nullptr, Player);
				std::vector<Played::Sighting> Of;
				for (const Played::Sighting& Seen : Q.Sightings)
					if (Seen.Key == 1984 || Seen.Key == 2048) Of.push_back(Seen);
				const std::vector<Played::Sighting> Ruled = {
					{ 0.0, 1984, false }, { 0.0, 2048, false }, { 63.8, 2048, true }, { 130.0, 1984, true }, { 240.05, 1984, false }, { 250.0, 1984, true },
					{ 448.05, 1984, false }, { 456.0, 1984, true } };
				std::string RuledSaid;
				const bool bRuled = Pin(Of, Ruled, RuledSaid);
				const bool bRead = Q.ShownUnfound == 0 && Q.HeldHidden == 0 && Q.ShownStale == 0 && Q.Check.ContactsOdd == 0;
				Limits.push_back({ "an ahead-thrown run's hold, a late loss and a boat given up, each as its rule says", bRuled && bRead,
				                   RuledSaid + "; " + std::to_string(Q.ShownUnfound) + " shown unfound, " + std::to_string(Q.HeldHidden) + " hidden while held, " +
				                       std::to_string(Q.ShownStale) + " shown stale, " + std::to_string(Q.Check.ContactsOdd) + " odd losses",
				                   "each as pinned here, within 0.1 s; 0, 0, 0, 0" });
			}
		}
		else if (Boats > 0 && Player >= 0)
		{
			const Played Flip = Play(Rec, Fps, nullptr, 1 - Player);
			const Played FlipAgain = Play(Rec, Fps, nullptr, 1 - Player);
			const Played FlipHalf = Play(Rec, Fps * 0.5, nullptr, 1 - Player);
			Limits.push_back({ "the player's own boats never hidden", P.UnseenFrames == 0, std::to_string(P.UnseenFrames) + " ship-frames hidden", "0" });
			Limits.push_back({ "as the other side: his enemy's boats hidden until found", Flip.EnemyBoats > 0 && Flip.UnseenFrames > 0,
			                   std::to_string(Flip.EnemyBoats) + " boats, " + std::to_string(Flip.UnseenFrames) + " ship-frames hidden", "some" });
			HideLimits(Flip, FlipAgain, FlipHalf, true);
		}
		if (Rec.Key == "wolf-pack-surrender")
		{
			// A struck boat the battle sends down with no way said (its own sea:sunk names none): her crew's way, scuttled, by
			// the stern as the stage takes her, as when it says so; on the night as recorded and with Boat A's way left out.
			SeaFeed::Recording Unsaid = Rec;
			int Cleared = 0;
			for (SeaFeed::Frame& F : Unsaid.Views)
				for (SeaShow::Event& E : F.Events)
					if (E.What == "sea:sunk" && E.Unit == 30 && !E.How.empty())
					{
						E.How.clear();
						++Cleared;
					}
			const Played Q = Play(Unsaid, Fps, nullptr, Player);
			auto EndsOf = [](const Played& Of, int& OutStruck, int& OutStern)
			{
				std::string Words;
				OutStruck = OutStern = 0;
				for (const auto& Sent : Of.SinkEnd)
				{
					if (!Of.StruckAt.count(Sent.first)) continue;
					++OutStruck;
					OutStern += Sent.second == "scuttled/stern" ? 1 : 0;
					Words += (Words.empty() ? "" : ", ") + std::to_string(Sent.first) + " " + Sent.second;
				}
				return Words;
			};
			int Struck = 0, Stern = 0, UnsaidStruck = 0, UnsaidStern = 0;
			const std::string Said = EndsOf(P, Struck, Stern), UnsaidWords = EndsOf(Q, UnsaidStruck, UnsaidStern);
			Limits.push_back({ "a struck boat sent down scuttled, by the stern, its way said or not", Cleared == 1 && Struck > 0 && Stern == Struck && UnsaidStruck == Struck && UnsaidStern == Struck,
			                   Said + "; its way left out: " + UnsaidWords, "scuttled/stern each, both" });
			// A prize the battle sends down after all (Boat B, at 500, no way said): her captor's party, below and on her, back
			// into their whaler (seated, its crew of seven and five), none counted among her men nor going over her side, none
			// on her more than HurryFor after; she goes scuttled, by the stern.
			SeaFeed::Recording Lost = Rec;
			for (SeaFeed::Frame& F : Lost.Views)
			{
				if (F.Head.T < 500.0 - 1e-9) continue;
				SeaShow::Event E;
				E.T = 500.0;
				E.What = "sea:sunk";
				E.Unit = 31;
				E.Side = 0;
				E.Ship = 1;
				F.Events.push_back(E);
				break;
			}
			const Played R = Play(Lost, Fps, nullptr, Player);
			int LostStruck = 0, LostStern = 0;
			const std::string LostWords = EndsOf(R, LostStruck, LostStern);
			// (its crew of seven and its party of five cross in it; taken, it lies alongside her with its crew, its party on her
			// or below; sent down, it goes home with all twelve)
			const bool bBack = P.MostInWhaler == 12 && R.MostInWhaler == 12 && P.LastInWhaler == 7 && R.LastInWhaler == 12 && R.Check.HandsOut == P.Check.HandsOut &&
			                   R.Check.OverFromDeck == R.Check.MenOfStruck && R.HandsLate == 0;
			Limits.push_back({ "a prize sent down after all: her captor's party back in their whaler, never her crew, off her within HurryFor; scuttled, by the stern",
			                   bBack && LostStruck == 2 && LostStern == 2,
			                   std::to_string(R.MostInWhaler) + " in the whaler at the most, " + std::to_string(R.LastInWhaler) + " going home (" + std::to_string(P.MostInWhaler) +
			                       " as taken, " + std::to_string(P.LastInWhaler) + " left in it alongside her), " + std::to_string(R.Check.HandsOut) + " of her men out (" +
			                       std::to_string(P.Check.HandsOut) + "), " + std::to_string(R.Check.OverFromDeck) + " of " + std::to_string(R.Check.MenOfStruck) + " over from her casing, " +
			                       std::to_string(R.HandsLate) + " man-frames late; " + LostWords,
			                   "12, 12 (12, 7), the same, all, 0; scuttled/stern each" });
		}
	}
	// The tug-of-war bar (release 2; the UI director's ruling, 21 November): the knot each view gives, from the
	// player's flag. First the rule itself on views made up for it, then the recording's own.
	{
		auto Made = [](double La, double Ld, const char* Me, const char* Broken, const char* Winner)
		{
			SeaFeed::Top H;
			H.LostAtt = La;
			H.LostDef = Ld;
			H.Me = Me;
			H.Broken = Broken;
			H.bOver = Winner[0] != 0;
			H.Winner = Winner;
			return SeaFeed::KnotOf(H);
		};
		const double Level = Made(0.0, 0.0, "att", "", ""), Ahead = Made(0.2, 0.4, "att", "", ""), Mirror = Made(0.2, 0.4, "def", "", "");
		const double Broke = Made(0.3, 0.32, "att", "def", ""), Lost = Made(0.3, 0.6, "att", "", "def"), None = Made(-1.0, -1.0, "att", "", "");
		// (the side that broke off, named the winner at the end when the last of its chasers is lost: the end's word stands)
		const double Turned = Made(0.3, 0.2, "att", "att", "att");
		const bool bRule = std::fabs(Level - 0.5) < 1e-9 && std::fabs(Ahead - 0.45 / 0.7) < 1e-9 && std::fabs(Mirror - (1.0 - Ahead)) < 1e-9
			&& std::fabs(Broke - (0.5 + SeaFeed::SettleBy)) < 1e-9 && std::fabs(Lost - (0.5 - SeaFeed::SettleBy)) < 1e-9 && None < 0.0
			&& std::fabs(Turned - (0.5 + SeaFeed::SettleBy)) < 1e-9;
		Limits.push_back({ "the bar's rule (level, exchange, mirror, break, end, broken-off winner)", bRule,
		                   Num(Level, 3) + ", " + Num(Ahead, 3) + ", " + Num(Mirror, 3) + ", " + Num(Broke, 3) + ", " + Num(Lost, 3) + ", " + Num(None, 0) + ", " + Num(Turned, 3),
		                   "0.5, 0.643, 0.357, 0.6, 0.4, -1, 0.6" });
		int Recorded = 0, WrongSide = 0;
		double FirstKnot = -1.0, LastKnot = -1.0;
		const SeaFeed::Top* FirstHead = nullptr;
		for (const SeaFeed::Frame& F : Rec.Views)
		{
			const double Knot = SeaFeed::KnotOf(F.Head);
			if (Knot < 0.0)
			{
				continue;
			}
			if (Recorded++ == 0)
			{
				FirstKnot = Knot;
				FirstHead = &F.Head;
			}
			LastKnot = Knot;
			const int BrokeSide = SeaFeed::SideOf(F.Head.Broken), NamedSide = F.Head.bOver ? SeaFeed::SideOf(F.Head.Winner) : -1;
			const int WonSide = NamedSide >= 0 ? NamedSide : BrokeSide >= 0 ? 1 - BrokeSide : -1;
			if (WonSide >= 0)
			{
				const bool bMineWon = WonSide == SeaFeed::SideOf(F.Head.Me);
				WrongSide += (bMineWon ? Knot < 0.5 + SeaFeed::SettleBy - 1e-9 : Knot > 0.5 - SeaFeed::SettleBy + 1e-9) ? 1 : 0;
			}
		}
		if (Recorded == 0)
		{
			Limits.push_back({ "the bar's knot (the views' lost shares)", true, "none recorded yet: the scene keeps the bar hidden", "shown once recorded" });
		}
		else
		{
			// (a recording from its battle's start opens level: the fleet actions and the sub-air stand-in, all from t 0. One that
			// opens on the battle under way, a convoy night's window, carries what both sides have lost by then: its knot on the
			// side of the one who has lost less, level only where they have lost alike)
			const bool bFromStart = Rec.Views.front().Head.T <= 1e-9;
			if (bFromStart || !FirstHead) Limits.push_back({ "the bar's knot starts level", std::fabs(FirstKnot - 0.5) < 1e-9, Num(FirstKnot, 3), "0.5" });
			else
			{
				const SeaFeed::Top& Open = *FirstHead;
				const bool bDef = SeaFeed::SideOf(Open.Me) == 1;
				const double Mine = bDef ? Open.LostDef : Open.LostAtt, Theirs = bDef ? Open.LostAtt : Open.LostDef;
				// (or, a side broken off by then, on the other side's half: the bar's rule, above)
				const bool bWhere = !Open.Broken.empty() ? (SeaFeed::SideOf(Open.Broken) == SeaFeed::SideOf(Open.Me) ? FirstKnot < 0.5 : FirstKnot > 0.5)
				                                         : (FirstKnot - 0.5) * (Theirs - Mine) >= 0.0 && (std::fabs(Theirs - Mine) < 1e-9) == (std::fabs(FirstKnot - 0.5) < 1e-9);
				Limits.push_back({ "the bar's knot starts where the battle stands as the recording opens on it", bWhere,
				                   Num(FirstKnot, 3) + " at " + Num(Open.T, 0) + " s, lost " + Num(Mine, 3) + " to " + Num(Theirs, 3) + " (" + Open.Me + ")",
				                   "past the middle on the side that has lost less, level where alike" });
			}
			Limits.push_back({ "the bar's knot on the winner's side from the break or the end", WrongSide == 0 && Rec.Views.back().Head.bOver,
			                   std::to_string(WrongSide) + " views wrong, the last at " + Num(LastKnot, 3), "0 wrong" });
		}
	}
	// The whole show.
	{
		// Brian, 21 November: the odds are the rules' (not every shell hits), and a hit always shows on what it hit (the
		// hits-on-their-ship check above).
		const int Salvos = P.Fx.count("salvo") ? P.Fx.at("salvo") : 0, Hits = P.Fx.count("shellhit") ? P.Fx.at("shellhit") : 0;
		Limits.push_back({ "most salvos miss (hits only as the battle books them)", Salvos == 0 || Hits * 5 <= Salvos,
		                   std::to_string(Hits) + " hits for " + std::to_string(Salvos) + " salvos", "a fifth or fewer" });
		Limits.back().Measure = std::max(0.0, Hits - Salvos / 5.0); // (hits over a fifth of the salvos)
	}
	Limits.push_back({ "every battle line formed or turned told to the camera", (P.Fx.count("line") ? P.Fx.at("line") : 0) == LineTurns,
	                   std::to_string(P.Fx.count("line") ? P.Fx.at("line") : 0) + " of " + std::to_string(LineTurns), "all" });
	Limits.push_back({ "every event told (its words)", P.Fx.count("dispatch") && P.Fx.at("dispatch") == Told,
	                   std::to_string(P.Fx.count("dispatch") ? P.Fx.at("dispatch") : 0) + " of " + std::to_string(Told), "all with words" });
	Limits.push_back({ "the same show every time", P.EndWords == Again.EndWords, P.EndWords == Again.EndWords ? "same" : "different", "same" });
	Limits.push_back({ "the same show at half the frame rate", Missing == 0 && MostDrift <= 25.0, Num(MostDrift, 1) + " m apart, " + std::to_string(Missing) + " missing", "25 m or less" });
	// The dramatic moments' item 10, the show's part: the side each hit
	// struck her on (Fx::Normal), which -TheaterSeaTrueSide=1 lists her toward as the stage draws her, and the holes her oil
	// runs out of (SeaShow::OilLeak), kept as a record only that nothing draws yet (the effects thread's sea_leak, next round).
	{
		const uint64_t Seed = Rec.Seed ? Rec.Seed : 239;
		const double Step = 0.05 + 1.0 / Fps + 1e-6; // (the show's fixed step and a frame: a Sink's step before it is seen)
		auto SameLeak = [](const SeaShow::OilLeak& A, const SeaShow::OilLeak& B)
		{
			return A.Ship == B.Ship && A.Hole == B.Hole && A.What == B.What && A.Along == B.Along && A.Side == B.Side && A.From == B.From && A.Rate0 == B.Rate0 &&
			       A.Life == B.Life && A.Until == B.Until;
		};
		bool bSameLeaks = P.Leaks.size() == Again.Leaks.size();
		for (size_t K = 0; bSameLeaks && K < P.Leaks.size(); ++K) bSameLeaks = SameLeak(P.Leaks[K], Again.Leaks[K]);
		std::map<std::string, int> ByWhat;
		std::set<int> HoledShips;
		std::map<int, int> NextHole;
		int Unhashed = 0, OutOfRange = 0, Misnumbered = 0, SeedBlind = 0, Rises = 0, NotDone = 0, NotFromStart = 0, Unstopped = 0, StoppedOdd = 0, RunsOn = 0, StoppedSunk = 0,
		    StoppedAtOnce = 0;
		std::string LeakOddAt;
		double FlowAtEnd = 0.0;
		for (const SeaShow::OilLeak& L : P.Leaks)
		{
			const int OddBefore = Unhashed + OutOfRange + Misnumbered + Rises + NotDone + NotFromStart + Unstopped + StoppedOdd;
			++ByWhat[L.What];
			HoledShips.insert(L.Ship);
			// (its numbers the hash of the seed, her key, the hole's number and its kind, nothing else: worked out again they
			// are the same; from another seed, others)
			SeaShow::OilLeak Again_ = L;
			Again_.Rate0 = -1.0;
			Again_.Life = -1.0;
			SeaShow::OilLeak::Hashed(Seed, Again_);
			if (Again_.Rate0 != L.Rate0 || Again_.Life != L.Life) ++Unhashed;
			SeaShow::OilLeak Other = L;
			SeaShow::OilLeak::Hashed(Seed + 1, Other);
			if (Other.Rate0 == L.Rate0 && Other.Life == L.Life) ++SeedBlind;
			const bool bKnown = L.What == "torpedo" || L.What == "shell_heavy" || L.What == "bomb";
			const double Lo = L.What == "torpedo" ? 0.6 : L.What == "shell_heavy" ? 0.2 : 0.1, Hi = L.What == "torpedo" ? 1.0 : L.What == "shell_heavy" ? 0.45 : 0.3;
			if (!bKnown || L.Rate0 < Lo || L.Rate0 > Hi || L.Life < 600.0 || L.Life > 1800.0 || std::fabs(L.Along) > 0.5 || std::fabs(L.Side) != 1.0) ++OutOfRange;
			if (L.Hole != NextHole[L.Ship]++) ++Misnumbered;
			// (its flow: none before she is holed, her first rate as she is, never rising, none at its life's end)
			double Was = 1e18;
			bool bRose = false;
			for (int K = 0; K <= 400; ++K)
			{
				const double R = L.RateAt(L.From + L.Life * K / 400.0);
				bRose = bRose || R > Was;
				Was = R;
			}
			Rises += bRose ? 1 : 0;
			if (L.RateAt(L.From + L.Life) != 0.0 || L.RateAt(L.From + L.Life + 1.0) != 0.0 || L.RateAt(L.From - 0.01) != 0.0) ++NotDone;
			if ((L.Until < 0.0 || L.Until > L.From) && L.RateAt(L.From) != L.Rate0) ++NotFromStart;
			// (stopped as the show sent her down: at the step its Sink was on, within a step and a frame before it was seen; or
			// at once, holed after; and only a ship sent down)
			const auto Sank = P.SankSeen.find(L.Ship);
			if (Sank == P.SankSeen.end())
			{
				if (L.Until >= 0.0) ++StoppedOdd;
				else ++RunsOn;
			}
			else if (L.Until < 0.0)
			{
				++Unstopped;
			}
			else
			{
				const bool bAtSinking = L.Until >= Sank->second - Step && L.Until <= Sank->second + 1e-9 && L.From <= L.Until;
				const bool bAtOnce = L.Until == L.From && L.From >= Sank->second - Step;
				if (!(bAtSinking || bAtOnce) || L.RateAt(L.Until) != 0.0 || L.RateAt(P.EndShown) != 0.0) ++StoppedOdd;
				else if (bAtOnce && !bAtSinking) ++StoppedAtOnce;
				else ++StoppedSunk;
			}
			FlowAtEnd += L.RateAt(P.EndShown);
			if (LeakOddAt.empty() && Unhashed + OutOfRange + Misnumbered + Rises + NotDone + NotFromStart + Unstopped + StoppedOdd != OddBefore)
				LeakOddAt = "ship " + std::to_string(L.Ship) + " hole " + std::to_string(L.Hole) + " (" + L.What + "): rate " + Num(L.Rate0, 3) + ", life " + Num(L.Life, 0) + " s, from " +
				            Num(L.From, 2) + ", until " + Num(L.Until, 2) + (Sank == P.SankSeen.end() ? std::string(", not sent down") : ", sent down seen at " + Num(Sank->second, 2));
		}
		// (the same holes at half the frame rate, each with the same numbers: the hash, never the frame)
		int HalfMatched = 0, HalfDiffer = 0;
		for (const SeaShow::OilLeak& L : P.Leaks)
			for (const SeaShow::OilLeak& M : Half.Leaks)
				if (M.Ship == L.Ship && M.Hole == L.Hole && M.What == L.What)
				{
					++HalfMatched;
					HalfDiffer += M.Rate0 == L.Rate0 && M.Life == L.Life ? 0 : 1;
				}
		bool bSamePrints = P.Prints.size() == Dry.Prints.size();
		size_t FirstOff = P.Prints.size();
		for (size_t K = 0; K < std::min(P.Prints.size(), Dry.Prints.size()); ++K)
			if (P.Prints[K] != Dry.Prints[K])
			{
				bSamePrints = false;
				FirstOff = K;
				break;
			}
		const int Torps = ByWhat.count("torpedo") ? ByWhat.at("torpedo") : 0, Heavies = ByWhat.count("shell_heavy") ? ByWhat.at("shell_heavy") : 0,
		          Bombs = ByWhat.count("bomb") ? ByWhat.at("bomb") : 0;
		const int TorpOwed = P.HolesOwed.count("torpedo") ? P.HolesOwed.at("torpedo") : 0, HeavyOwed = P.HolesOwed.count("shell_heavy") ? P.HolesOwed.at("shell_heavy") : 0;
		std::printf("  oil leaks (a record only, nothing drawn yet): %zu holes (%d torpedo, %d heavy shell, %d bomb close aboard) on %zu ships; %d stopped as she went down, %d holed after "
		            "and stopped at once, %d running on at the end (flow %.2f of a torpedo hole's); %d the same at half the frame rate\n",
		            P.Leaks.size(), Torps, Heavies, Bombs, HoledShips.size(), StoppedSunk, StoppedAtOnce, RunsOn, FlowAtEnd, HalfMatched);
		Limits.push_back({ "oil leaks: the same holes every time, and the same at half the frame rate", bSameLeaks && HalfDiffer == 0,
		                   std::string(bSameLeaks ? "same" : "different") + ", " + std::to_string(HalfMatched - HalfDiffer) + " of " + std::to_string(HalfMatched) + " alike at half the rate", "same" });
		Limits.push_back({ "oil leaks: hashed from the seed, her key and the hole (no draw)", Unhashed == 0 && Misnumbered == 0 && OutOfRange == 0 && (P.Leaks.empty() || SeedBlind < static_cast<int>(P.Leaks.size())),
		                   std::to_string(Unhashed) + " not the hash, " + std::to_string(Misnumbered) + " misnumbered, " + std::to_string(OutOfRange) + " out of range, " +
		                       std::to_string(SeedBlind) + " of " + std::to_string(P.Leaks.size()) + " the same from another seed" + (LeakOddAt.empty() ? "" : " (" + LeakOddAt + ")"),
		                   "the hash; torpedo 0.6-1, heavy shell 0.2-0.45, bomb 0.1-0.3; 600-1,800 s" });
		Limits.push_back({ "oil leaks: each falls to nothing over 10 to 30 minutes, never rising", Rises == 0 && NotDone == 0 && NotFromStart == 0,
		                   std::to_string(Rises) + " rising, " + std::to_string(NotDone) + " not done at their end, " + std::to_string(NotFromStart) + " not at their rate as holed", "0" });
		Limits.push_back({ "oil leaks: stop as she goes down, run on only afloat", Unstopped == 0 && StoppedOdd == 0,
		                   std::to_string(StoppedSunk + StoppedAtOnce) + " stopped as she went down, " + std::to_string(Unstopped) + " running on her sent down, " + std::to_string(StoppedOdd) + " stopped otherwise" +
		                       (LeakOddAt.empty() ? "" : " (" + LeakOddAt + ")"),
		                   "0 running on, 0 otherwise" });
		Limits.push_back({ "oil leaks: one for each torpedo and heavy shell that struck", Torps == TorpOwed && Heavies == HeavyOwed,
		                   std::to_string(Torps) + " of " + std::to_string(TorpOwed) + " torpedo, " + std::to_string(Heavies) + " of " + std::to_string(HeavyOwed) + " heavy shell", "all" });
		Limits.push_back({ "oil leaks: the show the same without them, frame for frame", bSamePrints && Dry.EndWords == P.EndWords && Dry.Leaks.empty(),
		                   std::to_string(std::min(FirstOff, P.Prints.size())) + " of " + std::to_string(P.Prints.size()) + " frames alike, " + std::to_string(Dry.Leaks.size()) + " kept without",
		                   "every frame alike, none kept" });
		std::string Kinds;
		for (const auto& Pair : P.SidesBy) Kinds += (Kinds.empty() ? "" : ", ") + std::to_string(Pair.second) + " " + Pair.first;
		Limits.push_back({ "every hit's side across her, and as the stage draws her the same side", P.SidesBent == 0 && P.SidesDrawnOdd == 0 && P.TorpOffSide == 0 && P.TorpNoSide == 0 && P.SidesNoShip == 0,
		                   std::to_string(P.SidesGiven) + " sides (" + (Kinds.empty() ? std::string("none") : Kinds) + "), " + std::to_string(P.SidesNone) + " bombs on her deck with none; " +
		                       std::to_string(P.SidesBent) + " bent, " + std::to_string(P.SidesDrawnOdd) + " drawn on the other side, " + std::to_string(P.TorpOffSide) + " torpedoes off their side, " +
		                       std::to_string(P.TorpNoSide) + " torpedoes with none" + (P.SideOddAt.empty() ? "" : " (" + P.SideOddAt + ")"),
		                   "0 of each" });
	}
	// The dramatic moments' item 11 (-TheaterSeaGunSmoke=1, off by default): the cost of the kit's naval rows in place of the
	// land guns' at every salvo of the big guns (ASeaBattle's Salvo: three turrets a battleship, two any other; a boat's and a
	// merchant's gun are not among them), counted from the effects head's rows (bb0d367b's fx json: muzzle.naval_heavy 18
	// cloud and 10 ring puffs a call, naval_medium 14 and 8, naval_light 10; linger.gun.by: thick 3, 2 and 1 s, gone 45, 30
	// and 15 s; keep 0.5, go_by 0.33), every puff of a call kept to its cloud's end and none shed for room, so the most there
	// could be. Today's land rows' smoke is gone by 10 s (linger.gun.by.howitzer and tank_gun). A count for the Mac's frame
	// check, not a check.
	if (!P.BigSalvos.empty())
	{
		struct NavalRow
		{
			const char* Name;
			double Puffs, Thick, Gone;
		};
		const NavalRow Rows[3] = { { "heavy", 28.0, 3.0, 45.0 }, { "medium", 22.0, 2.0, 30.0 }, { "light", 10.0, 1.0, 15.0 } };
		const double Keep = 0.5, GoBy = 0.33, TodayGone = 10.0;
		auto RowOf = [](double Calibre, const std::string& What) { return Calibre >= 280.0 ? 0 : Calibre >= 150.0 || (What == "ca" && Calibre >= 127.0) ? 1 : 2; };
		auto PuffsAt = [&](const NavalRow& R, double Age)
		{
			if (Age < 0.0 || Age >= R.Gone) return 0.0;
			if (Age < R.Thick) return R.Puffs;
			const double Tail = GoBy * (R.Gone - R.Thick);
			return Age < R.Thick + Tail ? R.Puffs * (1.0 - (1.0 - Keep) * (Age - R.Thick) / Tail) : R.Puffs * Keep;
		};
		int Calls[3] = { 0, 0, 0 }, Salvos[3] = { 0, 0, 0 };
		for (const Played::BigSalvo& B : P.BigSalvos)
		{
			const int R = RowOf(B.Calibre, B.What);
			++Salvos[R];
			Calls[R] += B.What == "bb" ? 3 : 2;
		}
		double Most = 0.0, MostAt = 0.0, Sum = 0.0;
		int MostCalls = 0, MostToday = 0, Samples = 0;
		const double From = P.BigSalvos.front().T, To = P.BigSalvos.back().T + 45.0;
		size_t First = 0;
		for (double T = From; T <= To + 1e-9; T += 0.25)
		{
			while (First < P.BigSalvos.size() && P.BigSalvos[First].T < T - 45.0) ++First;
			double Puffs = 0.0;
			int CallsNow = 0, Today = 0;
			for (size_t K = First; K < P.BigSalvos.size() && P.BigSalvos[K].T <= T; ++K)
			{
				const Played::BigSalvo& B = P.BigSalvos[K];
				const NavalRow& R = Rows[RowOf(B.Calibre, B.What)];
				const int N = B.What == "bb" ? 3 : 2;
				const double Each = PuffsAt(R, T - B.T);
				Puffs += N * Each;
				CallsNow += Each > 0.0 ? N : 0;
				Today += T - B.T < TodayGone ? N : 0;
			}
			if (Puffs > Most)
			{
				Most = Puffs;
				MostAt = T;
				MostCalls = CallsNow;
			}
			MostToday = std::max(MostToday, Today);
			Sum += Puffs;
			++Samples;
		}
		std::printf("  gun smoke under -TheaterSeaGunSmoke=1 (the kit's naval rows, the most there could be): %zu salvos of the big guns (%d heavy, %d medium, %d light row), "
		            "%d muzzle calls; at once at the most %.0f puffs hanging (%.0f s, %d calls' smoke standing), %.0f on the mean over the firing; today's land rows: %d calls' smoke "
		            "standing at the most, gone by 10 s; the kit's room %d puffs\n",
		            P.BigSalvos.size(), Salvos[0], Salvos[1], Salvos[2], Calls[0] + Calls[1] + Calls[2], Most, MostAt, MostCalls, Samples ? Sum / Samples : 0.0, MostToday, 3000);
	}
	// The side as the stage draws her (the dramatic moments' item 10, -TheaterSeaTrueSide=1), worked through as the game works
	// it: a torpedo from her port side and from her starboard side at every heading, her look drawn by the game's own picker
	// from the game's own table (Content/Data/Battle/fates.json, SEA_SHOW_FATES), turned to the side it struck as the stage's
	// FShipLooks::Hit turns it (ShipTrueSide::Apply, with the side ShipTrueSide::OfWay names in the frame the stage draws her
	// in), her list eased in as the stage's Fates::Hull eases it, and her model turned as the stage turns it (MoveShip:
	// FRotator(trim, her yaw, her list), the engine's own rotation): the side of her waterline that goes down is the side
	// the torpedo struck. And the same without the turn, to show it is the turn that does it; and every pick the picker
	// makes the same with the turn or without (it comes after the draw). The game's own lines this rests on are read from
	// its source (SEA_SHOW_SRC), so the test's frame is the game's.
	{
		std::string Why;
		Fates::Table Table;
		const char* FatesPath = std::getenv("SEA_SHOW_FATES");
		const bool bTable = FatesPath && Table.Load(ReadText(FatesPath), Why);
		int Looks = 0, Toward = 0, Away = 0, Port = 0, Starboard = 0, PortToward = 0, StarboardToward = 0, PlainToward = 0, Level = 0;
		std::string AwayAt;
		const char* const Families[] = { "bb", "ca", "cv", "dd", "ap" };
		for (int F = 0; bTable && F < 5; ++F)
		{
			for (int Deg = 0; Deg < 360; Deg += 15)
			{
				for (const double ShowSide : { -1.0, 1.0 })
				{
					// (the torpedo's side as the show gives it: the way out of her side struck, in the board's frame)
					const double Hd = Deg * Pi / 180.0;
					const Vec Normal = Vec(std::cos(Hd), -std::sin(Hd), 0.0) * ShowSide;
					// (as the scene hands it to the stage: WorldVector swaps the board's X and Y; her yaw as Steer lays it)
					const double Yaw = Deg + 180.0;
					const double Drawn = ShipTrueSide::OfWay(Yaw, Normal.Y, Normal.X);
					for (int Draw = 0; Draw < 4; ++Draw)
					{
						Fates::Director Picker(Table, 7919u * static_cast<uint64_t>(Deg + 1) + static_cast<uint64_t>(Draw) * 104729u + static_cast<uint64_t>(F) * 31u);
						Fates::Blow Blow;
						Blow.Domain = "sea";
						Blow.Family = Families[F];
						Blow.Weapon = "torpedo";
						Blow.Result = "worn";
						Blow.Hurt = 0.25 * Draw;
						Blow.Nerve = 0.65;
						Blow.Unit = 64 * (F + 1) + Draw;
						const Fates::Fate Drawn0 = Picker.Choose(Blow);
						bool bLists = false;
						for (const Fates::Beat& B : Drawn0.Beats) bLists = bLists || B.Do == "list";
						if (!bLists) continue;
						// her pose at its fullest over her first five minutes, turned (as the stage) and not (as before)
						auto LowSide = [&](const Fates::Fate& Look, double& OutLow)
						{
							Fates::Hull Hull;
							Hull.Take(Look, 0.0);
							double Fullest = 0.0, FullTrim = 0.0;
							for (double T = 0.0; T <= 300.0; T += 1.0)
							{
								double List = 0.0, Trim = 0.0, Settle = 0.0;
								Hull.Pose(T, List, Trim, Settle);
								if (std::fabs(List) > std::fabs(Fullest))
								{
									Fullest = List;
									FullTrim = Trim;
								}
							}
							// (her model's +Y and -Y edges at her waterline amidships, turned as MoveShip turns her: the lower one,
							// and which way across the sea it lies)
							const Vec PlusY = Turned(FullTrim, Yaw, Fullest, Vec(0.0, 1.0, 0.0));
							OutLow = std::fabs(Fullest);
							const Vec Down = PlusY.Z < 0.0 ? PlusY : PlusY * -1.0;
							// (the torpedo's way in the world: the scene's WorldVector of the show's Normal)
							return Down.X * Normal.Y + Down.Y * Normal.X > 0.0;
						};
						Fates::Fate Look = Drawn0;
						ShipTrueSide::Apply(Look, Drawn);
						double Low = 0.0, PlainLow = 0.0;
						const bool bToward = LowSide(Look, Low);
						const bool bPlain = LowSide(Drawn0, PlainLow);
						if (Low < 0.5) continue; // (a list taken all back: no side to see)
						++Looks;
						++(ShowSide > 0.0 ? Starboard : Port);
						Toward += bToward ? 1 : 0;
						(ShowSide > 0.0 ? StarboardToward : PortToward) += bToward ? 1 : 0;
						PlainToward += bPlain ? 1 : 0;
						Level += std::fabs(Low - PlainLow) < 1e-9 ? 1 : 0;
						if (!bToward)
						{
							++Away;
							if (AwayAt.empty()) AwayAt = std::string(Families[F]) + " heading " + std::to_string(Deg) + ", from " + (ShowSide > 0.0 ? "starboard" : "port") + ": " + Look.Key;
						}
					}
				}
			}
		}
		Limits.push_back({ "a torpedo from port lists her to port, from starboard to starboard, as the stage draws her", bTable && Looks > 0 && Away == 0 && Level == Looks && Port > 0 && Starboard > 0,
		                   !bTable ? std::string("the looks table not read (SEA_SHOW_FATES: ") + (FatesPath ? FatesPath : "not given") + (Why.empty() ? "" : "; " + Why) + ")"
		                           : std::to_string(Toward) + " of " + std::to_string(Looks) + " looks that list her down on the side struck (from port " + std::to_string(PortToward) + " of " +
		                                 std::to_string(Port) + ", from starboard " + std::to_string(StarboardToward) + " of " + std::to_string(Starboard) + "), as far over as drawn " +
		                                 std::to_string(Level) + "; as rolled, without the turn, " + std::to_string(PlainToward) + " of " + std::to_string(Looks) + (AwayAt.empty() ? "" : " (" + AwayAt + ")"),
		                   "every one" });
		// (the turn comes after the draw: two pickers on one seed, one turning every look it gives, pick alike, blow for blow)
		int Picks = 0, PicksOdd = 0, StepsTurned = 0, DialsOdd = 0;
		if (bTable)
		{
			Fates::Director A(Table, 241u), B(Table, 241u);
			const char* const Weapons[] = { "torpedo", "bomb", "bomb_heavy", "shell_heavy", "shell_medium", "shell_light" };
			const char* const Results[] = { "worn", "worn", "out", "lost" };
			for (int K = 0; K < 240; ++K)
			{
				Fates::Blow Blow;
				Blow.Domain = "sea";
				Blow.Family = Families[K % 5];
				Blow.Weapon = Weapons[(K / 5) % 6];
				Blow.Result = Results[(K / 30) % 4];
				Blow.Hurt = 0.1 * (K % 10);
				Blow.Nerve = 0.65;
				Blow.Unit = 1000 + K % 17;
				Fates::Fate Kept = A.Choose(Blow);
				const Fates::Fate Plain = B.Choose(Blow);
				const double Side = K % 3 == 0 ? 0.0 : K % 3 == 1 ? 1.0 : -1.0;
				StepsTurned += ShipTrueSide::Apply(Kept, Side);
				++Picks;
				bool bAlike = Kept.Key == Plain.Key && Kept.Aspect == Plain.Aspect && Kept.Beats.size() == Plain.Beats.size();
				for (size_t J = 0; bAlike && J < Kept.Beats.size(); ++J)
				{
					const Fates::Beat &X = Kept.Beats[J], &Y = Plain.Beats[J];
					const bool bSided = X.Do == "list" || X.Do == "column";
					bAlike = X.T == Y.T && X.Do == Y.Do && X.At == Y.At && X.Kind == Y.Kind && X.A == Y.A && X.C == Y.C && X.N == Y.N &&
					         (bSided && Side != 0.0 ? X.B == Side : X.B == Y.B);
				}
				for (const auto& Dial : Plain.Dials)
				{
					const auto Mine = Kept.Dials.find(Dial.first);
					const bool bSideDial = Dial.first == "side" && Side != 0.0;
					if (Mine == Kept.Dials.end() || (bSideDial ? Mine->second != (Side < 0.0 ? "-1" : "1") : Mine->second != Dial.second)) ++DialsOdd;
				}
				PicksOdd += bAlike ? 0 : 1;
			}
		}
		Limits.push_back({ "the side turned after the draw: every pick the same", bTable && PicksOdd == 0 && DialsOdd == 0 && StepsTurned > 0,
		                   std::to_string(Picks - PicksOdd) + " of " + std::to_string(Picks) + " picks alike, " + std::to_string(StepsTurned) + " steps turned, " + std::to_string(DialsOdd) + " dials odd",
		                   "every pick alike" });
		// (the game's own lines the frame above is the game's by, read from its source: the scene's WorldVector and the stage's
		// yaw, its model turned by FRotator(trim, yaw, list), the stage laid at the world's origin unturned, the side worked out
		// from the stage's own yaw, and the look turned after the picker's draw in both the hit and the ship out of the fight;
		// the air battle's call with the side the bomb or torpedo came from, AIR-SCENE.md item 151's filmed fire)
		const char* SrcPath = std::getenv("SEA_SHOW_SRC");
		const std::string Src = SrcPath ? SrcPath : "";
		const std::string Scene = Src.empty() ? "" : ReadText(Src + "/Battle/SeaBattle.cpp"), StageCpp = Src.empty() ? "" : ReadText(Src + "/Battle/AirStage.cpp"),
		                  LooksCpp = Src.empty() ? "" : ReadText(Src + "/Battle/ShipLooks.cpp"), Air = Src.empty() ? "" : ReadText(Src + "/Battle/AirBattle.cpp");
		auto Has = [](const std::string& Text, const std::string& Bit) { return Text.find(Bit) != std::string::npos; };
		const std::string HitBody = BodyAt(LooksCpp, "void FShipLooks::Hit("), OutBody = BodyAt(LooksCpp, "void FShipLooks::Out(");
		// (the hit's look drawn from the hits' picker, the out look from its own: FShipLooks::Begin)
		auto TurnedAfterDraw = [&Has](const std::string& Body, const std::string& DrawLine)
		{
			const size_t Draw = Body.find(DrawLine), Turn = Body.find("ShipTrueSide::Apply(Look, Side);"), Take = Body.find("Hulls.FindOrAdd(Id).Take(Look, Now);");
			return Has(Body, "ShipTrueSide::Apply(Look, Side);") && Draw != std::string::npos && Turn > Draw && Take > Turn;
		};
		std::vector<std::string> Lacks;
		auto Need = [&Lacks, &Has](const std::string& Text, const std::string& Bit, const char* Where)
		{
			if (!Has(Text, Bit)) Lacks.push_back(Where);
		};
		Need(Scene, "return FVector(Y * UnitsPerMetre, X * UnitsPerMetre, Z * UnitsPerMetre);", "WorldVector");
		Need(Scene, "Stage = Here->SpawnActor<AAirStage>(FVector::ZeroVector, FRotator::ZeroRotator);", "the stage laid");
		Need(Scene, "return Stage->SideOf(E.Key, WorldVector(E.Normal.X, E.Normal.Y, 0.0));", "StruckSide");
		Need(Scene, "const double Face = FMath::DegreesToRadians(Ship.Heading);", "the heading steered");
		Need(BodyAt(StageCpp, "void AAirStage::Steer("), "Ship->Yaw = HeadingToYaw(Face) + 180.0;", "Steer");
		Need(BodyAt(StageCpp, "double AAirStage::HeadingToYaw("), "return FMath::RadiansToDegrees(BoardHeading);", "HeadingToYaw");
		// (and what a hit rocks her by on top of it, nothing with the row "searock" off: Tools/sea_fire/sea_rock_test.cpp holds its side)
		Need(BodyAt(StageCpp, "void AAirStage::MoveShip("), "FRotator(Trim + Ship.WayTrim + Struck.Trim, Ship.Yaw, List + Ship.WayList + Struck.List)", "MoveShip");
		Need(BodyAt(StageCpp, "void AAirStage::MoveShip("), "Struck = bRockUnderWay && Ship.bUnderWay ? Ship.Lay : ShipRock::Lean();", "MoveShip's rock");
		Need(BodyAt(StageCpp, "double AAirStage::SideOf("), "return ShipTrueSide::OfWay(Ship->Yaw, Local.X, Local.Y);", "SideOf");
		Need(BodyAt(StageCpp, "void AAirStage::Hit("), "Looks.Hit(Id, Ship->Given.Class, Strike, Ship->bHarbour, (Ship->Hits - 1) * 0.25, Now, Column, Side);", "the stage's Hit");
		Need(Air, "Stage->Hit(E.Key, Strike, Now, FString(), ShipStruckSide(E.Key, Strike));", "the air battle's call");
		if (!TurnedAfterDraw(HitBody, "Fates::Fate Look = Picker->Choose(Blow);")) Lacks.push_back("FShipLooks::Hit");
		if (!TurnedAfterDraw(OutBody, "Fates::Fate Look = OutPicker->Choose(Blow);")) Lacks.push_back("FShipLooks::Out");
		std::string Lacking;
		for (const std::string& M : Lacks) Lacking += (Lacking.empty() ? "" : ", ") + M;
		Limits.push_back({ "the side's frame the game's own (its source read)", !Src.empty() && Lacks.empty(),
		                   Src.empty() ? std::string("SEA_SHOW_SRC not given") : Lacks.empty() ? std::string("WorldVector, the stage laid, Steer, MoveShip, SideOf, Hit and Out, the air battle's call") : "not found: " + Lacking,
		                   "all found" });
		// (the dramatic moments' item 10, part 7, -TheaterSeaLimpLooks=1: the table's looks for a ship out of the fight
		// (fates.json's ship.limp_burning, limp_bow and limp_steam, on "out"), which FShipLooks::Out draws as the scene's
		// LeaveLine comes. No hit's blow ("worn") nor her end's ("lost") ever draws one, which is why they never played: worked
		// through the game's own picker and table for every family the scene's ships take (a merchant's the transports'), every
		// strike she can have taken last and her hurt; and in the game's source, the out blow, the scene's one call behind its
		// switch, and none from the air battle)
		int OutBlows = 0, OutLimp = 0, WornLimp = 0, LostLimp = 0;
		std::map<std::string, int> OutKeys;
		if (bTable)
		{
			Fates::Director OutPicker(Table, 4127u), Other(Table, 4127u);
			const char* const LastBlows[] = { "torpedo", "shell_heavy", "shell_medium", "shell_light", "bomb", "bomb_heavy" };
			for (int K = 0; K < 5 * 6 * 4; ++K)
			{
				Fates::Blow Blow;
				Blow.Domain = "sea";
				Blow.Family = Families[K % 5];
				Blow.Weapon = LastBlows[(K / 5) % 6];
				Blow.Hurt = 0.25 * ((K / 30) % 4);
				Blow.Nerve = 0.65;
				Blow.Unit = 2000 + K;
				Blow.Result = "out";
				const Fates::Fate Limp = OutPicker.Choose(Blow);
				++OutBlows;
				if (Limp.Key.rfind("ship.limp_", 0) == 0)
				{
					++OutLimp;
					++OutKeys[Limp.Key];
				}
				Blow.Result = "worn";
				WornLimp += Other.Choose(Blow).Key.rfind("ship.limp_", 0) == 0 ? 1 : 0;
				Blow.Result = "lost";
				LostLimp += Other.Choose(Blow).Key.rfind("ship.limp_", 0) == 0 ? 1 : 0;
			}
		}
		size_t SceneOuts = 0;
		for (size_t At = Scene.find("Stage->Out("); At != std::string::npos; At = Scene.find("Stage->Out(", At + 1)) ++SceneOuts;
		const bool bOutSource = Has(OutBody, "Blow.Result = \"out\";") && SceneOuts == 1 &&
		                        Has(Scene, "if (bLimpLooks)\n\t\t\t{\n\t\t\t\tconst FString* Last = LastStrike.Find(E.Key);\n\t\t\t\tStage->Out(E.Key, Last ? *Last : FString(), Now);") &&
		                        Has(BodyAt(StageCpp, "void AAirStage::Out("), "Looks.Out(") && !Has(Air, "->Out(") && !Has(Air, "Looks.Out(");
		std::string LimpKeys;
		for (const auto& Pair : OutKeys) LimpKeys += (LimpKeys.empty() ? "" : ", ") + std::to_string(Pair.second) + " " + Pair.first.substr(5);
		Limits.push_back({ "a ship out of the fight: the table's limp looks on her leaving the line, never from a hit or her end", bTable && OutBlows > 0 && OutLimp == OutBlows && OutKeys.size() == 3 && WornLimp == 0 && LostLimp == 0 && bOutSource,
		                   !bTable ? std::string("the looks table not read")
		                           : std::to_string(OutLimp) + " of " + std::to_string(OutBlows) + " out blows a limp look (" + (LimpKeys.empty() ? std::string("none") : LimpKeys) + "), " + std::to_string(WornLimp) +
		                                 " from a hit, " + std::to_string(LostLimp) + " from her end; " +
		                                 (bOutSource ? std::string("the out blow, the scene's one call under -TheaterSeaLimpLooks=1, none from the air battle") : std::string("the source not as built (") + std::to_string(SceneOuts) + " scene calls)"),
		                   "every out blow, all three looks; none otherwise" });
		// (-TheaterSeaLimpLooks=1 alone changes the look of the ship leaving the line and nothing else: its out look is drawn from
		// a picker of its own (FShipLooks::Begin, OutPicker), because each draw moves a picker's count, which seeds every later
		// blow's dice (Fates' Director::DiceFor), and its memories on. This recording's every hit, ship leaving the line and end,
		// in turn, played through the scene's looks as the game plays them (SceneLooks), with the switch and without, with
		// -TheaterSeaTrueSide=1 and without: every hit's and end's look the same, on every ship. Against it, the out look drawn
		// from the hits' picker, as before the mend, for what that changed. The game's lines this rests on read from its source.)
		int OutLooks = 0, LooksCompared = 0, LooksOdd = 0, SharedOdd = 0;
		if (bTable)
		{
			const uint64_t SceneSeed = Rec.Seed ? Rec.Seed : 239;
			for (const bool bTrue : { false, true })
			{
				SceneLooks Off(Table, SceneSeed), On(Table, SceneSeed), Shared(Table, SceneSeed);
				Off.bTrueSide = On.bTrueSide = Shared.bTrueSide = bTrue;
				On.bLimpLooks = Shared.bLimpLooks = true;
				Shared.bShared = true;
				for (const LookEv& E : P.LookEvs)
				{
					Off.Play(E);
					On.Play(E);
					Shared.Play(E);
				}
				OutLooks += bTrue ? 0 : On.Outs;
				LooksCompared += static_cast<int>(Off.Prints.size());
				LooksOdd += Off.Prints.size() == On.Prints.size() ? 0 : 1;
				for (size_t K = 0; K < Off.Prints.size() && K < On.Prints.size(); ++K) LooksOdd += Off.Prints[K] == On.Prints[K] ? 0 : 1;
				for (size_t K = 0; K < Off.Prints.size() && K < Shared.Prints.size(); ++K) SharedOdd += Off.Prints[K] == Shared.Prints[K] ? 0 : 1;
			}
		}
		const std::string BeginBody = BodyAt(LooksCpp, "bool FShipLooks::Begin("), EndBody = BodyAt(LooksCpp, "void FShipLooks::End("),
		                  SinkBody = BodyAt(LooksCpp, "const Fates::Fate* FShipLooks::Sink(");
		// (every picker FShipLooks::Out names is its own)
		size_t OutPickers = 0, OutOwnPickers = 0;
		for (size_t At = OutBody.find("Picker"); At != std::string::npos; At = OutBody.find("Picker", At + 1)) ++OutPickers;
		for (size_t At = OutBody.find("OutPicker"); At != std::string::npos; At = OutBody.find("OutPicker", At + 1)) ++OutOwnPickers;
		const bool bOwnPicker = Has(BeginBody, "Picker = MakeUnique<Fates::Director>(*Table, Seed);") && Has(BeginBody, "OutPicker = MakeUnique<Fates::Director>(*Table, Seed ^ 0x6A09E667F3BCC909ull);") &&
		                        Has(EndBody, "OutPicker.Reset();") && Has(OutBody, "Fates::Fate Look = OutPicker->Choose(Blow);") && OutPickers == OutOwnPickers &&
		                        Has(HitBody, "Fates::Fate Look = Picker->Choose(Blow);") && Has(SinkBody, "const Fates::Fate Look = Picker->Choose(Blow);") && !Has(HitBody, "OutPicker") && !Has(SinkBody, "OutPicker") &&
		                        Has(StageCpp, "Looks.Begin(Seed ^ 0x5EAu);") &&
		                        Has(BodyAt(StageCpp, "void AAirStage::Out("), "Looks.Out(Id, Ship->Given.Class, Strike, Ship->bHarbour, Ship->Hits * 0.25, Now, Looks.SideOf(Id));");
		Limits.push_back({ "a ship out of the fight changes no other look: every hit's and end's look the same with her out look drawn", bTable && LooksOdd == 0 && bOwnPicker,
		                   !bTable ? std::string("the looks table not read")
		                           : std::to_string(LooksCompared - LooksOdd) + " of " + std::to_string(LooksCompared) + " hit and end looks alike with -TheaterSeaLimpLooks=1 and without (" +
		                                 std::to_string(OutLooks) + " out looks drawn; with -TheaterSeaTrueSide=1 and without); from the hits' picker, as before, " + std::to_string(SharedOdd) +
		                                 " would differ; " + (bOwnPicker ? std::string("the out look's own picker in the game's source") : std::string("the source not as built")),
		                   "every one alike" });
		// (-TheaterSeaTrueSide=1: her end rolls to the side she was last struck on (AAirStage::Sink takes FShipLooks::SideOf, the
		// side her looks keep). A hit struck on a known side keeps that side as hers, whether its look names a side (turned to
		// it) or names none (splinters, a turret hit, a fire fought, her bow stove in), so a ship whose looks named none rolls
		// to the side she was struck on, not the side her end's own look draws. Played through the scene's looks with the
		// switch on: every end of a ship struck on a known side, on the side she was last struck on, leaving out only a ship
		// whose look for a later hit of no known side (a bomb on her deck) named one; and against it, her side kept from a side
		// dial only, as before the mend. The game's lines read from its source.)
		int EndsKnown = 0, EndsOnStruck = 0, EndsNoneNamed = 0, EndsNoneNamedOnStruck = 0, EndsRolledLeft = 0, DialOnlyAway = 0;
		if (bTable)
		{
			const uint64_t SceneSeed = Rec.Seed ? Rec.Seed : 239;
			SceneLooks TrueRun(Table, SceneSeed), DialOnly(Table, SceneSeed);
			TrueRun.bTrueSide = DialOnly.bTrueSide = true;
			DialOnly.bDialSides = true;
			for (const LookEv& E : P.LookEvs)
			{
				TrueRun.Play(E);
				DialOnly.Play(E);
			}
			for (size_t K = 0; K < TrueRun.EndSides.size(); ++K)
			{
				const SceneLooks::EndSide& End = TrueRun.EndSides[K];
				const auto Struck = TrueRun.LastStruck.find(End.Key);
				if (Struck == TrueRun.LastStruck.end()) continue;
				if (TrueRun.RolledSide[End.Key])
				{
					++EndsRolledLeft;
					continue;
				}
				++EndsKnown;
				const bool bOn = Struck->second == End.Side;
				EndsOnStruck += bOn ? 1 : 0;
				if (!TrueRun.NamedSide[End.Key])
				{
					++EndsNoneNamed;
					EndsNoneNamedOnStruck += bOn ? 1 : 0;
				}
				if (K < DialOnly.EndSides.size() && DialOnly.EndSides[K].Key == End.Key && DialOnly.EndSides[K].Side != Struck->second) ++DialOnlyAway;
			}
		}
		const bool bEndSource = Has(HitBody, "\tif (Side != 0.0)\n\t{\n") && Has(HitBody, "\t\tSides.Add(Id, Side < 0.0 ? -1.0 : 1.0);\n\t}\n\telse if (Look.Dials.count(\"side\"))\n\t{\n\t\tSides.Add(Id, Look.Dial(\"side\", 1.0) < 0.0 ? -1.0 : 1.0);\n\t}\n\tQueue(Id, Look, Now, false, Blow.Weapon);") &&
		                        Has(BodyAt(StageCpp, "void AAirStage::Sink("), "Ship->Side = Looks.SideOf(Id) != 0.0 ? Looks.SideOf(Id) : (Look->Dial(\"side\", 1.0) < 0.0 ? -1.0 : 1.0);");
		Limits.push_back({ "her end rolls to the side she was last struck on, as the stage draws her", bTable && EndsOnStruck == EndsKnown && EndsNoneNamedOnStruck == EndsNoneNamed && bEndSource,
		                   !bTable ? std::string("the looks table not read")
		                           : std::to_string(EndsOnStruck) + " of " + std::to_string(EndsKnown) + " ends of ships struck on a known side (" + std::to_string(EndsNoneNamedOnStruck) + " of " +
		                                 std::to_string(EndsNoneNamed) + " whose looks named no side), " + std::to_string(EndsRolledLeft) + " left out (a look for a later bomb on her deck named a side); " +
		                                 "her side from a side dial only, as before, " + std::to_string(DialOnlyAway) + " away; " +
		                                 (bEndSource ? std::string("the side kept in the game's source") : std::string("the source not as built")),
		                   "every one" });
	}
	// (the slowest frame in a thousand, as the machine's own hiccups make the very worst one meaningless; and the least of
	// three plays' such frames and means, as one busy stretch of a shared machine is not the show's: the air test's clock
	// lines do the same, and Samar's sat on this line, 0.59 to 1.18 ms over twelve runs of one SeaShow.cpp, the pre-check,
	// 22 November 11:31Z)
	const Played Third = Play(Rec, Fps, nullptr, Player);
	double Slow = 1e18, Mean = 1e18;
	for (const Played* Q : { &P, &Again, &Third })
	{
		std::vector<double> Times = Q->FrameMs;
		std::sort(Times.begin(), Times.end());
		Slow = std::min(Slow, Times.empty() ? 0.0 : Times[std::min(Times.size() - 1, static_cast<size_t>(Times.size() * 0.999))]);
		Mean = std::min(Mean, Q->TotalMs / std::max(1L, Q->Frames));
	}
	Limits.push_back({ "a frame within budget", Slow < 1.0 && Mean < 0.25,
	                   Num(Slow, 3) + " ms (one in a thousand), " + Num(Mean, 3) + " ms mean, " + Num(P.WorstFrameMs, 2) + " worst",
	                   "under 1 ms one in a thousand, 0.25 mean (the least of three plays)" });

	// The real nights' known failures (the review of 24 November, the second): the naval rules' side of a real night's
	// failure, until its fix lands, read from the list run.sh names (SEA_SHOW_KNOWN: Tools/sea_show/known_failures.txt; a
	// line each, tab apart: the recording's name without .json, the check's name as printed here, and the most it may read,
	// its Measure). Within that it prints KNOWN and fails nothing; past it, or any check not listed, fails as ever; one
	// listed that passes is told, to be taken off the list.
	std::map<std::string, double> Known;
	if (const char* KnownPath = std::getenv("SEA_SHOW_KNOWN"))
	{
		std::ifstream KnownIn(KnownPath);
		std::string Row;
		while (std::getline(KnownIn, Row))
		{
			if (Row.empty() || Row[0] == '#') continue;
			const size_t Tab1 = Row.find('\t'), Tab2 = Tab1 == std::string::npos ? std::string::npos : Row.find('\t', Tab1 + 1);
			if (Tab2 == std::string::npos || Row.compare(0, Tab1, Night) != 0) continue;
			Known[Row.substr(Tab1 + 1, Tab2 - Tab1 - 1)] = std::atof(Row.c_str() + Tab2 + 1);
		}
	}
	int Failed = 0, KnownFailed = 0;
	for (const Limit& L : Limits)
	{
		const auto Listed = Known.find(L.Name);
		if (!L.bOk && Listed != Known.end() && L.Measure >= 0.0 && L.Measure <= Listed->second + 1e-9)
		{
			std::printf("  KNOWN %-57s %s (%s; known on this night, the rules' side: up to %s)\n", L.Name, L.Got.c_str(), L.Want, Num(Listed->second, 1).c_str());
			++KnownFailed;
			continue;
		}
		std::printf("  %s %-58s %s (%s)%s\n", L.bOk ? "ok  " : "FAIL", L.Name, L.Got.c_str(), L.Want,
		            Listed == Known.end() ? "" : L.bOk ? " (listed as known: take it off the list)" : (" (past its known bound, " + Num(Listed->second, 1) + ")").c_str());
		if (!L.bOk) ++Failed;
	}
	if (Failed) std::printf("SOME CHECKS FAILED\n");
	else if (KnownFailed) std::printf("ALL CHECKS PASSED (%d known failures, each within its bound)\n", KnownFailed);
	else std::printf("ALL CHECKS PASSED\n");
	return Failed ? 1 : 0;
}
