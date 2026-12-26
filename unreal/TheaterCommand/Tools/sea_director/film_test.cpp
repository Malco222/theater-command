// The film camera's cloud test (Tools/sea_director/run.sh): Battle/SeaDirector films whole live battles, fought by the game's
// own rules, from the first minute to the last.
//
//   film_test <serve.mjs> <rules.js> <place> <size> <att|def> <seed> <his> <theirs> <pace 1|2|4|0 as the battle has it> [frames.txt] [grand [skip|crew|guns|epic|all]]
//       grand: with the grand shots (Director::bGrand, the row "seagrand") and a low sun
//       skip: N is pressed in the filmed quiet; crew: with the shots among her men (Director::Men, the row "seaaboard")
//       epic: with a ship's last moments, the long glasses and the opening sweep (Director::bEpic, the row "seaepic")
//       all: with her men and her end both
//       guns: and with her light guns that turn after the planes (the row "seagunsturn", Battle/ShipGunMounts)
//       frames.txt: the shots written out, a line each, and what the drawing program needs of the middle of each

#include "../sea_aboard/ships.h"
#include "../sea_live/stage.h"
#include "doom.h"

#include "Battle/SeaDirector.h"
#include "Battle/SeaGrand.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <set>

using FreeEye::Vec;
using SeaShow::FxKind;

namespace
{
	int Checks = 0, Failed = 0;

	void Is(bool bOk, const std::string& What)
	{
		++Checks;
		if (bOk) return;
		++Failed;
		std::printf("  FAILED %s\n", What.c_str());
	}

	std::string Said(const char* Form, double A, double B = 0.0, double C = 0.0)
	{
		char S[240];
		std::snprintf(S, sizeof(S), Form, A, B, C);
		return S;
	}

	struct Taken
	{
		SeaDirector::Kind What;
		int On = -1, With = -1;
		std::string Whom;
		double At = 0.0, For = 0.0, Lost = 0.0, Kick = 0.0, Share = 0.0, Shake = 0.0;
		int Frames = 0, Fired = 0, Splashes = 0, Hits = 0;
		double Turned = 0.0, Clear = 180.0, Manned = 0.0, Muzzle = 0.0; // (at a gun: how far round it is when the picture opens; the least its barrel points past the camera, degrees; seconds its men, and its muzzle, are in the picture)
		double Took = 0.0, Rose = 0.0, Lay = 0.0, Sank = 0.0; // (a ship's last: her end's own seconds as the picture opens and as it closes; the most she stands up or lies over in it, degrees; how deep she is at its end, metres)
		std::string How;
		double Rounds = 0.0, Heads = 0.0, High = 0.0; // (among her men: seconds the gun beside it fires; men on their way over her side near the camera, for each frame; the least over the sea)
	};

	bool OnDeck(SeaDirector::Kind What) { return What == SeaDirector::Kind::GunCrew || What == SeaDirector::Kind::OverSide; }

}

int main(int Argc, char** Argv)
{
	if (Argc < 10) return 2;
	LiveBench::Pipe Rules(Argv[1], Argv[2]);
	std::string Spec, Error;
	if (!Rules.Ask("~spec", std::string("[") + Argv[3] + "," + Argv[4] + ",\"" + Argv[5] + "\"," + Argv[6] + ",\"" + Argv[7] + "\",\"" + Argv[8] + "\"]", Spec, Error)) throw std::runtime_error(Error);
	const int Speed = std::atoi(Argv[9]);
	LiveBench::Stage S([&](const std::string& Function, const std::string& Arguments, std::string& Reply, std::string& Why) { return Rules.Ask(Function, Arguments, Reply, Why); });
	if (!S.Open("customSeaStart", "[" + Spec + "]")) throw std::runtime_error(S.Why);
	SeaAdmiral::Desk& D = S.Live.Desk();
	SeaDirector::Director Film;
	const bool bGrand = Argc > 11 && !std::strcmp(Argv[11], "grand");
	const bool bSkip = Argc > 12 && !std::strcmp(Argv[12], "skip"); // (N is pressed in the filmed quiet)
	const bool bAll = Argc > 12 && !std::strcmp(Argv[12], "all"); // (her men and her end, as the game will have them)
	const bool bEpic = bAll || (Argc > 12 && !std::strcmp(Argv[12], "epic"));
	DirectorBench::Doom Dying;
	Film.bGrand = bGrand;
	Film.bEpic = bEpic;
	if (bEpic) Film.Dying = &Dying;
	if (bGrand)
	{
		Film.bSun = true;
		Film.SunFrom = 250.0;
		Film.SunUp = 9.0;
	}
	// Among her men: every ship as the scene has it, her finest model, her living crew and her light guns (as if each were near).
	const bool bTurn = Argc > 12 && !std::strcmp(Argv[12], "guns"), bCrew = bTurn || bAll || (Argc > 12 && !std::strcmp(Argv[12], "crew"));
	std::map<std::pair<int, int>, ShipGunMounts::Lay> Lays; // (the guns that turn, near the eye: AAirStage::TurnGuns)
	AboardBench::Yard Yard(Argc > 13 ? Argv[13] : "");
	std::map<std::string, SeaAboard::Faces> Faces;
	std::map<int, ShipGunPlaces::Ship> LightGuns;
	std::map<std::pair<int, int>, double> FiredAt; // (ship and gun: its last round)
	SeaAboard::Men Aboard;
	const auto HullOf = [&](const SeaShow::ShipOut& Ship) { return Yard.Of(Ship.Class, Ship.Nation, Ship.Key); };
	if (bCrew)
	{
		std::string Why;
		if (!SeaAboard::ReadFaces(AboardBench::Text(std::string(Argv[13]) + "/../../Data/SeaAboard.json"), Faces, Why)) throw std::runtime_error(Why);
		Aboard.Of = [&](int Key, SeaAboard::Her& Out)
		{
			const SeaShow::ShipOut* Ship = S.Show->Ship(Key);
			const AboardBench::Hull* Hull = Ship && Ship->bShown && Ship->How != "break" ? HullOf(*Ship) : nullptr;
			if (!Hull || Hull->Men.Posts.empty()) return false;
			Out.Decks = &Hull->Decks;
			Out.Men = &Hull->Men;
			Out.Guns = &Hull->Guns;
			if (bTurn)
			{
				Out.Mounts = &Hull->Mounts;
				Out.Lay = [&Lays, Key](int Gun, SeaAboard::Laid& Is)
				{
					const auto Found = Lays.find({ Key, Gun });
					if (Found == Lays.end()) return false;
					Is = { Found->second.Turn, Found->second.Raise };
					return true;
				};
			}
			const auto Known = Faces.find(Hull->Name);
			Out.Seen = Known == Faces.end() ? nullptr : &Known->second;
			const double H = Ship->Heading * 3.14159265 / 180.0, L = Ship->Heel * 3.14159265 / 180.0, B = Ship->Pitch * 3.14159265 / 180.0;
			const Vec Fore{ std::sin(H), std::cos(H), 0.0 }, Right{ std::cos(H), -std::sin(H), 0.0 }, Top{ 0.0, 0.0, 1.0 };
			Out.Lies.Ahead = Fore * std::cos(B) + Top * std::sin(B);
			const Vec Keel = Top * std::cos(B) - Fore * std::sin(B);
			Out.Lies.Starboard = Right * std::cos(L) - Keel * std::sin(L);
			Out.Lies.Up = Keel * std::cos(L) + Right * std::sin(L);
			Out.Lies.At = Vec{ Ship->At.X, Ship->At.Y, Ship->At.Z + Ship->Heave };
			return true;
		};
		Film.Men = &Aboard;
	}
	std::vector<Taken> Shots;
	double Spent = 0.0, Worst = 0.0;
	int Frames = 0, Big = 0, BigSeen = 0, Down = 0, DownSeen = 0;
	std::vector<std::pair<double, Vec>> Moments; // (a big blow, until it is seen or a second and a half has gone)
	std::vector<bool> Sinks;
	std::set<int> Gone, GoneShown; // (the ships that went down, and those of them given a shot of it)
	double Real = 0.0;

	SeaGrand::Body Body; // (the man behind the camera, whom the guns shake)
	double MostJolt = 0.0, Shaken = 0.0, Filmed = 0.0;
	int MostBlows = 0;
	std::map<int, double> BlewUp, BlewAt; // (magazines: when, and in the film's own seconds)
	struct Slick { double X = 0.0, Y = 0.0, Heading = 0.0, A = 1.0, B = 1.0; };
	std::map<int, Slick> Oil;
	double OilSeen = 0.0, OilHides = 0.0; // (seconds of film of a ship going down with her oil burning, and of those with it before her)
	double Against = 0.0, InLight = 0.0; // (seconds of film with the light behind the ship it shows, and of all that are pictures of her)
	S.OnEffects = [&](const std::vector<SeaShow::Fx>& Effects)
	{
		Film.Note(Effects, S.T);
		if (bEpic)
			for (const SeaShow::Fx& E : Effects)
				if (const SeaShow::ShipOut* Her = E.Kind == FxKind::Sink ? S.Show->Ship(E.Key) : nullptr; Her && Her->Class != "ss")
				{
					Dying.Sink(*Her, E.What, S.T);
					if (E.What == "explode") { BlewUp[E.Key] = S.T; BlewAt[E.Key] = Real; }
				}
		for (const SeaShow::Fx& E : Effects)
		{
			if (!bCrew || E.Kind != FxKind::Gun) continue;
			const int Key = (E.Key - ShipGuns::StreamBase) / 64;
			const SeaShow::ShipOut* Ship = S.Show->Ship(Key);
			const AboardBench::Hull* Hull = Ship ? HullOf(*Ship) : nullptr;
			if (!Hull) continue;
			ShipGunPlaces::Ship& Hers = LightGuns.try_emplace(Key, Hull->Guns).first->second;
			const double H = Ship->Heading * 3.14159265 / 180.0, Dx = E.At.X - Ship->At.X, Dy = E.At.Y - Ship->At.Y, Ax = E.Aim.X - E.At.X, Ay = E.Aim.Y - E.At.Y;
			const int Gun = Hers.Of((E.Key & 63) / 2, Dx * std::sin(H) + Dy * std::cos(H), Dx * std::cos(H) - Dy * std::sin(H), Ax * std::sin(H) + Ay * std::cos(H), Ax * std::cos(H) - Ay * std::sin(H), S.T);
			if (Gun < 0) continue;
			const int N = Hers.Places()[static_cast<size_t>(Gun)].N;
			if (const auto Lies = Lays.find({ Key, N }); Lies != Lays.end())
			{
				const auto Of = std::find_if(Hull->Mounts.Mounts.begin(), Hull->Mounts.Mounts.end(), [N](const ShipGunMounts::Mount& M) { return M.N == N; });
				ShipGunMounts::Follow(Lies->second, *Of, Ax * std::sin(H) + Ay * std::cos(H), Ax * std::cos(H) - Ay * std::sin(H), E.Aim.Z - E.At.Z, S.T);
				if (!ShipGunMounts::Fires(Lies->second, *Of)) continue;
			}
			Aboard.Fires(Key, N, S.T, Vec{ E.Aim.X, E.Aim.Y, E.Aim.Z });
			FiredAt[{ Key, N }] = S.T;
		}
		if (bGrand) Body.Hear(Effects, S.T);
		if (Shots.empty() || D.Looking() != SeaAdmiral::View::Film) return;
		Taken& Now = Shots.back();
		for (const SeaShow::Fx& E : Effects)
		{
			if (E.Kind == FxKind::Salvo && E.Key == Film.On()) ++Now.Fired;
			const SeaShow::ShipOut* On = S.Show->Ship(Film.On());
			if (E.Kind == FxKind::Splash && On && std::hypot(E.At.X - On->At.X, E.At.Y - On->At.Y) < 500.0) ++Now.Splashes;
			const bool bBlow = E.Kind == FxKind::TorpedoHit || E.Kind == FxKind::BombHit || (E.Kind == FxKind::ShellHit && E.Size >= 180.0) || E.Kind == FxKind::Sink;
			if (!bBlow) continue;
			if (E.Key == Film.On()) ++Now.Hits;
			++Big;
			Down += E.Kind == FxKind::Sink ? 1 : 0;
			if (E.Kind == FxKind::Sink) Gone.insert(E.Key);
			const SeaShow::ShipOut* Hers = S.Show->Ship(E.Key);
			Moments.emplace_back(Real, Hers ? Vec{ Hers->At.X, Hers->At.Y, 8.0 } : Vec{ E.At.X, E.At.Y, 8.0 });
			Sinks.push_back(E.Kind == FxKind::Sink);
		}
	};
	S.Show->Columns.Filmed(); // (as the game with the row "seafling")
	S.Film = [&](double Dt)
	{
		const auto Began = std::chrono::steady_clock::now();
		const SeaLiveEye::Shot P = Film.Frame(S.Looking(Dt), S.T);
		S.Show->Columns.Kept = Film.KeepsColumns();
		S.Show->Columns.KeptWithin = Film.KeepsWithin();
		const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		Spent += Ms;
		Worst = std::max(Worst, Ms);
		++Frames;
		return P;
	};

	// (the quiet minutes at the ships' own pace, the time made good at the cuts: ASeaBattle::StepLive with the row "seagrand")
	double EndRuns = 0.0, Quiet = 0.0, QuietFrom = -1.0, QuietTo = 0.0, Fastest = 0.0, Leapt = 0.0, WasT = S.T;
	int Leaps = 0, OffCut = 0;
	if (bGrand)
	{
		S.Stroll = SeaGrand::Stroll;
		S.Rolling = [&]() { return Film.Rolling(); };
		S.Ends = [&](double Dt) { return Film.Ends(Dt); };
		S.Leave = [&]() { Film.Leave(); };
		if (bEpic) S.Holds = [&]() { return Film.Holds(); };
		S.OnRunOn = S.OnEffects;
	}

	std::FILE* Out = Argc > 10 ? std::fopen(Argv[10], "w") : nullptr;
	const double Dt = 1.0 / 30.0;
	Vec WasEye, WasWay, WasTurn, WasSpeed;
	double WasPace = -1.0, LeastUp = 1e9;
	double SkipAt = -1.0, SkipFrom = 0.0, SkipTo = 0.0, BackAt = -1.0;
	size_t ShotsBefore = 0;
	double NearestWater = 1e9, MostRoll = 0.0;
	int Steady = 0, Bad = 0, Inside = 0, BadAt = 0;
	double NextOrder = 3.0;
	bool bPictured = false;
	while (!S.Live.Over() && Real < 1500.0)
	{
		Real += Dt;
		if (D.Waiting()) { D.Press("begin"); continue; }
		if (Real > NextOrder && NextOrder > 0.0)
		{
			// (the staff's fight: every ship at the enemy's nearest, once; then he sits back and watches)
			for (const SeaShow::ShipOut& Ship : S.Show->Ships())
				if (Ship.Side == S.Side && Ship.Slot == 0) { D.Press("pick:" + std::to_string(Ship.Piece)); break; }
			D.Press("clear");
			D.Press("film");
			NextOrder = -1.0;
		}
		if (D.AsksChase(0.5)) D.Press("no");
		if (Speed && D.Pace() > 0.0 && D.Pace() < 8.0 && D.Pace() != Speed) D.Press("speed:" + std::to_string(Speed));
		// (N in the middle of a filmed quiet minute: out of the film, over the rest of it, and back into the film at the first gun)
		if (bSkip && SkipAt < 0.0 && Real > 14.0 && D.Hurries() && Film.Rolling())
		{
			Is(D.Press("nextmoment"), "N is taken while the film rolls");
			SkipAt = Real;
			SkipFrom = S.T;
			ShotsBefore = Shots.size();
		}
		else if (SkipAt >= 0.0 && BackAt < 0.0 && Real > SkipAt + 0.1 && Shots.size() > ShotsBefore)
		{
			BackAt = Real;
			SkipTo = Shots.back().At;
		}
		const bool bHurries = D.Hurries();
		S.Frame(Dt);
		if (bTurn)
		{
			// (as the stage turns them: at a cut to a gun those of hers that fire are on their planes at once, and swing on from there;
			// away from her they stand as they were built)
			if (S.Seen.bCut)
			{
				Lays.clear();
				std::vector<std::pair<int, Vec>> On;
				SeaAboard::Her Ship;
				if (Film.AtGun() > 0) Aboard.Aims(Film.On(), Film.AtGun(), S.T, On);
				if (!On.empty() && Aboard.Of(Film.On(), Ship))
					for (const auto& [Gun, Aim] : On)
						if (const ShipGunMounts::Mount* Of = SeaAboard::MountOf(Ship, Gun))
						{
							ShipGunMounts::Lay& Lies = Lays[{ Film.On(), Gun }];
							const Vec To = Aim - Ship.Lies.At;
							ShipGunMounts::Follow(Lies, *Of, AboardBench::Dot(To, Ship.Lies.Ahead) - Of->Fore, AboardBench::Dot(To, Ship.Lies.Starboard) - Of->Right, AboardBench::Dot(To, Ship.Lies.Up) - Of->Up, S.T);
							ShipGunMounts::Settle(Lies, *Of);
						}
			}
			else if (SeaAboard::Her Ship; !Lays.empty() && Aboard.Of(Lays.begin()->first.first, Ship))
				for (auto& [Whose, Lies] : Lays) ShipGunMounts::Move(Lies, *SeaAboard::MountOf(Ship, Whose.second), S.T - WasT, S.T);
		}
		const double Went = S.T - WasT;
		WasT = S.T;
		if (bGrand && bHurries && Film.Rolling() && D.Looking() == SeaAdmiral::View::Film)
		{
			if (QuietFrom < 0.0) QuietFrom = S.T;
			Quiet += Dt;
			QuietTo = S.T;
			if (Went > 1.0)
			{
				++Leaps;
				Leapt = std::max(Leapt, Went);
				OffCut += S.Seen.bCut ? 0 : 1;
			}
			// (a leap of less than a second, at a cut, is one too)
			else if (Quiet > 0.2 && !S.Seen.bCut) Fastest = std::max(Fastest, Went / Dt);
		}
		// (a ship's end at the pace such things have, whatever the battle runs at)
		if (Film.Holds() > 0.0 && Film.Age() > 0.1) EndRuns = std::max(EndRuns, Went / Dt);
		if (D.Looking() != SeaAdmiral::View::Film || !Film.Rolling()) { Steady = 0; continue; }
		const SeaLiveEye::Shot& P = S.Seen;
		const Vec Way = (P.Look - P.Eye).Unit();
		const SeaShow::ShipOut* On = S.Show->Ship(Film.On());
		if (P.bCut || Shots.empty())
		{
			Taken New;
			New.What = Film.Showing();
			New.On = Film.On();
			New.With = Film.With();
			New.Whom = On ? On->Nation + " " + On->Class : "?";
			New.At = S.T;
			Shots.push_back(New);
			Steady = 0;
			bPictured = false;
		}
		Taken& Now = Shots.back();
		if (Now.What == SeaDirector::Kind::Sinking || Now.What == SeaDirector::Kind::Blast || Now.What == SeaDirector::Kind::LastOf) GoneShown.insert(Now.On);
		if (Now.What == SeaDirector::Kind::LastOf)
		{
			ShipEnd::Hers Is;
			double T = 0.0, Its = 1.0;
			if (Dying.Goes(Now.On, S.T, Is, T, Its))
			{
				const ShipEnd::Pose Lies = ShipEnd::Lies(Is, T);
				if (Now.Frames == 0) Now.Took = T;
				Now.How = Is.How;
				Now.Sank = T;
				Now.Rose = std::max(Now.Rose, Is.bTorn ? ShipTorn::Lies(T, true, 0.25 * 200.0, Is.High).Rise : std::max(std::fabs(Lies.Pitch), Lies.Break));
				Now.Lay = std::max(Now.Lay, std::fabs(Lies.Roll));
			}
		}
		Now.For += Dt;
		++Now.Frames;
		if (!P.Eye.Finite() || !P.Look.Finite() || !(P.Lens > 5.0) || P.Lens > 90.0) { ++Bad; BadAt = static_cast<int>(Shots.size()); }
		LeastUp = std::min(LeastUp, P.Eye.Z);
		int Key = -1;
		const double Off = SeaLiveEye::NearestHull(S.Looking(Dt), P.Eye.X, P.Eye.Y, &Key);
		const SeaShow::ShipOut* Near = S.Show->Ship(Key);
		if (OnDeck(Now.What))
		{
			const auto Round = FiredAt.find({ Now.On, Film.AtGun() });
			Now.Rounds += Round != FiredAt.end() && S.T - Round->second < 0.35 ? Dt : 0.0;
			for (const SeaShow::ManOut& Man : S.Show->Men()) Now.Heads += Man.Ship == Now.On && Man.Doing == SeaShow::Swim::Jump && std::hypot(Man.At.X - P.Eye.X, Man.At.Y - P.Eye.Y) < 45.0 ? 1.0 : 0.0;
			Now.High = Now.Frames == 1 ? P.Eye.Z : std::min(Now.High, P.Eye.Z);
			SeaAboard::Her Ship;
			SeaAboard::Crew Men;
			SeaAboard::Laid Lies;
			if (Film.AtGun() > 0 && Aboard.Of(Now.On, Ship))
			{
				if (Ship.Lay) Ship.Lay(Film.AtGun(), Lies);
				if (Now.Frames == 1) Now.Turned = Lies.Turn;
				SeaAboard::CrewOf(Ship, Film.AtGun(), Men, Lies);
				const Vec Off3 = P.Eye - Ship.Lies.At;
				Now.Clear = std::min(Now.Clear, SeaAboard::ClearOf(Men, { AboardBench::Dot(Off3, Ship.Lies.Ahead), AboardBench::Dot(Off3, Ship.Lies.Starboard), AboardBench::Dot(Off3, Ship.Lies.Up) }));
				const auto In = [&](const Vec& Hers)
				{
					double Across = 0.0, Up = 0.0;
					const Vec At = Ship.Lies.Point(Hers);
					return S.OnScreen(At.X, At.Y, At.Z, Across, Up);
				};
				Now.Manned += std::all_of(Men.Heads.begin(), Men.Heads.end(), In) ? Dt : 0.0;
				Now.Muzzle += In(Men.Muzzle) ? Dt : 0.0;
			}
		}
		else if (Near && Off < 2.0 && P.Eye.Z < std::clamp(0.155 * Near->Long, 8.0, 42.0) && Near->Down < 0.3) ++Inside;
		double X = 0.0, Y = 0.0;
		// (whom it shows is in the picture; behind a torpedo or an aircraft she is only where it goes)
		// (and from her own bridge it is her forward guns that are)
		const bool bAboard = Now.What == SeaDirector::Kind::Bridge;
		const double Fore = bAboard && On ? 0.27 * On->Long : 0.0, OnHead = On ? On->Heading * 3.14159265 / 180.0 : 0.0;
		// (the sweep comes to rest beside her bridge: over her forward guns)
		const auto There = [&](double Ahead, double Up) { return S.OnScreen(On->At.X + Ahead * std::sin(OnHead), On->At.Y + Ahead * std::cos(OnHead), Up, X, Y); };
		// (of a ship in her last act both ends of what still stands over the sea, and then the place where her last air comes up)
		ShipEnd::Hers Ending;
		double EndT = 0.0, EndPace = 1.0;
		const bool bActs = On && Now.What == SeaDirector::Kind::LastOf && Dying.Goes(Now.On, S.T, Ending, EndT, EndPace);
		// (her oil burns where the stage lays it, AAirStage::BurnOil, from when she lies still: between the camera and her it would hide her)
		if (bEpic)
			for (const SeaShow::ShipOut& One : S.Show->Ships())
				if (One.Doing == SeaShow::Fate::Sinking && One.bLies && One.Class != "ss" && !Oil.count(One.Key))
				{
					const double Head = One.Heading * 3.14159265 / 180.0, Aside = ShipEnd::OilSide(Head, S.Show->WindFrom()) * ShipEnd::OilOff(One.Beam, One.Long, 0.12 * One.Long);
					Oil[One.Key] = { One.At.X + Aside * std::cos(Head), One.At.Y - Aside * std::sin(Head), Head, 0.3 * One.Long, 0.12 * One.Long };
				}
		if (const auto Hers = On && (Now.What == SeaDirector::Kind::LastOf || Now.What == SeaDirector::Kind::Sinking) ? Oil.find(Now.On) : Oil.end(); Hers != Oil.end())
		{
			OilSeen += Dt;
			const Slick& Lies = Hers->second;
			bool bThrough = false;
			for (double K = 0.02; K < 1.0; K += 0.02)
			{
				const double Dx = std::lerp(P.Eye.X, On->At.X, K) - Lies.X, Dy = std::lerp(P.Eye.Y, On->At.Y, K) - Lies.Y;
				bThrough = bThrough || std::hypot((Dx * std::sin(Lies.Heading) + Dy * std::cos(Lies.Heading)) / Lies.A, (Dx * std::cos(Lies.Heading) - Dy * std::sin(Lies.Heading)) / Lies.B) < 1.0;
			}
			OilHides += bThrough ? Dt : 0.0;
		}
		if (bActs)
		{
			double Aft = ShipEnd::LastAir(Ending, On->Long).Where * On->Long, Rest = Aft;
			ShipEnd::Shows(Ending, EndT, On->Long, Aft, Rest);
			if (!There(Aft, 2.0) || !There(Rest, 2.0)) Now.Lost += Dt;
		}
		else if (On && !OnDeck(Now.What) && On->Doing != SeaShow::Fate::Gone && !There(Fore, bAboard ? 10.0 : 6.0) && !(Now.What == SeaDirector::Kind::Sweep && There(0.27 * On->Long, 10.0))) Now.Lost += Dt;
		if (On && !OnDeck(Now.What) && Now.What != SeaDirector::Kind::LowSide && Now.What != SeaDirector::Kind::Column && Now.What != SeaDirector::Kind::Bridge && Now.What != SeaDirector::Kind::Sweep)
		{
			// (she is a black shape where the sun stands behind her)
			const double Behind = std::fabs(std::remainder(std::atan2(P.Eye.X - On->At.X, P.Eye.Y - On->At.Y) - Film.SunFrom * 3.14159265 / 180.0, 2.0 * 3.14159265));
			InLight += Dt;
			Against += Behind > 2.3 ? Dt : 0.0;
		}
		MostRoll = std::max(MostRoll, std::fabs(P.Roll));
		if (bGrand)
		{
			const SeaGrand::Jolt J = Body.Feel(P.Eye, S.T, Dt, P.Lens, 1.0);
			const double Off2 = std::max(std::fabs(J.Pitch), std::fabs(J.Yaw)) / P.Lens; // (a share of the picture)
			MostJolt = std::max(MostJolt, Off2);
			Shaken += Off2 > 0.004 ? Dt : 0.0;
			Filmed += Dt;
			Now.Shake = std::max(Now.Shake, Off2);
			MostBlows = std::max(MostBlows, Body.Count());
		}
		if (Now.What == SeaDirector::Kind::Bow || Now.What == SeaDirector::Kind::LowSide || Now.What == SeaDirector::Kind::NearMiss || Now.What == SeaDirector::Kind::Blast || Now.What == SeaDirector::Kind::LastOf)
		{
			const double Under = std::atan(std::tan(0.5 * P.Lens * 3.14159265 / 180.0) / (16.0 / 9.0)) - std::asin(std::clamp(Way.Z, -1.0, 1.0));
			if (Under > 0.0) NearestWater = std::min(NearestWater, P.Eye.Z / std::tan(Under));
		}
		if (On && Now.Frames == 30) Now.Share = 2.0 * std::atan(0.5 * On->Long / std::max((Vec{ On->At.X, On->At.Y, 0.0 } - P.Eye).Length(), 1.0)) * 180.0 / 3.14159265 / P.Lens;
		for (size_t K = 0; K < Moments.size();)
		{
			const bool bSeen = (Moments[K].second - P.Eye).Length() < 3000.0 && S.OnScreen(Moments[K].second.X, Moments[K].second.Y, Moments[K].second.Z, X, Y);
			if (!bSeen && Real - Moments[K].first < 1.5) { ++K; continue; }
			BigSeen += bSeen ? 1 : 0;
			DownSeen += bSeen && Sinks[K] ? 1 : 0;
			Moments.erase(Moments.begin() + static_cast<long>(K));
			Sinks.erase(Sinks.begin() + static_cast<long>(K));
		}
		const Vec Turn = (Way - WasWay) * (1.0 / Dt);
		Steady = P.bCut || S.Live.Pace() != WasPace ? 0 : Steady + 1;
		if (Steady > 3)
		{
			const double Kick = (Turn - WasTurn).Length() / Dt * 180.0 / 3.14159265 / (P.Lens / 45.0);
			Now.Kick = std::max(Now.Kick, Kick);
		}
		WasWay = Way;
		WasTurn = Turn;
		WasPace = S.Live.Pace();
		if (Out && !bPictured && Now.For > (bGrand && Now.What == SeaDirector::Kind::Rise ? 8.0 : 2.6)) // (a rise over the fleets, near its end)
		{
			bPictured = true;
			std::fprintf(Out, "shot %zu %s | %s | battle %.0f\neye %.2f %.2f %.2f look %.2f %.2f %.2f lens %.2f\nwind %.4f %.4f\n", Shots.size(), SeaDirector::NameOf(Now.What), Now.Whom.c_str(), S.T, P.Eye.X, P.Eye.Y, P.Eye.Z,
				P.Look.X, P.Look.Y, P.Look.Z, P.Lens, S.Show->Wind().X, S.Show->Wind().Y);
			for (const SeaShow::ShipOut& Ship : S.Show->Ships())
				if (Ship.bShown && Ship.Doing != SeaShow::Fate::Gone)
					std::fprintf(Out, "ship %d %.2f %.2f %.2f %.3f %.3f %.3f %.2f %.2f %.2f %s %s %d %.3f %d\n", Ship.Key, Ship.At.X, Ship.At.Y, Ship.Heave, Ship.Heading, Ship.Heel, Ship.Pitch, Ship.Long, Ship.Beam, Ship.Speed, Ship.Class.c_str(),
						Ship.Nation.c_str(), Ship.bBurning ? 1 : 0, Ship.Down, Ship.Side);
			std::fprintf(Out, "end\n");
		}
	}
	if (Out) std::fclose(Out);

	std::map<std::string, int> Kinds;
	std::set<int> Whom;
	double Total = 0.0, Kick = 0.0, Lost = 0.0;
	int Decked = 0, GunShots = 0, Still = 0, Empty = 0, Glared = 0, Cropped = 0;
	int Short = 0, Long = 0, Twice = 0, Wide = 0, WideHit = 0, Under = 0, UnderHit = 0;
	std::string KickIn;
	for (size_t I = 0; I < Shots.size(); ++I)
	{
		const Taken& T = Shots[I];
		++Kinds[SeaDirector::NameOf(T.What)];
		Whom.insert(T.On);
		Total += T.For;
		if (T.What != SeaDirector::Kind::Torpedo && T.What != SeaDirector::Kind::Strike) Lost += T.Lost;
		Short += T.For < 2.9 && I + 1 < Shots.size() ? 1 : 0;
		Long += T.For > (T.What == SeaDirector::Kind::Sweep || T.What == SeaDirector::Kind::LastOf ? 14.4 : 13.4) ? 1 : 0;
		if (T.What == SeaDirector::Kind::LastOf)
			std::printf("    her last: a %s that goes by \"%s\", from her %.0fth second to her %.0fth, %.1f s of film: stands up %.0f degrees, lies over %.0f\n", T.Whom.c_str(), T.How.c_str(), T.Took, T.Sank, T.For, T.Rose, T.Lay);
		if (I > 0 && Shots[I - 1].What == T.What && Shots[I - 1].On == T.On) ++Twice;
		// (the last picture may be cut short by the battle's end)
		const bool bCutShort = bEpic && &T == &Shots.back() && T.For < 2.9;
		if (!bCutShort && (T.What == SeaDirector::Kind::Broadside || T.What == SeaDirector::Kind::Bridge || T.What == SeaDirector::Kind::LowSide || T.What == SeaDirector::Kind::Shoulder)) { ++Wide; WideHit += T.Fired > 0; }
		if (T.What == SeaDirector::Kind::UnderFire || T.What == SeaDirector::Kind::NearMiss || T.What == SeaDirector::Kind::Bracket) { ++Under; UnderHit += T.Splashes + T.Hits > 0; }
		if (T.Kick > Kick) { Kick = T.Kick; KickIn = std::string(SeaDirector::NameOf(T.What)) + " (shot " + std::to_string(I + 1) + ")"; }
		if (std::getenv("SEA_DIRECTOR_WORDS"))
			std::printf("    %3zu %-14s %-7s battle %5.0f, %4.1f s, fills %.2f, off the picture %.1f s, fired %d, splashes %d, hits %d, kick %.0f, shaken %.1f%%\n", I + 1, SeaDirector::NameOf(T.What), T.Whom.c_str(), T.At, T.For, T.Share, T.Lost, T.Fired,
				T.Splashes, T.Hits, T.Kick, 100.0 * T.Shake);
		if (OnDeck(T.What))
		{
			++Decked;
			std::printf("    among them: %s of a %s, %.0f s into the battle, for %.1f s: the gun fires for %.1f s of it, %.1f men going over near it, %.1f m over the sea at least, kick %.0f\n", SeaDirector::NameOf(T.What), T.Whom.c_str(), T.At, T.For,
				T.Rounds, T.Heads / std::max(T.Frames, 1), T.High, T.Kick);
			if (T.What == SeaDirector::Kind::GunCrew)
			{
				std::printf("      turned %.0f degrees as it opens; the barrel points %.0f past the camera at least; the men in the picture for %.1f s, the muzzle for %.1f\n", T.Turned, T.Clear, T.Manned, T.Muzzle);
				Glared += T.Clear < 15.0 ? 1 : 0;
				Cropped += T.Manned < 0.85 * T.For ? 1 : 0;
			}
			GunShots += T.What == SeaDirector::Kind::GunCrew ? 1 : 0;
			Still += T.What == SeaDirector::Kind::GunCrew && T.Rounds < 0.35 * T.For ? 1 : 0;
			Empty += T.What == SeaDirector::Kind::OverSide && T.Heads < 0.6 * T.Frames ? 1 : 0;
		}
	}
	std::printf("  %s/%s %s seed %s %s-%s pace %s: %.0f battle s, %zu shots of %.1f s, %zu ships;", Argv[3], Argv[4], Argv[5], Argv[6], Argv[7], Argv[8], Argv[9], S.T, Shots.size(), Total / std::max(static_cast<double>(Shots.size()), 1.0), Whom.size());
	for (const auto& [Name, N] : Kinds) std::printf(" %s %d,", Name.c_str(), N);
	std::printf(" guns seen %d of %d, falls %d of %d, blows %d of %d, sinkings %d of %d, least %.1f m up, kick %.0f, %.3f ms a frame, worst %.2f\n", WideHit, Wide, UnderHit, Under, BigSeen, Big, DownSeen, Down, LeastUp, Kick,
		Spent / std::max(Frames, 1), Worst);
	Is(Shots.size() > 10, "it films the battle");
	Is(Bad == 0, Said("every picture is a picture: %.0f are not (shot %.0f)", Bad, BadAt));
	Is(LeastUp > 2.0 && Inside == 0, Said("the camera never under 2 m (%.1f) nor in a ship (%.0f frames)", LeastUp, Inside));
	Is(Lost < 0.03 * Total, Said("whom it shows is in the picture: lost %.1f of %.0f s", Lost, Total));
	Is(Short <= static_cast<int>(Shots.size()) / 12 && Long == 0, Said("no shot too short (%.0f under 2.9 s) or too long (%.0f)", Short, Long));
	Is(Kick < 900.0, Said("no jolt: %.0f degrees a second squared, ", Kick) + KickIn);
	Is(Kinds.size() >= 5, Said("%.0f kinds of shot", static_cast<double>(Kinds.size())));
	Is(Twice <= static_cast<int>(Shots.size()) / 12, Said("hardly ever the same shot of the same ship twice running: %.0f", Twice));
	// (one may be missed in any battle: a ship told to hold her fire, her enemy lost in the smoke, when the camera stands there)
	Is(WideHit * 10 >= Wide * 9 || Wide - WideHit <= 1, Said("a broadside shot has its broadside: %.0f of %.0f", WideHit, Wide));
	Is(UnderHit * 4 >= Under * 3, Said("a ship under fire has shells falling round her: %.0f of %.0f", UnderHit, Under));
	if (bGrand)
	{
		Is(NearestWater > 20.0, Said("down on the water no sea nearer than 20 m is in the picture: %.1f m", NearestWater));
		Is(MostRoll > 0.3 && MostRoll < 12.0, Said("the picture leans with the boat and the ship: %.1f degrees at most", MostRoll));
		// (felt when something goes off near, and still between: a picture that never stands still says nothing)
		std::printf("  shaken: %.1f%% of the picture at most, more than 0.4%% of it for %.0f of %.0f s, %d blows at once at most\n", 100.0 * MostJolt, Shaken, Filmed, MostBlows);
		Is(MostJolt > 0.005 && MostJolt < 0.026, Said("the guns shake the camera, and never throw it off: %.1f%% of the picture", 100.0 * MostJolt));
		Is(Shaken < 0.35 * Filmed, Said("it stands still between: shaken %.0f of %.0f s", Shaken, Filmed));
		if (Quiet > 10.0)
		{
			std::printf("  the quiet: %.0f battle s in %.1f s, %d leaps of %.0f s at most\n", QuietTo - QuietFrom, Quiet, Leaps, Leapt);
			Is(Fastest < 1.01, Said("the ships keep their own pace before the first shot: %.2f times", Fastest));
			Is(Leaps > 0 && OffCut == 0 && Leapt < 100.0, Said("time leaps at the cuts alone: %.0f times, %.0f off them", Leaps, OffCut));
			// (a last shot begun just before the first contact is let run its time)
			Is(Quiet < (QuietTo - QuietFrom) / 8.0 + 9.0, Said("and nobody waits longer for it than at eight times the pace: %.1f s for %.0f", Quiet, QuietTo - QuietFrom));
		}
		const int Grand = Kinds["under her bow"] + Kinds["from her bridge"] + Kinds["low broadside"] + Kinds["near miss"] + Kinds["blowing up"] + Kinds["going under"] + Kinds["past her guns"] + Kinds["bracketed"];
		Is(Grand * 6 >= static_cast<int>(Shots.size()), Said("the grand shots are there: %.0f of %.0f", Grand, static_cast<double>(Shots.size())));
	}
	else Is(MostRoll == 0.0 && NearestWater == 1e9, "nothing of the grand shots without their row");
	if (bCrew)
	{
		Is(Decked > 0, "her men are filmed from among them");
		Is(Still * 3 <= GunShots, Said("the gun filmed is one that fires: %.0f of %.0f stand still", Still, GunShots));
		Is(Glared == 0, Said("no barrel points into the camera: %.0f of %.0f do", Glared, GunShots));
		Is(Cropped * 5 <= GunShots, Said("the men who serve it stay in the picture: not in %.0f of %.0f", Cropped, GunShots));
		Is(Empty * 3 <= Decked - GunShots, Said("men go over while her rail is filmed: %.0f of %.0f without", Empty, Decked - GunShots));
		Is(Decked * 6 <= static_cast<int>(Shots.size()), Said("a few of the shots, no more: %.0f of %.0f", Decked, static_cast<double>(Shots.size())));
	}
	else Is(Decked == 0, "nobody is filmed from her deck without the row");
	const int Epic = Kinds["blowing up"] + Kinds["going under"] + Kinds["past her guns"] + Kinds["bracketed"] + Kinds["sweeping in"];
	if (bEpic)
	{
		Is(!Shots.empty() && Shots.front().What == SeaDirector::Kind::Sweep && Kinds["sweeping in"] == 1, "the film opens with the sweep along his flagship, and has it once");
		int Seen = 0, Ends = 0, Lasts = 0;
		for (const auto& [Key, When] : BlewUp)
			for (const Taken& T : Shots)
				if (T.What == SeaDirector::Kind::Blast && T.On == Key) { ++Seen; Is(T.At - When < 16.0 && T.For > 2.0, Said("a magazine is seen at once: %.1f s after", T.At - When)); break; }
		// (one that goes up as the battle ends has nobody left to see her)
		for (const auto& [Key, When] : BlewAt)
			if (Real - When < 2.0) BlewUp.erase(Key);
		// (one may go while another does)
		Is(BlewUp.size() < 2 ? Seen == static_cast<int>(BlewUp.size()) : 3 * Seen >= 2 * static_cast<int>(BlewUp.size()), Said("a ship that blows up is seen whole: %.0f of %.0f", Seen, static_cast<double>(BlewUp.size())));
		for (const Taken& T : Shots)
			if (T.What == SeaDirector::Kind::LastOf) { ++Lasts; Ends += T.Rose > 9.0 || T.Lay > 40.0 || T.How == "sink"; }
		Is(Ends == Lasts, Said("a ship's last is filmed as she stands up, rolls over or slides under: %.0f of %.0f", Ends, Lasts));
		Is(OilHides < 0.1 * OilSeen + 0.01, Said("the oil that burns beside her does not hide her: %.1f of %.1f s", OilHides, OilSeen));
		Is(EndRuns < 1.01, Said("a ship goes down at her own pace: %.2f times", EndRuns));
		Is(Epic >= 3, Said("the shots of the row are there: %.0f of %.0f", Epic, static_cast<double>(Shots.size())));
		Is(Against < 0.2 * InLight, Said("the light is seldom behind the ship it shows: %.0f of %.0f s", Against, InLight));
		std::printf("  epic: %d of %zu shots; %zu blew up, %d seen; %d of a ship's last; against the light %.0f of %.0f s; behind burning oil %.1f of %.1f s\n", Epic, Shots.size(), BlewUp.size(), Seen, Lasts, Against, InLight,
			OilHides, OilSeen);
	}
	else Is(Epic == 0, "nothing of the row \"seaepic\" without it");
	if (bSkip) Is(BackAt > 0.0 && BackAt - SkipAt < 6.0 && SkipTo > SkipFrom + 60.0, Said("N passes the filmed quiet over, and the film is back: %.1f s for %.0f of the battle's", BackAt - SkipAt, SkipTo - SkipFrom));
	int Shown = 0;
	for (const int Key : Gone) Shown += GoneShown.count(Key) ? 1 : 0;
	// (at x4 there are half as many shots to give)
	Is((Speed == 4 ? 3 : 2) * Shown >= static_cast<int>(Gone.size()), Said("%.0f of %.0f ships that went down are shown going down", Shown, static_cast<double>(Gone.size())));
	Is(Spent / std::max(Frames, 1) < 0.25, Said("it costs little: %.3f ms a frame", Spent / std::max(Frames, 1)));
	std::printf("film: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
