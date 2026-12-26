// The water a ship makes under an air battle (AIR-SCENE.md item 196, 25 December 2026; Brian: "Make this the new go forward
// standard on all graphicw"). The Mac's picture of the night before had a carrier at Midway standing on the sea as if parked.
//
// It holds:
//   A. a ship's way (Battle/AirWakes.h): a carrier with her fleet at 25 knots, her wake there from the first moment, as long
//      as the sea battles' foam can lay it, starting at her stern and running aft in one slow curve; what she left on the water
//      goes aft as fast as she steams; any run of frames lays the same;
//   B. a ship that is struck slows, one that is lost stops, and her wake runs out astern and is gone; one that is none of the
//      fleet's, or was never laid, makes none;
//   C. the recorded Midway fleet with the foam laid on it as the game lays it (Battle/SeaFoam.h): every ship has hers, near and
//      far, none of it ahead of her, and what it costs;
//   D. the scene's side, read from its source.
//
// Usage: air_wakes_test <Content/Data/AirBattles/midway-fleet.json>
//        air_wakes_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirFeed.h"
#include "Battle/AirWakes.h"
#include "Battle/SeaFoam.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Failures = 0;

	void Check(bool bOk, const char* What, const std::string& Seen)
	{
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What, Seen.empty() ? "" : ": ", Seen.c_str());
		Failures += bOk ? 0 : 1;
	}

	std::string Said(const char* Form, ...)
	{
		char Text[400];
		va_list Given;
		va_start(Given, Form);
		std::vsnprintf(Text, sizeof Text, Form, Given);
		va_end(Given);
		return Text;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Text;
		Text << In.rdbuf();
		Out = Text.str();
		return In.good() && !Out.empty();
	}

	const AirWakes::Berth Carrier{ 3, 100.0, 200.0, 0.0, 1.0, 247.0, 25.0 }; // (her bow north)

	const FleetWake::Ship* Of(const FleetWake::Scene& Scene, int Key)
	{
		for (const FleetWake::Ship& One : Scene.Ships)
		{
			if (One.Key == Key) return &One;
		}
		return nullptr;
	}

	/** How long her wake is, along its steps (metres). */
	double LongOf(const FleetWake::Ship& One)
	{
		double Sum = 0.0;
		for (size_t K = 1; K < One.Path.size(); ++K)
		{
			Sum += std::hypot(One.Path[K].X - One.Path[K - 1].X, One.Path[K].Y - One.Path[K - 1].Y);
		}
		return Sum;
	}

	void Run(AirWakes::Fleet& Fleet, double From, double To, double Step)
	{
		for (int K = 1; From + K * Step < To; ++K) Fleet.Advance(From + K * Step);
		Fleet.Advance(To);
	}

	void WayOfHers()
	{
		std::printf("A. a ship under way\n");
		AirWakes::Fleet Fleet;
		Fleet.Join(3, "cv", 50.0);
		FleetWake::Scene First, Later;
		Fleet.Lay({ Carrier }, First);
		const FleetWake::Ship* Her = Of(First, 3);
		if (!Her || Her->Path.size() < 10)
		{
			Check(false, "a carrier has her wake from the first moment", "none");
			return;
		}
		Check(Her->bUnderWay && LongOf(*Her) > 900.0, "a carrier has her wake from the first moment", Said("%.0f m of it at %.1f m/s, %zu marks", LongOf(*Her), Her->Speed, Her->Path.size()));
		const FleetWake::Step &End = Her->Path.back(), &Old = Her->Path.front();
		Check(std::fabs(End.X - 100.0) < 1.0 && End.Y < 200.0 - 0.4 * 247.0 && End.Y > 200.0 - 0.52 * 247.0, "it starts at her stern", Said("%.0f m behind her middle", 200.0 - End.Y));
		double Sharpest = 0.0;
		bool bAft = true, bOrder = true;
		for (size_t K = 1; K + 1 < Her->Path.size(); ++K)
		{
			const FleetWake::Step &A = Her->Path[K - 1], &B = Her->Path[K], &C = Her->Path[K + 1];
			const double Turn = std::atan2(C.Y - B.Y, C.X - B.X) - std::atan2(B.Y - A.Y, B.X - A.X);
			Sharpest = std::max(Sharpest, std::fabs(std::atan2(std::sin(Turn), std::cos(Turn))));
			bAft = bAft && A.Y < B.Y;
			bOrder = bOrder && A.T < B.T && A.Along < B.Along;
		}
		Check(bAft && bOrder && Sharpest < 0.02 && std::fabs(Old.X - 100.0) > 100.0, "and runs aft in one slow curve, oldest first", Said("%.0f m aside at its end, at most %.2f degrees from one mark to the next", std::fabs(Old.X - 100.0), Sharpest * 57.29578));
		// (one mark on the water, ten seconds on: gone aft by ten seconds of her speed)
		Run(Fleet, 50.0, 60.0, 1.0 / 60.0);
		Fleet.Lay({ Carrier }, Later);
		const double Along = Her->Path[Her->Path.size() - 5].Along, Was = Her->Path[Her->Path.size() - 5].Y;
		double Is = 1.0e9;
		for (const FleetWake::Step& P : Of(Later, 3)->Path)
		{
			if (std::fabs(P.Along - Along) < 0.01) Is = P.Y;
		}
		Check(std::fabs((Was - Is) - 10.0 * Her->Speed) < 3.0, "the water goes by as fast as she steams", Said("%.1f m in 10 s", Was - Is));
		// (any run of frames)
		std::string Worst;
		double Apart = 0.0;
		std::vector<FleetWake::Scene> Ways;
		for (const double Step : { 1.0 / 240.0, 1.0 / 30.0, 0.37, 7.0 })
		{
			AirWakes::Fleet One;
			One.Join(3, "cv", 0.0);
			Run(One, 0.0, 30.0, Step);
			One.Struck(3, "torpedo");
			Run(One, 30.0, 90.0, Step);
			Ways.emplace_back();
			One.Lay({ Carrier }, Ways.back());
		}
		for (const FleetWake::Scene& One : Ways)
		{
			const FleetWake::Ship &A = Ways[0].Ships.at(0), &B = One.Ships.at(0);
			Apart = std::max(Apart, std::fabs(A.Speed - B.Speed));
			for (size_t K = 1; K <= std::min(A.Path.size(), B.Path.size()); ++K)
			{
				const FleetWake::Step &P = A.Path[A.Path.size() - K], &Q = B.Path[B.Path.size() - K];
				Apart = std::max(Apart, std::hypot(P.X - Q.X, P.Y - Q.Y));
			}
		}
		Check(Apart < 0.75, "240 frames a second or one in seven seconds: the same wake", Said("%.2f m apart at the most", Apart));
		Check(AirWakes::Steams("dd") > 12.0 && AirWakes::Steams("ss") < 9.0 && AirWakes::Steams("mv") < 6.0, "warships at the fleet's speed, submarines and merchants at theirs", "");
	}

	void Losing()
	{
		std::printf("B. struck, and lost\n");
		AirWakes::Fleet Fleet;
		for (int K = 1; K <= 4; ++K) Fleet.Join(K, "cv", 0.0);
		const double Full = Fleet.SpeedOf(1);
		Fleet.Struck(2, "dive");
		Fleet.Struck(3, "torpedo");
		Fleet.Lost(4, "burn");
		Fleet.Advance(1.0 / 60.0);
		Check(Fleet.SpeedOf(3) > 0.99 * Full, "a ship of 30,000 tons does not stop dead", Said("%.2f of her speed in the frame after", Fleet.SpeedOf(3) / Full));
		Run(Fleet, 1.0 / 60.0, 90.0, 0.05);
		Check(std::fabs(Fleet.SpeedOf(1) - Full) < 1e-9 && Fleet.SpeedOf(2) < 0.9 * Full && Fleet.SpeedOf(3) < 0.7 * Full && Fleet.SpeedOf(3) < Fleet.SpeedOf(2) && Fleet.SpeedOf(4) < 0.05 * Full, "after a minute and a half: unhurt, a bomb, a torpedo, lost",
			Said("%.1f, %.1f, %.1f, %.1f m/s", Fleet.SpeedOf(1), Fleet.SpeedOf(2), Fleet.SpeedOf(3), Fleet.SpeedOf(4)));
		for (int K = 0; K < 12; ++K) Fleet.Struck(3, "torpedo");
		Run(Fleet, 90.0, 500.0, 0.05);
		Check(Fleet.SpeedOf(3) > 0.3 * Full, "one the battle keeps afloat goes on, slowly, however often she is struck", Said("%.1f m/s", Fleet.SpeedOf(3)));
		AirWakes::Berth Lost = Carrier;
		Lost.Key = 4;
		AirWakes::Berth None = Carrier;
		None.Key = 77;
		FleetWake::Scene Scene;
		Fleet.Lay({ Carrier, Lost, None }, Scene);
		Check(!Of(Scene, 4) && Of(Scene, 3) && !Of(Scene, 77), "the lost one's wake is gone in the end, the hurt one keeps hers, a stranger has none", Said("%zu ships", Scene.Ships.size()));
		// (her wake as she stops: never longer, and never a leap from one second to the next)
		AirWakes::Fleet Ends;
		Ends.Join(4, "cv", 0.0);
		Ends.Lost(4, "sink");
		double Most = 0.0, Before = 1.0e9, Gone = -1.0, Grew = 0.0;
		for (int K = 1; K <= 300; ++K)
		{
			Ends.Advance(K);
			Ends.Lay({ Lost }, Scene);
			const double Now = Scene.Ships.empty() ? 0.0 : LongOf(Scene.Ships[0]);
			if (K > 1)
			{
				Most = std::max(Most, Before - Now);
				Grew = std::max(Grew, Now - Before);
			}
			Before = Now;
			if (Now <= 0.0 && Gone < 0.0) Gone = K;
		}
		Check(Gone > 60.0 && Gone < 260.0 && Most < 40.0, "it runs out by itself", Said("gone after %.0f s, at most %.0f m shorter from one second to the next, %.0f m longer", Gone, Most, Grew));
		// (back in time, as a replay wound back, and far on)
		AirWakes::Fleet Leaps;
		Leaps.Join(3, "cv", 0.0);
		Run(Leaps, 0.0, 100.0, 0.05);
		Leaps.Advance(20.0);
		Leaps.Lay({ Carrier }, Scene);
		const double Back = LongOf(Scene.Ships.at(0));
		Leaps.Advance(5000.0);
		Leaps.Lay({ Carrier }, Scene);
		Check(Back > 900.0 && LongOf(Scene.Ships.at(0)) > 900.0, "wound back or far on, her wake is whole", Said("%.0f m and %.0f m", Back, LongOf(Scene.Ships.at(0))));
	}

	void Midway(const char* Path)
	{
		std::printf("C. the recorded fleet at Midway\n");
		std::string Text, Why;
		AirFeed::Recording Told;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Told, Why))
		{
			Check(false, "the recording is read", Path);
			return;
		}
		const std::vector<AirFeed::ShipRow>* Rows = nullptr;
		for (const AirFeed::Frame& View : Told.Views)
		{
			if (!View.ShipRows.empty())
			{
				Rows = &View.ShipRows;
				break;
			}
		}
		if (!Rows)
		{
			Check(false, "it has ships", "");
			return;
		}
		AirWakes::Fleet Fleet;
		std::vector<AirWakes::Berth> At;
		std::string Kinds;
		for (const AirFeed::ShipRow& Row : *Rows)
		{
			const AirFeed::HullSize Hull = AirFeed::HullOf(Row.Class, Row.Name, Row.Nation);
			Fleet.Join(Row.Id, Row.Class, 0.0);
			At.push_back({ Row.Id, Row.X, Row.Y, std::sin(Row.Face), std::cos(Row.Face), Hull.Long, Hull.Beam });
			Kinds += (Kinds.empty() ? "" : " ") + Row.Class;
		}
		FleetWake::Scene Scene;
		Fleet.Advance(0.05);
		Fleet.Lay(At, Scene);
		Check(Scene.Ships.size() == At.size() && At.size() > 3, "every ship makes way", Said("%zu: %s", At.size(), Kinds.c_str()));
		// (from low beside the first carrier, from the bombers' height, and from far off)
		const AirWakes::Berth& Her = At.front();
		struct View { const char* Name; double Aside, Up; };
		for (const View& From : { View{ "150 m off", 150.0, 40.0 }, View{ "3 km up", 1500.0, 3000.0 }, View{ "20 km off", 20000.0, 4000.0 } })
		{
			SeaFoam::Look By;
			By.EyeX = Her.X + Her.AheadY * From.Aside;
			By.EyeY = Her.Y - Her.AheadX * From.Aside;
			By.EyeZ = From.Up;
			const double Off = std::hypot(From.Aside, From.Up);
			By.WayX = (Her.X - By.EyeX) / Off;
			By.WayY = (Her.Y - By.EyeY) / Off;
			By.WayZ = -From.Up / Off;
			By.HalfWide = 0.5;
			SeaFoam::Sheet Sheet;
			double Best = 1.0e9;
			for (int K = 0; K < 7; ++K)
			{
				const auto Began = std::chrono::steady_clock::now();
				SeaFoam::Lay(Scene, By, Sheet);
				Best = std::min(Best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count());
			}
			// (each point to the ship it lies nearest behind: some for each, none well ahead of her bow)
			std::map<int, int> Hers;
			int Wild = 0;
			for (const SeaFoam::Point& P : Sheet.Points)
			{
				bool bAny = false;
				for (const AirWakes::Berth& One : At)
				{
					const double Ahead = (P.X - One.X) * One.AheadX + (P.Y - One.Y) * One.AheadY, Side = (P.X - One.X) * One.AheadY - (P.Y - One.Y) * One.AheadX;
					if (Ahead < 0.6 * One.Long && Ahead > -1500.0 && std::fabs(Side) < 700.0)
					{
						++Hers[One.Key];
						bAny = true;
					}
				}
				Wild += bAny ? 0 : 1;
			}
			bool bSane = true;
			for (const SeaFoam::Point& P : Sheet.Points) bSane = bSane && std::isfinite(P.X) && std::isfinite(P.Y) && std::isfinite(P.Z) && P.Z >= 0.0f && P.Z < 12.0f;
			Check(Hers.size() == At.size() && Wild == 0 && bSane && Sheet.Points.size() < 30000 && Best < 6.0, From.Name,
				Said("foam at %zu of %zu ships, %zu points, %zu triangles, %.2f ms", Hers.size(), At.size(), Sheet.Points.size(), Sheet.Index.size() / 3, Best));
		}
	}

	int Source(const std::string& Root)
	{
		std::printf("D. the scene's side\n");
		std::string Battle, Stage, Sea, Head;
		if (!ReadText(Root + "/Battle/AirBattle.cpp", Battle) || !ReadText(Root + "/Battle/AirStage.cpp", Stage) || !ReadText(Root + "/Battle/SeaBattle.cpp", Sea) || !ReadText(Root + "/Battle/AirStage.h", Head))
		{
			Check(false, "the sources are read", Root);
			return 1;
		}
		auto Has = [](const std::string& Text, const char* What) { return Text.find(What) != std::string::npos; };
		Check(Has(Battle, "!FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirNoWakes\")) && Stage->SetWakes(true)"), "the air battle asks for the wakes, and one word on its command line leaves them out", "");
		Check(!Has(Sea, "SetWakes("), "the sea battles, whose ships steam, do not", "");
		const size_t Ticks = Stage.find("void AAirStage::Advance("), Lays = Stage.find("LayWakes(Now);", Ticks), Asks = Stage.rfind("if (Wakes.IsValid())", Lays);
		Check(Ticks != std::string::npos && Lays != std::string::npos && Asks > Ticks && Lays - Asks < 60, "nothing is laid where nobody asked", "");
		const size_t Hits = Stage.find("void AAirStage::Hit("), Struck = Stage.find("WakeStruck(Id, Strike);", Hits), Tells = Stage.find("void AAirStage::WakeStruck("), Sinks = Stage.find("void AAirStage::Sink("), Lost = Stage.find("Wakes->Fleet.Lost(Id", Sinks);
		Check(Struck != std::string::npos && Struck < Sinks && Tells != std::string::npos && Stage.find("Wakes->Fleet.Struck(Id", Tells) - Tells < 300 && Lost != std::string::npos && Lost - Sinks < 1200, "a hit slows her, her end stops her", "");
		const size_t Lay = Stage.find("void AAirStage::LayWakes(");
		Check(Lay != std::string::npos && Stage.find("if (Ship.bHarbour || Ship.bDocked || Ship.bUnderWay)", Lay) - Lay < 1800, "none in a harbour or a dock", "");
		Check(Has(Stage, "M_SeaFoam.M_SeaFoam") && Has(Stage, "the ships make no wakes"), "and none, told once, where the foam's material has not been built", "");
		Check(Has(Stage, "WakeMesh->SetTranslucentSortPriority(-46)") && Has(Battle, "CloudShadows->SetTranslucentSortPriority(-40)") && Has(Battle, "DeckSheet->SetTranslucentSortPriority(-45)") && Has(Battle, "HazeBand->SetTranslucentSortPriority(-48)"), "drawn over the far haze, under the clouds, their shadows and the smoke", "");
		return Failures > 0 ? 1 : 0;
	}
}

int main(int Count, char** Given)
{
	if (Count == 3 && std::string(Given[1]) == "--source") return Source(Given[2]);
	if (Count != 2)
	{
		std::printf("Usage: air_wakes_test <midway-fleet.json> | --source <Source/TheaterCommand>\n");
		return 1;
	}
	WayOfHers();
	Losing();
	Midway(Given[1]);
	std::printf(Failures == 0 ? "all passed\n" : "%d FAILED\n", Failures);
	return Failures > 0 ? 1 : 0;
}
