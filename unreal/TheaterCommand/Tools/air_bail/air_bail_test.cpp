// Crews who bail out (release 2, 25 December 2026; AirShow::Show::SetBail, Battle/AirBail.h, AIR-SCENE.md item 176).
// Brian, 25 December: "remember parachutes and realistic graphics if they can bail out". The battle says how many get out
// of an aircraft and when each canopy opens; the show has a man leave her for each, fall, open on that moment, drift and
// come down. This flies recorded battles at the player's pace with it off and on and holds:
//
// B1 off, a show never told of it and one told it is off are the same in every aircraft, effect and small thing;
// B2 on, every aircraft, every effect but the parachutes' sound, every bomb and piece goes as before: the show's dice are
//    thrown as they were;
// B3 as many men are seen as the battle lets out, never more, and one is left out only where she is in the ground or the
//    sea too soon; every canopy is full on the battle's moment, to a frame; no man comes down without one;
// B4 he leaves her outside of her, and comes clear of her wing and tail;
// B5 he falls and drifts as a man does: under 95 m/s when her speed is off him (2.5 s), 6 to 11 under his canopy,
//    no more than 11 g; the same at 15 frames a second as at 120, to 3 m;
// B6 what is drawn: every number a number, every facing a metre long, no triangle over the makings' limits, his silk as
//    long from crown to hem at every stage of its opening, and fewer triangles the farther he is;
// B7 the Unreal side's lines, read from their source.
//
//   air_bail_test <Source/TheaterCommand> <recording.json> ...

#include "Battle/AirBail.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{
	using AirShow::Vec;
	/** The player's own pace (the row airRealPace). */
	const double Pace = 0.5;

	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Detail.c_str());
		if (!bOk) ++Bad;
	}

	std::string Say(const char* Form, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Line[320];
		std::snprintf(Line, sizeof Line, Form, A, B, C, D);
		return Line;
	}

	bool ReadText(const std::string& Path, std::string& Text)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		Text.assign((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		return true;
	}

	size_t Count(const std::string& In, const std::string& What)
	{
		size_t N = 0;
		for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + What.size())) ++N;
		return N;
	}

	struct Hash
	{
		std::uint64_t H = 1469598103934665603ull;
		void Take(double V)
		{
			unsigned char Bytes[sizeof V];
			std::memcpy(Bytes, &V, sizeof V);
			for (const unsigned char B : Bytes) H = (H ^ B) * 1099511628211ull;
		}
		void Take(const std::string& S) { for (const char C : S) H = (H ^ static_cast<unsigned char>(C)) * 1099511628211ull; }
	};

	/** A place in an aircraft's own frame (X forward, Y right, Z up), from how she is drawn. */
	Vec InHers(const AirShow::PlaneOut& P, const Vec& At)
	{
		const double Deg = 3.14159265358979 / 180.0, H = P.Heading * Deg, G = P.Pitch * Deg, B = P.Bank * Deg;
		const Vec F(std::sin(H) * std::cos(G), std::cos(H) * std::cos(G), std::sin(G)), R0(std::cos(H), -std::sin(H), 0.0), U0 = R0.Cross(F);
		const Vec R = R0 * std::cos(B) - U0 * std::sin(B), U = U0 * std::cos(B) + R0 * std::sin(B), D = At - P.At;
		return Vec(D.Dot(F), D.Dot(R), D.Dot(U));
	}

	/** How far a place is from a box about her middle (0: in it). */
	double FromBox(const Vec& P, const Vec& Low, const Vec& High)
	{
		const Vec D(std::max({ Low.X - P.X, 0.0, P.X - High.X }), std::max({ Low.Y - P.Y, 0.0, P.Y - High.Y }), std::max({ Low.Z - P.Z, 0.0, P.Z - High.Z }));
		return D.Length();
	}

	struct Seen
	{
		std::string Model;
		AirBail::Way By = AirBail::Way::Side;
		double FirstAt = 0.0, OpenedAt = -1.0, DownAt = -1.0, LastAge = 0.0, Clear = 1e9, Fastest = 0.0, MostG = 0.0;
		double SinkLow = 1e9, SinkHigh = 0.0;
		Vec Was, WasVel;
		bool bWas = false, bNoCanopyDown = false;
		std::vector<std::pair<double, Vec>> Way; // his age and where he was from where he let go
	};

	struct Flown
	{
		Hash Flight, Others, Things, All;
		AirShow::Checks C;
		int Told = 0;                   // parachutes the battle told of, of losses that had an aircraft
		std::map<std::pair<int, int>, Seen> Men;
		std::vector<double> Wanted;     // the air time each canopy was to open
		std::vector<double> Opened;
		int MostHanging = 0;
		std::map<std::pair<int, int>, AirShow::Thing> Some; // men to draw
	};

	enum class As { Untold, Off, On };

	Flown Fly(const AirFeed::Recording& Rec, As How, double Fps)
	{
		Flown Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBoxKeep(true);
		Show.SetNoStall(true);
		Show.SetGunTrue(true);
		Show.SetHitRun(true);
		Show.SetGoHome(true);
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetStragFall(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		Show.SetBoxApart(true);
		Show.SetFlakHits(true);
		Show.SetFallLooks(true);
		Show.SetShipFlak(true);
		Show.SetPressOn(true);
		Show.SetPassFire(true);
		Show.SetEngineOut(true);
		Show.SetEngineSpent(true);
		if (How != As::Untold) Show.SetBail(How == As::On);
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		Show.Eye = Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		size_t Taken = 0;
		auto Next = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			for (const auto& Ev : F.Events) if (Ev.What == "air:lost" && Ev.Models > 0) Out.Told += Ev.Chutes;
		};
		Next();
		const double Scale = std::max(0.1, Rec.Board.Scale), Real = 1.0 / Fps, Step = Real * Pace / Scale;
		double T = Rec.Views.front().Head.T;
		const double End = Rec.Views.back().Head.T;
		double First = 1e18;
		for (const AirFeed::Frame& F : Rec.Views)
			for (const auto& Ev : F.Events)
				if (Ev.What == "air:lost" || Ev.What == "air:hit") First = std::min(First, F.Head.T);
		std::map<int, AirShow::Shape> Shapes;
		std::map<int, AirShow::PlaneOut> PlaneWas;
		while (T < End - 1e-9)
		{
			T = std::min(End, T + (T < First - 5.0 ? 10.0 / 30.0 / Scale : Step));
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) Next();
			const double Before = Show.AirNow();
			Show.Advance(T);
			const double Air = Show.AirNow(), Dt = Air - Before;
			std::map<int, const AirShow::PlaneOut*> Planes;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				Planes[P.Key] = &P;
				for (const double V : { static_cast<double>(P.Key), P.At.X, P.At.Y, P.At.Z, P.Heading, P.Pitch, P.Bank, P.bFalling ? 1.0 : 0.0 }) { Out.Flight.Take(V); Out.All.Take(V); }
			}
			for (const AirShow::Fx& E : Show.Effects)
			{
				Hash One;
				for (const double V : { static_cast<double>(E.Kind), static_cast<double>(E.Key), E.At.X, E.At.Y, E.At.Z, E.Tof, E.Size }) One.Take(V);
				One.Take(E.What);
				Out.All.Take(static_cast<double>(One.H >> 12));
				if (!(E.Kind == AirShow::FxKind::Sound && E.What == "parachute_open")) Out.Others.Take(static_cast<double>(One.H >> 12));
			}
			Show.Effects.clear();
			int Hanging = 0;
			for (const AirShow::Thing& Th : Show.Things())
			{
				for (const double V : { Th.At.X, Th.At.Y, Th.At.Z, Th.Vel.X, Th.Age, Th.bOpen ? 1.0 : 0.0 })
				{
					Out.All.Take(V);
					if (Th.Kind != AirShow::ThingKind::Chute) Out.Things.Take(V);
				}
				if (Th.Kind != AirShow::ThingKind::Chute || !Th.Man.bOn) continue;
				Hanging += Th.bOpen && Th.Man.Down < 0.0 ? 1 : 0;
				const std::pair<int, int> Who(Th.Man.From, Th.Man.Nth);
				Seen& M = Out.Men[Who];
				if (M.LastAge <= 0.0)
				{
					M.FirstAt = Air - Th.Age;
					M.By = Th.Man.By;
					Out.Some[Who] = Th;
				}
				M.LastAge = Th.Age;
				if (Th.bOpen && M.OpenedAt < 0.0) { M.OpenedAt = Air; Out.Opened.push_back(Air - (M.FirstAt + Th.Man.Opens)); }
				if (Th.Man.Down >= 0.0) { if (M.DownAt < 0.0) M.DownAt = Air; M.bNoCanopyDown |= !Th.bOpen; continue; }
				if (Th.Man.bHeld) continue;
				if (M.Way.empty()) M.Was = Th.At;
				M.Way.emplace_back(Th.Age - Th.Man.Opens, Th.At - M.Was);
				M.Fastest = std::max(M.Fastest, Th.Vel.Length() - (Th.Age - Th.Man.Left < 2.5 ? 1000.0 : 0.0));
				if (M.bWas && Dt > 0.0 && Dt < 0.05) M.MostG = std::max(M.MostG, ((Th.Vel - M.WasVel) * (1.0 / Dt)).Length() / 9.81);
				M.WasVel = Th.Vel;
				M.bWas = true;
				if (Th.Age > Th.Man.Opens + 8.0) { M.SinkLow = std::min(M.SinkLow, -Th.Vel.Z); M.SinkHigh = std::max(M.SinkHigh, -Th.Vel.Z); }
				const auto Her = Planes.find(Th.Man.From);
				const double Since = Th.Age - Th.Man.Left;
				if (Her != Planes.end() && Since > 0.0 && Since < 2.5 && Her->second->bShown)
				{
					const AirShow::PlaneOut& P = *Her->second;
					if (!Shapes.count(P.Key)) Shapes[P.Key] = AirShow::ShapeOf(P.Model, P.bFighter);
					const AirShow::Shape& Sh = Shapes[P.Key];
					M.Model = P.Model;
					const Vec L = InHers(P, Th.At);
					// Her tail's planes, her fin, and her wing once he is behind the way he came out.
					const double Tail = FromBox(L, Vec(-Sh.Long * 0.5, -Sh.Span * 0.17, -0.1), Vec(-Sh.Long * 0.38, Sh.Span * 0.17, 0.5));
					const double Fin = FromBox(L, Vec(-Sh.Long * 0.5, -0.1, 0.0), Vec(-Sh.Long * 0.36, 0.1, Sh.Long * 0.17));
					// (the tail gunner's own hatch is under her tail: from when he is out of it)
					if (Th.Man.By != AirBail::Way::Tail || Since > 0.3) M.Clear = std::min(M.Clear, std::min(Tail, Fin));
				}
			}
			Out.MostHanging = std::max(Out.MostHanging, Hanging);
		}
		Out.C = Show.Checked();
		return Out;
	}

	const char* Name(AirBail::Way W)
	{
		static const char* const Names[] = { "over the side", "nose hatch", "bomb bay", "side door", "tail hatch", "floor hatch" };
		return Names[static_cast<int>(W)];
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3) { std::fprintf(stderr, "usage: air_bail_test <Source/TheaterCommand> <recording.json> ...\n"); return 2; }
	const std::string Src = Argv[1];
	for (int K = 2; K < Argc; ++K)
	{
		AirFeed::Recording Rec;
		std::string Text, Error;
		if (!ReadText(Argv[K], Text) || !AirFeed::ReadRecording(Text, Rec, Error)) { std::printf("FAIL %s: %s\n", Argv[K], Error.c_str()); return 1; }
		std::printf("%s\n", Argv[K]);
		const Flown On = Fly(Rec, As::On, 30.0), Off = Fly(Rec, As::Off, 30.0);
		if (K == 2)
		{
			const Flown Untold = Fly(Rec, As::Untold, 30.0);
			Check(Untold.All.H == Off.All.H, "B1 off, as a show never told of it", Say("%.0f men", static_cast<double>(Off.Men.size())));
		}
		Check(On.Flight.H == Off.Flight.H, "B2 every aircraft flies as before", Say("%.0f falls", On.C.Falls));
		Check(On.Others.H == Off.Others.H, "B2 every effect but the parachutes' sound as before", "");
		Check(On.Things.H == Off.Things.H, "B2 every bomb and piece as before", "");
		const int Men = static_cast<int>(On.Men.size());
		Check(Men + On.C.BailsNone == On.C.BailsOut + On.C.BailsNone && Men <= On.Told, "B3 never more men than the battle lets out", Say("%.0f of %.0f told, %.0f not shown (too low), %.0f sooner for it", Men, On.Told, On.C.BailsNone, On.C.BailsLow));
		Check(Men >= On.Told * 8 / 10, "B3 and nearly all of them", Say("%.0f of %.0f; before %.0f", Men, On.Told, Off.C.Chutes));
		double Late = 0.0;
		for (const double D : On.Opened) Late = std::max(Late, std::fabs(D));
		Check(On.C.ChutesOffTime == 0 && Late < 1.0 / 30.0 * Pace + 1e-3, "B3 each canopy full on its moment", Say("%.0f opened, %.3f air s off at most, %.0f late", static_cast<double>(On.Opened.size()), Late, On.C.ChutesOffTime));
		int NoSilk = 0, Vanished = 0;
		double Clear = 1e9, Fast = 0.0, MostG = 0.0, Low = 1e9, High = 0.0;
		std::string Closest;
		std::map<std::string, int> Ways;
		for (const auto& Pair : On.Men)
		{
			const Seen& M = Pair.second;
			NoSilk += M.bNoCanopyDown ? 1 : 0;
			Vanished += M.OpenedAt < 0.0 && M.LastAge > 6.0 ? 1 : 0;
			if (M.Clear < Clear) { Clear = M.Clear; Closest = M.Model + ", " + Name(M.By); }
			Fast = std::max(Fast, M.Fastest);
			MostG = std::max(MostG, M.MostG);
			Low = std::min(Low, M.SinkLow);
			High = std::max(High, M.SinkHigh);
			Ways[Name(M.By)]++;
		}
		std::string By;
		for (const auto& W : Ways) By += (By.empty() ? "" : ", ") + std::to_string(W.second) + " " + W.first;
		Check(NoSilk == 0 && Vanished == 0, "B3 nobody comes down without an open canopy", Say("%.0f, %.0f down on land, %.0f in the sea; at most %.0f in the air at once", NoSilk, On.C.BailsDown, On.C.BailsAtSea, On.MostHanging));
		std::printf("        by: %s\n", By.c_str());
		Check(Men == 0 || Clear > 0.7, "B4 clear of her tail", Say("%.2f m at the nearest", Clear) + " (" + Closest + ")");
		Check(Fast < 95.0 && MostG < 11.0, "B5 he falls as a man does", Say("%.0f m/s at the most, %.1f g", Fast, MostG));
		Check(Low > 5.5 && High < 11.5, "B5 and sinks as one under a canopy", Say("%.1f to %.1f m/s", Low, High));
	}

	// B5: the same way however the frames fall.
	{
		double Most = 0.0;
		for (uint32_t Own = 1; Own < 12; ++Own)
		{
			Vec End[2];
			for (int K = 0; K < 2; ++K)
			{
				AirBail::Man M;
				M.bOn = true;
				M.Own = Own;
				M.Opens = 3.6;
				Vec At(0.0, 0.0, 4500.0), Vel(110.0, 20.0, -30.0);
				const double Dt = K == 0 ? 1.0 / 30.0 : 1.0 / 240.0;
				double Age = 0.0;
				while (Age < 30.0 - 1e-9) { Age += Dt; AirBail::Step(M, At, Vel, Age, Dt, Vec(3.0, -2.0, 0.0)); }
				End[K] = At;
			}
			Most = std::max(Most, (End[0] - End[1]).Length());
		}
		Check(Most < 3.0, "B5 at 15 frames a second as at 120", Say("%.2f m apart after 30 air s", Most));
	}

	// B6: what is drawn.
	{
		size_t Nearest = 0, Triangles[5] = { 0, 0, 0, 0, 0 };
		int Wrong = 0, Short = 0;
		double Longest = 0.0;
		const double Aways[5] = { 30.0, 120.0, 400.0, 1200.0, 4000.0 };
		const Vec Sun = Vec(0.5, -0.5, 0.7).Unit();
		for (uint32_t Own = 1; Own < 7; ++Own)
		{
			for (int By = 0; By < 6; ++By)
			{
				for (int K = 0; K < 5; ++K)
				{
					AirBail::Man M;
					M.bOn = true;
					M.Own = Own;
					M.By = static_cast<AirBail::Way>(By);
					M.Wears = static_cast<AirBail::Dress>(By);
					M.bPilot = By == 0;
					M.Opens = 3.0;
					M.bPlate = true;
					Vec At(0.0, 0.0, 900.0), Vel(100.0, 0.0, -20.0);
					M.PlateAt = At;
					M.PlateVel = Vel;
					double Age = 0.0;
					bool bWas = false;
					Vec HarnessWas;
					while (Age < 170.0)
					{
						const double Dt = Age < 6.0 ? 0.05 : 3.0;
						Age += Dt;
						if (M.Down < 0.0)
						{
							AirBail::Step(M, At, Vel, Age, Dt, Vec(3.0, -2.0, 0.0));
							if (At.Z < 0.0) { M.Down = Age; M.bSea = (Own & 1) != 0; Vel = Vec(); }
						}
						AirBail::Mesh Mesh;
						AirBail::Draw(Mesh, M, At, Vel, Age, Aways[K], Sun, Vec(3.0, -2.0, 0.0));
						Triangles[K] = std::max(Triangles[K], Mesh.Triangles.size() / 3);
						if (Mesh.Facings.size() != Mesh.Points.size() || Mesh.Colours.size() != Mesh.Points.size() || Mesh.Outward.size() * 3 != Mesh.Triangles.size()) ++Wrong;
						for (size_t P = 0; P < Mesh.Points.size(); ++P)
						{
							const Vec& At_ = Mesh.Points[P];
							const Vec& C = Mesh.Colours[P];
							const double N = Mesh.Facings[P].Length();
							if (!(At_.Length() < (Age < 12.0 ? 400.0 : 14.0)) || !(std::fabs(N - 1.0) < 1e-6) || !(C.X >= 0.0 && C.X <= 1.0 && C.Y >= 0.0 && C.Y <= 1.0 && C.Z >= 0.0 && C.Z <= 1.0)) ++Wrong;
						}
						for (const int P : Mesh.Triangles) if (P < 0 || static_cast<size_t>(P) >= Mesh.Points.size()) ++Wrong;
						const AirBail::Stance S = AirBail::StanceAt(M, Vel, Age, Vec(3.0, -2.0, 0.0));
						// (his swing carries him, and never throws him about)
						if (bWas && Dt < 0.1 && (S.Harness - HarnessWas).Length() > 0.6) ++Short;
						HarnessWas = S.Harness;
						bWas = true;
					}
					Nearest = std::max(Nearest, Triangles[0]);
				}
			}
		}
		for (int K = 0; K <= 40; ++K)
		{
			double Wide[11], Under[11], Long = 0.0;
			AirBail::Outline(K / 40.0, 10, Wide, Under);
			for (int J = 1; J <= 10; ++J) Long += std::hypot(Wide[J] - Wide[J - 1], Under[J] - Under[J - 1]);
			Longest = std::max(Longest, std::fabs(Long - AirBail::SilkLong));
		}
		// (Its outside is outside all over: down a gore no piece faces the other way from the one above it. The silk under
		// the ball of air was once taken for its inside.)
		int Turned = 0, Pieces = 0;
		for (uint32_t Own = 1; Own < 7; ++Own)
		{
			for (double Age = 1.0; Age < 3.5; Age += 0.05)
			{
				AirBail::Man M;
				M.bOn = true;
				M.Own = Own;
				M.Opens = 3.0;
				const Vec Wind(3.0, -2.0, 0.0), Vel(40.0, 0.0, -30.0);
				const AirBail::Finish F = AirBail::FinishAt(30.0);
				AirBail::Mesh Silk;
				AirBail::DrawSilk(Silk, M, Age, AirBail::StanceAt(M, Vel, Age, Wind), F, Sun, Wind);
				if (AirBail::Filled(M, Age) <= -1.0) continue;
				// (a gore's piece of the crown is two triangles, the outer first; every other is four, the outer two first)
				const auto Faces = [&](int K, int J) { return Silk.Outward[static_cast<size_t>(K == 0 ? J * 2 : F.Round * 2 + ((K - 1) * F.Round + J) * 4)]; };
				for (int K = 1; K < F.Rings; ++K)
				{
					for (int J = 0; J < F.Round; ++J) { ++Pieces; if (Faces(K, J).Dot(Faces(K - 1, J)) < -0.2) ++Turned; }
				}
			}
		}
		Check(Pieces > 0 && Turned == 0, "B6 the silk's outside is outside all over as it fills", std::to_string(Turned) + " of " + std::to_string(Pieces) + " pieces turned over");
		Check(Wrong == 0, "B6 every point, facing and colour is one", std::to_string(Wrong) + " wrong");
		Check(Short == 0, "B6 he is never thrown from one place to another", std::to_string(Short) + " times");
		Check(Longest < 0.6, "B6 the silk keeps its length as it fills", Say("%.2f m off at most of %.2f", Longest, AirBail::SilkLong));
		Check(Triangles[0] < 6100 && Triangles[1] < 4200 && Triangles[2] < 1500 && Triangles[3] < 520 && Triangles[4] < 120, "B6 triangles by how far off he is",
			std::to_string(Triangles[0]) + " at 30 m, " + std::to_string(Triangles[1]) + " at 120, " + std::to_string(Triangles[2]) + " at 400, " + std::to_string(Triangles[3]) + " at 1,200, " + std::to_string(Triangles[4]) + " at 4,000");
	}

	// B7: the game's own lines.
	{
		std::string Battle, Radio;
		const bool bRead = ReadText(Src + "/Battle/AirBattle.cpp", Battle) && ReadText(Src + "/Battle/AirRadio.cpp", Radio);
		Check(bRead && Count(Battle, "Show.SetBail(!FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirOldChutes\"))") == 1, "B7 the air battle switches it on, but for -TheaterAirOldChutes", "");
		Check(bRead && Count(Battle, "AirBail::Draw(") == 1, "B7 and draws the men", "");
		Check(bRead && Count(Radio, "T.Man.From") >= 2, "B7 the crews' radio counts each man for the aircraft he left", "");
	}
	std::printf(Bad ? "%d FAILED\n" : "all right\n", Bad);
	return Bad ? 1 : 0;
}
