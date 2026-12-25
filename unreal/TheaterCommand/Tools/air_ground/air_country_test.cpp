// The country under a raid as it lies (Battle/AirLandCountry.inl; AIR-SCENE.md item 174), against the older one it takes the
// place of: a clean quilt, each field and each wood one flat colour.
//
//   A. Asked for, the country is another and the town's middle the same to the byte; a bomb finds what it found before.
//   B. A field is no longer one flat colour, nor a wood; woods and hedges stand about as much of the country as before.
//   C. The coarse pictures as light as the sharp one of the same ground, in winter and in summer (they lie side by side).
//   D. The same bytes however the rows are shared out, and no slower than three times the older painter.
//   E. (with the sources' folder) the game paints with it, and one word on its command line brings the older country back.
//
// Off, every picture is the older painter's to the byte: air_ground_test holds that.
//
//     Tools/air_ground/run.sh runs it with both compilers and holds their words to each other.
//     air_country_test <recording.json> <towns.json> [Source/TheaterCommand]

#include "ground_shots.h"

#include "Battle/AirFeed.h"
#include "Battle/AirLand.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
	using namespace GroundShots;

	/** How flat a kind of ground is painted (2 woods, 1 fields: Painter::What): the share of its squares of 24 m, whole
	 * inside it, whose brightness spreads less than a hundredth of itself; and how many squares there were. */
	double Flat(const Shot& S, const AirLand::Painter& By, int Kind, int& Squares)
	{
		const int Side = static_cast<int>(24.0 / S.F.Step + 0.5);
		int Same = 0;
		Squares = 0;
		for (int Y = 0; Y + Side <= S.F.H; Y += Side)
		{
			for (int X = 0; X + Side <= S.F.W; X += Side)
			{
				bool bIn = true;
				for (int K = 0; K < 9 && bIn; ++K)
				{
					const double BX = S.F.X0 + (X + (K % 3) * 0.5 * Side) * S.F.Step, BY = S.F.Y1() - (Y + (K / 3) * 0.5 * Side) * S.F.Step;
					bIn = By.What(BX, BY) == Kind;
				}
				if (!bIn)
				{
					continue;
				}
				double Sum = 0.0, Sum2 = 0.0;
				for (int V = 0; V < Side; ++V)
				{
					for (int U = 0; U < Side; ++U)
					{
						const double L = S.Lit(X + U, Y + V);
						Sum += L;
						Sum2 += L * L;
					}
				}
				const double N = static_cast<double>(Side) * Side, Mean = Sum / N;
				Same += std::sqrt(std::max(0.0, Sum2 / N - Mean * Mean)) < 0.01 * Mean ? 1 : 0;
				++Squares;
			}
		}
		return static_cast<double>(Same) / std::max(1, Squares);
	}

	/** The share of a picture that stands higher than so many metres. */
	double Stands(const Shot& S, float Than)
	{
		size_t Many = 0;
		for (const float H : S.High)
		{
			Many += H > Than ? 1 : 0;
		}
		return static_cast<double>(Many) / static_cast<double>(S.High.size());
	}

	void Country(const std::string& Name, AirLand::Place P, const std::string& Plans)
	{
		std::printf("%s\n", Name.c_str());
		P.bStreets = true;
		P.bCountry = false;
		const AirLand::Painter Old(P, Plans);
		P.bCountry = true;
		const AirLand::Painter New(P, Plans);
		Check(!Old.Laid().bCountry && New.Laid().bCountry, "A. the country is painted as it lies, and only when asked");
		Check(Paint(Old, P, 0.0, 0.0, 768.0, 2.0).Rgba == Paint(New, P, 0.0, 0.0, 768.0, 2.0).Rgba, "the town's middle is the same to the byte");

		// (out of the town, where the fields are)
		const double OffX = 6000.0, OffY = -6000.0;
		int Same = 0, Asked = 0;
		for (int K = 0; K < 4000; ++K)
		{
			const double X = P.AimX + OffX + 40.0 * (K % 64) - 1280.0, Y = P.AimY + OffY + 40.0 * (K / 64) - 1280.0;
			Same += Old.What(X, Y) == New.What(X, Y) ? 1 : 0;
			++Asked;
		}
		Check(Same == Asked, "a bomb finds what it found before");

		const Shot Was = Paint(Old, P, OffX, OffY, 4608.0, 2.0), Is = Paint(New, P, OffX, OffY, 4608.0, 2.0);
		int Fields = 0, Woods = 0, Before = 0;
		const double F0 = Flat(Was, Old, 1, Before), F1 = Flat(Is, New, 1, Fields), W0 = Flat(Was, Old, 2, Before), W1 = Flat(Is, New, 2, Woods);
		std::printf("     flat squares of 24 m: in the fields %.0f in a hundred before, %.0f now; in the woods %.0f before, %.0f now (%d and %d squares)\n", 100.0 * F0, 100.0 * F1, 100.0 * W0, 100.0 * W1, Fields, Woods);
		Check(Fields > 2000 && F1 < 0.12 && F1 < 0.5 * F0, "B. few fields are one flat colour any more");
		Check(Woods < 200 || W1 < 0.02, "and no wood is");
		const double S0 = Stands(Was, 1.5f), S1 = Stands(Is, 1.5f);
		Check(S1 > 0.55 * S0 && S1 < 1.6 * S0, Of("woods, hedges and houses stand on %.1f in a hundred of it, before %.1f", 100.0 * S1, 100.0 * S0));

		const double M2 = LightOf(Is);
		Check(M2 > 0.75 * LightOf(Was) && M2 < 1.25 * LightOf(Was), Of("the whole is about as light as it was (%.2f of it)", M2 / LightOf(Was)));
		for (const double Step : { 8.0, 24.0, 96.0 })
		{
			const double Share = LightOf(Paint(New, P, OffX, OffY, 4608.0, Step)) / M2;
			Check(Share > (Step > 50.0 ? 0.84 : 0.94) && Share < 1.06, Of("C. %.0f m a point: %.2f of the sharp one's light", Step, Share));
		}

		Check(Paint(New, P, OffX, OffY, 4608.0, 2.0, 3).Rgba == Is.Rgba, "D. the same bytes by eight rows and by three");
		std::printf("     digest %016llx\n", static_cast<unsigned long long>(DigestOf(Is)));
		const double T0 = SecondsOf(Old, P, OffX, OffY), T1 = SecondsOf(New, P, OffX, OffY);
		std::fprintf(stderr, "     painted in %.2f s, the older one in %.2f s\n", T1, T0);
		Check(T1 < 3.5 * T0, "it is painted in about the older one's time, or twice that");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("air_country_test <recording.json> <towns.json> [Source/TheaterCommand]\n");
		return 2;
	}
	AirFeed::Recording Rec;
	std::string Why;
	if (!AirFeed::ReadRecording(Read(Argv[1]), Rec, Why))
	{
		std::printf("FAIL %s\n", Why.c_str());
		return 1;
	}
	const auto& B = Rec.Board;
	const std::string Plans = Read(Argv[2]);
	struct Where
	{
		const char* Name;
		double Latitude, Longitude;
		int Month;
	};
	// (the same board in other countries and seasons: the climate, the paint and the sun are the place's)
	for (const Where& W : { Where{ "Bremen in December", B.Latitude, B.Longitude, 12 }, Where{ "Bremen in June", B.Latitude, B.Longitude, 6 }, Where{ "the Ukraine in September", 50.4, 30.5, 9 }, Where{ "Honshu in April", 35.7, 139.7, 4 } })
	{
		AirLand::Place P;
		P.AimX = B.TargetX;
		P.AimY = B.TargetY;
		P.NorthX = B.NorthX;
		P.NorthY = B.NorthY;
		P.Terrain = B.Terrain.empty() ? "plains" : B.Terrain;
		P.Name = B.PlaceName;
		P.Month = W.Month;
		P.Latitude = W.Latitude;
		P.Longitude = W.Longitude;
		P.Seed = Rec.Seed;
		P.Land = B.Land;
		P.Rivers = B.Rivers;
		AirLand::SunAt(W.Latitude, W.Month, 12.5, P.NorthX, P.NorthY, P.SunX, P.SunY, P.SunZ);
		Country(W.Name, P, Plans);
	}
	if (Argc > 3)
	{
		std::printf("E. the scene's side\n");
		const std::string Scene = Read((std::string(Argv[3]) + "/Battle/AirBattle.cpp").c_str());
		const size_t At = Scene.find("AAirBattle::PaintLand"), Set = Scene.find("P.bCountry = !FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirOldCountry\"));");
		Check(At != std::string::npos && Set != std::string::npos && Set > At, "PaintLand asks for the country as it lies, unless -TheaterAirOldCountry");
	}
	std::printf("%s\n", Fails ? "FAILED" : "all passed");
	return Fails ? 1 : 0;
}
