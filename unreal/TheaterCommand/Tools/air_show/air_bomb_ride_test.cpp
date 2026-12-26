// The bombs ridden down (AIR-SCENE.md item 163, 24 December 2026; Brian: "The main things I want us to focus on is improving
// the graphics ... realistic like I'm watching a World War II movie"). On the MacBook Air's Bremen the bomb run's eye hung
// over a town 4 km below for seventy real seconds with not a bomb to be seen, and left as its houses caught fire. With
// AirDesk::BombEye::SetRide the eye goes down close beside the lead's stick, comes to rest low over the town as the bombs
// fall on ahead, sees them burst, and stays while the quarter burns.
//
// It plays recorded raids through the code the game runs, as AAirBattle::Tick plays them (the clock at x1 with the slower
// pace, quickened by BombEye::Quicken; the city's fires lit as the scene lights them and told before Watch), and measures
// each frame of the fall: the stick's bombs in the picture and big enough to see; no bomb nearer the eye than ClearM; the eye
// never in the ground, never jumping, never turning faster than a pan; the bursts and then the fires in the picture and not
// behind the deck; the clock at the player's own pace as they burst; and how long all of it takes.
//
// Usage: air_bomb_ride_test <Content/Data/AirGround/towns.json> <recording.json> ...
//        air_bomb_ride_test --source <Source/TheaterCommand>: the scene's side, read from its source.
// With AIR_RIDE_CSV=<file>, the last recording's frames: real, air, eye x y z, look x y z, lens, the clock's quickening,
// then x y z and the way of each bomb in the air (to draw the shot in the cloud).
// Exit 1 on a failure.

#include "Battle/AirCityFire.h"
#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirLand.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	/** What a frame may not break: metres to the nearest bomb, metres over the ground. */
	constexpr double ClearM = 12.0, LowM = 140.0;
	using Vec = AirShow::Vec;

	int Failures = 0;

	void Check(bool bOk, const std::string& What, const std::string& Found)
	{
		std::printf("  %s: %s (%s)\n", bOk ? "pass" : "FAIL", What.c_str(), Found.c_str());
		Failures += bOk ? 0 : 1;
	}

	template <typename... T>
	std::string Said(const char* Form, T... V)
	{
		char B[400];
		std::snprintf(B, sizeof B, Form, V...);
		return B;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream S;
		S << In.rdbuf();
		Out = S.str();
		return true;
	}

	double Len(const Vec& V) { return std::sqrt(V.Dot(V)); }

	/** Where a point falls in a picture 16 by 9 through a lens Lens degrees across: -1 to 1 across and up inside it. */
	bool InPicture(const Vec& Eye, const Vec& Look, double Lens, const Vec& P, double& X, double& Y)
	{
		Vec F = Look - Eye;
		F = F * (1.0 / std::max(1e-6, Len(F)));
		Vec R(F.Y, -F.X, 0.0);
		R = R * (1.0 / std::max(1e-6, Len(R)));
		const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X), D = P - Eye;
		const double Z = D.Dot(F), Tan = std::tan(0.5 * Lens * Pi / 180.0);
		if (Z <= 0.0) return false;
		X = D.Dot(R) / (Z * Tan);
		Y = D.Dot(U) / (Z * Tan * 9.0 / 16.0);
		return std::fabs(X) <= 1.0 && std::fabs(Y) <= 1.0;
	}

	size_t Count(const std::string& Text, const std::string& What)
	{
		size_t N = 0;
		for (size_t I = Text.find(What); I != std::string::npos; I = Text.find(What, I + What.size())) ++N;
		return N;
	}

	int Source(const std::string& Root)
	{
		std::string Battle, State;
		if (!ReadText(Root + "/Battle/AirBattle.cpp", Battle) || !ReadText(Root + "/Battle/AirBattleState.h", State)) { std::printf("FAIL: no source at %s\n", Root.c_str()); return 1; }
		std::printf("the scene's side\n");
		const size_t Tick = Battle.find("void AAirBattle::Tick(float DeltaSeconds)");
		const auto After = [&](const char* What, size_t From) { return Battle.find(What, From); };
		const size_t Step = After("S.Clock.Step(Real", Tick), Fast = After("S.BombEye.Quicken(S.Clock.AirPace(), Real)", Tick), Cut = After("S.Cut.Step(Clocked", Tick), Show = After("S.Show.Advance(LastFlown(Real, S.BattleT))", Tick);
		Check(Tick != std::string::npos && Step < Fast && Fast < Cut && Cut < Show && Show != std::string::npos, "the clock quickened after its own step and before the cuts and the show", "");
		const size_t Told = After("S.BombEye.Burning(", Tick), Watch = After("S.BombEye.Watch(S.Show", Tick);
		Check(Told < Watch && Watch != std::string::npos, "the fires told before the watch", "");
		Check(Count(Battle, "|| S.BombEye.Stays()") == 1, "the clock held from the run home while the eye stays for the fires", "");
		Check(Count(Battle, "TEXT(\"TheaterAirOldBombFall\")") == 1 && Count(Battle, "S.BombEye.SetRide(bRide);") == 1 && Count(Battle, "\tS.bBombEye = BombEyeOn();\n\tRideRead(S);") == 2, "-TheaterAirOldBombFall: as before, read as either kind of battle opens", "");
		const size_t Deck = After("S.BombEye.SetDeck(S.Sky.Base, S.Sky.DeckTop);", Tick);
		Check(Count(Battle, "S.BombEye.Seen = ") == 1 && Deck < Watch, "the deck told before the watch, and asked", "");
		const size_t Eyes = Battle.find("bool AAirBattle::BombEyeAim(double Real)"), Aims = Battle.find("void AAirBattle::AimEye(double Real)"), Glide = Battle.find("if (S.bFlying && S.GlideT < 0.0)", Aims);
		const size_t Opened = Battle.find("\tIris(Shot.Stops);", Eyes), Given = Battle.find("\t\tIris(0.0);\n\t\tif (bBombEyeOn)", Eyes), Shut = Battle.find("if (S.bIris && S.BombEye.Now().What != AirDesk::BombEye::Part::Fall)", Aims);
		Check(Given < Opened && Opened < Aims && Shut < Glide && Glide != std::string::npos, "the lens opened with the shot, and as it was before anything else is aimed", "");
		return Failures ? 1 : 0;
	}

	struct Played
	{
		double FallReal = 0.0, ToBurst = 0.0, BurstReal = 0.0, FireReal = 0.0, FallAir = 0.0, EndAfter = 0.0;
	};

	// ("--high", "--mixed": drawn at the height such bombers flew, the row "flyHighRaid", AIR-SCENE.md item 182: as a high
	// mission, or as a raid whose high squadrons fly over the rest)
	AirHeights::Level Asked = AirHeights::Level::Rules;

	void Play(const std::string& Path, const std::string& Towns, bool bRide, double Speed, bool bPrint, Played& Out)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error)) { Check(false, "a recording to read", Path); return; }
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::RaiseTo(Rec.Board, Asked != AirHeights::Level::Rules, Asked);
		AirFeed::RaiseViews(Rec.Board, Rec.Views);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBombRun(true);
		const std::shared_ptr<const AirGround::BoardLand> Land = Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		AirSky::Placing Place = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
		if (Land && !Land->IsEmpty())
		{
			Place.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
			Place.GroundTop = AirGround::BoardLand::LandHigh;
		}
		Place.bBreak = AirFeed::BreakOver(Rec.Board, Rec.Views.front().Groups);
		const AirSky::Field Sky = AirSky::Lay(Rec.Board.Cloud, Place);
		Show.CloudTop = Sky.DeckTop;
		std::unique_ptr<AirLand::Painter> Painter;
		if (Land && !Land->IsEmpty())
		{
			AirLand::Place P;
			P.AimX = Rec.Board.TargetX;
			P.AimY = Rec.Board.TargetY;
			P.NorthX = Rec.Board.NorthX;
			P.NorthY = Rec.Board.NorthY;
			P.Terrain = Rec.Board.Terrain.empty() ? "plains" : Rec.Board.Terrain;
			P.Name = Rec.Board.PlaceName;
			P.Month = Rec.Board.Month + 1;
			P.Seed = Rec.Seed;
			P.Land = Rec.Board.Land;
			P.Rivers = Rec.Board.Rivers;
			P.Latitude = Rec.Board.Latitude;
			P.Longitude = Rec.Board.Longitude;
			P.bStreets = true; // (as AAirBattle::PaintLand asks: AIR-SCENE.md item 172)
			AirLand::SunAt(Rec.Board.Latitude, P.Month, 12.5, P.NorthX, P.NorthY, P.SunX, P.SunY, P.SunZ);
			Painter = std::make_unique<AirLand::Painter>(P, Towns);
		}
		const auto Seen = [&Sky](const Vec& A, const Vec& B) {
			if (Sky.DeckTop <= 0.0) return true;
			const double Mid = 0.5 * (Sky.Base + Sky.Top);
			if ((A.Z - Mid) * (B.Z - Mid) >= 0.0) return true;
			const Vec Cross = A + (B - A) * ((A.Z - Mid) / (A.Z - B.Z));
			return Sky.DeckAt(Cross.X, Cross.Y) <= 0.0;
		};
		AirDesk::Desk Desk;
		Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
		const int Mine = Desk.MySideIndex();
		AirDesk::Clock Clock;
		Clock.Speed = Speed;
		Clock.SetRealPace(true);
		AirDesk::BombEye Eye;
		Eye.SetRide(bRide);
		Eye.SetFar(Rec.Board.High.FallsLonger());
		Eye.Seen = Seen;
		AirCityFire::City City;
		City.Begin(Rec.Seed, AirCityFire::Tune::Blocks());
		const double Scale = std::max(0.1, Rec.Board.Scale), Real = 1.0 / 60.0;
		size_t Taken = 0;
		const auto TakeNext = [&]() {
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Desk.Take(F);
		};
		double T = Rec.Views.front().Head.T;
		const double EndT = Rec.Views.back().Head.T;
		while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		Show.Effects.clear();
		std::ofstream Csv;
		if (const char* To = std::getenv("AIR_RIDE_CSV")) if (bPrint) Csv.open(To);
		int With = 0, StickIn = 0, Bursts = 0, BurstsIn = 0, BurstsSeen = 0, FireFrames = 0, FiresIn = 0, FiresAsked = 0, FiresSeen = 0, Cuts = 0;
		double Clear = 1e9, Low = 1e9, Jump = 0.0, Pan = 0.0, FastAtBurst = 1.0, MostFast = 1.0, RealNow = 0.0, BurstFrom = -1.0, LensLast = 0.0, LastBurst = -1.0, Big = 1e9, EndHigh = 0.0, EndOff = 0.0;
		std::vector<double> Pixels;
		double Lens[2] = { 0.0, AirDesk::BombEye::RideStops }; // (stops: the most well over a deck, the least under one)
		Vec Was, WasWas, FaceWas;
		double RunWas = 0.0;
		bool bWas = false;
		while (T < EndT - 1e-9)
		{
			Clock.bStrike = Show.StrikeOn() || Eye.Stays();
			std::string Tag;
			const double Clocked = Clock.Step(Real, Desk.Head(), Scale, Tag);
			const double Fast = Eye.Quicken(Clock.AirPace(), Real), Run = Clocked * Fast;
			if (Run <= 0.0 && Desk.Head().bOver) break;
			T = std::min(EndT, T + Run);
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Desk.Reach(Show.Shown());
			const double Air = Show.AirNow();
			std::vector<Vec> Alight;
			for (const AirCityFire::Fire& F : City.Fires())
				if (F.LitAt <= Air) Alight.push_back(Vec(F.X, F.Y, 0.0));
			Eye.Burning(Alight);
			Eye.SetDeck(Sky.Base, Sky.DeckTop);
			Eye.Watch(Show, Mine);
			RealNow += Real;
			const AirDesk::BombEye::Shot& Shot = Eye.Now();
			if (Shot.What == AirDesk::BombEye::Part::Fall)
			{
				Cuts += Shot.bCut ? 1 : 0;
				Out.FallReal += Real;
				MostFast = std::max(MostFast, Fast);
				const double Ground = Show.Ground ? Show.Ground(Shot.Eye.X, Shot.Eye.Y) : 0.0;
				Low = std::min(Low, Shot.Eye.Z - Ground);
				if (Sky.DeckTop <= 0.0 || Shot.Eye.Z >= Sky.DeckTop + AirDesk::BombEye::RideOpenM) Lens[0] = std::max(Lens[0], Shot.Stops);
				else if (Shot.Eye.Z <= Sky.Base) Lens[1] = std::min(Lens[1], Shot.Stops);
				std::map<int, int> GroupOf;
				for (const AirShow::PlaneOut& P : Show.Planes()) GroupOf[P.Key] = P.Group;
				int Falling = 0, In = 0;
				double Largest = 0.0;
				for (const AirShow::Thing& B : Show.Things())
				{
					if (B.Kind != AirShow::ThingKind::Bomb || B.bTorpedo) continue;
					Clear = std::min(Clear, Len(B.At - Shot.Eye));
					if (!GroupOf.count(B.Key) || GroupOf[B.Key] != Eye.Box()) continue;
					++Falling;
					double X = 0.0, Y = 0.0;
					if (!InPicture(Shot.Eye, Shot.Look, Shot.Lens, B.At, X, Y)) continue;
					++In;
					// (how long a 1.8 m bomb is on a picture 1440 points across, seen at its slant)
					const Vec To = B.At - Shot.Eye, Way = B.Vel * (1.0 / std::max(1.0, Len(B.Vel)));
					const double Far = Len(To), Slant = std::sqrt(std::max(0.0, 1.0 - std::pow(Way.Dot(To) / Far, 2.0)));
					Largest = std::max(Largest, (1.8 * Slant + 0.4) * 720.0 / (Far * std::tan(0.5 * Shot.Lens * Pi / 180.0)));
				}
				if (BurstFrom < 0.0 && Falling > 0)
				{
					Out.ToBurst += Real;
					++With;
					StickIn += In >= 3 ? 1 : 0;
					Pixels.push_back(Largest);
				}
				for (const AirShow::Fx& E : Show.Effects)
				{
					if (E.Kind != AirShow::FxKind::BombHit) continue;
					if (BurstFrom < 0.0) { BurstFrom = RealNow; EndHigh = Shot.Eye.Z - Ground; EndOff = std::hypot(Shot.Eye.X - E.At.X, Shot.Eye.Y - E.At.Y); }
					LastBurst = RealNow;
					double X = 0.0, Y = 0.0;
					++Bursts;
					BurstsIn += InPicture(Shot.Eye, Shot.Look, Shot.Lens, E.At, X, Y) ? 1 : 0;
					BurstsSeen += Seen(Shot.Eye, E.At) ? 1 : 0;
					FastAtBurst = std::max(FastAtBurst, Fast);
				}
				if (Falling == 0 && Alight.size() >= 2)
				{
					Out.FireReal += Real;
					++FireFrames;
					for (const Vec& F : Alight)
					{
						double X = 0.0, Y = 0.0;
						if (std::hypot(F.X - Shot.Look.X, F.Y - Shot.Look.Y) > AirDesk::BombEye::BurnNearM) continue;
						++FiresAsked;
						FiresIn += InPicture(Shot.Eye, Shot.Look, Shot.Lens, F, X, Y) ? 1 : 0;
						FiresSeen += Seen(Shot.Eye, F) ? 1 : 0;
					}
				}
				const Vec Face = (Shot.Look - Shot.Eye) * (1.0 / std::max(1.0, Len(Shot.Look - Shot.Eye)));
				if (bWas && !Shot.bCut)
				{
					Pan = std::max(Pan, std::acos(std::clamp(Face.Dot(FaceWas), -1.0, 1.0)) * 180.0 / Pi / Real);
					// (a jump: this frame's step against the last one's, each by the air seconds it took)
					const double Dt = Run * Scale;
					if (RunWas > 1e-9 && Dt > 1e-9) Jump = std::max(Jump, Len((Shot.Eye - Was) * (1.0 / Dt) - (Was - WasWas) * (1.0 / RunWas)));
				}
				if (!bWas || Shot.bCut) { WasWas = Shot.Eye; RunWas = 0.0; } else { WasWas = Was; RunWas = Run * Scale; }
				Was = Shot.Eye;
				FaceWas = Face;
				bWas = true;
				LensLast = Shot.Lens;
				if (Csv.is_open()) Csv << RealNow << "," << Air << "," << Shot.Eye.X << "," << Shot.Eye.Y << "," << Shot.Eye.Z << "," << Shot.Look.X << "," << Shot.Look.Y << "," << Shot.Look.Z << "," << Shot.Lens << "," << Fast;
				if (Csv.is_open())
				{
					for (const AirShow::Thing& B : Show.Things())
						if (B.Kind == AirShow::ThingKind::Bomb && !B.bTorpedo) Csv << "," << B.At.X << "," << B.At.Y << "," << B.At.Z << "," << B.Vel.X << "," << B.Vel.Y << "," << B.Vel.Z;
					Csv << "\n";
				}
			}
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind != AirShow::FxKind::BombHit) continue;
				City.Struck(Air, E.At.X, E.At.Y, E.Size > 0.0 ? E.Size : 250.0, E.What == "water" ? "water" : Painter ? AirLand::BurstsOn(Painter->What(E.At.X, E.At.Y)) : "earth");
			}
			Show.Effects.clear();
			if (Eye.Over()) break;
		}
		Out.BurstReal = LastBurst - BurstFrom;
		Out.FallAir = Eye.EndAt - Eye.FallFrom;
		Out.EndAfter = RealNow - LastBurst;
		if (!bPrint) return;
		std::printf("%s at x%g: the fall %.0f real s (%.0f with the bombs, %.0f as they burst, %.0f after, fires in %.0f of them), %.1f air s\n", Rec.Key.c_str(), Speed, Out.FallReal, Out.ToBurst, Out.BurstReal, Out.EndAfter, Out.FireReal, Out.FallAir);
		if (Eye.FallFrom < 0.0) { Check(false, "a fall to watch", ""); return; }
		std::sort(Pixels.begin(), Pixels.end());
		Big = Pixels.empty() ? 0.0 : Pixels[Pixels.size() / 2];
		Check(Cuts == 1, "one shot from the first frame to the last", Said("%d cuts", Cuts));
		Check(StickIn >= With * 0.9, "with the bombs: at least three of the box's in the picture", Said("%d of %d frames", StickIn, With));
		Check(Big >= 100.0, "and the nearest a fifteenth of it long or more, not a speck", Said("%.0f points on 1440 in the middle frame", Big));
		Check(Clear >= ClearM, "no bomb through the eye", Said("nearest %.0f m", Clear));
		Check(Low >= LowM, "the eye well over the ground", Said("lowest %.0f m", Low));
		Check(Jump <= 25.0, "no jump in the eye's way", Said("its speed changes %.1f m/s at most from one frame to the next", Jump));
		Check(Pan <= 40.0, "no whip of the picture", Said("%.0f degrees a real second at most", Pan));
		Check(Bursts > 0 && BurstsIn >= Bursts * 0.8, "the bursts in the picture", Said("%d of %d, seen from %.0f m up, %.0f m off", BurstsIn, Bursts, EndHigh, EndOff));
		Check(BurstsSeen >= Bursts * 0.9, "and not behind the deck", Said("%d of %d", BurstsSeen, Bursts));
		Check(FastAtBurst <= 1.35, "the clock at the player's own pace as they burst", Said("%.2f times it at most", FastAtBurst));
		if (FireFrames > 0)
		{
			Check(FiresIn >= FiresAsked * 0.75 && FiresSeen >= FiresAsked * 0.9, "three fires of four in the picture or more, not behind the deck", Said("%d and %d of %d, the lens at %.0f degrees at the end", FiresIn, FiresSeen, FiresAsked, LensLast));
			Check(Eye.EndAt >= 0.0 && Out.FireReal >= 6.0, "and watched long enough to take hold", Said("%.1f real s", Out.FireReal));
		}
		Check(Lens[0] == 0.0 && std::fabs(Lens[1] - AirDesk::BombEye::RideStops) < 1e-9, "the lens opened as it goes down under a deck, and only there", Said("%.2f stops over it at most, %.2f under it at least", Lens[0], Lens[1]));
		if (Speed == 1.0) Check(Out.FallReal <= 48.0, "all of it in less than fifty real seconds", Said("%.0f", Out.FallReal));
		Check(MostFast <= 3.0 * Rec.Board.High.FallsLonger() + 0.001, "never more than three times his pace, and from higher up by so much more as the fall is longer", Said("%.2f", MostFast));
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source") return Source(Argv[2]);
	if (Argc < 3) { std::fprintf(stderr, "usage: air_bomb_ride_test <towns.json> [--high|--mixed] <recording.json> ... | --source <Source/TheaterCommand>\n"); return 2; }
	std::string Towns;
	if (!ReadText(Argv[1], Towns)) { std::fprintf(stderr, "cannot read %s\n", Argv[1]); return 2; }
	Asked = std::string(Argv[2]) == "--high" ? AirHeights::Level::High : std::string(Argv[2]) == "--mixed" ? AirHeights::Level::Mixed : AirHeights::Level::Rules;
	const int From = Asked != AirHeights::Level::Rules ? 3 : 2;
	for (int I = From; I < Argc; ++I)
	{
		Played Before, Now, Quick;
		Play(Argv[I], Towns, false, 1.0, false, Before);
		Play(Argv[I], Towns, true, 1.0, true, Now);
		Check(Now.FallReal < Before.FallReal, "shorter than it was, and more of it to see", Said("%.0f real s, it was %.0f", Now.FallReal, Before.FallReal));
		if (I == From) Play(Argv[I], Towns, true, 4.0, true, Quick);
	}
	std::printf("%s\n", Failures ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failures ? 1 : 0;
}
