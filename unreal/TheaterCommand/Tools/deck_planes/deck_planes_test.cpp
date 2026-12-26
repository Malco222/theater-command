// The aircraft on the decks of the campaign map's ships (tc.Speed.DeckPlanes), built by the game's own code against the stand-ins of
// Tools/true_armies: each class of ship of each nation as the map builds her, with the switch off and on.
// 1. She is the same ship: every point, colour and corner that is not an aircraft's is there in both, in the same order; her funnels,
//    her length and her beam are the same, which her smoke and her wake go by. What differs is one aircraft on a battleship or a
//    cruiser and four on a carrier, nothing on a destroyer or a submarine.
// 2. Nobody can tell: she is drawn both ways as the map's eye sees her, from its lowest height upwards, on a window and on the Mac's
//    whole screen, and the two pictures are compared dot by dot.
// 3. A fleet, off and on: its triangles, its points and the time it takes to put together.
// Usage: deck_planes_test [a folder for pictures]
#include "Campaign/CampaignMiniatureParts.h"
#include "Campaign/CampaignMiniatures.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
	int32 Checks = 0, Faults = 0;

	void Check(bool bHolds, const char* Fault, const std::string& Where)
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			std::printf("  FAULT: %s: %s\n", Fault, Where.c_str());
		}
	}

	FMiniatureMesh Made(const std::string& Name, bool bPlain)
	{
		TGuardValue<bool> Decks(FMiniatureMesh::bDecksPlain, bPlain);
		FMiniatureMesh Ship;
		Ship.Vehicle(FString(Name.c_str()), FVector::ZeroVector, 1.0, 0.0);
		return Ship;
	}

	bool SamePoint(const FMiniatureMesh& A, int32 I, const FMiniatureMesh& B, int32 J)
	{
		return A.Vertices[I] == B.Vertices[J] && A.Normals[I] == B.Normals[J] && std::memcmp(&A.Colors[I], &B.Colors[J], sizeof(FColor)) == 0;
	}

	/** Light as the eye takes it from a colour's byte, and back. */
	double Light(double Byte)
	{
		const double Share = Byte / 255.0;
		return Share <= 0.04045 ? Share / 12.92 : std::pow((Share + 0.055) / 1.055, 2.4);
	}
	double Byte(double Lit)
	{
		const double Held = std::min(1.0, Lit);
		return 255.0 * (Held <= 0.0031308 ? Held * 12.92 : 1.055 * std::pow(Held, 1.0 / 2.4) - 0.055);
	}

	struct FPicture
	{
		int32 Wide = 0, High = 0;
		std::vector<uint8> Dots;
	};

	/** The ship as the map's eye sees her at this zoom (its height, its pitch and its lens of 42 degrees), Across dots to the screen's width,
	 * each dot the mean of Fine by Fine. The lamp is a stand-in; it is the same for both. */
	FPicture Drawn(const FMiniatureMesh& Ship, double Zoom, double Across, double YawDegrees, int32 Fine)
	{
		const double Away = 750.0 * std::pow(40.0, Zoom), Pitch = (40.0 + 34.0 * std::pow(Zoom, 0.85)) * PI / 180.0, Yaw = YawDegrees * PI / 180.0;
		const double Dot = 2.0 * Away * std::tan(21.0 * PI / 180.0) / Across, Metre = 0.066 * 14.0 / Dot * Fine; // (a map unit is 10, a piece's 14)
		const FVector Right(-std::sin(Yaw), std::cos(Yaw), 0.0), Up(std::cos(Yaw) * std::sin(Pitch), std::sin(Yaw) * std::sin(Pitch), std::cos(Pitch));
		const FVector Eye(-std::cos(Yaw) * std::cos(Pitch), -std::sin(Yaw) * std::cos(Pitch), std::sin(Pitch));
		FPicture Out;
		Out.Wide = static_cast<int32>(std::ceil(300.0 * Metre / Fine));
		Out.High = static_cast<int32>(std::ceil(260.0 * Metre / Fine));
		const int32 W = Out.Wide * Fine, H = Out.High * Fine;
		std::vector<float> Near(static_cast<size_t>(W) * H);
		std::vector<float> Lit(static_cast<size_t>(W) * H * 3);
		for (int32 Y = 0; Y < H; ++Y)
		{
			const double High = -(Y + 0.5 - H / 2.0) / Metre;
			for (int32 X = 0; X < W; ++X)
			{
				const size_t At = static_cast<size_t>(Y) * W + X;
				Near[At] = static_cast<float>(-High * Up.Z / Eye.Z); // (the sea, which hides her bottom)
				Lit[At * 3] = 0.02f, Lit[At * 3 + 1] = 0.055f, Lit[At * 3 + 2] = 0.09f;
			}
		}
		const FVector Lamp = FVector(0.45, -0.5, 0.74).GetSafeNormal();
		for (int32 K = 0; K + 2 < Ship.Triangles.Num(); K += 3)
		{
			const int32 I[3] = { Ship.Triangles[K], Ship.Triangles[K + 1], Ship.Triangles[K + 2] };
			const FVector P[3] = { Ship.Vertices[I[0]], Ship.Vertices[I[1]], Ship.Vertices[I[2]] };
			if ((FVector::CrossProduct(P[1] - P[0], P[2] - P[0]) | Eye) >= 0.0)
			{
				continue; // (its back)
			}
			double X[3], Y[3], Z[3];
			for (int32 J = 0; J < 3; ++J)
			{
				X[J] = (P[J] | Right) * Metre + W / 2.0;
				Y[J] = -(P[J] | Up) * Metre + H / 2.0;
				Z[J] = P[J] | Eye;
			}
			const double Area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
			if (std::abs(Area) < 1e-12)
			{
				continue;
			}
			const int32 X0 = std::max(0, static_cast<int32>(std::floor(std::min({ X[0], X[1], X[2] })))), X1 = std::min(W - 1, static_cast<int32>(std::ceil(std::max({ X[0], X[1], X[2] }))));
			const int32 Y0 = std::max(0, static_cast<int32>(std::floor(std::min({ Y[0], Y[1], Y[2] })))), Y1 = std::min(H - 1, static_cast<int32>(std::ceil(std::max({ Y[0], Y[1], Y[2] }))));
			for (int32 V = Y0; V <= Y1; ++V)
			{
				for (int32 U = X0; U <= X1; ++U)
				{
					const double A = U + 0.5 - X[0], B = V + 0.5 - Y[0];
					const double S1 = (A * (Y[2] - Y[0]) - (X[2] - X[0]) * B) / Area, S2 = ((X[1] - X[0]) * B - A * (Y[1] - Y[0])) / Area, S0 = 1.0 - S1 - S2;
					const size_t At = static_cast<size_t>(V) * W + U;
					const float Depth = static_cast<float>(S0 * Z[0] + S1 * Z[1] + S2 * Z[2]);
					if (S0 < 0.0 || S1 < 0.0 || S2 < 0.0 || Depth <= Near[At])
					{
						continue;
					}
					Near[At] = Depth;
					const FVector Facing = (Ship.Normals[I[0]] * S0 + Ship.Normals[I[1]] * S1 + Ship.Normals[I[2]] * S2).GetSafeNormal();
					const double Much = 1.5 * std::max(0.0, Facing | Lamp) + 0.4 * (0.5 + 0.5 * Facing.Z);
					const FColor& C0 = Ship.Colors[I[0]];
					const FColor& C1 = Ship.Colors[I[1]];
					const FColor& C2 = Ship.Colors[I[2]];
					Lit[At * 3] = static_cast<float>(Much * (S0 * Light(C0.R) + S1 * Light(C1.R) + S2 * Light(C2.R)));
					Lit[At * 3 + 1] = static_cast<float>(Much * (S0 * Light(C0.G) + S1 * Light(C1.G) + S2 * Light(C2.G)));
					Lit[At * 3 + 2] = static_cast<float>(Much * (S0 * Light(C0.B) + S1 * Light(C1.B) + S2 * Light(C2.B)));
				}
			}
		}
		Out.Dots.resize(static_cast<size_t>(Out.Wide) * Out.High * 3);
		for (size_t Each = 0; Each < Out.Dots.size(); ++Each)
		{
			const size_t Column = Each / 3 % Out.Wide, Row = Each / 3 / Out.Wide;
			double Sum = 0.0;
			for (int32 V = 0; V < Fine; ++V)
			{
				for (int32 U = 0; U < Fine; ++U)
				{
					Sum += Lit[((Row * Fine + V) * W + Column * Fine + U) * 3 + Each % 3];
				}
			}
			Out.Dots[Each] = static_cast<uint8>(std::lround(Byte(Sum / (Fine * Fine))));
		}
		return Out;
	}

	void Keep(const FPicture& Picture, const std::string& Path)
	{
		if (std::FILE* File = std::fopen(Path.c_str(), "wb"))
		{
			std::fprintf(File, "P6\n%d %d\n255\n", Picture.Wide, Picture.High);
			std::fwrite(Picture.Dots.data(), 1, Picture.Dots.size(), File);
			std::fclose(File);
		}
	}
}

int main(int Count, char** Words)
{
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	GProjectDir = PROJECT;
	GContentDir = GProjectDir + "Content/";
	const std::string Pictures = Count > 1 ? Words[1] : "";
	const char* const Nations[] = { "UK", "USA", "GER", "JAP", "ITA", "FRA", "SOV", "SWE" };
	const char* const Kinds[] = { "Battleship", "Carrier", "Cruiser", "Destroyer", "Submarine" };
	const int32 Aboard[] = { 1, 4, 1, 0, 0 };

	// 1. The same ship.
	int64 Off = 0, On = 0;
	for (const char* Nation : Nations)
	{
		for (int32 K = 0; K < 5; ++K)
		{
			const std::string Name = std::string(Kinds[K]) + ":" + Nation;
			const FMiniatureMesh Was = Made(Name, false), Now = Made(Name, true), Again = Made(Name, false);
			FMiniatureMesh Fine, Plain;
			Fine.Vehicle(FMiniatureMesh::MainFighterOf(FString(Nation)), FVector::ZeroVector, 1.0, 0.0, true);
			Plain.Vehicle(FMiniatureMesh::MainFighterOf(FString(Nation)), FVector::ZeroVector, 1.0, 0.0, false);
			Off += Was.Triangles.Num() / 3;
			On += Now.Triangles.Num() / 3;
			Check(Was.Vertices.Num() > 500 && Fine.Vertices.Num() > 3 * Plain.Vertices.Num() && Plain.Vertices.Num() > 0, "a ship or an aircraft that is not there", Name);
			Check(Again.Vertices.Num() == Was.Vertices.Num(), "one form taken for the other once both are kept", Name);
			Check(Was.Vertices.Num() - Aboard[K] * Fine.Vertices.Num() == Now.Vertices.Num() - Aboard[K] * Plain.Vertices.Num()
				&& Was.Triangles.Num() - Aboard[K] * Fine.Triangles.Num() == Now.Triangles.Num() - Aboard[K] * Plain.Triangles.Num(), "more or less than the aircraft differs", Name);
			// (the aircraft stand together in her list of points: what is before the first and after the last is hers)
			const int32 Hers = Now.Vertices.Num() - Aboard[K] * Plain.Vertices.Num();
			int32 Before = 0, After = 0;
			while (Before < Hers && SamePoint(Was, Before, Now, Before))
			{
				++Before;
			}
			while (After < Hers && SamePoint(Was, Was.Vertices.Num() - 1 - After, Now, Now.Vertices.Num() - 1 - After))
			{
				++After;
			}
			Check(Before + After >= Hers, "one of her own points has changed", Name);
			const FVector SizeWas = FBox(Was.Vertices).GetSize(), SizeNow = FBox(Now.Vertices).GetSize();
			Check((SizeWas - SizeNow).Size() < 0.001, "her length, her beam or her height has changed", Name);
			bool bFunnels = Was.FunnelTops.Num() == Now.FunnelTops.Num();
			for (int32 Funnel = 0; bFunnels && Funnel < Was.FunnelTops.Num(); ++Funnel)
			{
				bFunnels = Was.FunnelTops[Funnel] == Now.FunnelTops[Funnel];
			}
			Check(bFunnels, "her funnels have moved", Name);
		}
	}
	std::printf("40 ships: %lld triangles off, %lld on\n", static_cast<long long>(Off), static_cast<long long>(On));

	// 2. The picture. (1,441 dots across is the game's window on the Mac, 2,880 the whole of the widest MacBook Air's screen. The bars
	// hold what was looked at on 26 December 2026 and found the same at six times its size, with a little to spare: the worst of all
	// is Britain's carrier from the lowest height, where the edges of the four Hurricanes' camouflage are a little softer.)
	for (const double Across : { 1441.0, 2880.0 })
	{
		for (const double Zoom : { 0.0, 0.25, 0.45 })
		{
			int32 Seen = 0, Clear = 0, Most = 0, Shots = 0;
			for (const char* Nation : { "UK", "GER" })
			{
				for (int32 K = 0; K < 3; ++K)
				{
					const std::string Name = std::string(Kinds[K]) + ":" + Nation;
					const FMiniatureMesh Was = Made(Name, false), Now = Made(Name, true);
					for (const double Yaw : { 60.0, 240.0 })
					{
						const int32 Fine = Zoom < 0.2 ? 3 : 6;
						const FPicture A = Drawn(Was, Zoom, Across, Yaw, Fine), B = Drawn(Now, Zoom, Across, Yaw, Fine);
						int32 Over8 = 0, Over24 = 0;
						for (size_t Dot = 0; Dot + 2 < A.Dots.size(); Dot += 3)
						{
							const int32 Apart = std::max({ std::abs(A.Dots[Dot] - B.Dots[Dot]), std::abs(A.Dots[Dot + 1] - B.Dots[Dot + 1]), std::abs(A.Dots[Dot + 2] - B.Dots[Dot + 2]) });
							Over8 += Apart > 8 ? 1 : 0;
							Over24 += Apart > 24 ? 1 : 0;
							Most = std::max(Most, Apart);
						}
						Seen = std::max(Seen, Over8);
						Clear = std::max(Clear, Over24);
						++Shots;
						if (!Pictures.empty() && Across > 2000.0 && Zoom < 0.05 && Yaw < 100.0)
						{
							Keep(A, Pictures + "/" + Kinds[K] + "-" + Nation + "-off.ppm");
							Keep(B, Pictures + "/" + Kinds[K] + "-" + Nation + "-on.ppm");
						}
					}
				}
			}
			std::printf("%4.0f dots across, zoom %.2f: %d pairs; at the worst %d dots of a ship's picture differ by over 8 of 255, %d by over 24, the most %d\n", Across, Zoom, Shots, Seen, Clear, Most);
			const bool bWhole = Across > 2000.0;
			Check(Seen <= (Zoom < 0.05 ? (bWhole ? 800 : 200) : Zoom < 0.3 ? (bWhole ? 120 : 20) : 20) && Clear <= (Zoom < 0.05 ? (bWhole ? 160 : 20) : bWhole ? 10 : 2), "the two can be told apart", std::to_string(Across) + " " + std::to_string(Zoom));
		}
	}

	// 3. A great fleet at sea: a battleship, a carrier and a cruiser.
	int32 Weighs[2] = { 0, 0 };
	for (int32 Way = 0; Way < 2; ++Way)
	{
		TGuardValue<bool> Decks(FMiniatureMesh::bDecksPlain, Way == 1);
		double Best = 1e9;
		int32 Points = 0;
		for (int32 Round = 0; Round < 12; ++Round)
		{
			const auto From = std::chrono::steady_clock::now();
			FMiniatureMesh Fleet;
			for (const char* Kind : { "Battleship:JAP", "Carrier:JAP", "Cruiser:JAP" })
			{
				Fleet.Vehicle(FString(Kind), FVector::ZeroVector, 0.924, 4.0);
			}
			Best = std::min(Best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count());
			Weighs[Way] = Fleet.Triangles.Num() / 3;
			Points = Fleet.Vertices.Num();
		}
		std::printf("a great fleet, switch %d: %d triangles on %d points, put together in %.2f ms on this machine\n", Way, Weighs[Way], Points, Best);
	}
	Check(Weighs[1] * 4 < Weighs[0], "a fleet is not four times lighter", "JAP");
	std::printf("%d checks, %d faults\n", Checks, Faults);
	return Faults ? 1 : 0;
}
