// A ship's funnel smoke behind a cut of the camera or a leap of the battle's clock (the Mac's pictures of 25 December 2026,
// the two lines of battleships: streaks of smoke that begin in empty air beside a ship). Which ships have a plume is chosen
// anew at every cut, and the clock leaps at some: a plume laid only from that moment on stood as a short stub on her funnel,
// and the one let go hung in the air by itself, half a minute long. Battle::PlumePast lays the smoke she made before, and
// Battle::PlumeGone takes hers away; here, with the game's recipe and no engine:
//
//   - a plume begun behind a cut is as long, as thick and as unbroken as one that has been laid for a minute, and hangs on
//     her funnel; begun without one, it comes into sight in three seconds and nothing jumps;
//   - one taken away is gone in the next picture (behind a cut) or in three seconds, and nobody else's goes with it; one
//     whose fires are out (TrailStop) drifts on as it did;
//   - over a leap of the clock of a few seconds the smoke goes on, over a longer one it is laid whole where she is now,
//     and none is left where she was;
//   - of a ship that has turned, with the way she came told, it hangs round her turn as one laid all along does; without it
//     (every plume behind a cut until 26 December 2026) it stood straight out astern, a pole beside a wake that curves;
//   - under SetFilmFunnels (the row "seafunnels", 26 December 2026) the same plume is laid of the filmed fires' rolling smoke:
//     as many pieces at the same places, neighbours never the same picture, thick at the funnel and haze astern, and an eye in
//     the middle of it sees through; without it every frame is what it was;
//   - a place or a time that is no number lays nothing;
//   - and the scene calls them.
//
//     Tools/sea_fire/run.sh [out folder]
//     sea_plume_test <the project's folder>
#include "../fx_lamps/fx_lamps_recipe.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Battle;
	using TheaterFx::Vec;

	int Failed = 0;
	void Check(bool bOk, const std::string& What, const std::string& Measured = std::string())
	{
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Measured.empty() ? "" : ": ", Measured.c_str());
		Failed += bOk ? 0 : 1;
	}
	std::string Say(const char* Form, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Text[256];
		std::snprintf(Text, sizeof(Text), Form, A, B, C, D);
		return Text;
	}
	std::string ReadAll(const std::string& Path)
	{
		std::ifstream File(Path, std::ios::binary);
		std::stringstream Text;
		Text << File.rdbuf();
		return Text.str();
	}

	double Flat(void*, double, double) { return 0.0; }

	constexpr double Speed = 13.0, High = 22.0, Tick = 1.0 / 30.0;
	const Vec Goes(Speed, 0.0, 0.0);
	/** Her funnel at a time, on a straight course. */
	Vec FunnelAt(double Now, double Beside = 0.0) { return Vec(Speed * Now, Beside, High); }

	/** Seen from Eye, looking at the middle of what hangs astern of her. */
	Battle::View Looking(const Vec& Eye)
	{
		Battle::View V;
		V.Eye = Eye;
		V.Forward = Vec(0.0, Eye.Y < 0.0 ? 1.0 : -1.0, 0.0);
		V.Right = Vec(1.0, 0.0, 0.0);
		V.Up = Vec(0.0, 0.0, 1.0);
		V.PixelsPerRadian = 1700.0;
		return V;
	}

	void Set(Battle& Kit, const TheaterFx::Recipe& Row)
	{
		Kit.Setup(&Row, &Flat, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.SetWind(Vec(-2.0, 3.0, 0.0));
	}

	/** What a picture shows of the smoke: how far astern of a funnel it reaches, where it begins, the widest hole in it, and how much there is. */
	struct Seen
	{
		int Pieces = 0;
		double Reach = 0.0, Begins = 1.0e9, Hole = 0.0, Much = 0.0;
	};
	Seen Look(Battle& Kit, double Now, const Vec& Funnel, const Vec& Eye)
	{
		const int Laid = Kit.Draw(Now, Looking(Eye)), Each = Kit.PerPuff(), Ring = Kit.Ring();
		std::vector<double> Astern;
		Seen Out;
		for (int K = 0; K < Laid; ++K)
		{
			Vec At;
			double Alpha = 0.0;
			for (int I = 0; I < Each; ++I) { Alpha = std::max(Alpha, static_cast<double>(Kit.Colours()[static_cast<size_t>((K * Each + I) * 4 + 3)]) / 255.0); }
			for (int I = 0; I < Ring; ++I) { At = At + Kit.Points()[static_cast<size_t>(K * Each + Each - Ring + I)] * (1.0 / Ring); }
			if (Alpha < 0.01) { continue; }
			++Out.Pieces;
			Out.Much += Alpha;
			Astern.push_back(Funnel.X - At.X);
		}
		std::sort(Astern.begin(), Astern.end());
		for (size_t K = 0; K < Astern.size(); ++K)
		{
			Out.Hole = K > 0 ? std::max(Out.Hole, Astern[K] - Astern[K - 1]) : 0.0;
		}
		if (!Astern.empty()) { Out.Begins = Astern.front(); Out.Reach = Astern.back(); }
		return Out;
	}
	std::string Told(const Seen& S) { return Say("%.0f pieces from %.0f to %.0f m astern, the widest hole %.0f m", S.Pieces, S.Begins, S.Reach, S.Hole); }

	/** Where the pieces of smoke of a picture are. */
	std::vector<Vec> Pieces(Battle& Kit, double Now, const Vec& Eye)
	{
		const int Laid = Kit.Draw(Now, Looking(Eye)), Each = Kit.PerPuff(), Ring = Kit.Ring();
		std::vector<Vec> Out;
		for (int K = 0; K < Laid; ++K)
		{
			Vec At;
			double Alpha = 0.0;
			for (int I = 0; I < Each; ++I) { Alpha = std::max(Alpha, static_cast<double>(Kit.Colours()[static_cast<size_t>((K * Each + I) * 4 + 3)]) / 255.0); }
			for (int I = 0; I < Ring; ++I) { At = At + Kit.Points()[static_cast<size_t>(K * Each + Each - Ring + I)] * (1.0 / Ring); }
			if (Alpha >= 0.01) { Out.push_back(At); }
		}
		return Out;
	}
	/** How far the pieces of one picture are from the nearest of another, seen from above: the farthest but one in twenty. */
	double Beside(const std::vector<Vec>& Of, const std::vector<Vec>& To)
	{
		std::vector<double> Away;
		for (const Vec& A : Of)
		{
			double Least = 1.0e9;
			for (const Vec& B : To) { Least = std::min(Least, std::hypot(A.X - B.X, A.Y - B.Y)); }
			Away.push_back(Least);
		}
		std::sort(Away.begin(), Away.end());
		return Away.empty() ? 1.0e9 : Away[Away.size() * 19 / 20];
	}

	/** Steams from one moment to another with her smoke going up (from the first: a plume that is on). */
	void Steam(Battle& Kit, int Id, double From, double To, const Vec& Eye, double Beside = 0.0)
	{
		for (double T = From; T < To + 1.0e-6; T += Tick)
		{
			Kit.TrailMove(T, Id, FunnelAt(T, Beside), Goes, 0.85);
			Kit.Draw(T, Looking(Eye));
		}
	}
}

int main(int Argc, char** Argv)
{
	const std::string Root = Argc > 1 ? Argv[1] : ".";
	LandJson::Json Text;
	std::string Error;
	if (!LandJson::Parse(ReadAll(Root + "/Content/Effects/battle-fx.json"), Text, Error))
	{
		std::printf("battle-fx.json: %s\n", Error.c_str());
		return 2;
	}
	FxLamps::JsonRecipe Row;
	Row.Walk(Text, "");
	constexpr double Cut = 70.0;
	const Vec Eye(Speed * Cut - 60.0, -260.0, 30.0), Far(-9000.0, 4000.0, 60.0);

	std::printf("a plume begun behind a cut\n");
	Battle Long;
	Set(Long, Row);
	Long.TrailStart(0.0, 5, FunnelAt(0.0), Goes, "funnel", 4.0);
	Steam(Long, 5, 0.0, Cut, Eye);
	const Seen Whole = Look(Long, Cut, FunnelAt(Cut), Eye);
	Battle Stub;
	Set(Stub, Row);
	Stub.Draw(Cut - Tick, Looking(Far));
	Stub.TrailStart(Cut, 5, FunnelAt(Cut), Goes, "funnel", 4.0);
	Stub.TrailMove(Cut, 5, FunnelAt(Cut), Goes, 0.85);
	const Seen Bare = Look(Stub, Cut, FunnelAt(Cut), Eye);
	Battle Anew;
	Set(Anew, Row);
	Anew.Draw(Cut - Tick, Looking(Far));
	Anew.TrailStart(Cut, 5, FunnelAt(Cut), Goes, "funnel", 4.0);
	Anew.PlumePast(Cut, 5, FunnelAt(Cut), Goes, 0.85, Eye, true);
	const Seen Now = Look(Anew, Cut, FunnelAt(Cut), Eye);
	Check(Whole.Reach > 250.0 && Whole.Pieces > 60, "laid for a minute, it reaches far astern", Told(Whole));
	Check(Bare.Reach < 20.0, "begun at the cut without its past, it is a stub", Told(Bare));
	Check(Now.Reach > 0.93 * Whole.Reach && Now.Reach < 1.07 * Whole.Reach && Now.Begins < Whole.Begins + 3.0 && Now.Hole < 1.25 * Whole.Hole + 1.0, "with it, as long and as unbroken, from her funnel on", Told(Now));
	Check(std::fabs(Now.Much / Whole.Much - 1.0) < 0.1, "and as thick", Say("%.1f against %.1f", Now.Much, Whole.Much));
	Steam(Anew, 5, Cut + Tick, Cut + 12.0, Eye + Goes * 6.0);
	Steam(Long, 5, Cut + Tick, Cut + 12.0, Eye + Goes * 6.0);
	const Seen Later = Look(Anew, Cut + 12.0, FunnelAt(Cut + 12.0), Eye + Goes * 12.0), Same = Look(Long, Cut + 12.0, FunnelAt(Cut + 12.0), Eye + Goes * 12.0);
	Check(Later.Reach > 0.93 * Same.Reach && Later.Hole < 1.25 * Same.Hole + 1.0 && std::fabs(Later.Much / Same.Much - 1.0) < 0.1, "twelve seconds on it is still one plume", Told(Later));

	std::printf("a plume begun in the open\n");
	Battle Slow;
	Set(Slow, Row);
	Slow.Draw(Cut - Tick, Looking(Eye));
	Slow.TrailStart(Cut, 5, FunnelAt(Cut), Goes, "funnel", 4.0);
	Slow.PlumePast(Cut, 5, FunnelAt(Cut), Goes, 0.85, Eye, false);
	double Was = Look(Slow, Cut, FunnelAt(Cut), Eye).Much, Jump = 0.0, Half = 0.0, All = 0.0;
	const double First = Was;
	for (double T = Cut + Tick; T < Cut + 4.0; T += Tick)
	{
		Slow.TrailMove(T, 5, FunnelAt(T), Goes, 0.85);
		const double Much = Look(Slow, T, FunnelAt(T), Eye).Much;
		Jump = std::max(Jump, std::fabs(Much - Was));
		Half = T < Cut + 1.5 ? Much : Half;
		All = Much;
		Was = Much;
	}
	Check(First < 0.02 * Whole.Much && All > 0.85 * Whole.Much && Half > 0.15 * Whole.Much && Half < 0.85 * Whole.Much, "it comes into sight over three seconds", Say("%.1f, %.1f half way, %.1f", First, Half, All));
	Check(Jump < 0.05 * Whole.Much, "and nothing jumps", Say("%.1f of %.1f from one frame to the next at most", Jump, Whole.Much));

	std::printf("a plume taken away\n");
	auto Two = [&](Battle& Kit)
	{
		Set(Kit, Row);
		Kit.TrailStart(40.0, 5, FunnelAt(40.0), Goes, "funnel", 4.0);
		Kit.TrailStart(40.0, 6, FunnelAt(40.0, 700.0), Goes, "funnel", 4.0);
		for (double T = 40.0; T < Cut + 1.0e-6; T += Tick)
		{
			Kit.TrailMove(T, 5, FunnelAt(T), Goes, 0.85);
			Kit.TrailMove(T, 6, FunnelAt(T, 700.0), Goes, 0.85);
			Kit.Draw(T, Looking(Eye));
		}
	};
	Battle One, None, Fades, Left;
	Set(One, Row);
	One.TrailStart(40.0, 6, FunnelAt(40.0, 700.0), Goes, "funnel", 4.0);
	Steam(One, 6, 40.0, Cut, Eye, 700.0);
	const Seen Other = Look(One, Cut, FunnelAt(Cut), Eye);
	Two(None);
	None.PlumeGone(Cut, 5, true);
	const Seen Gone = Look(None, Cut, FunnelAt(Cut), Eye);
	Check(Other.Pieces > 20 && std::abs(Gone.Pieces - Other.Pieces) <= 2, "behind a cut it is gone in the next picture, and the other ship's is all there", Say("%.0f pieces, that one alone %.0f", Gone.Pieces, Other.Pieces));
	Two(Fades);
	const double Before = Look(Fades, Cut, FunnelAt(Cut), Eye).Much;
	Fades.PlumeGone(Cut, 5, false);
	double Less = 0.0, Drop = 0.0;
	Was = Before;
	for (double T = Cut + Tick; T < Cut + 3.2; T += Tick)
	{
		const double Much = Look(Fades, T, FunnelAt(T), Eye).Much;
		Drop = std::max(Drop, std::fabs(Was - Much));
		Less = T < Cut + 1.5 ? Much : Less;
		Was = Much;
	}
	Check(Less < 0.9 * Before && Less > 1.1 * Was && Was <= 1.02 * Other.Much && Drop < 0.05 * Before, "in the open it thins away over three seconds", Say("%.1f, then %.1f, then %.1f (the other ship's %.1f)", Before, Less, Was, Other.Much));
	Two(Left);
	Left.TrailStop(5);
	const Seen Drifts = Look(Left, Cut + 5.0, FunnelAt(Cut), Eye), Without = Look(None, Cut + 5.0, FunnelAt(Cut), Eye);
	Check(Drifts.Much > 1.7 * Without.Much && Without.Much > 1.0, "a plume whose fires are out drifts on", Say("%.1f five seconds after, %.1f without it", Drifts.Much, Without.Much));

	std::printf("a leap of the clock\n");
	for (const double Leap : { 2.0, 25.0, -30.0 })
	{
		Battle Kit;
		Set(Kit, Row);
		Kit.TrailStart(0.0, 5, FunnelAt(0.0), Goes, "funnel", 4.0);
		Steam(Kit, 5, 0.0, Cut, Eye);
		const double T = Cut + Leap;
		const Vec EyeThen = Eye + Goes * Leap;
		Kit.PlumePast(T, 5, FunnelAt(T), Goes, 0.85, EyeThen, true);
		const Seen Then = Look(Kit, T, FunnelAt(T), EyeThen);
		Check(Then.Begins > Whole.Begins - 3.0 && Then.Begins < Whole.Begins + 3.0 && Then.Reach > 0.93 * Whole.Reach && Then.Reach < 1.07 * Whole.Reach && Then.Hole < 1.25 * Whole.Hole + 1.0 && std::fabs(Then.Much / Whole.Much - 1.0) < 0.1,
			Say("by %.0f seconds: one whole plume on her funnel, and no other", Leap), Told(Then));
	}

	std::printf("a ship that has turned\n");
	{
		// (straight on until 25 seconds before the cut, then round by 5 degrees a second for 22 of them, as a destroyer does)
		std::vector<Vec> Track, Bow;
		Vec At(0.0, 0.0, High);
		for (int I = 0; I * Tick < Cut + 1.0e-6; ++I)
		{
			const double Turned = std::clamp(I * Tick - (Cut - 25.0), 0.0, 22.0) * 5.0 * 3.14159265358979 / 180.0;
			Bow.push_back(Vec(std::cos(Turned), std::sin(Turned), 0.0));
			Track.push_back(At);
			At = At + Bow.back() * (Speed * Tick);
		}
		const size_t Last = Track.size() - 1;
		const double Then = static_cast<double>(Last) * Tick;
		const Vec Sees = Track.back() + Vec(-60.0, -260.0, 8.0), Way = Bow.back() * Speed;
		Battle Steamed, Round, Pole;
		Set(Steamed, Row);
		Steamed.TrailStart(0.0, 5, Track[0], Goes, "funnel", 4.0);
		std::vector<Battle::Been> Came;
		for (size_t I = 0; I <= Last; ++I)
		{
			const double T = static_cast<double>(I) * Tick;
			Steamed.TrailMove(T, 5, Track[I], Bow[I] * Speed, 0.85);
			Steamed.Draw(T, Looking(Sees));
			if (I % 36 == 0 && I < Last) { Came.push_back({ T, Track[I], 0.85 }); } // (a point every 15 m or so, as her wake has them)
		}
		auto Begin = [&](Battle& Kit, const std::vector<Battle::Been>& Told)
		{
			Set(Kit, Row);
			Kit.Draw(Then - Tick, Looking(Far));
			Kit.TrailStart(Then, 5, Track[Last], Way, "funnel", 4.0);
			Kit.PlumePast(Then, 5, Track[Last], Way, 0.85, Sees, true, Told);
			return Pieces(Kit, Then, Sees);
		};
		const std::vector<Vec> True = Pieces(Steamed, Then, Sees), Laid = Begin(Round, Came), Straight = Begin(Pole, {});
		const double Off = std::max(Beside(True, Laid), Beside(Laid, True)), Stood = std::max(Beside(True, Straight), Beside(Straight, True));
		Check(True.size() > 40 && Off < 12.0 && std::fabs(static_cast<double>(Laid.size()) / static_cast<double>(True.size()) - 1.0) < 0.15,
			"behind a cut her smoke hangs round the turn, as if it had been laid all along", Say("%.0f m off it at most, %.0f pieces against %.0f", Off, static_cast<double>(Laid.size()), static_cast<double>(True.size())));
		Check(Stood > 60.0, "without the way she came it stands straight out astern", Say("%.0f m off it", Stood));

		// (points that are no places, or that go back in time or past now, are passed over)
		std::vector<Battle::Been> Odd;
		for (const Battle::Been& Each : Came)
		{
			Odd.push_back(Each);
			Odd.push_back({ Each.T - 3.0, Vec(9000.0, 9000.0, High), 0.85 });
			Odd.push_back({ Each.T + 0.5, Vec(std::numeric_limits<double>::quiet_NaN(), 0.0, High), 0.85 });
		}
		Odd.push_back({ Then + 4.0, Vec(9000.0, 9000.0, High), 0.85 });
		Battle Held;
		const std::vector<Vec> Again = Begin(Held, Odd);
		Check(Again.size() == Laid.size() && Beside(Again, Laid) < 1.0e-6, "points of it that are no places, or out of their order, change nothing");

		// (a short way told: straight on before its first point)
		Battle Short;
		const std::vector<Vec> Part = Begin(Short, std::vector<Battle::Been>(Came.end() - 22, Came.end()));
		Check(std::max(Beside(True, Part), Beside(Part, True)) < 25.0, "told from just before the turn only, she came straight on until then", Say("%.0f m off it", std::max(Beside(True, Part), Beside(Part, True))));
	}

	std::printf("of the filmed smoke\n");
	{
		auto Laid = [&](Battle& Kit, bool bFilm, bool bFunnels, double Power, const Vec& Sees)
		{
			Set(Kit, Row);
			Kit.SetFilm(bFilm, bFilm);
			Kit.SetFilmFunnels(bFunnels);
			Kit.TrailStart(0.0, 5, FunnelAt(0.0), Goes, "funnel", 4.0);
			for (double T = 0.0; T < Cut + 1.0e-6; T += Tick)
			{
				Kit.TrailMove(T, 5, FunnelAt(T), Goes, Power);
				Kit.Draw(T, Looking(Sees));
			}
			return Kit.Draw(Cut, Looking(Sees));
		};
		/** How thick a piece is: the most of its points. */
		auto Thick = [](const Battle& Kit, int K)
		{
			int Most = 0;
			for (int I = 0; I < Kit.PerPuff(); ++I) { Most = std::max(Most, static_cast<int>(Kit.Colours()[static_cast<size_t>((K * Kit.PerPuff() + I) * 4 + 3)])); }
			return Most / 255.0;
		};
		Battle Round, Fires, Rolls;
		const int Of = Laid(Round, false, false, 0.85, Eye), Beside_ = Laid(Fires, true, false, 0.85, Eye), Now_ = Laid(Rolls, true, true, 0.85, Eye);
		Check(Of > 60 && Beside_ == Of && Round.Points().size() == Fires.Points().size() && Round.Colours() == Fires.Colours(), "the filmed fires alone leave a plume as it was, to the byte", Say("%.0f pieces", Beside_));
		Battle Alone;
		Set(Alone, Row);
		Alone.SetFilmFunnels(true);
		Alone.TrailStart(0.0, 5, FunnelAt(0.0), Goes, "funnel", 4.0);
		Steam(Alone, 5, 0.0, Cut, Eye);
		Check(Alone.Draw(Cut, Looking(Eye)) == Of && Alone.Colours() == Round.Colours(), "and so does the switch without them");
		int Shown = 0, Twins = 0;
		for (int K = 0; K < Now_; ++K)
		{
			const float* Each = Rolls.Films().data() + static_cast<size_t>(K * Battle::FilmTold);
			Shown += std::fabs(Each[0] - 2.0f) < 0.1f ? 1 : 0;
			Twins += K > 0 && std::fabs(Each[1] - Each[1 - Battle::FilmTold]) < 0.02f ? 1 : 0;
		}
		Check(Now_ <= Of && Now_ > 0.9 * Of && Shown == Now_, "with both, no more pieces than before, and each one a piece of the film", Say("%.0f, was %.0f", Now_, Of));
		Check(Twins * 20 < Now_, "neighbours show different pictures of it", Say("%.0f pairs alike", Twins));
		const std::vector<Vec> Was_ = Pieces(Round, Cut, Eye), Is = Pieces(Rolls, Cut, Eye);
		Check(std::max(Beside(Was_, Is), Beside(Is, Was_)) < 6.0, "where the round ones were", Say("%.1f m off them at most", std::max(Beside(Was_, Is), Beside(Is, Was_))));
		const Seen Full = Look(Rolls, Cut, FunnelAt(Cut), Eye), Soft = Look(Round, Cut, FunnelAt(Cut), Eye);
		Battle Haze, Crawl;
		Laid(Haze, true, true, 0.3, Eye);
		Laid(Crawl, false, false, 0.3, Eye);
		const Seen Thin = Look(Haze, Cut, FunnelAt(Cut), Eye), ThinWas = Look(Crawl, Cut, FunnelAt(Cut), Eye);
		Check(Full.Much > 0.4 * Soft.Much && Full.Much < 1.1 * Soft.Much && Thin.Much < 0.7 * ThinWas.Much && Thin.Much < 0.5 * Full.Much, "dark at full power, a thin haze when she cruises", Say("%.1f against %.1f, and %.1f against %.1f", Full.Much, Soft.Much, Thin.Much, ThinWas.Much));
		// (the camera astern of her, down in her smoke, looking along it at her)
		const Vec In = FunnelAt(Cut) + Vec(-70.0, 20.0, 12.0);
		Battle About;
		const int Near = Laid(About, true, true, 0.85, In);
		double Worst = 0.0;
		for (int K = 0; K < Near; ++K)
		{
			Vec Mid, Side;
			const int Each = About.PerPuff(), Ring = About.Ring();
			for (int I = 0; I < Ring; ++I) { Mid = Mid + About.Points()[static_cast<size_t>(K * Each + Each - Ring + I)] * (1.0 / Ring); }
			for (int I = 0; I < Ring; ++I) { const Vec Out = About.Points()[static_cast<size_t>(K * Each + Each - Ring + I)] - Mid; Side = Out.Length() > Side.Length() ? Out : Side; }
			Worst = Side.Length() > 0.7 * (Mid - In).Length() ? std::max(Worst, Thick(About, K)) : Worst;
		}
		Check(Near > 30 && Worst > 0.02 && Worst < 0.2, "a piece wide across the picture is seen through", Say("the thickest %.2f", Worst));
		bool bReal = true;
		for (const Battle* Kit : { &Rolls, &Haze, &About })
		{
			for (const Vec& Each : Kit->Points()) { bReal = bReal && std::isfinite(Each.X) && std::isfinite(Each.Y) && std::isfinite(Each.Z); }
			for (const float Each : Kit->Films()) { bReal = bReal && std::isfinite(Each); }
		}
		Check(bReal, "and every number of it is one");
	}

	std::printf("numbers that are none\n");
	{
		const double Nan = std::numeric_limits<double>::quiet_NaN();
		Battle Kit;
		Set(Kit, Row);
		Kit.Draw(0.0, Looking(Eye));
		Kit.PlumePast(1.0, 77, Vec(), Goes, 0.85, Eye, true); // (no such trail)
		Kit.PlumeGone(1.0, 77, true);
		Kit.TrailStart(1.0, 5, FunnelAt(1.0), Goes, "funnel", 4.0);
		Kit.PlumePast(1.0, 5, Vec(Nan, 0.0, 0.0), Goes, 0.85, Eye, true);
		Kit.PlumePast(1.0, 5, FunnelAt(1.0), Vec(0.0, Nan, 0.0), 0.85, Eye, true);
		Kit.PlumePast(1.0, 5, FunnelAt(1.0), Goes, 0.85, Vec(0.0, 0.0, Nan), true);
		Kit.PlumePast(Nan, 5, FunnelAt(1.0), Goes, 0.85, Eye, true);
		Check(Look(Kit, 1.0, FunnelAt(1.0), Eye).Pieces == 0, "a place, a way, an eye or a time that is no number lays nothing");
	}

	std::printf("the scene\n");
	{
		const std::string Scene = ReadAll(Root + "/Source/TheaterCommand/Battle/SeaBattle.cpp");
		auto Has = [&](const char* Words) { return Scene.find(Words) != std::string::npos; };
		Check(Has("bFilmedFunnels = SeaLookSwitches::TakeOnOffWhere(SeaLook, \"TheaterSeaFunnelFilm=\", bFilmedFires, &bRefused);") && Has("if (bFilmedFires && bFilmedFunnels)") && Has("Effects->SetFilmFunnels(true);"), "it lays them of the filmed smoke where its word and the filmed fires are there");
		Check(Has("Kit->PlumePast(Now, Id, Spot, Velocity, Power, EyeAt, bFunnelsAtOnce, Way);") && Has("Wakes.Find(Ship.Key)") && Has("Kit->PlumeGone(Now, *It, bFunnelsAtOnce);"), "it lays a plume's past where one begins, along her wake, and takes away one that is no longer chosen");
	}
	std::printf("sea_plume_test: %s\n", Failed == 0 ? "all passed" : (std::to_string(Failed) + " failed").c_str());
	return Failed == 0 ? 0 : 1;
}
