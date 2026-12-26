// The film's night over a sea battle (Battle/SeaDayCore's FilmNight; the row "seanights"), held to what it is for: a night
// that looks like night and can still be played. No engine. What the pictures were chosen by, on the cloud's own film of the
// night battles, is written here as numbers, so that a later change to one lamp cannot quietly put the ships out.
// Usage: Tools/sea_waves/run_night_sky.sh
#include "Battle/SeaDayCore.h"
#include "Battle/SeaFilmSky.h"
#include "Battle/ShipSeaCore.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace
{
	int Checks = 0, Failed = 0;
	void Check(bool bTrue, const std::string& What)
	{
		++Checks;
		if (!bTrue)
		{
			++Failed;
			std::printf("FAILED: %s\n", What.c_str());
		}
	}

	SeaDay::Field NightOver(double MoonUp, double MoonLit, double MoonFrom = 140.0, uint64_t Seed = 77)
	{
		SeaDay::Field F;
		F.Lat = -9.0;
		F.Lon = 160.0;
		F.Month = 10;
		F.Seed = Seed;
		F.Wind = 7.0;
		F.bLight = true;
		F.SunUp = -18.0;
		F.MoonUp = MoonUp;
		F.MoonLit = MoonLit;
		F.MoonFrom = MoonFrom;
		return F;
	}

	SeaDay::Look LookAt(const SeaDay::Field& F, const SeaDay::CloudsLeave& Under)
	{
		SeaDay::Asked A;
		A.Day = SeaDay::Mode::Field;
		const SeaDay::Look True = SeaDay::LookOf(F, SeaDay::StageSun(), A, SeaDay::TodayScene());
		return SeaDay::FilmNight(True, SeaDay::FilmNightOf(F), SeaDay::TodayScene(), Under, A.UnitsPerMetre);
	}

	double Lum(const SeaDay::Rgb& C) { return 0.2126 * C.R + 0.7152 * C.G + 0.0722 * C.B; }

	/** The engine's film curve (its toe, straight and shoulder as shipped), on one light. */
	double Curve(double C)
	{
		constexpr double Slope = 0.88, Toe = 0.55, Shoulder = 0.26, WhiteClip = 0.04, Mid = 0.18;
		constexpr double ToeScale = 1.0 - Toe, ShoulderScale = 1.0 + WhiteClip - Shoulder;
		const double L = std::log10(std::max(C, 1e-9)), Bt = Mid / ToeScale - 1.0;
		const double ToeAt = std::log10(Mid) - 0.5 * std::log((1.0 + Bt) / (1.0 - Bt)) * (ToeScale / Slope);
		const double StraightAt = (1.0 - Toe) / Slope - ToeAt, ShoulderAt = Shoulder / Slope - StraightAt;
		const double Straight = Slope * (L + StraightAt);
		const double T = L < ToeAt ? 2.0 * ToeScale / (1.0 + std::exp((-2.0 * Slope / ToeScale) * (L - ToeAt))) : Straight;
		const double S = L > ShoulderAt ? 1.0 + WhiteClip - 2.0 * ShoulderScale / (1.0 + std::exp((2.0 * Slope / ShoulderScale) * (L - ShoulderAt))) : Straight;
		const double Between = std::min(std::max((L - ToeAt) / (ShoulderAt - ToeAt), 0.0), 1.0), K = ShoulderAt < ToeAt ? 1.0 - Between : Between;
		return T + (S - T) * (3.0 - 2.0 * K) * K * K;
	}

	/** A light as the screen shows it, 0 to 255: the lens's stops, its contrast about middle grey, the film curve. */
	double Pixel(const SeaDay::Rgb& Light, double Stops, double Contrast)
	{
		const double V = std::min(std::max(Curve(std::pow(Lum(Light) * std::exp2(Stops) / 0.18, Contrast) * 0.18), 0.0), 1.0);
		return 255.0 * (V <= 0.0031308 ? 12.92 * V : 1.055 * std::pow(V, 1.0 / 2.4) - 0.055);
	}

	/** Grey steel of a hull (it gives back 0.18 of what falls on it) in the key's light square on, and in the shadow. */
	SeaDay::Rgb Steel(const SeaDay::Look& L, const SeaDay::CloudsLeave& Under, bool bLit)
	{
		const double Back = 0.18 / 3.14159265;
		auto Of = [&](double Key, double Fill) { return Back * ((bLit ? L.KeyLight * Under.Key * Key : 0.0) + (L.SkyLight + L.FillLight) * Under.Above * Fill * 3.14159265 * 0.5); };
		return { Of(L.KeyTint.R, L.FillTint.R), Of(L.KeyTint.G, L.FillTint.G), Of(L.KeyTint.B, L.FillTint.B) };
	}

	/** One night's picture: what must be so whatever the moon and the clouds. */
	void Picture(const char* Name, const SeaDay::Field& F, const SeaDay::CloudsLeave& Under)
	{
		const std::string Of = std::string(Name) + ": ";
		const SeaDay::NightFilm N = SeaDay::FilmNightOf(F);
		const SeaDay::Look L = LookAt(F, Under);
		const double Sky = Pixel(L.SeaSkyLight, L.Bias, L.Contrast), Lit = Pixel(Steel(L, Under, true), L.Bias, L.Contrast), Shade = Pixel(Steel(L, Under, false), L.Bias, L.Contrast), DaySky = Pixel(SeaDay::BuiltInScene(100.0).SeaSkyLight, 0.0, 1.42);
		std::printf("%-34s moon %.2f; the horizon %3.0f of 255 (by day %3.0f), a hull lit %3.0f, in the shadow %3.0f; the unlit at %.3f; a flame %.1f times its light by day\n",
			Name, N.Moon, Sky, DaySky, Lit, Shade, L.UnlitShare, std::exp2(L.Bias));
		Check(Sky > 38.0 && Sky < 120.0, Of + "the horizon is dark, and not black: a ship stands out against it");
		Check(Sky < 0.6 * DaySky, Of + "and nothing like the day's");
		Check(Lit > 34.0, Of + "a hull in the moon's light can be seen");
		Check(Shade > 12.0 && Shade < Lit, Of + "and her shadow side is no hole");
		Check(L.SeaSkyLight.B > 1.6 * L.SeaSkyLight.R, Of + "the sky is blue");
		Check(std::exp2(L.Bias) > 2.4, Of + "fire, flashes and star shells burn brighter than by day");
		Check(L.Contrast > 1.0 && L.Contrast < 1.3, Of + "a softer lens than the day's 1.42, which drowns a night");
		Check(L.UnlitShare < 0.2, Of + "foam and splashes do not glow");
		Check(std::fabs(Lum(L.FoamTint) - 1.0) < 1e-9 && L.FoamTint.B > 1.5 * L.FoamTint.R, Of + "foam is as blue as the light on it, and no brighter for that");
		Check(Lum(L.HourLight) < 0.25 && L.HourLight.B > L.HourLight.R, Of + "smoke is dark, and blue rather than brown");
		// (the engine's own sky, lit by the key, comes out at the horizon the haze and the sea have)
		const SeaDay::Rgb Now = SeaDay::BuiltInScene(100.0).SeaSkyLight;
		const SeaDay::Rgb Made{ L.Behind.R * L.KeyShare * Under.Key * L.KeyLamp.R, L.Behind.G * L.KeyShare * Under.Key * L.KeyLamp.G, L.Behind.B * L.KeyShare * Under.Key * L.KeyLamp.B };
		const SeaDay::Rgb Want{ L.SeaSkyLight.R / Now.R, L.SeaSkyLight.G / Now.G, L.SeaSkyLight.B / Now.B };
		Check(std::fabs(Made.R - Want.R) < 1e-9 && std::fabs(Made.G - Want.G) < 1e-9 && std::fabs(Made.B - Want.B) < 1e-9, Of + "sky, haze and water end in one horizon");
		Check(L.Air.Kind == SeaDay::HazeKind::Today && L.Air.Start == SeaDay::BuiltInScene(100.0).FogStart && !L.Air.bSun, Of + "the air is the clear day's: the rules say who is seen");
		// (the engine takes the air's share off the lamp of its sky, wherever that is worked out: what is left on the sea is the
		// night's blue at the night's strength, or a low moon would turn the battle orange and halve its light)
		const SeaDay::LampPaint Told = SeaDay::PaintOf(L.KeyLamp);
		const double High = L.Key.Toward.Z;
		const SeaDay::Rgb Lands{ Told.Strength * Told.Colour.R * ShipSeaCore::AirLeaves(0, High), Told.Strength * Told.Colour.G * ShipSeaCore::AirLeaves(1, High), Told.Strength * Told.Colour.B * ShipSeaCore::AirLeaves(2, High) };
		Check(!L.bPerPixelTransmittance && std::fabs(Lands.R - L.KeyTint.R) < 1e-9 && std::fabs(Lands.G - L.KeyTint.G) < 1e-9 && std::fabs(Lands.B - L.KeyTint.B) < 1e-9, Of + "what lands of the moon's light is blue and whole, however low she stands");
		for (const SeaDay::LampPaint& Lamp : { Told, SeaDay::PaintOf(L.FillTint) })
		{
			Check(std::max({ Lamp.Colour.R, Lamp.Colour.G, Lamp.Colour.B }) <= 1.0 && std::min({ Lamp.Colour.R, Lamp.Colour.G, Lamp.Colour.B }) > 0.1 && Lamp.Strength >= 1.0 && Lamp.Strength < 5.0, Of + "a lamp's colour keeps within its bytes, its strength does the rest");
		}
		Check(L.StarShare > 0.4 && L.Stars.Visible > 0.4, Of + "there are stars");
	}
}

int main()
{
	using namespace SeaDay;
	const CloudsLeave Clear;
	auto Beneath = [](LandDome::Kind Picture)
	{
		const SeaFilmSky::Day D = SeaFilmSky::Under(Picture, false, 30.0);
		CloudsLeave Out;
		Out.Key = D.Sun;
		Out.Above = D.Above;
		Out.Horizon = D.Horizon;
		return Out;
	};
	Picture("a full moon, a clear sky", NightOver(40.0, 1.0), Clear);
	Picture("a full moon, low cloud", NightOver(22.0, 1.0), Beneath(LandDome::Kind::Low));
	Picture("a half moon, towers", NightOver(9.0, 0.55), Beneath(LandDome::Kind::Towers));
	Picture("a thin moon just up, fair", NightOver(3.0, 0.2), Beneath(LandDome::Kind::Fair));
	Picture("no moon, clear", NightOver(-20.0, 0.9), Clear);
	Picture("no moon, a closed deck", NightOver(-20.0, 0.0), Beneath(LandDome::Kind::Deck));

	// The key stands where the moon does, never so low that she lights no deck; without her it comes from the side.
	const Look Full = LookAt(NightOver(40.0, 1.0, 140.0), Clear), Low = LookAt(NightOver(4.0, 1.0, 250.0), Clear), None = LookAt(NightOver(-5.0, 1.0), Clear);
	Check(Full.Key.Kind == BodyKind::Moon && std::fabs(Full.Key.Up - 40.0) < 1e-9 && std::fabs(Full.Key.From - 140.0) < 1e-9, "the moon that is seen is the moon that lights");
	Check(Low.Key.Kind == BodyKind::Moon && Low.Key.Up >= 12.0 && std::fabs(Low.Key.From - 250.0) < 1e-9, "a low moon still lights a deck, from her own side");
	Check(None.Key.Kind == BodyKind::Glow && None.Key.Up > 30.0 && None.Key.Up < 65.0, "without a moon the light comes from the side, not from overhead");
	int Sides = 0;
	for (uint64_t Seed = 1; Seed <= 40; ++Seed)
	{
		const double From = FilmNightOf(NightOver(-20.0, 0.0, 0.0, Seed)).KeyFrom;
		Check(From >= 0.0 && From < 360.0, "a bearing is a bearing");
		Sides |= 1 << static_cast<int>(From / 90.0);
	}
	Check(Sides == 15, "and from every side, battle by battle");

	// More moon, more light, step by step, and no jump as she rises.
	double Was = -1.0;
	for (int K = 0; K <= 100; ++K)
	{
		const NightFilm N = FilmNightOf(NightOver(30.0, K / 100.0));
		Check(N.Key >= Was, "more moon, no less light");
		Was = N.Key;
	}
	const NightFilm Down = FilmNightOf(NightOver(-0.01, 1.0)), Up = FilmNightOf(NightOver(0.01, 1.0));
	Check(std::fabs(Down.Key - Up.Key) < 1e-3 && std::fabs(Down.Sky - Up.Sky) < 1e-3, "a moon at the horizon changes nothing yet");
	Check(FilmNightOf(NightOver(30.0, 0.0)).Moon == 0.0, "a new moon is no moon");

	// Nothing of it is in any other look: the scene's lines that read these are the day's as they were.
	Asked A;
	const Look Seeded = LookOf(NightOver(30.0, 1.0), StageSun(), A, TodayScene());
	A.Day = Mode::Field;
	const Look True = LookOf(NightOver(30.0, 1.0), StageSun(), A, TodayScene());
	for (const Look* L : { &Seeded, &True })
	{
		Check(L->Contrast == 0.0 && L->Behind.R < 0.0 && L->KeyTint.R == 1.0 && L->KeyTint.B == 1.0 && L->KeyLamp.R == 1.0 && L->KeyLamp.B == 1.0 && L->FillTint.R == 1.0 && L->FillTint.B == 1.0, "the day, and the true night, keep their own lens, lamps and air");
	}
	std::printf("sea_film_night_test: %d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
