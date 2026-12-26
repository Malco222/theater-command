// The rough air a formation flies through, and what a shell bursting close by does to it (Battle/AirRough; AIR-SCENE.md item
// 204, the Battle rules card's row "flyRoughAir"; Brian, 25 and 26 December 2026: "make it realistic and cinimatic feeling",
// "make it more realistic, and dramatic battles").
//
// The law first, on made-up skies: what lifts one lifts the next as she comes to the same air; two neighbours never near
// each other by more than there is room for; a burst under a wing brings that wing up and throws her off it, and it is over in
// some seconds; one falling, on the ground or low has none, and none comes or goes at once; an effect of hers stays on her
// to the centimetre. Then every recorded battle given, played as the scene plays it: how much they ride, how steadily, how
// often a burst throws one, and how near any two are brought. With --source, the scene's hooks.
//
// Usage: air_rough_test <recording.json> ...
//        air_rough_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirRough.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Pi = 3.14159265358979323846;
	int Failed = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s: %s%s%s%s\n", bOk ? "pass" : "FAIL", What.c_str(), Detail.empty() ? "" : " (", Detail.c_str(), Detail.empty() ? "" : ")");
		Failed += bOk ? 0 : 1;
	}

	std::string Said(const char* How, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Line[240];
		std::snprintf(Line, sizeof Line, How, A, B, C, D);
		return Line;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Text;
		Text << In.rdbuf();
		Out = Text.str();
		return true;
	}

	double Nth(std::vector<double> Of, double Share)
	{
		if (Of.empty()) return 0.0;
		const size_t N = static_cast<size_t>(Share * static_cast<double>(Of.size() - 1));
		std::nth_element(Of.begin(), Of.begin() + static_cast<std::ptrdiff_t>(N), Of.end());
		return Of[N];
	}

	double Off(const AirRough::Rock& R) { return std::sqrt(R.Ahead * R.Ahead + R.Right * R.Right + R.Up * R.Up); }

	/** What is laid over one now (none: nothing). */
	AirRough::Rock Its(const AirRough& Rough, int Key)
	{
		const AirRough::Rock* const R = Rough.Of(Key);
		return R ? *R : AirRough::Rock();
	}

	// ---- The law ----
	constexpr double Goes = 75.0; // (metres a second, north)

	/** Bombers in line astern, 60 m apart, 5,000 m up, going north. */
	std::vector<AirShow::PlaneOut> Line(int N, double T, double Alt = 5000.0)
	{
		std::vector<AirShow::PlaneOut> All;
		for (int K = 0; K < N; ++K)
		{
			AirShow::PlaneOut P;
			P.Key = K + 1;
			P.bFighter = false;
			P.Span = 31.0;
			P.At = Vec(100.0, Goes * T - 60.0 * K, Alt);
			All.push_back(P);
		}
		return All;
	}

	void Law()
	{
		std::printf("the law\n");
		constexpr double Dt = 1.0 / 30.0;
		const auto Land = [](double, double) { return 0.0; };
		{
			// The same air lifts one after another: what the first had, the fifth has 240 m later.
			AirRough Rough;
			std::vector<std::vector<double>> Up(5);
			for (int F = 0; F < 3000; ++F)
			{
				const double T = F * Dt;
				Rough.Step(Line(5, T), {}, T, Land);
				for (int K = 0; K < 5; ++K) Up[static_cast<size_t>(K)].push_back(Its(Rough, K + 1).Up);
			}
			const size_t Late = static_cast<size_t>(std::lround(240.0 / Goes / Dt));
			double Same = 0.0, Once = 0.0, Most = 0.0, Mean = 0.0;
			int N = 0;
			for (size_t F = 600; F + Late < Up[0].size(); ++F, ++N)
			{
				Same = std::max(Same, std::fabs(Up[4][F + Late] - Up[0][F]));
				Once = std::max(Once, std::fabs(Up[4][F] - Up[0][F]));
				Most = std::max(Most, std::fabs(Up[0][F]));
				Mean += std::fabs(Up[0][F]);
			}
			Check(Same < 0.05 && Once > 0.4, "the gusts stand in the air: one lifts where the one before her has lifted", Said("the fifth 240 m behind the first: %.3f m apart at the same place, up to %.2f m at the same moment", Same, Once));
			Check(Most <= AirRough::HeaveMost && Mean / N > 0.2, "and they lift her by what can be seen, and no more", Said("%.2f m in the mean, %.2f at the most", Mean / N, Most));
		}
		{
			// A burst under her right wing: that wing comes up, she is thrown up and left, and it is over in some seconds.
			AirRough Plain, Struck;
			double Tipped = 0.0, Left = 0.0, Lifted = 0.0, After = 0.0, Jump = 0.0, WasBank = 0.0;
			for (int F = 0; F < 1200; ++F)
			{
				const double T = F * Dt;
				const auto Sky = Line(1, T);
				std::vector<AirShow::Fx> Fx;
				if (F == 600)
				{
					AirShow::Fx E;
					E.Kind = AirShow::FxKind::Flak;
					E.What = "heavy";
					E.At = Sky[0].At + Vec(18.0, 0.0, -14.0);
					Fx.push_back(E);
				}
				Plain.Step(Sky, {}, T, Land);
				Struck.Step(Sky, Fx, T, Land);
				const AirRough::Rock A = Its(Plain, 1), B = Its(Struck, 1);
				if (F < 600) continue;
				const double Bank = B.Bank - A.Bank;
				Tipped = std::min(Tipped, Bank);
				Left = std::min(Left, B.Right - A.Right);
				Lifted = std::max(Lifted, B.Up - A.Up);
				if (T - 20.0 > 6.0) After = std::max(After, std::fabs(Bank) + Off({ B.Ahead - A.Ahead, B.Right - A.Right, B.Up - A.Up, 0.0, 0.0, 0.0 }));
				if (F > 600) Jump = std::max(Jump, std::fabs(Bank - WasBank) / Dt);
				WasBank = Bank;
			}
			Check(Struck.Throws == 1 && Tipped < -4.0 && Left < -0.4 && Lifted > 0.3, "a shell bursting under the right wing brings that wing up and throws her off it", Said("%.1f degrees, %.2f m left, %.2f m up", -Tipped, -Left, Lifted));
			Check(After < 0.15 && Jump < 45.0, "and she is fought back level", Said("%.2f of it left after six seconds; she rolls at most %.0f degrees a second", After, Jump));
		}
		{
			// Bursts round a box in close order: never brought near enough to touch.
			AirRough Rough;
			double Nearest = 1e9, Most = 0.0, Bank = 0.0;
			for (int F = 0; F < 1800; ++F)
			{
				const double T = F * Dt;
				auto Sky = Line(2, T);
				Sky[1].At = Sky[0].At + Vec(40.0, -12.0, 3.0);
				std::vector<AirShow::Fx> Fx;
				if (F > 300 && F % 9 == 0)
				{
					AirShow::Fx E;
					E.Kind = F % 90 ? AirShow::FxKind::Flak : AirShow::FxKind::Blast;
					E.What = "heavy";
					E.Key = -5;
					E.At = Sky[F % 2 ? 0 : 1].At + Vec(F % 2 ? -22.0 : 22.0, F % 27 - 13.0, F % 31 - 15.0);
					Fx.push_back(E);
				}
				Rough.Step(Sky, Fx, T, Land);
				Nearest = std::min(Nearest, (Rough.Laid(Sky[1]).At - Rough.Laid(Sky[0]).At).X);
				for (int K = 1; K <= 2; ++K) { Most = std::max(Most, Off(Its(Rough, K))); Bank = std::max(Bank, std::fabs(Its(Rough, K).Bank)); }
			}
			Check(Nearest > 40.0 - 2.0 * AirRough::OffMost && Most <= AirRough::OffMost && Bank <= AirRough::BankMost, "however thick the bursts, held within what there is room for", Said("two 40 m apart, %.1f at the nearest; %.2f m off and %.1f degrees at the most", Nearest, Most, Bank));
		}
		{
			// Falling, and low: none of it, and none of it comes or goes at once.
			AirRough Rough;
			double Jump = 0.0, Last = 0.0, Low = 0.0;
			Vec Was;
			for (int F = 0; F < 1500; ++F)
			{
				const double T = F * Dt;
				auto Sky = Line(2, T);
				Sky[0].bFalling = F >= 600;
				Sky[1].At.Z = 60.0;
				Rough.Step(Sky, {}, T, Land);
				const Vec Now = Rough.Laid(Sky[0]).At - Sky[0].At;
				if (F > 0) Jump = std::max(Jump, std::sqrt((Now - Was).Dot(Now - Was)) / Dt);
				Was = Now;
				if (F > 1200) Last = std::max(Last, std::sqrt(Now.Dot(Now)));
				Low = std::max(Low, Off(Its(Rough, 2)));
			}
			Check(Last == 0.0 && Low == 0.0 && Jump < 3.0, "one falling and one low over the ground have none, and it is given up smoothly", Said("%.2f m a second at the fastest", Jump));
		}
		{
			// What is hers stays on her: a place on her as the core has her, on her as she is drawn; and nothing else is moved.
			AirRough Rough;
			double Worst = 0.0, Others = 0.0;
			for (int F = 0; F < 900; ++F)
			{
				const double T = F * Dt;
				auto Sky = Line(1, T);
				Sky[0].Heading = 40.0;
				Sky[0].Pitch = 4.0;
				Sky[0].Bank = -11.0;
				std::vector<AirShow::Fx> Fx;
				if (F % 200 == 100) { AirShow::Fx E; E.Kind = AirShow::FxKind::Flak; E.What = "heavy"; E.At = Sky[0].At + Vec(14.0, 6.0, -20.0); Fx.push_back(E); }
				Rough.Step(Sky, Fx, T, Land);
				const auto Place = [](const Vec& At, double H, double G, double B, const Vec& L) {
					H *= Pi / 180.0; G *= Pi / 180.0; B *= Pi / 180.0;
					const Vec Fo(std::sin(H) * std::cos(G), std::cos(H) * std::cos(G), std::sin(G)), R0(std::cos(H), -std::sin(H), 0.0), U0 = R0.Cross(Fo);
					return At + Fo * L.X + (R0 * std::cos(B) - U0 * std::sin(B)) * L.Y + (U0 * std::cos(B) + R0 * std::sin(B)) * L.Z;
				};
				const Vec Tip(2.0, 15.0, 1.0);
				AirShow::Fx E;
				E.Kind = AirShow::FxKind::Gun;
				E.Key = 64 + 3;
				E.At = Place(Sky[0].At, 40.0, 4.0, -11.0, Tip);
				const AirRough::Pose P = Rough.Laid(Sky[0]);
				const Vec Apart = Rough.Carry(E) - Place(P.At, P.Heading, P.Pitch, P.Bank, Tip);
				Worst = std::max(Worst, std::sqrt(Apart.Dot(Apart)));
				for (const auto Kind : { AirShow::FxKind::Flak, AirShow::FxKind::BombHit, AirShow::FxKind::ShipGun, AirShow::FxKind::MarkGun, AirShow::FxKind::Blast })
				{
					E.Kind = Kind;
					const Vec Moved = Rough.Carry(E) - E.At;
					Others = std::max(Others, std::sqrt(Moved.Dot(Moved)));
				}
			}
			Check(Worst < 0.25 && Others == 0.0, "her guns' flashes and her smoke stay on her, and nothing else is moved", Said("a wing's tip %.3f m off at the most", Worst));
		}
	}

	// ---- The recorded battles ----
	void Play(const std::string& Path)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "read " + Path, Error);
			return;
		}
		std::printf("%s\n", Path.substr(Path.rfind('/') + 1).c_str());
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBombRun(true);
		Show.SetCrashes(true);
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		size_t Taken = 0;
		const auto TakeNext = [&]() {
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
		};
		double T = Rec.Views.front().Head.T;
		const double EndT = Rec.Views.back().Head.T, Step = 1.0 / 30.0 / std::max(0.1, Rec.Board.Scale);
		AirRough Rough;
		std::map<int, AirRough::Rock> Was;
		std::vector<double> Bombers, Banks;
		double Most = 0.0, Fast = 0.0, Rolls = 0.0, Nearer = 0.0, Bad = 0.0, LastAir = -1.0;
		int Frames = 0, Up = 0;
		while (T < EndT)
		{
			T += Step;
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			const double Air = Show.AirNow(), Dt = LastAir < 0.0 ? 0.0 : Air - LastAir;
			LastAir = Air;
			const int Before = Rough.Throws;
			Rough.Step(Show.Planes(), Show.Effects, Air, Show.Ground);
			Show.Effects.clear();
			const bool bThrown = Rough.Throws != Before;
			++Frames;
			std::map<int, AirRough::Rock> Now;
			std::vector<const AirShow::PlaneOut*> Big;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				const AirRough::Rock* R = Rough.Of(P.Key);
				if (!P.bShown || !R) continue;
				Now[P.Key] = *R;
				if (!std::isfinite(Off(*R) + R->Bank + R->Pitch + R->Yaw)) Bad += 1.0;
				Most = std::max(Most, Off(*R));
				Banks.push_back(std::fabs(R->Bank));
				if (!P.bFighter) { Bombers.push_back(std::fabs(R->Up)); ++Up; if (!P.bFalling && Frames % 15 == 0) Big.push_back(&P); }
				const auto Then = Was.find(P.Key);
				if (Then == Was.end() || Dt <= 0.0 || bThrown) continue;
				const AirRough::Rock& W = Then->second;
				Fast = std::max(Fast, Off({ R->Ahead - W.Ahead, R->Right - W.Right, R->Up - W.Up, 0.0, 0.0, 0.0 }) / Dt);
				Rolls = std::max(Rolls, std::fabs(R->Bank - W.Bank) / Dt);
			}
			Was.swap(Now);
			for (size_t A = 0; A < Big.size(); ++A) for (size_t B = A + 1; B < Big.size(); ++B)
			{
				const Vec D = Big[A]->At - Big[B]->At;
				const double Far = std::sqrt(D.Dot(D));
				if (Far > 80.0) continue;
				const Vec L = Rough.Laid(*Big[A]).At - Rough.Laid(*Big[B]).At;
				Nearer = std::max(Nearer, Far - std::sqrt(L.Dot(L)));
			}
		}
		Check(Bad == 0.0 && Most <= AirRough::OffMost, "nothing wild", Said("%.2f m off her place at the most", Most));
		Check(Up == 0 || (Nth(Bombers, 0.5) > 0.1 && Nth(Bombers, 0.99) <= AirRough::OffMost), "the bombers ride", Said("lifted or sunk %.2f m in the middle, %.2f one time in twenty; banked %.1f and %.1f degrees more or less than the core flies them", Nth(Bombers, 0.5), Nth(Bombers, 0.95), Nth(Banks, 0.5), Nth(Banks, 0.95)));
		Check(Fast < 14.0 && Rolls < 75.0, "and no jolt but a burst's", Said("%.1f m a second and %.0f degrees of roll a second at the fastest", Fast, Rolls));
		Check(Nearer < 5.2, "two in close order are brought no nearer than there is room for", Said("%.2f m nearer at the most", Nearer));
		std::printf("  bursts and blasts have thrown an aircraft %d times in %.0f s\n", Rough.Throws, Frames / 30.0);
	}

	// ---- The scene's side, read from its source ----
	size_t Count(const std::string& Text, const std::string& What)
	{
		size_t N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + What.size())) ++N;
		return N;
	}

	std::string Body(const std::string& Text, const std::string& Head)
	{
		const size_t From = Text.find(Head);
		return From == std::string::npos ? std::string() : Text.substr(From, Text.find("\n}", From) - From);
	}

	void Source(const std::string& Root)
	{
		std::printf("the scene's side, from its source (%s)\n", Root.c_str());
		std::string Rules, Ship, Scene, Mine;
		if (!ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Battle/AirBattle.cpp", Scene) || !ReadText(Root + "/Battle/AirBattleRough.cpp", Mine))
		{
			Check(false, "read the scene's source", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyRoughAir\"), TEXT(\"Rough air and close bursts rock the planes\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoRoughAir\"), false, TEXT(\"TheaterAirRoughAir\") }") == 1
			&& Count(Ship, "{ TEXT(\"flyRoughAir\"), EKind::LandRule") == 1 && Count(Mine, "return FLandLive::RuleNow(TEXT(\"flyRoughAir\"));") == 1, "the row flyRoughAir on the card and in the ship list, read by the air battle", "");
		Check(Count(Body(Scene, "bool AAirBattle::BeginReplay("), "\tRoughRead();") == 1 && Count(Body(Scene, "bool AAirBattle::BeginLiveCall("), "\tRoughRead();") == 1, "read once as each battle opens, a recording's and a live one's", "");
		const size_t Flown = Scene.find("S.Show.Advance(LastFlown(Real, S.BattleT));"), Laid = Scene.find("\tRoughStep();"), Played = Scene.find("\tPlayEffects();", Laid);
		Check(Count(Scene, "\tRoughStep();") == 1 && Flown < Laid && Played != std::string::npos, "worked out once a frame, after the show's own step and before its effects are played", "");
		Check(Count(Body(Scene, "void AAirBattle::Draw("), "RoughLaid(P)") == 1 && Count(Body(Scene, "void AAirBattle::PlayEffects("), "RoughAt(E)") == 1, "each aircraft drawn as she rides, and what is hers played there", "");
		const std::string Steps = Body(Mine, "void AAirBattle::RoughStep(");
		Check(Steps.find("if (!S.bRoughAir)") < Steps.find("S.Rough.Step(") && Count(Mine, "return State->bRoughAir ? State->Rough.Laid(P) : AirRough::Pose{ P.At, P.Heading, P.Pitch, P.Bank };") == 1
			&& Count(Mine, "return State->bRoughAir ? State->Rough.Carry(E) : E.At;") == 1, "off, nothing of it runs, and each is where the show has it", "");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source") Source(Argv[2]);
	else
	{
		Law();
		for (int I = 1; I < Argc; ++I) Play(Argv[I]);
	}
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
