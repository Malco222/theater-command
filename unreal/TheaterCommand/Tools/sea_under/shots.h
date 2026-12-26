#pragma once
// The moments that Tools/sea_under/look.cpp draws, each laid out by hand in board metres: a Type VII boat heads east from (0, 0).
namespace
{
	Model& Get(const std::string& Name, const std::string& Form = "near")
	{
		static std::map<std::string, Model> Kept;
		const auto It = Kept.find(Name);
		if (It != Kept.end()) { return It->second; }
		return Kept[Name] = ReadShip(Name, Form);
	}
	Model& Fish(double Turn)
	{
		static Model One;
		std::vector<SeaUnderFilm::Corner> Corners;
		SeaUnderFilm::MakeFish(Turn, Corners);
		One = OfCorners(Corners);
		return One;
	}
	Model& Drum()
	{
		static Model One;
		if (One.Points.empty())
		{
			std::vector<SeaUnderFilm::Corner> Corners;
			SeaUnderFilm::MakeDrum(Corners);
			One = OfCorners(Corners);
		}
		return One;
	}
	P3 Told(const std::string& Name, const P3& Else) { return P3(Of(Name + "x", Else.X), Of(Name + "y", Else.Y), Of(Name + "z", Else.Z)); }

	bool Shot(const std::string& Name, double T, Scene& S)
	{
		S.T = 40.0 + T;
		S.Day.See = Of("see", 85.0);
		S.Day.Daylight = Of("day", 1.0);
		S.Day.SunUp = Of("sunup", 42.0);
		S.Day.SunFrom = Of("sunfrom", 300.0);
		S.Day.Ripples = Of("ripples", 1.0);
		const std::string Boat = Word("boat", "Submarine_GER"), Prey = Word("prey", "Freighter");
		if (Name == "stalk" || Name == "fire")
		{
			const double Deep = Of("deep", 9.2);
			const Laid Her{ &Get(Boat), P3(0.0, 0.0, -Deep), 90.0, Of("pitch", 0.0), 0.0, 0.5f };
			S.Things.push_back(Her);
			Lengthwise(S, Her, 0.0);
			SeaUnderFilm::LayScrews(Her.Place(P3(-33.0, 0.0, -2.6)), 90.0, 1.5, 0.12, 1.6, 0.3, S.Clouds);
			if (Name == "stalk")
			{
				S.Eye = Told("eye", P3(50.0, -24.0, -17.0));
				S.Look = Told("look", P3(6.0, 2.0, -8.0));
				S.Lens = Of("lens", 55.0);
				return true;
			}
			// (two eels out of their tubes, the second a second and a half behind the first)
			for (int K = 0; K < 2; ++K)
			{
				const double Out = Of("since", 1.35) + T - 1.5 * K;
				if (Out < 0.0) { continue; }
				const P3 Tube = Her.Place(K == 0 ? P3(30.0, 0.54, -1.5) : P3(29.9, -0.37, -2.6));
				const double Ran = Out * 10.0 + 0.5 * 4.0 * std::min(Out, 1.4) * std::min(Out, 1.4) + 5.6 * std::max(Out - 1.4, 0.0);
				Laid Eel{ &Fish(Out * 900.0), P3(Tube.X - 3.6 + Ran, Tube.Y, Tube.Z - 0.25 * std::min(Out, 1.0)), 90.0, -0.8, 0.0, 0.7f };
				S.Things.push_back(Eel);
				SeaUnderFilm::LayTubeAir(Tube, 90.0, Out, 0.17 + 0.4 * K, S.Clouds);
				if (Out > 0.5) { SeaUnderFilm::LayTrail(Eel.Place(P3(-3.75, 0.0, 0.0)), 90.0, Ran - 7.0, 12.0, 0.7 + 0.2 * K, S.Clouds); }
			}
			S.Eye = Told("eye", P3(54.0, -13.0, -13.0));
			S.Look = Told("look", P3(33.0, 1.0, -10.4));
			S.Lens = Of("lens", 58.0);
			return true;
		}
		if (Name == "run" || Name == "hit")
		{
			// (she steams north past the end of the eel's run)
			Laid Ship{ &Get(Prey), P3(0.0, 0.0, 0.0), 0.0, 0.0, 0.0, 0.5f };
			S.Things.push_back(Ship);
			Lengthwise(S, Ship, 0.9);
			SeaUnderFilm::LayScrews(Ship.Place(P3(-60.0, 0.0, -4.6)), 0.0, 6.0, 0.9, 0.0, 0.2, S.Clouds);
			const double Side = -0.5 * Ship.What->Beam;
			const P3 At(Side, Of("at", 8.0), -3.6);
			if (Name == "run")
			{
				const double Left = Of("left", 46.0);
				Laid Eel{ &Fish(T * 900.0), P3(At.X - Left, At.Y, At.Z), 90.0, 0.0, 0.0, 0.7f };
				S.Things.push_back(Eel);
				SeaUnderFilm::LayTrail(Eel.Place(P3(-3.75, 0.0, 0.0)), 90.0, 400.0, 15.4, 0.7, S.Clouds);
				S.Eye = Told("eye", P3(Eel.At.X - 10.5, Eel.At.Y - 2.6, Eel.At.Z - 1.5));
				S.Look = Told("look", P3(Eel.At.X + 30.0, Eel.At.Y + 5.0, Eel.At.Z - 1.6));
				S.Lens = Of("lens", 70.0);
				return true;
			}
			SeaUnderFilm::LayStrike(At, P3(0.0, -1.0, 0.0), P3(1.0, 0.0, 0.0), Of("since", 0.22) + T, 280.0, 0.33, S.Clouds, S.Blows);
			SeaUnderFilm::LayTrail(P3(At.X - 1.0, At.Y, At.Z), 90.0, 400.0, 15.4, 0.7, S.Clouds);
			S.Eye = Told("eye", P3(-46.0, -26.0, -19.0));
			S.Look = Told("look", P3(-4.0, 8.0, -4.0));
			S.Lens = Of("lens", 62.0);
			return true;
		}
		if (Name == "charges")
		{
			if (Given.find("deep") == Given.end()) { Given["deep"] = "38"; }
			const double Deep = Of("deep", 38.0);
			const Laid Her{ &Get(Boat), P3(0.0, 0.0, -Deep), 90.0, Of("pitch", -6.0), Of("roll", 9.0), 0.5f };
			S.Things.push_back(Her);
			Lengthwise(S, Her, 0.0);
			SeaUnderFilm::LayScrews(Her.Place(P3(-33.0, 0.0, -2.6)), 90.0, 3.5, 0.35, 1.6, 0.3, S.Clouds);
			const Laid Hunter{ &Get("Destroyer_UK"), P3(46.0, 34.0, 0.0), 70.0, 0.0, 0.0, 0.5f };
			S.Things.push_back(Hunter);
			Lengthwise(S, Hunter, 1.0);
			SeaUnderFilm::LayScrews(Hunter.Place(P3(-54.0, 0.0, -2.8)), 70.0, 9.0, 1.0, 2.2, 0.2, S.Clouds);
			// (one going off off her port quarter, one just before it, the rest still on their way down)
			SeaUnderFilm::LayBurst(Told("at", P3(-15.0, -13.0, -Deep + 2.0)), Of("since", 0.16) + T, 136.0, 0.33, 7, S.Clouds, S.Blows);
			SeaUnderFilm::LayBurst(P3(-4.0, 24.0, -Deep + 6.0), Of("since", 0.16) + 2.1 + T, 136.0, 0.83, 7, S.Clouds, S.Blows);
			const double Falls[][5] = { { 6.0, 9.0, -25.0, 20.0, 35.0 }, { 18.0, -5.0, -17.0, 110.0, -20.0 }, { 25.0, 15.0, -9.0, 60.0, 60.0 }, { 31.5, -21.5, -Deep + 3.4, 25.0, 62.0 } };
			for (const auto& F2 : Falls)
			{
				Laid One{ &Drum(), P3(F2[0], F2[1], F2[2] - 3.0 * T), F2[3], F2[4] + 40.0 * T, 0.0, 0.5f };
				S.Things.push_back(One);
				SeaUnderFilm::Cloud Tail;
				Tail.A = P3(One.At.X, One.At.Y, One.At.Z + 0.3);
				Tail.B = P3(One.At.X + 0.3, One.At.Y, std::min(One.At.Z + 9.0, -0.5));
				Tail.Ra = 0.18; Tail.Rb = 0.55; Tail.Thick = 0.75; Tail.Luck = F2[0] * 0.13; Tail.Beads = 1.0;
				S.Clouds.push_back(Tail);
			}
			S.Eye = Told("eye", P3(43.0, -27.0, -Deep - 4.0));
			S.Look = Told("look", P3(2.0, 3.0, -Deep + 6.0));
			S.Lens = Of("lens", 60.0);
			return true;
		}
		return false;
	}
}
