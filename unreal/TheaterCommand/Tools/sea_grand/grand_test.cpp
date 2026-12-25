// The cloud test of Battle/SeaGrand (Tools/sea_grand/run.sh): the camera shaken by the guns, and the battle's hour.
//
//   grand_test <Source/TheaterCommand>

#include "Battle/SeaDayCore.h"
#include "Battle/SeaGrand.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

using SeaGrand::Body;
using SeaGrand::Jolt;
using SeaGrand::Vec;
using SeaShow::Fx;
using SeaShow::FxKind;

namespace
{
	int Checks = 0, Failed = 0;

	void Is(bool bOk, const std::string& What)
	{
		++Checks;
		if (bOk) return;
		++Failed;
		std::printf("  FAILED %s\n", What.c_str());
	}

	std::string Said(const char* Form, double A, double B = 0.0, double C = 0.0)
	{
		char S[240];
		std::snprintf(S, sizeof(S), Form, A, B, C);
		return S;
	}

	Fx Of(FxKind Kind, const char* What, double Size, double East)
	{
		Fx E;
		E.Kind = Kind;
		E.What = What;
		E.Size = Size;
		E.At = { East, 0.0, 10.0 };
		return E;
	}

	double Turned(const Jolt& J) { return std::max({ std::fabs(J.Pitch), std::fabs(J.Yaw), std::fabs(J.Roll) }); }

	struct Felt
	{
		/** From: battle seconds after it went off; For: how long he feels it, by his own clock. */
		double Most = 0.0, From = -1.0, For = 0.0;
	};

	/** What the camera feels of one thing that goes off at 10 s, its own breath taken off. */
	Felt Feels(const Fx& E, double Lens = 50.0, double Strength = 1.0, double Pace = 1.0)
	{
		Body One, Calm;
		Felt Out;
		double Began = 0.0;
		const double Dt = 1.0 / 60.0;
		bool bHeard = false;
		for (double T = 9.0, Real = 0.0; Real < 45.0; T += Dt * Pace, Real += Dt)
		{
			if (!bHeard && T >= 10.0)
			{
				One.Hear({ E }, T);
				bHeard = true;
			}
			const Vec Eye{ 0.0, 0.0, 10.0 };
			const Jolt A = One.Feel(Eye, T, Dt, Lens, Strength), B = Calm.Feel(Eye, T, Dt, Lens, Strength);
			const double Off = Turned({ A.Pitch - B.Pitch, A.Yaw - B.Yaw, A.Roll - B.Roll });
			Out.Most = std::max(Out.Most, Off);
			if (Off > 0.01)
			{
				if (Out.From < 0.0)
				{
					Out.From = T - 10.0;
					Began = Real;
				}
				Out.For = Real - Began;
			}
		}
		return Out;
	}

	std::string Read(const std::string& Path)
	{
		std::ifstream In(Path);
		std::stringstream All;
		All << In.rdbuf();
		return All.str();
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2) return 2;
	const std::string Src = std::string(Argv[1]) + "/";

	// ---- What shakes it, and when ----------------------------------------------------------------------------------------
	const Felt Beside = Feels(Of(FxKind::Salvo, "bb", 406.0, 60.0)), Off = Feels(Of(FxKind::Salvo, "bb", 406.0, 1000.0)), Far = Feels(Of(FxKind::Salvo, "bb", 406.0, 9000.0));
	std::printf("  a battleship's broadside: 60 m off %.2f degrees, 1,000 m off %.2f after %.1f s, 9,000 m off %.2f\n", Beside.Most, Off.Most, Off.From, Far.Most);
	Is(Beside.Most > 0.5 && Beside.Most < 1.6, Said("her own broadside knocks the picture about: %.2f degrees", Beside.Most));
	Is(Off.Most > 0.05 && Off.Most < 0.45 * Beside.Most, Said("a kilometre off it is a tremble: %.2f", Off.Most));
	Is(Far.Most < 0.12, Said("on the horizon hardly felt: %.2f", Far.Most));
	Is(std::fabs(Off.From - 1000.0 / SeaGrand::Sound) < 0.15, Said("it comes with its sound, 2.9 s after the flash: %.2f", Off.From));
	Is(Beside.From < 0.3, Said("beside her at once: %.2f", Beside.From));
	Is(Beside.For > 1.0 && Beside.For < 5.5, Said("and it dies away: %.1f s", Beside.For));
	const Felt Quick = Feels(Of(FxKind::Salvo, "bb", 406.0, 1000.0), 50.0, 1.0, 4.0);
	Is(std::fabs(Quick.From - 1000.0 / SeaGrand::Sound) < 0.3 && Quick.For > 0.6 * Off.For, Said("at four times the pace the sound comes by the battle's clock and dies by his: after %.2f, for %.2f s and %.2f", Quick.From, Quick.For, Off.For));

	const Felt Heavy = Feels(Of(FxKind::Splash, "", 380.0, 90.0)), Light = Feels(Of(FxKind::Splash, "", 127.0, 90.0));
	Is(Heavy.Most > 0.12 && Heavy.Most > 1.5 * Light.Most, Said("a heavy shell in the water 90 m off is felt (%.2f), a destroyer's less (%.2f)", Heavy.Most, Light.Most));
	const Felt Torpedo = Feels(Of(FxKind::TorpedoHit, "", 1.0, 200.0)), Magazine = Feels(Of(FxKind::Sink, "explode", 1.0, 2000.0));
	Is(Torpedo.Most > 0.15, Said("a torpedo's blow 200 m off: %.2f", Torpedo.Most));
	Is(Magazine.Most > 0.2, Said("a magazine 2 km off: %.2f", Magazine.Most));
	Is(Feels(Of(FxKind::ShipGun, "", 1.0, 100.0)).Most == 0.0 && Feels(Of(FxKind::Sink, "sink", 0.0, 100.0)).Most == 0.0, "the small guns and a ship that slips under shake nothing");

	// ---- How much of it --------------------------------------------------------------------------------------------------
	const Felt Long = Feels(Of(FxKind::Salvo, "bb", 406.0, 60.0), 10.0);
	Is(Long.Most <= 1.0 && Long.Most < 0.45 * Beside.Most + 0.6, Said("a long lens keeps its picture: %.2f degrees at 10 across", Long.Most));
	Is(Feels(Of(FxKind::Salvo, "bb", 406.0, 60.0), 50.0, 0.0).Most == 0.0, "none of it where none is wanted");
	const Felt Third = Feels(Of(FxKind::Salvo, "bb", 406.0, 60.0), 50.0, 0.35);
	Is(std::fabs(Third.Most - 0.35 * Beside.Most) < 0.02, Said("in his own view a third: %.2f", Third.Most));

	{
		// everything at once, close by
		Body One;
		double Most = 0.0;
		std::vector<Fx> All;
		for (int K = 0; K < 60; ++K) All.push_back(Of(K % 2 ? FxKind::BombHit : FxKind::Salvo, "bb", 406.0, 30.0 + K));
		for (double T = 0.0; T < 12.0; T += 1.0 / 60.0)
		{
			if (std::fmod(T, 0.5) < 1.0 / 60.0) One.Hear(All, T);
			const Jolt J = One.Feel({ 0.0, 0.0, 10.0 }, T, 1.0 / 60.0, 50.0, 1.0);
			Most = std::max(Most, Turned(J));
			Is(One.Count() <= 40 && std::isfinite(J.Pitch) && std::isfinite(J.Yaw) && std::isfinite(J.Roll), "never more than it keeps count of");
		}
		Is(Most < 1.2, Said("whatever goes off, never more than a fiftieth of the picture: %.2f degrees of 50", Most));
		One.Still();
		Is(One.Count() == 0, "the battle skipped on: nothing left of it");
	}
	{
		// the battle held: the picture too
		Body One;
		Jolt Was;
		double Moved = 0.0, Alive = 0.0;
		for (int K = 0; K < 600; ++K)
		{
			const Jolt J = One.Feel({ 0.0, 0.0, 10.0 }, K < 300 ? K / 60.0 : 5.0, 1.0 / 60.0, 50.0, 1.0);
			if (K > 301) Moved = std::max(Moved, Turned({ J.Pitch - Was.Pitch, J.Yaw - Was.Yaw, J.Roll - Was.Roll }));
			if (K < 300) Alive = std::max(Alive, Turned(J));
			Was = J;
		}
		Is(Moved == 0.0, "the battle held, the picture stands");
		Is(Alive > 0.02 && Alive < 0.15, Said("the battle running, the hands that hold it are alive: %.3f degrees", Alive));
	}

	// ---- The hour --------------------------------------------------------------------------------------------------------
	int Low = 0, All = 0, Morning = 0, Wrong = 0;
	double Least = 90.0, First = 24.0, Last = 0.0;
	for (const double Lat : { -40.0, -10.0, 0.0, 9.0, 20.0, 35.0, 43.0, 54.0, 60.0 })
		for (int Month = 0; Month < 12; ++Month)
			for (uint64_t Seed = 1; Seed <= 200; ++Seed)
			{
				const double Hour = SeaGrand::HourOf(Seed * 7919, Lat, Month);
				double From = 0.0, Up = 0.0, Noon = 0.0;
				SeaDay::SunAt(Lat, Month, Hour, From, Up);
				SeaDay::SunAt(Lat, Month, 12.0, From, Noon);
				if (Hour != SeaGrand::HourOf(Seed * 7919, Lat, Month) || !(Hour >= 5.0 && Hour <= 19.0)) ++Wrong;
				First = std::min(First, Hour);
				Last = std::max(Last, Hour);
				++All;
				if (Up < 16.5 && Noon > 20.0)
				{
					++Low;
					Morning += Hour < 12.0 ? 1 : 0;
				}
				if (Noon > 20.0) Least = std::min(Least, Up);
			}
	std::printf("  the hour: a low sun in %.0f of 100 battles, %.0f of 100 of those in the morning, never under %.1f degrees, %.1f to %.1f o'clock\n", 100.0 * Low / All, 100.0 * Morning / std::max(Low, 1), Least, First, Last);
	Is(Wrong == 0, "every battle has its hour, the same each time");
	Is(Low > 0.5 * All && Low < 0.75 * All, Said("a low sun more often than not, not always: %.0f of %.0f", Low, All));
	Is(Morning > 0.4 * Low && Morning < 0.6 * Low, "mornings and evenings");
	Is(Least > 0.0, Said("never a sun that has set: %.1f", Least));
	Is(SeaGrand::HourOf(1, 80.0, 0) >= 8.0 && SeaGrand::HourOf(2, 80.0, 0) <= 16.0, "in the polar night, somewhere about noon");
	Is(SeaGrand::KeyOf(12.0) == 1.0 && SeaGrand::KeyOf(40.0) == 1.0 && SeaGrand::KeyOf(6.0) > 1.2 && SeaGrand::KeyOf(6.0) < 1.5, "the lamp as it is from 12 degrees up, stronger under that");
	Is(SeaGrand::FillOf(24.0) == 1.0 && SeaGrand::FillOf(60.0) == 1.0 && SeaGrand::FillOf(17.0) == 1.3 && SeaGrand::FillOf(10.0) == 1.6 && SeaGrand::FillOf(6.0) == 1.6, "the sky's light as it is from 24 degrees up, stronger under a low sun");

	// ---- The scene's lines -----------------------------------------------------------------------------------------------
	const std::string Scene = Read(Src + "Battle/SeaBattle.cpp"), Live = Read(Src + "Battle/SeaBattleLive.cpp"), Rows = Read(Src + "Release2Ship.cpp"), Switches = Read(Src + "Battle/SeaLookSwitches.h");
	auto Has = [](const std::string& Text, const char* What) { return Text.find(What) != std::string::npos; };
	Is(Has(Scene, "if (SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaGrand=\"))\n\t{\n\t\tGrandBody = MakeShared<SeaGrand::Body>();"), "only its own switch makes it");
	Is(Has(Scene, "GrandBody ? GrandFacing(S.BattleT) : EyeFacing);"), "without it the camera is turned as before");
	Is(Has(Scene, "TEXT(\"TheaterSeaHour=\"), Asked) || Asked < 5.0f || Asked > 19.0f)\n\t\t{\n\t\t\tHour = SeaGrand::HourOf("), "an hour asked for is kept");
	Is(Has(Scene, "if (bSkip)\n\t\t{\n\t\t\tGrandBody->Still();"), "nothing is felt of what was skipped");
	Is(Has(Live, "if (GrandBody)\n\t\t{\n\t\t\tL.Film.bGrand = true;"), "the film's great shots come only with it");
	const size_t Row = Rows.find("TEXT(\"seagrand\")");
	Is(Row != std::string::npos && Rows.substr(Row, Rows.find('\n', Row) - Row).find("TEXT(\"-TheaterSeaGrand=1\")") != std::string::npos, "it stands on the release 2 list");
	Is(Has(Switches, "{ \"TheaterSeaGrand=\", \"0\", \"own\", \"grand\", true }"), "and among the sea's switches, off as made");

	std::printf("sea_grand: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
