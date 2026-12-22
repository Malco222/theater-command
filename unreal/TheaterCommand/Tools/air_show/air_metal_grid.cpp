// M_AirPaint's law on a fixed grid (rows flyB17Sheen, flyMustangMetal and flySkyFill): AirSheen::GuardOf, Law (with the
// worn paint's chips) and FillLaw for a few tunes, inks, suns, eyes, normals, carried pairs and fills, one line a case,
// for air_metal_material.py to compare with M_AirPaint's own nodes (Tools/build_content.py, its "if air:" block, run on
// plain numbers). So the material on the Mac and the law the cloud tests check are one law, wiring and all. Each line:
// the tune's seven launch-word numbers (gain floor spec metal metalfrom glare graze), the ink (rough, spec), the sun, the
// eye, the normal (x y z each), U, V, the chips' share, the guard, then rough, spec and metal; then the paint's colour
// (r g b, linear), FillSky, FillBelow (r g b each), FillSun's hold, FillMirror and the fill's emissive (r g b).
// Usage: air_metal_grid > grid.txt
#include "Battle/AirSheen.h"

#include <cmath>
#include <cstdio>

int main()
{
	const double Us[] = { 0, 0.01, 0.05, 0.2, 0.45, 0.62, 0.78, 0.83 };
	const double Vs[] = { 0, 0.4, 0.5, 0.55, 1 };
	const double Chips[] = { 0, 0.6 };
	const double Inks[][2] = { { 0.9, 0.15 }, { 0.6, 0.35 } };
	AirSheen::Tune Tunes[3];
	Tunes[1].Gain = 0.6;
	Tunes[1].Floor = 0.55;
	Tunes[1].Spec = 0.35;
	Tunes[1].Metal = 0.7;
	Tunes[1].MetalFrom = 0.4;
	Tunes[2] = AirSheen::BareTune();
	Tunes[2].Graze = 0.5;
	const double D = 3.14159265358979323846 / 180.0;
	const double Suns[] = { 10, 20, 35, 60 };
	const double Eyes[][2] = { { 13, 180 }, { 35, 180 }, { 5, 90 }, { -40, 20 } }; // (up, round from the sun)
	const AirSheen::Vec3 Normals[] = { { 0, 0, 1 }, { 0, 0.7071067811865476, 0.7071067811865476 }, { 0, -1, 0 }, { 0.6, 0, -0.8 } };
	const AirSheen::Rgb Albedos[] = { { 0.078, 0.084, 0.037 }, { 0.745, 0.768, 0.784 } };
	// (two days: a clear sky over Bremen's whole deck, and the sea under an overcast; the second fill at strength 1.6,
	// its sun held 0.8 and its mirror 0.5)
	AirSheen::FillTune Fills[2];
	Fills[1].Strength = 1.6;
	Fills[1].SunHold = 0.8;
	Fills[1].Mirror = 0.5;
	AirSheen::Rgb Sky[2], Below[2];
	AirSheen::FillOf(7.0, 1.0, AirSheen::UnderOf(0.77, false), 0.77, false, false, Fills[0], Sky[0], Below[0]);
	AirSheen::FillOf(7.0, 0.6, AirSheen::UnderOf(0.06, false), 0.06, false, true, Fills[1], Sky[1], Below[1]);
	int Case = 0;
	for (const AirSheen::Tune& T : Tunes)
	{
		for (const auto& Ink : Inks)
		{
			for (const double Sun : Suns)
			{
				for (const auto& Eye : Eyes)
				{
					for (const AirSheen::Vec3& Normal : Normals)
					{
						const AirSheen::Vec3 S{ std::cos(Sun * D), 0, std::sin(Sun * D) };
						const AirSheen::Vec3 E{ std::cos(Eye[0] * D) * std::cos(Eye[1] * D), std::cos(Eye[0] * D) * std::sin(Eye[1] * D), std::sin(Eye[0] * D) };
						const double G = AirSheen::GuardOf(Normal, E, S, T);
						for (const double U : Us)
						{
							for (const double V : Vs)
							{
								for (const double C : Chips)
								{
									const AirSheen::Finish F = AirSheen::Law(U, V, Ink[0], Ink[1], T, G, C);
									const int Which = Case % 2;
									const AirSheen::Rgb& A = Albedos[(Case / 2) % 2];
									const AirSheen::FillTune& Fl = Fills[Which];
									const AirSheen::Rgb Out = AirSheen::FillLaw(A, Normal, E, S, Fl.SunHold, Sky[Which], Below[Which], F.Metal, Fl.Mirror);
									++Case;
									std::printf("%.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g",
										T.Gain, T.Floor, T.Spec, T.Metal, T.MetalFrom, T.Glare, T.Graze, Ink[0], Ink[1], S.X, S.Y, S.Z, E.X, E.Y, E.Z, Normal.X, Normal.Y, Normal.Z, U, V, C, G,
										F.Rough, F.Spec, F.Metal);
									std::printf(" %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n", A.R, A.G, A.B, Sky[Which].R, Sky[Which].G, Sky[Which].B,
										Below[Which].R, Below[Which].G, Below[Which].B, Fl.SunHold, Fl.Mirror, Out.R, Out.G, Out.B);
								}
							}
						}
					}
				}
			}
		}
	}
	return 0;
}
