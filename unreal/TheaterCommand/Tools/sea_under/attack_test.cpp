// The film's view under the water (Battle/SeaUnderTale, Battle/SeaUnderFilm), played through recorded battles as the game plays
// them (battle.h), a thirtieth of a second at a time: attack_test FILE... Every window of both directors, watched and staged, as
// either side. What must hold: the windows keep apart; the eye is under the sea, in no hull, and never jumps but at a cut; no boat
// that the show hides is within the water's sight of it; a salvo leaves its tubes one by one and arrives where the show has it;
// a pattern goes off within the seconds the window has left for it; and every number handed to the ink is a number.
// And the same nights as if he fought them (Battle/SeaUnderLive): nothing planned, each window made as things happen, with the same
// to hold, and how many of the hits it saw coming came.
#include "battle.h"
#include "Battle/SeaUnderLive.h"

#include <cstdio>
#include <set>

namespace
{
	int Checks = 0, Faults = 0;
	void Hold(bool bTrue, const std::string& What, const std::string& Where)
	{
		++Checks;
		if (bTrue) { return; }
		if (++Faults <= 40) { std::printf("  FAULT %s: %s\n", Where.c_str(), What.c_str()); }
	}
	std::string Text(const char* Form, double A, double B = 0.0)
	{
		char Out[160];
		std::snprintf(Out, sizeof Out, Form, A, B);
		return Out;
	}
	using SeaUnder::P3;
	double Length(const P3& V) { return std::sqrt(V.X * V.X + V.Y * V.Y + V.Z * V.Z); }
	bool Sound(const SeaUnderFilm::Four& F) { return std::isfinite(F.X) && std::isfinite(F.Y) && std::isfinite(F.Z) && std::isfinite(F.W); }

	/** What must hold of a picture: the eye under the sea and in no hull, no jump but at a cut, nobody seen who is not found, and
	 * the ink told numbers. */
	struct Looking
	{
		int Shown = -1;
		P3 WasEye, WasLook;
		SeaUnderFilm::Stirred Stir;
		SeaUnderFilm::Numbers Ink;

		void At(UnderNight& Night, const SeaUnder::Window& W, const SeaUnder::EyePose& Pose, double T, int K, const std::string& Where)
		{
			Hold(Pose.Eye.Z <= -1.0, Text("the eye %.2f m from the face", Pose.Eye.Z), Where);
			for (const SeaUnder::Hull& H : Night.Others) { Hold(!SeaUnder::InsideHull(Pose.Eye, H, 0.4), Text("the eye in the hull of ship %.0f", H.Key), Where); }
			for (const SeaShow::ShipOut& Ship : Night.Live.Ships())
			{
				if (Ship.Class != "ss" || Ship.bShown || Ship.Doing == SeaShow::Fate::Gone) { continue; }
				const double Far = std::hypot(Ship.At.X - Pose.Eye.X, Ship.At.Y - Pose.Eye.Y) - 0.5 * Ship.Long;
				Hold(SeaUnder::LightLeft(Far, SeaUnderFilm::SeeDay) < 0.01, Text("a boat nobody has found %.0f m from the eye", Far), Where);
			}
			const P3 On = Pose.Look - Pose.Eye, Way = On * (1.0 / std::max(Length(On), 1e-6));
			if (Night.Picture == Shown)
			{
				const double Went = Length(Pose.Eye - WasEye) / Dt, Turned = std::acos(std::clamp(Way.X * WasLook.X + Way.Y * WasLook.Y + Way.Z * WasLook.Z, -1.0, 1.0)) * 57.29577951 / Dt;
				Hold(Went < 32.0, Text("the eye goes %.0f m a second", Went), Where);
				Hold(Turned < 100.0, Text("the eye turns %.0f degrees a second", Turned), Where);
			}
			Shown = Night.Picture;
			WasEye = Pose.Eye;
			WasLook = Way;
			// (what the ink is told, three times a second)
			if (K % 10 != 0) { return; }
			Night.Lay(&W, Pose.Eye, Stir);
			SeaUnderFilm::Tell(Pose.Eye, T, Night.Day(), Stir.Hulls, Stir.Blows, Stir.Clouds, Ink);
			bool bSound = Sound(Ink.Eye) && Sound(Ink.Sun) && Sound(Ink.Murk) && Sound(Ink.Takes) && Sound(Ink.Lain) && Ink.Lain.W <= SeaUnderFilm::CloudsMost;
			for (const SeaUnderFilm::Four& C : Ink.Clouds) { bSound = bSound && Sound(C); }
			for (int B = 0; B < 3; ++B) { bSound = bSound && Sound(Ink.Blows[B]); }
			Hold(bSound, "a number for the ink is none", Where);
			for (const SeaUnderFilm::Fish& F : Stir.Fishes)
			{
				Hold(F.At.Z < -0.5 && F.At.Z > -60.0, Text("a torpedo %.1f m from the face", F.At.Z), Where);
				for (const SeaUnderFilm::Fish& G : Stir.Fishes) { if (G.Key > F.Key) { Hold(Length(G.At - F.At) > 1.0, Text("two torpedoes %.1f m apart", Length(G.At - F.At)), Where); } }
			}
			for (const SeaUnder::Drum& D : Stir.Late) { Hold(D.At.Z < -0.5, "a charge that waits out of the water", Where); }
		}
		static constexpr double Dt = 1.0 / 30.0;
	};

	struct Count { int Windows = 0, Pictures = 0; std::map<std::string, int> Of; };

	void Play(const std::string& Path, int Mine, bool bStaged, Count& Sum)
	{
		UnderNight Night;
		std::string Error;
		const std::string Name = Path.substr(Path.rfind('/') + 1) + (Mine ? " as the defender" : " as the attacker") + (bStaged ? ", staged" : ", watched");
		if (!Night.Read(Path, Mine, Error)) { Hold(false, Error, Name); return; }
		Night.Plan(bStaged);
		const std::vector<SeaUnder::Window>& All = Night.Windows;
		for (size_t K = 1; K < All.size(); ++K) { Hold(All[K].From > All[K - 1].Until, Text("window at %.1f begins before the one before is over (%.1f)", All[K].From, All[K - 1].Until), Name); }
		if (All.empty()) { return; }
		Night.Begin();
		size_t Next = 0;
		Looking Look;
		int& Shown = Look.Shown;
		const double Dt = 1.0 / 30.0;
		for (int K = 0; Night.BeginT + K * Dt <= All.back().Until; ++K)
		{
			const double T = Night.BeginT + K * Dt;
			Night.Go(T);
			while (Next < All.size() && T > All[Next].Until) { ++Next; Shown = -1; }
			if (Next >= All.size() || T < All[Next].From) { continue; }
			const SeaUnder::Window& W = All[Next];
			const std::string Where = Name + ", " + W.Name + Text(" at %+.2f", T - (W.When >= 0.0 ? W.When : W.From));
			SeaUnder::EyePose Pose;
			if (!Night.Eye(W, Pose)) { Hold(false, "no eye", Where); continue; }
			if (Shown < 0) { ++Sum.Windows; ++Sum.Of[W.Name]; }
			if (Night.Picture != Shown) { ++Sum.Pictures; }
			if (!Pose.bUnder) { Shown = Night.Picture; continue; } // (her end, or her crew up: the surface's)
			Look.At(Night, W, Pose, T, K, Where);
		}
	}

	struct Foreseen { int Windows = 0, Strikes = 0, Came = 0, Hits = 0; double Off = 0.0; std::map<std::string, int> Of; };

	/** A night as if he fought it. bHand: he has gone down by his own hand beside the first boat that he may. */
	void Fight(const std::string& Path, int Mine, bool bHand, Foreseen& Sum)
	{
		UnderNight Night;
		std::string Error;
		const std::string Name = Path.substr(Path.rfind('/') + 1) + (Mine ? " as the defender" : " as the attacker") + (bHand ? ", fought from below" : ", fought");
		if (!Night.Read(Path, Mine, Error)) { Hold(false, Error, Name); return; }
		Night.Begin();
		const double ClearBy = SeaUnder::UnheldClearBy(SeaUnderFilm::SeeDay, SeaUnderFilm::SeeNight);
		SeaUnderFilm::Living Living;
		Living.Begin(ClearBy);
		std::vector<SeaUnder::Window> Plan;
		std::vector<SeaUnder::BoatAt> Boats;
		Looking Look;
		int Hand = -1, Was = -1, Told = 0;
		size_t Views = 0;
		double Before = 0.0;
		for (int K = 0; Night.BeginT + K * Looking::Dt <= Night.EndT; ++K)
		{
			// (the game's order: the happenings, the eye, then what the frame leaves behind)
			const double T = Night.BeginT + K * Looking::Dt;
			const std::vector<SeaShow::Fx> Happened = Night.Go(T);
			for (; Views < Night.Taken; ++Views) { Living.View(Night.Rec.Views[Views].Head.T); }
			for (const SeaShow::Fx& E : Happened)
			{
				Living.Effect(T, E, Night.Live);
				if (E.Kind == SeaShow::FxKind::TorpedoHit) { ++Sum.Hits; }
			}
			if (bHand && K % 30 == 0)
			{
				SeaUnder::BoatsOf(Night.Live, Boats);
				if (Hand < 0 || !SeaUnder::HandHolds(Boats, Hand, ClearBy))
				{
					Hand = -1;
					for (const SeaUnder::BoatAt& B : Boats) { if (Hand < 0 && SeaUnder::HandHolds(Boats, B.Key, ClearBy)) { Hand = B.Key; } }
				}
			}
			const int Now = static_cast<int>(Plan.size()) - 1;
			if (Now >= 0 && T >= Plan[static_cast<size_t>(Now)].From && T <= Plan[static_cast<size_t>(Now)].Until)
			{
				const SeaUnder::Window& W = Plan[static_cast<size_t>(Now)];
				const std::string Where = Name + ", " + W.Name + Text(" at %+.2f", T - (W.When >= 0.0 ? W.When : W.From));
				if (Now != Was) { Look.Shown = -1; Was = Now; }
				SeaUnder::EyePose Pose;
				if (!Night.Eye(W, Pose)) { Hold(T > W.Until - 0.1, "no eye", Where); }
				else if (Pose.bUnder) { Look.At(Night, W, Pose, T, K, Where); }
			}
			Living.Step(T, Night.Live, Hand, Plan);
			if (static_cast<int>(Plan.size()) > Told)
			{
				const SeaUnder::Window& W = Plan.back();
				Hold(static_cast<int>(Plan.size()) == Told + 1, "two windows in one step", Name);
				Hold(W.From >= T - 1e-9 && W.Until > W.From + 3.0, Text("a window from %+.2f, %.2f s long", W.From - T, W.Until - W.From), Name + ", " + W.Name);
				if (Told > 0) { Hold(W.From > Plan[Plan.size() - 2].Until, "a window begins before the one before is over", Name + ", " + W.Name); }
				Told = static_cast<int>(Plan.size());
				Before = W.When;
				++Sum.Windows;
				++Sum.Of[W.Name];
				if (W.What == SeaUnder::Kind::Strike) { ++Sum.Strikes; }
			}
			else if (!Plan.empty() && Plan.back().What == SeaUnder::Kind::Strike && !Plan.back().bForeseen && Before >= 0.0)
			{
				++Sum.Came;
				Sum.Off = std::max(Sum.Off, std::fabs(Plan.back().When - Before));
				Before = -1.0;
			}
		}
	}

	/** A pattern of ten that the show bursts in one step, and a salvo of four, by themselves. */
	void Pieces()
	{
		SeaUnderFilm::Tale Tale;
		SeaShow::Show Empty(239);
		Tale.Begin();
		for (int K = 0; K < 10; ++K)
		{
			SeaShow::Fx E;
			E.Kind = SeaShow::FxKind::ChargeBurst;
			E.At = SeaShow::Vec(100.0 + 14.0 * K, 50.0 + 9.0 * (K % 3), -70.0);
			E.What = "charge";
			Tale.Effect(12.0, E, Empty);
		}
		Tale.Remember(12.0, Empty);
		std::vector<SeaUnderFilm::Tale::Blast> Out;
		int Times = 0, All = 0;
		for (int K = 0; K < 200; ++K)
		{
			Tale.WentOff(11.99 + K * 0.05, 12.04 + K * 0.05, Out);
			Times += Out.empty() ? 0 : 1;
			All += static_cast<int>(Out.size());
			for (const SeaUnderFilm::Tale::Blast& B : Out) { Hold(B.T <= 12.0 + SeaUnderFilm::Tale::RippleMost + 1e-9, "a charge goes off too late", "a pattern of ten"); }
		}
		Hold(All == 10, Text("%.0f of 10 charges went off", All), "a pattern of ten");
		Hold(Times >= 7, Text("they went off in %.0f moments", Times), "a pattern of ten");
		for (int Which = 0; Which < 3; ++Which)
		{
			std::vector<SeaUnderFilm::Corner> Shape;
			SeaUnderFilm::MakeScrap(Which, Shape);
			Hold(!Shape.empty() && Shape.size() % 3 == 0, "a scrap with no shape", "wreckage");
			for (const SeaUnderFilm::Corner& C : Shape) { Hold(std::fabs(Length(C.Facing) - 1.0) < 1e-3 && Length(C.At) < 1.3, "a corner astray", "wreckage"); }
		}
		for (double Since = 0.0; Since < 61.0; Since += 0.07)
		{
			std::vector<SeaUnderFilm::Cloud> Clouds;
			std::vector<SeaUnderFilm::Blow> Blows;
			SeaUnderFilm::LayStrike(P3(0.0, 0.0, -3.6), P3(1.0, 0.0, 0.0), P3(0.0, 1.0, 0.0), Since, 280.0, 0.4, Clouds, Blows);
			SeaUnderFilm::LayBurst(P3(0.0, 0.0, -80.0), Since, 136.0, 0.7, 7, Clouds, Blows);
			for (const SeaUnderFilm::Cloud& C : Clouds) { Hold(C.Ra > 0.0 && C.Rb > 0.0 && C.A.Z <= 0.0 && C.B.Z <= 0.0 && C.Thick >= 0.0 && std::isfinite(C.A.X + C.B.X + C.Ra + C.Rb), Text("a cloud out of the water or of no size at %.2f", Since), "a burst"); }
		}
	}
}

int main(int Argc, char** Argv)
{
	Pieces();
	Count Sum;
	for (int K = 1; K < Argc; ++K) { for (int Mine = 0; Mine < 2; ++Mine) { for (int Staged = 0; Staged < 2; ++Staged) { Play(Argv[K], Mine, Staged != 0, Sum); } } }
	std::printf("under the sea: %d windows of %d pictures (", Sum.Windows, Sum.Pictures);
	const char* Comma = "";
	for (const auto& Each : Sum.Of) { std::printf("%s%d %s", Comma, Each.second, Each.first.c_str()); Comma = ", "; }
	std::printf(")");
	Foreseen Sums;
	for (int K = 1; K < Argc; ++K) { for (int Mine = 0; Mine < 2; ++Mine) { for (int Hand = 0; Hand < 2; ++Hand) { Fight(Argv[K], Mine, Hand != 0, Sums); } } }
	std::printf("; fought: %d windows (", Sums.Windows);
	Comma = "";
	for (const auto& Each : Sums.Of) { std::printf("%s%d %s", Comma, Each.second, Each.first.c_str()); Comma = ", "; }
	std::printf("), %d of %d hits seen coming came (%.1f s off at most), of %d in all; %d checks, %d faults\n", Sums.Came, Sums.Strikes, Sums.Off, Sums.Hits, Checks, Faults);
	return Faults == 0 ? 0 : 1;
}
