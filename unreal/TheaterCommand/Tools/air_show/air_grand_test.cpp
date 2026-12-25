// The big shots a raid opens with (Battle/AirGrand, AirDesk::Flyover::BeginGrand; AIR-SCENE.md item 183, the Battle rules
// card's row "flyGrandOpen"; Brian, 25 December 2026: "i want the air battles to be grand and epic feeling", "why is the
// bomber movie showing only a few bombers?", "make it realistic and cinimatic feeling").
//
// It plays each recorded raid's opening as the scene does, thirty pictures a second, with the row on beside the row off, and
// measures: every one of the raid's bombers in the picture as the first shot ends; it begins close beside one of them, never
// comes nearer to an aircraft than it began, and neither the eye nor the look ever jumps; the second shot from under them and
// over the clouds; and the shots after them as they were, to the last bit, only later. Then raids too small for it. With
// --source, the scene's hooks and the row.
//
// Usage: air_grand_test <recording.json> ...
//        air_grand_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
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

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Text;
		Text << In.rdbuf();
		Out = Text.str();
		return true;
	}

	std::string Said(const char* How, double A, double B = 0.0, double C = 0.0)
	{
		char Line[240];
		std::snprintf(Line, sizeof Line, How, A, B, C);
		return Line;
	}

	/** The rows the game ships on that place a raid's aircraft. */
	void Rows(AirShow::Show& S)
	{
		S.SetSmooth(true);
		S.SetBoxKeep(true);
		S.SetTightBox(true);
		S.SetBoxClose(true);
		S.SetBoxApart(true);
		S.SetStragFall(true);
		S.SetEscortOver(true);
		S.SetBombRun(true);
	}

	bool Bomber(const AirShow::PlaneOut& P) { return P.Side == 0 && !P.bFighter && P.bShown && !P.bFalling && !P.bOnGround; }

	/** A recording played from its start, a frame at a time. */
	struct Played
	{
		const AirFeed::Recording& Rec;
		AirShow::Show Show;
		size_t Taken = 0;
		double T = 0.0;

		explicit Played(const AirFeed::Recording& In) : Rec(In), Show(In.Seed ? In.Seed : 238)
		{
			Rows(Show);
			AirFeed::Apply(Rec.Board, Show);
			Take();
			if (Taken < Rec.Views.size()) Take();
			T = Rec.Views.front().Head.T;
			Show.Advance(T);
		}
		void Take()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
		}
		void Frame(double Real)
		{
			T += Real / std::max(Rec.Board.Scale, 0.1);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) Take();
			Show.Advance(T);
		}
	};

	struct Lens
	{
		Vec Eye, F, R, U;
		double Across = 0.5, Up = 0.3;
		Lens(const AirDesk::Flyover::Shot& S)
		{
			Eye = S.Eye;
			F = (S.Look - S.Eye).Unit();
			R = Vec(F.Y, -F.X, 0.0).Unit();
			U = R.Cross(F);
			Across = std::tan(S.Wide * 0.5 * Pi / 180.0);
			// (between the flyover's bars, a share of the picture's height that no lens changes)
			Up = Across * std::tan(AirDesk::Flyover::RaidHigh * Pi / 180.0) / std::tan(AirDesk::Flyover::Lens * 0.5 * Pi / 180.0);
		}
		bool Holds(const Vec& At) const
		{
			const Vec D = At - Eye;
			const double Z = D.Dot(F);
			return Z > 1.0 && std::fabs(D.Dot(R)) < Across * Z && std::fabs(D.Dot(U)) < Up * Z;
		}
	};

	double Angle(const Vec& A, const Vec& B) { return std::acos(std::clamp(A.Dot(B), -1.0, 1.0)) * 180.0 / Pi; }

	void Play(const std::string& File)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(File, Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, File, "cannot be read: " + Error);
			return;
		}
		// As the game shows it with all of the rows of these four on: at the height it flew, as the kind of raid it is.
		AirFeed::RaiseTo(Rec.Board, true);
		AirFeed::RaiseViews(Rec.Board, Rec.Views);
		const std::string Name = File.substr(File.find_last_of('/') + 1);
		Played Of(Rec);
		const Vec Sun = Vec(-0.62, -0.61, 0.5).Unit();
		const double CloudTop = Rec.Board.Cloud.Cover > 0.0 ? Rec.Board.Cloud.Top : 0.0;
		AirDesk::Flyover Off, On;
		const bool bHarbour = Rec.Board.PlaceKind == "harbour";
		if (!Off.Begin(Of.Show.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, bHarbour)) { Check(false, Name, "no flyover"); return; }
		On.Begin(Of.Show.Groups(), Rec.Board.TargetX, Rec.Board.TargetY, bHarbour);
		int Bombers = 0;
		for (const AirShow::PlaneOut& P : Of.Show.Planes()) Bombers += Bomber(P) && P.Group == On.RaidGroup() ? 1 : 0;
		const bool bOn = On.BeginGrand(Of.Show.Planes(), Sun, CloudTop);
		Check(bOn == (Bombers >= 3) && On.IsGrand() == bOn, Name + ": the grand opening where the raid has three bombers or more", Said("%.0f bombers", Bombers));
		if (!bOn)
		{
			Check(On.Length() == Off.Length() && On.RaidEnds() == AirDesk::Flyover::RaidLong, Name + ": else the opening is as it was", "");
			return;
		}
		Check(std::fabs(On.Length() - Off.Length() - (AirGrand::Opening::Long() - AirDesk::Flyover::RaidLong)) < 1e-9, Name + ": the raid's part longer, the others as long", Said("%.1f s for %.1f s", On.Length(), Off.Length()));

		const double Frame = 1.0 / 30.0;
		double Nearest = 1e9, NearFirst = 1e9, Step = 0.0, Turn = 0.0, EndLeast = 1.0, WholeFrom = -1.0, SkyMost = 0.0, SkyUnder = 1e9, SkyClear = 1e9, StarWide = 0.0, StarSpan = 0.0;
		Vec EyeWas, WayWas, MidWas, StepWas;
		int Shown = 0;
		bool bFinite = true, bLate = true;
		const int StarAt = On.GrandStar();
		// (the old one's later shots, to be the same later on: both asked the same aircraft in the same frame)
		for (int N = 0; N * Frame < On.Length() - 1e-6; ++N)
		{
			const double RT = N * Frame;
			Of.Frame(Frame);
			const std::vector<AirShow::PlaneOut>& Planes = Of.Show.Planes();
			const AirDesk::Flyover::Shot S = On.At(RT, Of.Show.Groups(), Planes);
			bFinite = bFinite && std::isfinite(S.Eye.X + S.Eye.Y + S.Eye.Z + S.Look.X + S.Look.Y + S.Look.Z) && (S.Look - S.Eye).Length() > 1.0;
			if (RT >= On.RaidEnds() - 1e-9)
			{
				const AirDesk::Flyover::Shot Was = Off.At(RT - On.RaidEnds() + AirDesk::Flyover::RaidLong, Of.Show.Groups(), Planes);
				bLate = bLate && S.Index == Was.Index && S.Wide == AirDesk::Flyover::Lens && (S.Eye - Was.Eye).Length() < 1e-6 && (S.Look - Was.Look).Length() < 1e-6;
				continue;
			}
			// (the old shot sees the same frames, so that what it remembers of the raid is what it would have)
			Off.At(std::min(RT, AirDesk::Flyover::RaidLong - 0.01), Of.Show.Groups(), Planes);
			const Lens L(S);
			int All = 0, Held = 0;
			double Close = 1e9, Low = 1e9;
			Vec Mid;
			for (const AirShow::PlaneOut& P : Planes)
			{
				if (!P.bShown) continue;
				Close = std::min(Close, (P.At - S.Eye).Length());
				if (P.Key == StarAt && N == 0) StarSpan = P.Span;
				if (P.Key == StarAt && N == 0) StarWide = P.Span / ((P.At - S.Eye).Dot(L.F) * 2.0 * L.Across);
				if (!Bomber(P) || P.Group != On.RaidGroup()) continue;
				++All;
				Mid = Mid + P.At;
				Low = std::min(Low, P.At.Z);
				Held += L.Holds(P.At) ? 1 : 0;
			}
			Mid = Mid * (1.0 / std::max(All, 1));
			Shown = std::max(Shown, All);
			const double Share = static_cast<double>(Held) / std::max(All, 1);
			if (N == 0) NearFirst = Close;
			Nearest = std::min(Nearest, Close);
			if (RT < AirGrand::Opening::ArmadaLong)
			{
				if (Share >= 1.0 && WholeFrom < 0.0) WholeFrom = RT;
				if (Share < 1.0) WholeFrom = -1.0;
				if (RT > AirGrand::Opening::ArmadaLong - 1.0) EndLeast = std::min(EndLeast, Share);
				if (N > 1)
				{
					// (how unevenly it goes, in the raid's own frame: the change of its way from picture to picture, by its distance)
					const Vec Now = (S.Eye - Mid) - (EyeWas - MidWas);
					Step = std::max(Step, (Now - StepWas).Length() / std::max(Close, 20.0));
					StepWas = Now;
					Turn = std::max(Turn, Angle(L.F, WayWas) / Frame);
				}
				else if (N == 1) StepWas = (S.Eye - Mid) - (EyeWas - MidWas);
			}
			else
			{
				SkyMost = std::max(SkyMost, Share);
				SkyUnder = std::min(SkyUnder, Low - S.Eye.Z);
				SkyClear = std::min(SkyClear, S.Eye.Z - CloudTop);
			}
			EyeWas = S.Eye;
			WayWas = L.F;
			MidWas = Mid;
		}
		Check(bFinite, Name + ": an eye and a look in every picture", "");
		Check(StarWide > 0.55, Name + ": it begins close beside one bomber", Said("her wings %.0f%% of the picture's width, the eye %.0f m from the nearest", 100.0 * StarWide, NearFirst));
		Check(EndLeast >= 1.0 && WholeFrom >= 0.0, Name + ": every one of the raid's bombers is in the picture as it ends", Said("%.0f of them, all in from %.1f s on; at least %.0f%% in its last second", Shown, WholeFrom, 100.0 * EndLeast));
		Check(Nearest > 0.75 * NearFirst && Nearest > 0.6 * StarSpan, Name + ": it never comes nearer to an aircraft than it began", Said("%.0f m at the least, %.0f m at first", Nearest, NearFirst));
		Check(Step < 0.02 && Turn < 55.0, Name + ": the eye goes evenly and the look never whips round", Said("a change of pace of %.2f%% of its distance a picture at most, the look %.0f degrees a second", 100.0 * Step, Turn));
		Check(SkyMost >= 0.5 && SkyUnder > 25.0 && SkyClear > 0.0, Name + ": the second shot looks up at them, over the clouds", Said("%.0f%% of them in it at the best, %.0f m under the lowest, %.0f m over the cloud", 100.0 * SkyMost, SkyUnder, SkyClear));
		Check(bLate, Name + ": the target's shot and the third are as they were, only later", "");
	}

	/** Raids made up for it: how many, and whether a second group beside the first is in the picture too. */
	void Made()
	{
		const auto Box = [](std::vector<AirShow::PlaneOut>& Out, int Group, int Count, double X, double Y, double Z, bool bFighter, int Side) {
			for (int K = 0; K < Count; ++K)
			{
				AirShow::PlaneOut P;
				P.Key = Group * 100 + K;
				P.Group = Group;
				P.Side = Side;
				P.bFighter = bFighter;
				P.Span = bFighter ? 11.0 : 31.6;
				P.At = Vec(X + 60.0 * (K % 6), Y - 80.0 * (K / 6), Z + 15.0 * (K % 3));
				Out.push_back(P);
			}
		};
		const Vec Sun = Vec(-0.6, 0.5, 0.6).Unit();
		const auto In = [&](const std::vector<AirShow::PlaneOut>& Planes, double T, int Group) {
			AirGrand::Opening O;
			if (!O.Begin(Planes, 1, Sun, 2500.0)) return -1.0;
			AirDesk::Flyover::Shot S;
			const AirGrand::Shot G = O.At(T, Planes, std::tan(AirDesk::Flyover::RaidHigh * Pi / 180.0) / std::tan(AirDesk::Flyover::Lens * 0.5 * Pi / 180.0));
			S.Eye = G.Eye;
			S.Look = G.Look;
			S.Wide = G.Lens;
			const Lens L(S);
			int All = 0, Held = 0;
			for (const AirShow::PlaneOut& P : Planes)
				if (P.Group == Group) { ++All; Held += L.Holds(P.At) ? 1 : 0; }
			return static_cast<double>(Held) / std::max(All, 1);
		};
		std::vector<AirShow::PlaneOut> Two, One, Pair, Far, Many;
		Box(Two, 1, 2, 0.0, 0.0, 7900.0, false, 0);
		Box(One, 1, 24, 0.0, 0.0, 7900.0, true, 0);
		AirGrand::Opening O;
		Check(!O.Begin(Two, 1, Sun, 0.0) && !O.Begin(One, 1, Sun, 0.0) && !O.Is(), "two bombers, or fighters alone, are no armada", "");
		Box(Pair, 1, 24, 0.0, 0.0, 7900.0, false, 0);
		Far = Pair;
		Box(Pair, 2, 18, 900.0, -1600.0, 7700.0, false, 0);
		Box(Pair, 3, 40, 500.0, 900.0, 8300.0, false, 1);
		Box(Far, 2, 18, 15000.0, -1600.0, 7700.0, false, 0);
		Check(In(Pair, 7.0, 1) >= 1.0 && In(Pair, 7.0, 2) >= 1.0, "a second group of bombers beside the first is in the picture too", Said("%.0f%% and %.0f%%", 100.0 * In(Pair, 7.0, 1), 100.0 * In(Pair, 7.0, 2)));
		Check(In(Far, 7.0, 1) >= 1.0 && std::fabs(In(Far, 7.0, 1) - 1.0) < 1e-9, "one far off is left to itself", "");
		Box(Many, 1, 400, 0.0, 0.0, 7900.0, false, 0);
		Check(In(Many, 7.0, 1) >= 1.0, "four hundred of them as well", Said("%.0f%%", 100.0 * In(Many, 7.0, 1)));
		// (all of them shot down as it runs: the last picture's place stands)
		O.Begin(Pair, 1, Sun, 2500.0);
		const AirGrand::Shot Before = O.At(3.0, Pair);
		const AirGrand::Shot After = O.At(3.0, {});
		Check(After.Index == 0 && (Before.Eye - After.Eye).Length() < 1e-6, "none left to show: its last picture stands", "");
		Check(O.At(-0.1, Pair).Index < 0 && O.At(AirGrand::Opening::Long(), Pair).Index < 0, "no picture before it or after it", "");
	}

	size_t Count(const std::string& In, const std::string& What)
	{
		size_t N = 0;
		for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + What.size())) ++N;
		return N;
	}

	void Source(const std::string& Root)
	{
		std::string Air, Rules, Ship, Home, Critic;
		if (!ReadText(Root + "/Battle/AirBattle.cpp", Air) || !ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship)
			|| !ReadText(Root + "/Battle/AirBattleHome.cpp", Home) || !ReadText(Root + "/Campaign/FilmCritic.cpp", Critic))
		{
			Check(false, "the scene's sources", "cannot be read under " + Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyGrandOpen\"), TEXT(\"Grand opening shots\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoGrandOpen\"), false, TEXT(\"TheaterAirGrandOpen\") }") == 1
			&& Count(Ship, "{ TEXT(\"flyGrandOpen\"), EKind::LandRule") == 1, "its row stands on the Battle rules card, off there, and in the ship list", "");
		const size_t Begin = Air.find("S.Fly.Begin(S.Show.Groups()"), Grand = Air.find("FLandLive::RuleNow(TEXT(\"flyGrandOpen\")) && S.Fly.BeginGrand("), Flying = Air.find("S.bFlying = true;", Grand == std::string::npos ? 0 : Grand);
		Check(Count(Air, "S.Fly.BeginGrand(") == 1 && Begin != std::string::npos && Begin < Grand && Grand < Flying && Flying != std::string::npos, "the scene asks for it with the row on alone, once the flyover stands and before it runs", "");
		Check(Count(Air, "Lens->SetFieldOfView(static_cast<float>(Shot.Wide));") == 1, "the eye takes each shot's own lens", "");
		Check(Count(Air + Home + Critic, "Flyover::RaidLong") == 0, "nothing in the scene takes the raid's shot for five seconds long", "");
	}
}

int main(int ArgCount, char** Args)
{
	if (ArgCount == 3 && std::strcmp(Args[1], "--source") == 0)
	{
		Source(Args[2]);
	}
	else if (ArgCount > 1)
	{
		Made();
		for (int K = 1; K < ArgCount; ++K) Play(Args[K]);
	}
	else
	{
		std::printf("usage: air_grand_test <recording.json> ... | --source <Source/TheaterCommand>\n");
		return 2;
	}
	std::printf("%s\n", Failed ? "FAILED" : "all pass");
	return Failed ? 1 : 0;
}
