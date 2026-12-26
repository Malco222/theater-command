// A plane going down that hits another, and the others that get out of its way (Show::SetCrashes, the Battle rules card's
// row "flyCrashes"; Brian, 25 December 2026: "if a plane is spiring out of of formation and going down it can hit and take
// down another plane", "have the other planes aware and try to avoid if possible", "but have the physics be real that they
// can hit each other", "enemy planes going down can take out bombers to if they cant control it"). Plays recorded air
// battles whose rules had the switch 'crash' on (src/battle/air/crash.ts) through the game's own flight core, every row as
// the game ships it, and looks at each frame.
//
// Usage: air_collide_test <recording.json> ... ; AIR_COLLIDE_TELL=1 prints each blow and each bomber that broke away;
// AIR_COLLIDE_SEED=<n> and AIR_COLLIDE_FPS=<n> the show's dice and its pictures an air second (30); AIR_COLLIDE_ONLY=1 leaves out
// the runs with the row off; AIR_COLLIDE_ANY=1 leaves out what one battle by itself need not have (a bomber struck; more who
// got away than were struck). Or: air_collide_test --source <Source/TheaterCommand>, the scene's side.
//
// The gate (exit 1 when broken), over all the recordings given:
//  - every bomber the battle says was struck is seen to be: the two airframes touch as she is lost;
//  - what she loses is what was struck (Brian, the same day, of the first film of it: "when the bomber hits the other bomber
//    it should have ripped off the wing not the tail", "use the physics to make it realistic", "that german fighter should
//    have ripped through the middle of the bomber in half"): out on a wing, that wing goes, and on that side; a fighter into
//    her fuselage ahead of her tail cuts her in two; and two bombers do not go down inside one another, nor side by side
//    as one: they are thrown well clear of each other;
//  - and where two bombers tear at one another it is told, some times a second for as long as they do, there where they
//    touch (FxKind::Tear, the scene's torn metal, dust and petrol), and never else;
//  - no way down is bent harder than an aircraft out of control may slew: MeetPullMost for a bomber, MeetPullFtr for a
//    fighter, 1.6 times that at the very worst;
//  - a bomber getting out of the way flies as a heavy bomber can: she never rolls faster than RollMost, never banks past
//    BankMost, never jumps; and she comes back to her place;
//  - nobody is seen to jump as his aircraft strikes another or is struck, nor out of the fire of it: the crew of either are out
//    before, or stay till she has fallen clear;
//  - with the row off nobody is struck in the picture and nobody dodges.
// How close the others come to one another and to what is falling is air_box_apart_test's to say (AIR_APART_CRASH=1).

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double RollMost = 60.0; // degrees a second, a bomber in her box
	constexpr double BankMost = 60.0; // degrees
	constexpr double ClearIn = 2.0;   // air seconds after a blow, by when two bombers are out of one another
	constexpr double ClearBy = 28.0;  // metres, middle to middle (before 26 December, 25 to 45 over sixteen runs of one raid; since, 32 to 52)
	constexpr double TearNear = 24.0; // metres off her middle: her wing's tip and a little
	constexpr double OutOnWing = 5.0; // metres off her middle: well out of a bomber's fuselage
	constexpr double LeapLeast = 0.8, StayLeast = 1.3; // air seconds before a blow and after it that nobody jumps in
	constexpr double InHerBody = 1.6; // metres off her middle: in it

	int Failed = 0;
	void Judge(bool bOk, const std::string& What)
	{
		std::printf("%s: %s\n", bOk ? "pass" : "FAIL", What.c_str());
		if (!bOk) ++Failed;
	}
	std::string Say(const char* Form, double A, double B = 0.0, double C = 0.0)
	{
		char Line[400];
		std::snprintf(Line, sizeof Line, Form, A, B, C);
		return Line;
	}

	struct Told
	{
		int Struck = 0, Foe = 0, Met = 0, ByFighters = 0, Unmet = 0, Laid = 0, Dodges = 0, Late = 0, Off = 0;
		double Apart = 0.0, Pull = 0.0, Waited = 0.0, Most = 0.0, Bank = 0.0, Roll = 0.0, Jump = 0.0, Out = 0.0;
		int OnWing = 0, WingOff = 0, IntoBody = 0, CutUp = 0;
		int Men = 0, Hurried = 0; // (of the two that met: seen to jump; and too near the blow)
		double Soonest = 1e9;
		double Inside = 1e9; // two bombers' middles, the nearest from ClearIn after the blow on
		int Tears = 0, Silent = 0; // (their tearing, told; and two bombers' meetings of which nothing was)
		double TearOff = 0.0;      // (the farthest of it off the middle of the one it is torn from)
	};

	bool Fly(const std::string& Path, bool bOn, bool bTell, Told& All)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Text;
		Text << In.rdbuf();
		AirFeed::Recording Rec;
		std::string Error;
		if (!In || !AirFeed::ReadRecording(Text.str(), Rec, Error)) { std::fprintf(stderr, "%s: %s\n", Path.c_str(), Error.c_str()); return false; }
		AirShow::SetFineB17(true);
		AirShow::Show Show(std::getenv("AIR_COLLIDE_SEED") ? std::strtoull(std::getenv("AIR_COLLIDE_SEED"), nullptr, 10) : Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBoxKeep(true);
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetStragFall(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		Show.SetHitRun(true);
		Show.SetGoHome(true);
		Show.SetFallLooks(true);
		Show.SetFlakHits(true);
		Show.SetNoStall(true);
		Show.SetBoxApart(true);
		Show.SetBail(true);
		Show.SetCrashes(bOn);
		if (const char* E = std::getenv("AIR_COLLIDE_PULL")) Show.MeetPullMost = std::atof(E);
		const std::shared_ptr<const AirGround::BoardLand> Land = Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		Show.Eye = Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		for (const AirFeed::Frame& V : Rec.Views) for (const AirShow::Event& E : V.Events)
			if (E.What == "air:lost" && E.How == "struck" && E.With >= 0 && E.Models > 0) { ++All.Struck; All.Foe += E.bFoe ? 1 : 0; }
		size_t Fed = 0;
		const double Scale = std::max(0.1, Rec.Board.Scale), Frame = 1.0 / (std::getenv("AIR_COLLIDE_FPS") ? std::max(5.0, std::atof(std::getenv("AIR_COLLIDE_FPS"))) : 30.0); // (air seconds a frame)
		std::map<int, AirShow::PlaneOut> Was;
		size_t MetWas = 0;
		std::vector<std::pair<size_t, double>> Fresh; // bombers' blows, and the air seconds since
		int DodgesWas = 0;
		std::map<std::pair<int, int>, double> Out; // (each man, by his aircraft and which of them he is: when he left her)
		std::vector<double> MetAt;
		std::map<int, int> TornOf; // (how often each one's tearing was told)
		const double End = Rec.Views.back().Head.T;
		for (double T = Rec.Views.front().Head.T; T < End; T += Frame / Scale)
		{
			for (; Fed < Rec.Views.size() && Rec.Views[Fed].Head.T <= T + 1.0 + 1e-9; ++Fed)
			{
				const AirFeed::Frame& F = Rec.Views[Fed];
				Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			}
			Show.Effects.clear();
			Show.Advance(T);
			std::map<int, AirShow::PlaneOut> Now;
			for (const AirShow::PlaneOut& P : Show.Planes()) Now[P.Key] = P;
			for (const AirShow::Fx& E : Show.Effects) if (E.Kind == AirShow::FxKind::Tear)
			{
				++All.Tears;
				++TornOf[E.Key];
				const auto Her = Now.find(E.Key);
				if (Her == Now.end()) continue; // (gone to pieces of it)
				const Vec D = E.At - Her->second.At;
				All.TearOff = std::max(All.TearOff, std::sqrt(D.Dot(D)));
			}
			for (const auto& Pair : Now)
			{
				const AirShow::PlaneOut& P = Pair.second;
				const auto Before = Was.find(Pair.first);
				if (P.bFighter || P.bFalling || P.bOnGround || Before == Was.end()) continue;
				const Vec D = P.At - Before->second.At;
				double Rolled = std::fabs(P.Bank - Before->second.Bank);
				Rolled = std::min(Rolled, 360.0 - Rolled) / Frame;
				All.Roll = std::max(All.Roll, Rolled);
				All.Bank = std::max(All.Bank, std::fabs(P.Bank));
				All.Jump = std::max(All.Jump, std::sqrt(D.Dot(D)) / Frame - P.Speed);
			}
			const auto& K = Show.Checked();
			if (bTell && K.MetBy.size() > MetWas)
			{
				for (size_t M = MetWas; M < K.Blows.size(); ++M)
				{
					const auto& B = K.Blows[M];
					const auto F = Now.find(B.By);
					std::printf("  %.1f: %s %d (%s)%s strikes %d %.0f ahead, %.0f right of her middle at %.0f m/s, %.1f MJ; torn %.2f %.2f %.2f %.2f %.2f; after %.2f s she loses %s\n", T, B.bFighter ? "fighter" : "bomber", B.By,
					            F != Now.end() ? F->second.Model.c_str() : "gone", B.bPiece ? ", a piece of it," : "", B.Her, B.X, B.Y, B.Speed, B.Has, B.Torn[0], B.Torn[1], B.Torn[2], B.Torn[3], B.Torn[4], B.After,
					            B.Lost == "cut" ? "everything: cut in two" : B.Lost == "wing" ? (B.Side > 0.0 ? "her starboard wing" : "her port wing") : B.Lost == "tail" ? "her tail" : "nothing, and burns");
				}
			}
			for (const AirShow::Thing& S : Show.Things()) if (S.Kind == AirShow::ThingKind::Chute && S.Man.bOn && !S.Man.bHeld) Out.emplace(std::make_pair(S.Man.From, S.Man.Nth), Show.AirNow() - S.Age + S.Man.Left);
			MetAt.resize(K.Blows.size(), Show.AirNow());
			for (size_t M = MetWas; M < K.Blows.size(); ++M)
			{
				const auto& B = K.Blows[M];
				if (B.bPiece) continue;
				if (std::fabs(B.Y) > OutOnWing) { ++All.OnWing; All.WingOff += B.Lost == "wing" && B.Side * B.Y > 0.0 ? 1 : 0; }
				else if (B.bFighter && std::fabs(B.Y) < InHerBody && B.X > -5.0) { ++All.IntoBody; All.CutUp += B.Lost == "cut" ? 1 : 0; }
				if (!B.bFighter) Fresh.emplace_back(M, 0.0);
			}
			for (auto& Each : Fresh)
			{
				Each.second += Frame;
				const auto A = Now.find(K.Blows[Each.first].By), B = Now.find(K.Blows[Each.first].Her);
				if (Each.second < ClearIn || Each.second > ClearIn + 3.0 || A == Now.end() || B == Now.end() || !A->second.bShown || !B->second.bShown) continue;
				const Vec D = A->second.At - B->second.At;
				All.Inside = std::min(All.Inside, std::sqrt(D.Dot(D)));
			}
			if (bTell && K.Dodges > DodgesWas) std::printf("  %.1f: %d break away\n", T, K.Dodges - DodgesWas);
			MetWas = K.MetBy.size();
			DodgesWas = K.Dodges;
			Was = Now;
		}
		const auto& K = Show.Checked();
		for (const auto& Man : Out) for (size_t M = 0; M < K.Blows.size(); ++M)
		{
			const auto& B = K.Blows[M];
			if (B.bPiece || (Man.first.first != B.By && Man.first.first != B.Her)) continue;
			const double After = Man.second - MetAt[M];
			++All.Men;
			All.Hurried += After > -LeapLeast && After < StayLeast ? 1 : 0;
			if (After >= 0.0) All.Soonest = std::min(All.Soonest, After);
			if (bTell) std::printf("  man %d of %d (%s) leaves %.2f s after the blow\n", Man.first.second, Man.first.first, Man.first.first == B.By ? (B.bFighter ? "a fighter, strikes" : "a bomber, strikes") : B.Lost == "cut" ? "cut in two" : "struck", After);
		}
		for (const auto& B : K.Blows) if (!B.bPiece && !B.bFighter && TornOf[B.Her] < 3) ++All.Silent;
		All.Met += K.MeetingsMet;
		All.ByFighters += K.MeetingsByFighters;
		All.Unmet += K.StruckUnmet;
		All.Laid += K.Meetings;
		All.Dodges += K.Dodges;
		All.Late += K.DodgesLate;
		All.Apart = std::max(All.Apart, K.MeetApart);
		All.Pull = std::max(All.Pull, K.MeetPull);
		All.Waited = std::max(All.Waited, K.MeetLate);
		All.Most = std::max(All.Most, K.DodgeMost);
		All.Out = std::max(All.Out, K.DodgeBank);
		std::printf("%s, the row %s: %d ways down laid, %d met (%d by fighters), %d unmet; bent %.1f m/s2 at the most, the longest wait %.1f s; %d broke away (%d struck all the same), %.1f m at the most, banked %.0f\n",
		            Path.substr(Path.rfind('/') + 1).c_str(), bOn ? "on" : "off", K.Meetings, K.MeetingsMet, K.MeetingsByFighters, K.StruckUnmet, K.MeetPull, K.MeetLate, K.Dodges, K.DodgesLate, K.DodgeMost, K.DodgeBank);
		return true;
	}
}

// The scene's side, read from its source: the row on the Battle rules card, off there; in the ship list; told to the rules as a
// battle opens, and read into the show both ways a battle opens, once the board is in it.
static int Source(const std::string& Root)
{
	const auto Read = [&Root](const char* File)
	{
		std::ifstream In(Root + "/" + File, std::ios::binary);
		std::stringstream Text;
		Text << In.rdbuf();
		return Text.str();
	};
	const auto Count = [](const std::string& In, const std::string& What)
	{
		int N = 0;
		for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + 1)) ++N;
		return N;
	};
	const std::string Air = Read("Battle/AirBattle.cpp"), Rules = Read("Battle/LandLive.cpp"), Ship = Read("Release2Ship.cpp"), Fx = Read("Effects/TheaterFxCore.cpp");
	Judge(Count(Rules, "{ TEXT(\"flyCrashes\"), TEXT(\"Falling planes can hit others\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoCrashes\"), false, TEXT(\"TheaterAirCrashes\") }") == 1
	      && Count(Ship, "{ TEXT(\"flyCrashes\"), EKind::LandRule") == 1, "its row stands on the Battle rules card, off there, and in the ship list");
	Judge(Count(Air, "\\\"crash\\\":%s}]") == 1 && Count(Air, "CrashesOn() ? TEXT(\"true\")") == 1, "the rules are told of it before a battle opens");
	const size_t First = Air.find("AirFeed::Apply(S.Board, S.Show);"), Second = Air.find("AirFeed::Apply(S.Board, S.Show);", First + 1);
	const size_t One = Air.find("CrashesRead(S.Show);"), Two = Air.find("CrashesRead(S.Show);", One + 1);
	Judge(Count(Air, "CrashesRead(S.Show);") == 2 && First < One && One < Second && Second < Two && Two != std::string::npos, "and the show reads it both ways a battle opens, with the board in it");
	const size_t Row = Air.find("if (S.Show.Crashes())"), Laid = Air.find("Kit.LayOver(TEXT(\"battle-fx-air-tear.json\"));"), Played = Air.find("case AirShow::FxKind::Tear:");
	Judge(Row != std::string::npos && Laid != std::string::npos && Row < Laid && Laid - Row < 80 && Played != std::string::npos && Air.find("TEXT(\"tear\")", Played) < Air.find("break;", Played),
	      "what they tear out of one another has its recipe, laid with the row alone, and is played");
	Judge(Count(Fx, "std::strcmp(Kind, \"tear\") == 0") == 1 && Read("../../Content/Effects/battle-fx-air-tear.json").find("\"tear\"") != std::string::npos, "and the effects know it by that name");
	return Failed ? 1 : 0;
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source") return Source(Argv[2]);
	if (Argc < 2) { std::fprintf(stderr, "usage: air_collide_test <recording.json> ...\n"); return 2; }
	const bool bTell = std::getenv("AIR_COLLIDE_TELL") != nullptr;
	Told On, Off;
	for (int K = 1; K < Argc; ++K) if (!Fly(Argv[K], true, bTell, On)) return 2;
	const bool bOnly = std::getenv("AIR_COLLIDE_ONLY") && std::string(std::getenv("AIR_COLLIDE_ONLY")) == "1";
	for (int K = 1; K < (bOnly ? 0 : std::min(Argc, 3)); ++K) if (!Fly(Argv[K], false, false, Off)) return 2;
	const bool bAll = !(std::getenv("AIR_COLLIDE_ANY") && std::string(std::getenv("AIR_COLLIDE_ANY")) == "1");
	if (bAll) Judge(On.Struck > 0, Say("the battles have bombers struck by one going down: %.0f, %.0f of them by a fighter", On.Struck, On.Foe));
	// (an enemy fighter's may be left out once a battle: where not one of his group comes anywhere near the box in a minute,
	// both are shown as ordinary losses)
	Judge(On.Unmet <= (On.Foe > 0 ? 1 : 0) && On.Met + On.Unmet == On.Struck, Say("each is seen to be struck: %.0f of %.0f, %.0f with nothing to be seen", On.Met, On.Struck, On.Unmet));
	Judge(On.Apart <= 1.0, Say("the two touch as she is lost (%.2f m apart at the most)", On.Apart));
	if (On.OnWing) Judge(On.WingOff == On.OnWing, Say("one that comes down on her wing takes that wing off: %.0f of %.0f", On.WingOff, On.OnWing));
	if (On.IntoBody) Judge(On.CutUp == On.IntoBody, Say("a fighter into the middle of her cuts her in two: %.0f of %.0f", On.CutUp, On.IntoBody));
	if (On.Inside < 1e8) Judge(On.Inside >= ClearBy, Say("and two bombers come clear of one another: their middles %.1f m apart at the least, %.1f s on", On.Inside, ClearIn));
	Judge(On.Silent == 0 && On.TearOff <= TearNear && (On.Tears > 0 || On.Met == 0), Say("and where they tear at one another it is told: %.0f times, %.1f m off her middle at the most, %.0f of two bombers' meetings without", On.Tears, On.TearOff, On.Silent));
	if (On.Men) Judge(On.Hurried == 0, Say("nobody jumps into it, nor out of its fire: %.0f men, %.0f too near the blow", On.Men, On.Hurried));
	Judge(On.Pull <= 1.6 * 30.0, Say("no way down is bent harder than %.1f m/s2", On.Pull));
	if (bAll) Judge(On.Dodges > 2 * On.Met, Say("the others get out of the way: %.0f broke away, %.0f of them too late", On.Dodges, On.Late));
	Judge(On.Roll <= RollMost && On.Bank <= BankMost, Say("as heavy bombers fly: never rolling faster than %.0f degrees a second, never banked past %.0f", On.Roll, On.Bank));
	Judge(On.Jump <= 25.0, Say("and never jumping: %.1f m/s over their own speed at the most", On.Jump));
	if (!bOnly) Judge(Off.Met + Off.Dodges + Off.Laid + Off.Unmet + Off.Tears == 0, "with the row off nobody meets, nobody dodges and nothing is torn");
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
