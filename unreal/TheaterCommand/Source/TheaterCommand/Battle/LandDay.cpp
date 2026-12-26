#include "Battle/LandDay.h"

#include <algorithm>
#include <cmath>

namespace LandDay
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;
		constexpr double Deg = Pi / 180.0;

		double Soft(double From, double To, double At)
		{
			const double T = std::clamp((At - From) / (To - From), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}

		double HeightOf(double SunZ)
		{
			return std::asin(std::clamp(SunZ, -1.0, 1.0)) / Deg;
		}

		double Declination(int Month)
		{
			const double Day = (Month - 1) * 30.4 + 15.0;
			return 23.44 * Deg * std::sin(2.0 * Pi * (284.0 + Day) / 365.0);
		}

		double SinHeight(double Lat, int Month, double Hour)
		{
			const double Decl = Declination(Month), Phi = Lat * Deg, H = 15.0 * (Hour - 12.0) * Deg;
			return std::sin(Phi) * std::sin(Decl) + std::cos(Phi) * std::cos(Decl) * std::cos(H);
		}
	}

	Way SunWay(double Lat, int Month, double Hour)
	{
		const double Decl = Declination(Month), Phi = Lat * Deg;
		const double Alt = std::asin(std::clamp(SinHeight(Lat, Month, Hour), -1.0, 1.0));
		// (bearing from north, clockwise: east in the morning, west after noon)
		const double CosAz = (std::sin(Decl) - std::sin(Alt) * std::sin(Phi)) / std::max(1e-6, std::cos(Alt) * std::cos(Phi));
		double Az = std::acos(std::clamp(CosAz, -1.0, 1.0));
		if (Hour > 12.0)
		{
			Az = 2.0 * Pi - Az;
		}
		const double Up = std::max(Alt, LeastSun * Deg);
		return { std::sin(Az) * std::cos(Up), std::cos(Az) * std::cos(Up), std::sin(Up) };
	}

	double SunHeight(double Lat, int Month, double Hour)
	{
		return HeightOf(SinHeight(Lat, Month, Hour));
	}

	double Evening(double SunZ, double Overcast)
	{
		return (1.0 - Soft(LeastSun, 32.0, HeightOf(SunZ))) * (1.0 - std::clamp(Overcast, 0.0, 1.0));
	}

	double ColourKept(double Day, double Low, double Late)
	{
		return Day + (std::max(Day, Low) - Day) * std::clamp(Late, 0.0, 1.0);
	}

	Lamps LampsOf(const Ask& A)
	{
		Lamps L;
		const double SunUp = std::max(A.SunZ, std::sin(LeastSun * Deg));
		const double Strong = 7.0 - 2.5 * A.Cover;
		L.Shade = std::clamp(A.ShadeFair + (A.ShadeDull - A.ShadeFair) * A.Overcast, 0.02, 0.95);
		L.Whole = Strong * SunUp + 0.5;
		L.FillKelvin = std::clamp(A.FillKelvin, 1700.0, 20000.0);
		const double Plain = (1.0 - L.Shade) * L.Whole / SunUp;
		if (A.bLow)
		{
			const double Late = Evening(SunUp, A.Overcast), Bare = 1.0 - std::clamp(A.Snow / 0.5, 0.0, 1.0), Fair = 1.0 - std::clamp(A.Overcast, 0.0, 1.0);
			const double Summer = Strong * std::sin(40.0 * Deg) + 0.5;
			L.Whole *= std::pow(std::max(1.0, Summer / L.Whole), std::clamp(A.Open, 0.0, 1.0) * Bare * Fair);
			L.Shade += (std::max(L.Shade, std::clamp(A.ShadeLow, 0.02, 0.95)) - L.Shade) * Late * (0.5 + 0.5 * Bare);
			// (snow throws the sun's colour back at the eye whole, where grass and earth drink most of it: half the gold there)
			L.KeyKelvin += (std::clamp(A.KelvinLow, 1700.0, 5200.0) - L.KeyKelvin) * std::pow(Late, 1.3) * (0.5 + 0.5 * Bare);
		}
		L.Key = (1.0 - L.Shade) * L.Whole / SunUp;
		L.Glitter = std::min(1.0, std::pow(Plain / std::max(0.01, L.Key), 2.0));
		// (the sky light's own share on open ground, from the table's daylight cubemap: about 0.15 of its strength, as
		// cut 1's shade measured; SkyShare of the shade from it, never less than cut 4's; the fill gives the rest)
		L.SkyLight = std::max(0.72 + 0.25 * A.Cover, std::clamp(A.SkyShare, 0.0, 0.95) * L.Shade * L.Whole / 0.15);
		L.Fill = std::max(0.05, (L.Shade * L.Whole - 0.15 * L.SkyLight) / std::sin(std::clamp(A.FillUp, 15.0, 90.0) * Deg));
		return L;
	}

	Drift SmokeOf(const Lamps& L, double SunZ, double Overcast, double Tan)
	{
		// (a forenoon with some cloud gives open ground 4 to 5.6: from a little under that up smoke is as it was painted)
		constexpr double Fair = 3.6, Least = 0.36;
		const double Dull = std::clamp(Overcast, 0.0, 1.0), Gold = Evening(SunZ, Dull) * std::clamp((5200.0 - L.KeyKelvin) / 2200.0, 0.0, 1.0), Sandy = std::clamp(Tan, 0.0, 1.0);
		const double Cool[3] = { -0.02, 0.0, 0.03 }, Warm[3] = { 0.16, -0.04, -0.26 }, Rosy[3] = { 0.06, -0.03, -0.06 }, Cream[3] = { 0.20, -0.07, -0.20 };
		const double Strong = std::clamp(L.Whole / Fair, Least, 1.0);
		Drift Out;
		for (int C = 0; C < 3; ++C)
		{
			const auto Under = [&](const double (&Sands)[3]) { return 1.0 + Cool[C] * Dull + (Warm[C] + (Sands[C] - Warm[C]) * Sandy) * Gold; };
			Out.Light[C] = Strong * Under(Rosy);
			Out.OnWhite[C] = Under(Cream) / Under(Rosy);
		}
		Out.Sun = 1.0 - 0.6 * Dull;
		return Out;
	}

	double EyeOpens(double Open, double Overcast, double Snow, double Up)
	{
		// (a fair forenoon gives open ground 4.2 in January and up to 6.5 in July)
		constexpr double Fair = 4.2, Most = 0.7, Low = 12.0, High = 70.0;
		const double Rise = std::clamp((Up - Low) / (High - Low), 0.0, 1.0), Missing = std::clamp(std::log2(Fair / std::max(Open, 0.1)), 0.0, Most);
		return Missing * std::clamp(Overcast, 0.0, 1.0) * (1.0 - std::clamp(Snow, 0.0, 1.0)) * Rise * Rise * (3.0 - 2.0 * Rise);
	}

	double SlopeOpens(double Taken, double SunZ, double Open, double Shade, double Snow)
	{
		constexpr double Fair = 4.2, Most = 0.8;
		const double Share = std::clamp(Shade, 0.05, 1.0), Left = Share + (1.0 - Share) * std::clamp(Taken / std::max(SunZ, 0.02), 0.0, 1.0);
		return std::clamp(std::min(-std::log2(Left), std::log2(Fair / std::max(Open * Left, 0.1))), 0.0, Most) * (1.0 - std::clamp(Snow, 0.0, 1.0));
	}

	Anchor SunOver(const double (&Place)[3], const double (&Sun)[3], double Base, const double (&Drift)[2])
	{
		// (where the place's own sun ray meets the clouds' foot, as the material reads it: clouds_over in build_content.py)
		const double Climb = (Base - Place[2]) / std::max(Sun[2], 0.15);
		const double U = (Place[0] + Sun[0] * Climb - Drift[0]) / ShadeWide, V = (Place[1] + Sun[1] * Climb - Drift[1]) / ShadeWide;
		return { 0.5 - (U - std::floor(U)), 0.5 - (V - std::floor(V)) };
	}

	double SkyTimes(double SunZ, double Overcast)
	{
		return 1.0 + 0.6 * Evening(SunZ, Overcast);
	}

	Air AirOf(const double (&Haze)[3], double SunZ, double Overcast)
	{
		// (away from the sun the evening's air is a little dimmer, mauve over the woods; into the sun it is lit through,
		// gold low down. Strengths by eye against the ground's own light in the same picture)
		const double Late = Evening(SunZ, Overcast);
		const double Times[3] = { 1.0, 0.80, 0.68 }, Gold[3] = { 0.85, 0.45, 0.12 };
		Air Out{};
		for (int C = 0; C < 3; ++C)
		{
			Out.Ink[C] = Haze[C] * (1.0 + (Times[C] - 1.0) * Late);
			Out.Toward[C] = Gold[C] * Late;
		}
		return Out;
	}

	namespace
	{
		/** The hour, before noon or after, at which the sun stands so high; noon where it never does. */
		double HourAt(double Lat, int Month, double Height, bool bAfter)
		{
			const double Decl = Declination(Month), Phi = Lat * Deg, Flat = std::cos(Phi) * std::cos(Decl);
			const double CosH = (std::sin(Height * Deg) - std::sin(Phi) * std::sin(Decl)) / std::max(1e-6, Flat);
			const double Off = std::acos(std::clamp(CosH, -1.0, 1.0)) / Deg / 15.0;
			return bAfter ? 12.0 + Off : 12.0 - Off;
		}

		uint64_t Mixed(uint64_t H)
		{
			H ^= H >> 33;
			H *= 0xff51afd7ed558ccdull;
			H ^= H >> 33;
			H *= 0xc4ceb9fe1a85ec53ull;
			return H ^ (H >> 33);
		}
	}

	double HourOf(uint64_t Seed, double Lat, int Month, double Cover, bool bDeck, double Given)
	{
		if (bDeck || Cover >= 0.8 || (Given != 10.0 && Given != 11.0))
		{
			return Given;
		}
		// (three battles in ten in the forenoon as today, two each at early light, in the late afternoon and in the last sun,
		// one at midday; the low suns some degrees over the least, so that their shadows end inside the field)
		const uint64_t Dice = Mixed(Seed ^ 0x40D27A11ull);
		const int Pick = static_cast<int>(Dice % 10);
		const double Within = static_cast<double>((Dice >> 20) & 1023) / 1023.0;
		const double Top = SunHeight(Lat, Month, 12.0);
		const double Low = std::min(11.0 + 5.0 * Within, Top * 0.75), Middle = std::min(24.0 + 8.0 * Within, Top * 0.85);
		if (Pick < 3)
		{
			return Given;
		}
		return Pick < 5 ? HourAt(Lat, Month, Low, false) : Pick < 7 ? HourAt(Lat, Month, Middle, true) : Pick < 9 ? HourAt(Lat, Month, Low, true) : 12.5;
	}

	const char* NameOf(double Lat, int Month, double Hour)
	{
		const double Height = SunHeight(Lat, Month, Hour);
		if (Hour > 11.4 && Hour < 13.0)
		{
			return "midday";
		}
		return Hour < 12.0 ? (Height < 18.0 ? "early light" : "the forenoon") : Height < 18.0 ? "the last sun" : "the late afternoon";
	}
}
