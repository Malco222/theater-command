// The sea battle's breaking waves (Battle/SeaCaps.h, AAirStage::RoughCaps). The picture the battle had, SeaFace::MakeFoam's, paints
// each wave as a smooth oval, and ovals are what stood round the ships like scraps of paper on the MacBook Air. So each wave of
// the new picture is held against the oval of its own size, lie and length: a scrap fills its oval, a broken crest does not.
// Usage: caps_test [picture.pgm]  (how much foam, to be looked at), or caps_test --source <Source/TheaterCommand>
#include "Battle/SeaCaps.h"
#include "Battle/SeaFace.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	bool bFailed = false;

	void Check(bool bGood, const char* Says)
	{
		std::printf("  %s: %s\n", bGood ? "pass" : "FAIL", Says);
		bFailed = bFailed || !bGood;
	}

	/** The waves of a picture of 160 m: each patch of foam (over a tenth) on its own, the picture repeating. */
	struct Waves
	{
		int Many = 0;
		/** The middle one's area and the largest twentieth's (square metres); how much of its own oval the middle one fills
		 * with foam; the share of the sea with foam on it; how many hold more than one wave's turn. */
		double Middling = 0.0, Great = 0.0, Fills = 0.0, Covers = 0.0;
		int Mixed = 0;
	};
	double At(std::vector<double> Of, double Share)
	{
		std::sort(Of.begin(), Of.end());
		return Of.empty() ? 0.0 : Of[std::min(Of.size() - 1, static_cast<size_t>(Share * static_cast<double>(Of.size())))];
	}
	Waves Read(const std::vector<uint8_t>& Picture, int Side)
	{
		constexpr int Seen = 26;
		const double Metre = 160.0 / Side;
		Waves Out;
		std::vector<char> Done(static_cast<size_t>(Side) * static_cast<size_t>(Side), 0);
		std::vector<double> Areas, Filled;
		auto Point = [Side](int U, int V) { return static_cast<size_t>(((V % Side) + Side) % Side) * static_cast<size_t>(Side) + static_cast<size_t>(((U % Side) + Side) % Side); };
		double Foam = 0.0;
		std::vector<std::pair<int, int>> Patch;
		for (int V0 = 0; V0 < Side; ++V0)
		{
			for (int U0 = 0; U0 < Side; ++U0)
			{
				const size_t P0 = Point(U0, V0);
				Foam += Picture[P0 * 4] / 255.0;
				if (Done[P0] || Picture[P0 * 4] < Seen)
				{
					continue;
				}
				Patch.assign(1, { U0, V0 });
				Done[P0] = 1;
				bool bOne = true;
				double Mu = 0.0, Mv = 0.0;
				for (size_t K = 0; K < Patch.size(); ++K)
				{
					const auto [U, V] = Patch[K];
					Mu += U;
					Mv += V;
					bOne = bOne && Picture[Point(U, V) * 4 + 1] == Picture[P0 * 4 + 1];
					for (int By = 0; By < 8; ++By)
					{
						static constexpr int Du[8] = { 1, 1, 0, -1, -1, -1, 0, 1 }, Dv[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
						const size_t P = Point(U + Du[By], V + Dv[By]);
						if (!Done[P] && Picture[P * 4] >= Seen)
						{
							Done[P] = 1;
							Patch.push_back({ U + Du[By], V + Dv[By] });
						}
					}
				}
				const double N = static_cast<double>(Patch.size());
				if (N * Metre * Metre < 0.5)
				{
					continue; // (a loose fleck)
				}
				++Out.Many;
				Out.Mixed += bOne ? 0 : 1;
				Areas.push_back(N * Metre * Metre);
				// (the oval with the same middle, lie and spread, which a filled oval would match point for point)
				Mu /= N;
				Mv /= N;
				double Uu = 1.0 / 12.0, Vv = 1.0 / 12.0, Uv = 0.0;
				for (const auto& [U, V] : Patch)
				{
					Uu += (U - Mu) * (U - Mu) / N;
					Vv += (V - Mv) * (V - Mv) / N;
					Uv += (U - Mu) * (V - Mv) / N;
				}
				const double Det = std::max(Uu * Vv - Uv * Uv, 1e-9);
				double Inside = 0.0;
				for (const auto& [U, V] : Patch)
				{
					const double X = U - Mu, Y = V - Mv;
					Inside += (Vv * X * X - 2.0 * Uv * X * Y + Uu * Y * Y) / Det <= 4.0 ? Picture[Point(U, V) * 4] / 255.0 : 0.0;
				}
				Filled.push_back(Inside / (4.0 * 3.14159265358979 * std::sqrt(Det)));
			}
		}
		Out.Middling = At(Areas, 0.5);
		Out.Great = At(Areas, 0.95);
		Out.Fills = At(Filled, 0.5);
		Out.Covers = Foam / (static_cast<double>(Side) * Side);
		return Out;
	}

	std::string Text(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::ostringstream Out;
		Out << In.rdbuf();
		return Out.str();
	}
}

int main(int Count, char** Words)
{
	if (Count > 2 && std::string(Words[1]) == "--source")
	{
		const std::string Root = Words[2], Sea = Text(Root + "/Battle/SeaBattle.cpp"), Stage = Text(Root + "/Battle/AirStage.cpp"), Air = Text(Root + "/Battle/AirBattle.cpp");
		const size_t Tears = Sea.find("Stage->TearCaps("), Roughs = Sea.find("Stage->RoughCaps()");
		Check(Tears != std::string::npos && Roughs != std::string::npos && Tears < Roughs, "the sea battle tears its whitecaps and then gives them the new picture");
		const size_t From = Stage.find("void AAirStage::RoughCaps()"), To = From == std::string::npos ? From : Stage.find("\n}\n", From);
		const std::string Body = From == std::string::npos || To == std::string::npos ? std::string() : Stage.substr(From, To - From);
		bool bAll = !Body.empty();
		for (const char* Name : { "SeaCaps::Make(SeaCaps::Side", "TEXT(\"Foam\")", "SeaCaps::Lace", "SeaCaps::Near", "SeaCaps::Span", "SeaCaps::Left", "SeaCaps::Speck" })
		{
			bAll = bAll && Body.find(Name) != std::string::npos;
		}
		Check(bAll, "the stage lays them by the numbers of Battle/SeaCaps.h");
		Check(!Air.empty() && Air.find("RoughCaps") == std::string::npos, "the air battles keep their own");
		return bFailed ? 1 : 0;
	}
	const std::vector<uint8_t> New = SeaCaps::Make(SeaCaps::Side, 160.0), Old = SeaFace::MakeFoam(512, 160.0);
	const Waves Now = Read(New, SeaCaps::Side), Was = Read(Old, 512);
	std::printf("  the ovals: %d waves, the middle one %.1f sq m, the largest twentieth over %.1f, fills its oval to %.0f %%, foam on %.2f %% of the sea\n", Was.Many, Was.Middling, Was.Great, 100.0 * Was.Fills, 100.0 * Was.Covers);
	std::printf("  the torn ones: %d waves, the middle one %.1f sq m, the largest twentieth over %.1f, fills its oval to %.0f %%, foam on %.2f %% of the sea\n", Now.Many, Now.Middling, Now.Great, 100.0 * Now.Fills, 100.0 * Now.Covers);
	Check(New == SeaCaps::Make(SeaCaps::Side, 160.0), "the same picture every time");
	Check(Was.Fills > 0.55, "a wave of the old picture is a filled oval (what this test measures by)");
	Check(Now.Fills < 0.45, "a wave of the new one is not");
	Check(Now.Mixed == 0, "no two waves touch, so none breaks in two halves");
	Check(Now.Great > 8.0 * Now.Middling, "of many sizes: the largest twentieth over eight times the middle one");
	Check(Now.Covers > 0.015 && Now.Covers < 0.045, "foam on 1.5 to 4.5 % of the sea if all broke at once");
	// (it repeats: no edge where one copy of it meets the next)
	double Edge = 0.0, Inner = 0.0;
	for (int K = 0; K < SeaCaps::Side; ++K)
	{
		auto Red = [&](int U, int V) { return static_cast<double>(New[(static_cast<size_t>(V) * SeaCaps::Side + static_cast<size_t>(U)) * 4]); };
		Edge += std::fabs(Red(0, K) - Red(SeaCaps::Side - 1, K)) + std::fabs(Red(K, 0) - Red(K, SeaCaps::Side - 1));
		for (int U = 1; U < SeaCaps::Side; U += 64)
		{
			Inner += (std::fabs(Red(U, K) - Red(U - 1, K)) + std::fabs(Red(K, U) - Red(K, U - 1))) / 16.0;
		}
	}
	Check(Edge < 2.0 * Inner + 200.0, "no edge where the picture repeats");
	if (Count > 1)
	{
		std::ofstream Out(Words[1], std::ios::binary);
		Out << "P5\n" << SeaCaps::Side << " " << SeaCaps::Side << "\n255\n";
		for (size_t K = 0; K < New.size(); K += 4)
		{
			Out.put(static_cast<char>(New[K]));
		}
	}
	std::printf("caps_test: %s\n", bFailed ? "FAILED" : "all passed");
	return bFailed ? 1 : 0;
}
