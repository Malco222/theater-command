// The opening shot that holds the raid and the fall that meets its time (release 2 pass 4, 22 December 2026; AIR-SCENE.md
// item 114), and the round that shows its strike: faults the three shipped recordings never show, over raids of other
// kinds and sizes. Flown with the rows as they ship.
//
//   air_shots_test <recording.json> ...            the checks, over each
//   air_shots_test <recording.json>@<dice> ...     flown on those dice instead of its own: the rounds and their strikes alone
//   air_shots_test --table <recording.json> ...    the opening shot's measures alone, at the raid's own size and others
//   air_shots_test --falls <recording.json> ...    the falls' measures alone
//   air_shots_test --rounds <recording.json> ...   the rounds ended on an aircraft with no strike, on four sets of dice

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"
#include "Battle/ShipGuns.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace
{
	int Bad = 0;
	constexpr double Pi = 3.14159265358979;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Detail.c_str());
		if (!bOk) ++Bad;
	}

	bool Read(const std::string& Path, AirFeed::Recording& Rec)
	{
		std::ifstream In(Path, std::ios::binary);
		const std::string Text((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		std::string Error;
		if (!In || !AirFeed::ReadRecording(Text, Rec, Error) || Rec.Views.empty())
		{
			std::fprintf(stderr, "cannot read %s: %s\n", Path.c_str(), Error.c_str());
			return false;
		}
		return true;
	}

	/** The rows as they ship (Release2Ship.cpp's air rows the flight core reads). */
	void Rows(AirShow::Show& S)
	{
		S.SetFlakHits(true);
		S.SetFallLooks(true);
		S.SetBoxApart(true);
		S.SetShipFlak(true);
		S.SetGunTrue(true);
		S.SetHitRun(true);
		S.SetGoHome(true);
		S.SetTightBox(true);
		S.SetBoxClose(true);
		S.SetStragFall(true);
		S.SetEscortOver(true);
		S.SetBombRun(true);
	}

	/** The opening's shot of the raid, as the scene plays it: a frame every thirtieth of a second, the picture 2881 by
	 * 1786 with the flyover's bars over its top and bottom 195 rows (air_show_test's own measure). */
	struct Opening
	{
		int Raid = 0, Shown = 0, Held = 0;          // the raid's aircraft at the shot's picture (3 s in), and those in it
		double Least = 1.0, Near = 0.0, Far = 1e9;  // the least share in the picture after the first second; the nearest three's widths then
		int Left = 0, Right = 0, Over = 0, Under = 0;
		double Step = 0.0;                          // the most the eye moved in a frame, metres a second
		double Turned = 0.0;                        // and the most the look turned, degrees a second
		double Away = 0.0;                          // the eye from the middle of the raid at the picture, metres
		int Into = 0;                               // frames with an aircraft within 40 m of the eye
		int Cloud = 0;                              // frames with the eye in the day's cloud, or the cloud between it and the raid
		uint64_t Print = 1469598103934665603ull;    // every frame's eye and look, to the last bit
		std::string Model;
	};

	/** Size: the raid's aircraft drawn, laid as a formation of so many (0: as recorded). */
	Opening Open(AirFeed::Recording& Rec, int Size)
	{
		Opening Out;
		AirShow::Show Fly(Rec.Seed ? Rec.Seed : 238);
		Rows(Fly);
		AirFeed::Apply(Rec.Board, Fly);
		int Id = -1;
		{
			AirDesk::Flyover Ask;
			std::map<int, AirShow::Group> First;
			for (const AirShow::Group& G : Rec.Views.front().Groups) First[G.Id] = G;
			if (Ask.Begin(First, Rec.Board.TargetX, Rec.Board.TargetY)) Id = Ask.RaidGroup();
		}
		size_t Taken = 0;
		auto Take = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			std::vector<AirShow::Group> Groups = F.Groups;
			for (AirShow::Group& G : Groups)
				if (Size > 0 && G.Id == Id) { G.Figures = G.Figures0 = Size; G.N = Size * std::max(1, G.Per); }
			Fly.Take(F.Head.T, Groups, F.Events, F.Ships);
		};
		Take();
		if (Taken < Rec.Views.size()) Take();
		double T = Rec.Views.front().Head.T;
		Fly.Advance(T);
		AirDesk::Flyover Flyover;
		if (!Flyover.Begin(Fly.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, Rec.Board.PlaceKind == "harbour")) return Out;
		Out.Raid = Flyover.RaidGroup();
		const double Focal = 1440.5 / std::tan(AirDesk::Flyover::Lens * 0.5 * Pi / 180.0), Frame = 1.0 / 30.0;
		AirShow::Vec LastEye, LastWay;
		bool bPictured = false;
		for (int N = 0; N * Frame < AirDesk::Flyover::RaidLong - 1e-6; ++N)
		{
			const double RT = N * Frame;
			T += Frame / std::max(Rec.Board.Scale, 0.1);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) Take();
			Fly.Advance(T);
			const AirDesk::Flyover::Shot Shot = Flyover.At(RT, Fly.Groups(), Fly.Planes());
			for (const double Each : { Shot.Eye.X, Shot.Eye.Y, Shot.Eye.Z, Shot.Look.X, Shot.Look.Y, Shot.Look.Z })
			{
				uint64_t Bits = 0;
				std::memcpy(&Bits, &Each, sizeof Bits);
				Out.Print = (Out.Print ^ Bits) * 1099511628211ull;
			}
			const AirShow::Vec Fw = (Shot.Look - Shot.Eye).Unit();
			const AirShow::Vec Rt = AirShow::Vec(Fw.Y, -Fw.X, 0.0).Unit();
			const AirShow::Vec Hi(Rt.Y * Fw.Z - Rt.Z * Fw.Y, Rt.Z * Fw.X - Rt.X * Fw.Z, Rt.X * Fw.Y - Rt.Y * Fw.X);
			if (N > 0)
			{
				Out.Step = std::max(Out.Step, (Shot.Eye - LastEye).Length() / Frame);
				Out.Turned = std::max(Out.Turned, std::acos(std::clamp(Fw.Dot(LastWay), -1.0, 1.0)) * 180.0 / Pi / Frame);
			}
			LastEye = Shot.Eye;
			LastWay = Fw;
			const AirSky::Day& Day = Rec.Board.Cloud;
			const auto Raid = Fly.Groups().find(Out.Raid);
			if (Day.Cover != 0.0 && Day.Top > Day.Base && Raid != Fly.Groups().end() && Shot.Eye.Z > Day.Base && Raid->second.Alt < Day.Top) ++Out.Cloud;
			int Shown = 0, Held = 0, Side[4] = {};
			std::vector<double> Widths;
			AirShow::Vec Mid;
			for (const AirShow::PlaneOut& P : Fly.Planes())
			{
				if (!P.bShown) continue;
				const AirShow::Vec D = P.At - Shot.Eye;
				if (D.Length() < 40.0) ++Out.Into;
				if (P.Group != Out.Raid || P.bFalling) continue;
				++Shown;
				Mid = Mid + P.At;
				Out.Model = P.Model;
				const double Z = std::max(D.Dot(Fw), 1e-3), X = 1440.5 + Focal * D.Dot(Rt) / Z, Y = 893.0 - Focal * D.Dot(Hi) / Z;
				if (Z > 1.0 && X >= 0.0 && X < 2881.0 && Y >= 195.0 && Y < 1591.0)
				{
					++Held;
					Widths.push_back(P.Span * Focal / Z);
				}
				else if (X < 0.0) ++Side[0];
				else if (X >= 2881.0) ++Side[1];
				else if (Y < 195.0) ++Side[2];
				else ++Side[3];
			}
			if (RT > 1.0 && Shown > 0) Out.Least = std::min(Out.Least, static_cast<double>(Held) / Shown);
			if (!bPictured && RT + 1e-9 >= 3.0)
			{
				bPictured = true;
				Out.Shown = Shown;
				Out.Held = Held;
				Out.Left = Side[0]; Out.Right = Side[1]; Out.Over = Side[2]; Out.Under = Side[3];
				if (Shown > 0) Out.Away = (Mid * (1.0 / Shown) - Shot.Eye).Length();
				std::sort(Widths.rbegin(), Widths.rend());
				for (size_t K = 0; K < 3 && K < Widths.size(); ++K) { Out.Near = std::max(Out.Near, Widths[K]); Out.Far = std::min(Out.Far, Widths[K]); }
				if (Widths.size() < 3) Out.Far = 0.0;
			}
		}
		return Out;
	}

	std::string Said(const Opening& O)
	{
		char Line[320];
		std::snprintf(Line, sizeof Line, "%-12s %3d of %3d in the picture (least %2.0f%%), nearest three %3.0f to %3.0f px, eye %4.0f m off; out: left %d right %d over %d under %d; eye %3.0f m/s, look %4.1f deg/s, near misses %d, in cloud %d; the shot %016llx",
			O.Model.c_str(), O.Held, O.Shown, O.Least * 100.0, O.Far, O.Near, O.Away, O.Left, O.Right, O.Over, O.Under, O.Step, O.Turned, O.Into, O.Cloud, static_cast<unsigned long long>(O.Print));
		return Line;
	}

	/** Every fall of a recording, flown by the core alone at 60 frames a second. */
	struct Falls
	{
		AirShow::Checks Is;
		double Steepest = 0.0; // the most degrees down of a bomber falling
		// Every round of an aircraft's guns that ends on an aircraft (in its airframe or within 0.75 m of it), and those
		// with no strike drawn on that aircraft within a fifth of a second (air_show_test's own measure).
		long Ends = 0, Bare = 0;
	};

	Falls Fall(AirFeed::Recording& Rec, uint64_t Dice = 0)
	{
		Falls Out;
		struct Round { AirShow::Vec From, Vel; double Born = 0.0, End = 0.0, Drag = 0.0, Drop = 0.0; };
		struct Ended { int Plane = 0; double At = 0.0; };
		std::vector<Round> Flying;
		std::vector<Ended> Ends;
		std::map<int, std::vector<double>> Struck;
		std::map<int, AirShow::Vec> WasAt;
		std::map<std::string, AirShow::Shape> Shapes;
		double WasAir = 0.0;
		AirShow::Show Show(Dice ? Dice : Rec.Seed ? Rec.Seed : 238);
		Rows(Show);
		AirFeed::Apply(Rec.Board, Show);
		Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		// (the board's land and the day's cloud, as the scene lays them)
		const AirGround::BoardLand Land(Rec.Board.Land);
		const bool bLand = Rec.Board.StageKey.empty() && !Land.IsEmpty();
		AirSky::Placing Here = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
		if (bLand)
		{
			Show.Ground = [&Land](double X, double Y) { return Land.At(X, Y); };
			Here.Ground = Show.Ground;
			Here.GroundTop = AirGround::BoardLand::LandHigh;
		}
		const AirSky::Field Sky = AirSky::Lay(Rec.Board.Cloud, Here);
		Show.CloudTop = Sky.DeckTop;
		if (Sky.DeckTop > 0.0)
		{
			Show.DeckAt = [&Sky](double X, double Y)
			{
				AirShow::DeckSpan Span;
				Span.Hide = Sky.DeckAt(X, Y, &Span.Foot);
				return Span;
			};
			Show.DeckReach = AirSky::Reach * 5.0 / 6.0;
		}
		size_t Taken = 0;
		double T = Rec.Views.front().Head.T;
		const double End = Rec.Views.back().Head.T + 5.0, Frame = 1.0 / 60.0;
		while (T < End)
		{
			while (Taken < Rec.Views.size() && (Taken < 2 || Rec.Views[Taken - 1].Head.T <= T + 1e-9))
			{
				const AirFeed::Frame& F = Rec.Views[Taken++];
				Show.Take(F.Head.T, F.Groups, F.Events, F.Ships);
			}
			T += Frame / std::max(Rec.Board.Scale, 0.1);
			Show.Advance(T);
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (!P.bFalling || P.bFighter || !P.bShown) continue;
				Out.Steepest = std::max(Out.Steepest, -P.Pitch);
			}
			const double Air = Show.AirNow();
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind == AirShow::FxKind::Hit && E.Key > 0 && E.Text == "air") Struck[E.Key].push_back(Air);
				if (E.Kind != AirShow::FxKind::Gun || E.Tof <= 0.0 || ShipGuns::IsStream(E.Key)) continue;
				auto Row = Show.Rounds.find(E.What);
				if (Row == Show.Rounds.end()) Row = Show.Rounds.find("hmg");
				Round R;
				R.From = E.At;
				R.Vel = (E.Aim - E.At).Unit() * (E.Mv > 0.0 ? E.Mv : 870.0) + E.Vel;
				R.Born = Air;
				R.End = E.Tof;
				if (Row != Show.Rounds.end()) { R.Drag = Row->second.Drag; R.Drop = Row->second.Drop; R.End = std::min(R.End, Row->second.Life); }
				Flying.push_back(R);
			}
			for (size_t K = 0; K < Flying.size();)
			{
				const Round R = Flying[K];
				if (Air < R.Born + R.End) { ++K; continue; }
				Flying[K] = Flying.back();
				Flying.pop_back();
				const AirShow::Vec Stop = AirShow::RoundAt(R.From, R.Vel, R.End, R.Drag, R.Drop);
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (!P.bShown || (P.At - Stop).Length() > P.Span + 6.0) continue;
					// (the aircraft where it was when the round was there, between the last frame's place and this one's)
					const auto Was = WasAt.find(P.Key);
					const double Back = Was == WasAt.end() || Air - WasAir < 1e-9 ? 0.0 : (Air - R.Born - R.End) / (Air - WasAir);
					const AirShow::Vec Then = Was == WasAt.end() ? P.At : P.At - (P.At - Was->second) * Back;
					const double H = P.Heading * Pi / 180.0, G = P.Pitch * Pi / 180.0, B = P.Bank * Pi / 180.0;
					const AirShow::Vec F(std::sin(H) * std::cos(G), std::cos(H) * std::cos(G), std::sin(G)), R0(std::cos(H), -std::sin(H), 0.0), U0 = R0.Cross(F);
					const AirShow::Vec Rt = R0 * std::cos(B) - U0 * std::sin(B), Up = U0 * std::cos(B) + R0 * std::sin(B), D = Stop - Then;
					auto Its = Shapes.find(P.Model);
					if (Its == Shapes.end()) Its = Shapes.emplace(P.Model, AirShow::ShapeOf(P.Model, P.bFighter)).first;
					if (!AirShow::InAirframe(Its->second, AirShow::Vec(D.Dot(F), D.Dot(Rt), D.Dot(Up)), 0.75)) continue;
					Ends.push_back({ P.Key, R.Born + R.End });
					break;
				}
			}
			for (const AirShow::PlaneOut& P : Show.Planes()) WasAt[P.Key] = P.At;
			WasAir = Air;
			Show.Effects.clear();
		}
		for (const Ended& Each : Ends)
		{
			bool bDrawn = false;
			for (const double At : Struck[Each.Plane]) bDrawn = bDrawn || std::fabs(At - Each.At) <= 0.2;
			++Out.Ends;
			Out.Bare += bDrawn ? 0 : 1;
		}
		Out.Is = Show.Checked();
		return Out;
	}
}

int main(int Argc, char** Argv)
{
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	const std::string What = Argc > 1 ? Argv[1] : "";
	if (What == "--table" || What == "--falls" || What == "--rounds")
	{
		for (int K = 2; K < Argc; ++K)
		{
			AirFeed::Recording Rec;
			if (!Read(Argv[K], Rec)) return 2;
			std::printf("%s\n", Argv[K]);
			if (What == "--rounds")
			{
				for (uint64_t Dice = 1; Dice <= 4; ++Dice)
				{
					const Falls F = Fall(Rec, Dice);
					std::printf("  dice %d: %ld of %ld\n", static_cast<int>(Dice), F.Bare, F.Ends);
				}
			}
			else if (What == "--table")
			{
				for (const int Size : { 0, 12, 24, 36, 48, 60, 72, 100, 150, 200 }) std::printf("  %3d: %s\n", Size, Said(Open(Rec, Size)).c_str());
			}
			else
			{
				const Falls F = Fall(Rec);
				const AirShow::Checks& Is = F.Is;
				std::printf("  falls %d: %d on time, %d off, worst %.1f s; %d low, %d as long as she takes; steepest bomber %.0f degrees; %ld of %ld rounds ended on an aircraft with no strike\n", Is.Falls, Is.FallsOnTime, Is.FallsOffTime, Is.MostOffTime, Is.FallsLow, Is.FallsTrue, F.Steepest, F.Bare, F.Ends);
			}
		}
		return 0;
	}
	if (Argc < 2)
	{
		std::fprintf(stderr, "usage: air_shots_test [--table | --falls | --rounds] <recording.json>[@dice] ...\n");
		return 2;
	}
	for (int K = 1; K < Argc; ++K)
	{
		std::string Path = Argv[K];
		const size_t Cut = Path.rfind('@');
		const uint64_t Dice = Cut == std::string::npos ? 0 : static_cast<uint64_t>(std::atoll(Path.c_str() + Cut + 1));
		if (Cut != std::string::npos) Path.resize(Cut);
		AirFeed::Recording Rec;
		if (!Read(Path, Rec)) return 2;
		std::printf("%s\n", Argv[K]);
		char Line[200];
		if (Dice)
		{
			const Falls F = Fall(Rec, Dice);
			std::snprintf(Line, sizeof Line, "%ld of %ld ended on one with no strike drawn, on dice %s", F.Bare, F.Ends, Argv[K] + Cut + 1);
			Check(F.Ends > 0 && F.Bare == 0, "every round that ends on an aircraft shows its strike", Line);
			continue;
		}
		// (as recorded, then its biggest formation laid as so many: the biggest a campaign's raids have drawn is 60)
		for (const int Size : { 0, 12, 24, 36, 48, 60 })
		{
			const Opening O = Open(Rec, Size);
			const std::string Who = Size > 0 ? "laid as " + std::to_string(Size) : std::string("as recorded");
			Check(O.Shown > 0 && O.Held * 4 >= O.Shown * 3 && O.Least >= 0.7, "the opening's shot of the raid holds three quarters of it, " + Who, Said(O));
			Check(O.Far >= 50.0 && O.Step <= 250.0 && O.Turned <= 12.0 && O.Into == 0,
			      "its nearest three 50 pixels wide or more, the eye gliding, no aircraft within 40 m of it, " + Who, Said(O));
		}
		const Falls F = Fall(Rec);
		std::snprintf(Line, sizeof Line, "%d on time, %d off, worst %.1f s; steepest bomber %.0f degrees", F.Is.FallsOnTime, F.Is.FallsOffTime, F.Is.MostOffTime, F.Steepest);
		Check(F.Is.FallsOffTime <= std::max(1, (F.Is.FallsOnTime + F.Is.FallsOffTime) / 20), "falls strike when the battle says, 1 in 20 may miss", Line);
		Check(F.Steepest < 90.0, "no bomber falls past the vertical", Line);
		std::snprintf(Line, sizeof Line, "%ld of %ld ended on one with no strike drawn", F.Bare, F.Ends);
		Check(F.Ends > 0 && F.Bare == 0, "every round that ends on an aircraft shows its strike", Line);
	}
	std::printf("%d failed\n", Bad);
	return Bad == 0 ? 0 : 1;
}
