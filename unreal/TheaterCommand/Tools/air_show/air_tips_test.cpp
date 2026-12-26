// Vapor off the wingtips of an aircraft that pulls hard (Battle/AirTips; AIR-SCENE.md item 216, the Battle rules card's row
// "flyTipVapor"; Brian, 26 December 2026: "make it more realistic, and dramatic battles").
//
// The law first, on made-up turns: nothing in level flight or an ordinary turn; in a hard one two lines from the very tips, back
// along the way they came, gone within their life of its end; sooner by the clouds than high above them; the pull read alike at
// every frame rate; nothing joined over a cut of the clock, or from one turn to the next; nothing far off, against the lens, or past
// the room there is. Then every recorded battle given, played as the scene plays it: who draws them and how often, never a
// heavy bomber, how many corners, and what they cost. With --source, the scene's hooks.
//
// Usage: air_tips_test <recording.json> ...
//        air_tips_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"
#include "Battle/AirTips.h"

#include <algorithm>
#include <chrono>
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
	using Corners = std::vector<AirVapour::Corner>;
	constexpr double Pi = 3.14159265358979323846;
	constexpr double Deck = 1500.0, DeckTop = 2000.0;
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

	/** An aircraft in a level turn at a pull of so many g, from a time on; straight and level before it and after Till. */
	struct Turner
	{
		double G = 6.0, From = 2.0, Till = 5.0, Z = 1800.0, Speed = 140.0;
		double Now = 0.0, Heading = 0.0, Bank = 0.0;
		Vec At{ 0.0, 0.0, 1800.0 };
		void On(double Dt)
		{
			Now += Dt;
			const bool bTurns = Now > From && Now <= Till;
			Bank = bTurns ? std::acos(1.0 / G) * 180.0 / Pi : 0.0;
			if (bTurns) Heading += 9.81 * std::sqrt(G * G - 1.0) / Speed * Dt * 180.0 / Pi;
			At = At + Vec(std::sin(Heading * Pi / 180.0), std::cos(Heading * Pi / 180.0), 0.0) * (Speed * Dt);
			At.Z = Z;
		}
		Vec Tip(int Side) const
		{
			const double H = Heading * Pi / 180.0, B = Bank * Pi / 180.0, Out = Side == 0 ? -5.0 : 5.0;
			return At + Vec(std::sin(H), std::cos(H), 0.0) * 1.5 + (Vec(std::cos(H), -std::sin(H), 0.0) * std::cos(B) - Vec(0.0, 0.0, 1.0) * std::sin(B)) * Out;
		}
	};
	const Vec Wings[2] = { Vec(1.5, -5.0, 0.0), Vec(1.5, 5.0, 0.0) };

	AirVapour::Eye EyeOn(const Vec& At, const Vec& On)
	{
		AirVapour::Eye E;
		E.At = At;
		E.Forward = (On - At).Unit();
		E.Right = E.Forward.Cross(Vec(0.0, 0.0, 1.0)).Unit();
		E.Up = E.Right.Cross(E.Forward);
		return E;
	}

	double Longest(const Corners& Of)
	{
		double Most = 0.0;
		for (size_t Q = 0; Q + 3 < Of.size(); Q += 4) Most = std::max(Most, (Of[Q].At - Of[Q + 3].At).Length());
		return Most;
	}

	void Tell(AirTips::Wisps& W, const Turner& T, int Key = 7)
	{
		if (W.Fly(Key, T.Now, T.At, T.Heading, 0.0, T.Bank, T.Speed)) W.Lay(Key, Wings);
		W.Step(T.Now);
	}

	void Law()
	{
		std::printf("the law, on made-up turns\n");
		{
			// Level, an ordinary turn, and a hard one; and when it is over, all of it gone.
			for (const double G : { 1.0001, 2.0, 3.2, 6.5 })
			{
				AirTips::Wisps W;
				W.Begin(0.6, Deck, DeckTop);
				Turner T;
				T.G = G;
				int Shown = 0, Late = 0, Most = 0;
				double Worst = 0.0, Back = 0.0;
				for (int F = 0; F < 480; ++F)
				{
					T.On(1.0 / 60.0);
					Tell(W, T);
					Corners Out;
					const int Many = W.Build(T.Now, EyeOn(T.At + Vec(0.0, 0.0, 40.0), T.At), Out, 9000);
					if (static_cast<size_t>(Many) * 4 != Out.size()) Worst = 1e9;
					Most = std::max(Most, Many);
					if (Many == 0) continue;
					++Shown;
					if (T.Now > T.Till + W.Is.Life + 0.3) ++Late;
					if (T.Now < T.From + 0.6 || T.Now > T.Till - 0.05) continue;
					// (each line's newest two corners stand either side of her tip as it is now)
					for (int S = 0; S < 2; ++S)
					{
						double Near = 1e9;
						for (size_t Q = 0; Q < Out.size(); Q += 4) Near = std::min(Near, ((Out[Q + 2].At + Out[Q + 3].At) * 0.5 - T.Tip(S)).Length());
						Worst = std::max(Worst, Near);
					}
					for (const AirVapour::Corner& C : Out) Back = std::max(Back, (C.At - T.At).Length());
				}
				if (G < 4.0) Check(Shown == 0, Said("nothing at a pull of %.1f g", G), "");
				else
				{
					Check(Shown > 170 && Shown < 250, "a hard turn shows for as long as it lasts", Said("%.0f frames of 180, %.0f quads at the most", Shown, Most));
					Check(Worst < 0.01, "from the very tips of her wings", Said("%.4f m off at the most", Worst));
					Check(Back > 40.0 && Back < T.Speed * W.Is.Life + 20.0, "back along the way she came, no farther than it lives", Said("%.0f m", Back));
					Check(Late == 0 && W.Places() == 0, "and is gone when she flies straight again", "");
				}
			}
		}
		{
			// By the clouds, and high above them, on a damp day and a dry one.
			AirTips::Wisps Damp, Dry;
			Damp.Begin(0.9, Deck, DeckTop);
			Dry.Begin(0.1, Deck, DeckTop);
			Check(Damp.FromAt(1500.0) < 3.7 && Damp.FromAt(8000.0) > 4.5 && Dry.FromAt(1500.0) > 4.4 && Dry.FromAt(8000.0) > 4.9 && Damp.Shows(5.0, 140.0, 1500.0) > 0.5 && Dry.Shows(4.9, 140.0, 8000.0) == 0.0
				&& Damp.Shows(7.0, 50.0, 1500.0) == 0.0, "sooner in damp air by the clouds than in the dry air above them, never at a crawl", Said("from %.1f g at a damp day's deck, %.1f at 8,000 m; %.1f and %.1f on a dry day", Damp.FromAt(1500.0), Damp.FromAt(8000.0), Dry.FromAt(1500.0), Dry.FromAt(8000.0)));
		}
		{
			// The pull is the pull, however fast the frames come.
			double Least = 1e9, Most = 0.0;
			for (const double Rate : { 12.0, 20.0, 30.0, 60.0, 144.0 })
			{
				AirTips::Wisps W;
				W.Begin(0.6, Deck, DeckTop);
				Turner T;
				while (T.Now < 4.0) { T.On(1.0 / Rate); Tell(W, T); }
				Least = std::min(Least, W.PullOf(7));
				Most = std::max(Most, W.PullOf(7));
			}
			Check(Least > 5.6 && Most < 6.3, "a pull of 6 g is read as that at 12 to 144 frames a second", Said("%.2f to %.2f", Least, Most));
		}
		{
			// A cut of the clock in the turn, one back, and two turns one after the other: no line across.
			AirTips::Wisps W;
			W.Begin(0.6, Deck, DeckTop);
			Turner T;
			double Far = 0.0;
			int Held = 0;
			for (int F = 0; F < 600; ++F)
			{
				if (F == 200) { T.Now += 3.0; T.Till += 3.0; T.At = T.At + Vec(900.0, 300.0, 0.0); }
				if (F == 330) { T.From = T.Now + 0.25; T.Till = T.From + 1.5; }
				if (F == 420) { T.Now -= 2.0; T.Till = T.Now + 2.0; T.From = T.Now; T.At = T.At + Vec(-400.0, 0.0, 0.0); }
				T.On(1.0 / 60.0);
				Tell(W, T);
				Corners Out, Again;
				W.Build(T.Now, EyeOn(T.At + Vec(0.0, 0.0, 40.0), T.At), Out, 9000);
				Far = std::max(Far, Longest(Out));
				// (the clock stands: the same picture)
				Tell(W, T);
				W.Build(T.Now, EyeOn(T.At + Vec(0.0, 0.0, 40.0), T.At), Again, 9000);
				if (Again.size() != Out.size()) ++Held;
				for (size_t K = 0; K < Out.size() && K < Again.size(); ++K) if ((Out[K].At - Again[K].At).Length() > 1e-9 || Out[K].Thick != Again[K].Thick) { ++Held; break; }
			}
			Check(Far > 1.0 && Far < 9.0, "no line across a cut of the clock, or from one turn to the next", Said("the longest piece %.1f m", Far));
			Check(Held == 0, "while the clock stands so does it", "");
		}
		{
			// Far off, against the lens, behind the eye, and a sky full of them.
			AirTips::Wisps W;
			W.Begin(0.6, Deck, DeckTop);
			std::vector<Turner> All(120);
			for (size_t K = 0; K < All.size(); ++K) All[K].At = Vec(20.0 * static_cast<double>(K % 11), 25.0 * static_cast<double>(K / 11), 1800.0);
			for (int F = 0; F < 200; ++F)
			{
				for (size_t K = 0; K < All.size(); ++K)
				{
					All[K].On(1.0 / 60.0);
					if (W.Fly(static_cast<int>(K), All[K].Now, All[K].At, All[K].Heading, 0.0, All[K].Bank, All[K].Speed)) W.Lay(static_cast<int>(K), Wings);
				}
				W.Step(All[0].Now);
			}
			const Vec One = All[60].At;
			Corners Near, Little, Far, Behind;
			const double Now = All[0].Now;
			const int Full = W.Build(Now, EyeOn(One + Vec(0.0, 0.0, 250.0), One), Near, 100000), Some = W.Build(Now, EyeOn(One + Vec(0.0, 0.0, 250.0), One), Little, 200);
			W.Build(Now, EyeOn(One + Vec(0.0, 0.0, 1300.0), One), Far, 100000);
			W.Build(Now, EyeOn(One + Vec(0.0, 0.0, 700.0), One + Vec(0.0, 0.0, 1400.0)), Behind, 100000);
			double Thick = 0.0;
			for (const AirVapour::Corner& C : Near) if ((C.At - (One + Vec(0.0, 0.0, 250.0))).Length() < W.Is.NearNone) Thick = std::max(Thick, static_cast<double>(C.Thick));
			Check(Full > 400 && Full <= W.Is.MostQuads && Some > 0 && Some <= 200 && Far.empty() && Behind.empty() && Thick == 0.0, "never more than there is room for, nothing far off, behind the eye or against the lens", Said("%.0f quads in a sky of 120 at once, %.0f where there is room for 200", Full, Some));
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
		double T = Rec.Views.front().Head.T;
		const double EndT = Rec.Views.back().Head.T, Step = 1.0 / 30.0 / std::max(0.1, Rec.Board.Scale);
		AirTips::Wisps Wisps;
		Wisps.Begin(Rec.Board.Cloud.Cover, Deck, DeckTop);
		int Frames = 0, Fighters = 0, Drawing = 0, Heavy = 0, Bad = 0, Most = 0;
		double Longer = 0.0, Pull = 0.0, Spent = 0.0, Slowest = 0.0;
		while (T < EndT)
		{
			T += Step;
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9)
			{
				const AirFeed::Frame& F = Rec.Views[Taken++];
				Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			}
			Show.Advance(T);
			Show.Effects.clear();
			const double Air = Show.AirNow();
			++Frames;
			const auto Began = std::chrono::steady_clock::now();
			const AirShow::PlaneOut* Nearest = nullptr;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (!P.bShown || P.bFalling || P.bOnGround) continue;
				Fighters += P.bFighter ? 1 : 0;
				if (!Wisps.Fly(P.Key, Air, P.At, P.Heading, P.Pitch, P.Bank, P.Speed)) continue;
				const Vec Ends[2] = { Vec(0.13 * P.Span, -0.49 * P.Span, 0.0), Vec(0.13 * P.Span, 0.49 * P.Span, 0.0) };
				Wisps.Lay(P.Key, Ends);
				Drawing += P.bFighter ? 1 : 0;
				Heavy += !P.bFighter && P.Span > 20.0 ? 1 : 0;
				Pull = std::max(Pull, Wisps.PullOf(P.Key));
				Nearest = &P;
			}
			Wisps.Step(Air);
			if (Nearest)
			{
				// (looked at from close by whoever draws one, the worst place for it)
				Corners Out;
				const Vec Eye = Nearest->At + Vec(30.0, -40.0, 25.0);
				const int Many = Wisps.Build(Air, EyeOn(Eye, Nearest->At), Out, 12000);
				Most = std::max(Most, Many);
				Longer = std::max(Longer, Longest(Out));
				for (const AirVapour::Corner& C : Out)
				{
					float N[8];
					AirVapour::Numbers(C, AirVapour::BaseOf(C), Eye, Vec(0.3, 0.4, 0.87), N);
					for (const float V : N) if (!std::isfinite(V)) ++Bad;
					if (!std::isfinite(C.At.X + C.At.Y + C.At.Z)) ++Bad;
				}
			}
			const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
			Spent += Took;
			Slowest = std::max(Slowest, Took);
		}
		Check(Bad == 0 && Longer < 14.0, "every corner a number, no piece longer than a step", Said("the longest %.1f m", Longer));
		Check(Heavy == 0, "never off a heavy bomber", "");
		Check(Most <= Wisps.Is.MostQuads, "no more than there is room for", Said("%.0f quads at the most", Most));
		const double Share = Fighters > 0 ? 100.0 * Drawing / Fighters : 0.0;
		Check(Share < 25.0, "a sight now and then, not a habit", Said("%.1f %% of the fighters' time, pulls up to %.1f g", Share, Pull));
		std::printf("  %.3f ms a frame in the middle of it all, with the numbers for the graphics chip (%.2f at the most)\n", Spent / std::max(1, Frames), Slowest);
	}

	// ---- The scene's side, read from its source ----
	size_t Count(const std::string& Text, const std::string& What)
	{
		size_t N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + What.size())) ++N;
		return N;
	}

	void Source(const std::string& Root)
	{
		std::printf("the scene's side, from its source (%s)\n", Root.c_str());
		std::string Rules, Ship, Scene, Mine, Trails;
		if (!ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Battle/AirBattle.cpp", Scene)
			|| !ReadText(Root + "/Battle/AirBattleTips.cpp", Mine) || !ReadText(Root + "/Battle/AirBattleVapour.cpp", Trails))
		{
			Check(false, "read the scene's source", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyTipVapor\"), TEXT(\"Vapor off the wingtips\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoTipVapor\"), false, TEXT(\"TheaterAirTipVapor\") }") == 1
			&& Count(Ship, "{ TEXT(\"flyTipVapor\"), EKind::LandRule") == 1 && Count(Mine, "S.bTipVapor = FLandLive::RuleNow(TEXT(\"flyTipVapor\")) && S.GrandTrailsOn == 1;") == 1,
			"the row flyTipVapor on the card and in the ship list, read by the air battle, and only with the trails' mesh there", "");
		const size_t Read = Scene.find("\tTrailsRead();"), Mine1 = Scene.find("\tTipsRead();");
		Check(Count(Scene, "\tTipsRead();") == 1 && Read != std::string::npos && Read < Mine1, "read once as the battle opens, after the trails", "");
		const size_t Rough = Scene.find("\tRoughStep();"), Fly = Scene.find("\tTipsFly();"), Build = Scene.find("\tTrailsBuild();");
		Check(Count(Scene, "\tTipsFly();") == 1 && Rough < Fly && Fly < Build && Build != std::string::npos, "told once a frame, of each aircraft as she is drawn, before the ribbons are laid", "");
		const size_t Off = Mine.find("\tif (!S.bTipVapor)\n\t{\n\t\treturn;\n\t}"), Steps = Mine.find("S.Wisps.Fly(");
		Check(Off != std::string::npos && Off < Steps && Count(Mine, "RoughLaid(P)") == 1 && Count(Trails, "(Keep->bTipVapor ? Keep->Wisps.Build(Now, Seen, Tips, RibbonRoom - Own) : 0)") == 1, "off, nothing of it runs, and the trails' mesh is as it was", "");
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
