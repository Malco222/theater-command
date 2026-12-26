// The breaking waves under an air battle (AIR-SCENE.md item 159; Battle/AirCaps.h, AAirStage::AirWaves). M_StageSea's sums for
// its whitecaps (Tools/build_content.py, build_stage_sea's caps) worked out here over 300 m of open sea as the eye has it from
// 400 m over it, with the whitecaps' own picture (SeaFace::MakeFoam) and the foam's own text (Battle/SeaFoamInk.inl), as the sea
// was made and as an air battle has it: fewer white places, of many sizes, torn. What stands for the picture is how white each
// place is, 0 to 1; a white place is one patch over a third. And the same with the picture an air battle has since item 178
// (Battle/AirBreakers.h): each wave a crest with its foam thinning out behind it, no chip of one white.
// Usage: air_caps_test [picture.ppm]  (the sea as made, item 159's and item 178's, side by side), or air_caps_test --source <Source/TheaterCommand>
#include "../fleet_sea/chip.h"

#include "Battle/AirBreakers.h"
#include "Battle/AirCaps.h"
#include "Battle/FleetSwell.h"
#include "Battle/SeaFace.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

namespace
{
	using Chip::float2;
	using Chip::float4;
	bool bFailed = false;

	void Check(bool bGood, const char* Says)
	{
		std::printf("  %s: %s\n", bGood ? "pass" : "FAIL", Says);
		bFailed = bFailed || !bGood;
	}

	Chip::Picture Loaded(const std::vector<uint8_t>& Bytes, int Side)
	{
		Chip::Picture Out;
		int Levels = 1;
		while (Side >> Levels) { ++Levels; }
		Out.Shape(Side, Levels, true);
		for (size_t K = 0; K < Bytes.size(); ++K) { Out.At[K] = static_cast<float>(Bytes[K]) / 255.0f; }
		Out.Shrink();
		return Out;
	}

	/** The material's numbers: as made (MovingSea with no wind of its own given), and AirWaves' over them. */
	struct Sea
	{
		double SizeA = 1.0, SizeB = 1.0;
		float Share = 1.0f, Near = 400.0f, Span = 1100.0f, FarShare = 0.75f, FarCount = 0.12f, HeadFade = 1.2f, TailLife = 1.0f, TailShare = 1.0f, Torn = 0.0f, HeadTone = 0.80f, TailTone = 0.45f;
	};
	Sea InTheAir(bool bTears)
	{
		Sea Out;
		Out.SizeA = AirCaps::Small;
		Out.SizeB = AirCaps::Large;
		Out.Share = static_cast<float>(bTears ? AirCaps::Share : AirCaps::ShareWhole);
		Out.Near = static_cast<float>(AirCaps::Near);
		Out.Span = static_cast<float>(AirCaps::Span);
		Out.FarShare = static_cast<float>(AirCaps::Speck);
		Out.FarCount = static_cast<float>(AirCaps::Left);
		Out.HeadFade = static_cast<float>(AirCaps::Dulls);
		Out.TailLife = static_cast<float>(AirCaps::Foam);
		Out.TailShare = static_cast<float>(bTears ? 1.0 : AirCaps::FoamWhole);
		Out.Torn = bTears ? 1.0f : 0.0f;
		return Out;
	}
	/** The same with the breaking waves' own picture (item 178). */
	Sea Breaking(bool bTears)
	{
		Sea Out = InTheAir(bTears);
		Out.SizeA = AirCaps::BreakersSmall;
		Out.SizeB = AirCaps::BreakersLarge;
		Out.Share = static_cast<float>(AirCaps::BreakersShare);
		Out.TailShare = 1.0f;
		Out.Torn = static_cast<float>(bTears ? AirCaps::BreakersLace : 0.0);
		Out.HeadTone *= (AirCaps::Crest[0] + AirCaps::Crest[1] + AirCaps::Crest[2]) / (0.79f + 0.81f + 0.82f);
		Out.TailTone *= (AirCaps::Stain[0] + AirCaps::Stain[1] + AirCaps::Stain[2]) / (0.50f + 0.62f + 0.62f);
		return Out;
	}

	constexpr int Points = 1200;
	constexpr float Metre = 0.25f; // (a point of the picture: what the Mac's 2,882 points across 55 degrees give at 700 m)

	/** How white each place is at this second, Off metres from the eye. */
	std::vector<float> White(const Sea& Of, const Chip::Picture& Foam, const Chip::Picture& Lace, double Now, float Off)
	{
		using Chip::saturate;
		std::vector<float> Out(static_cast<size_t>(Points) * Points);
		const float Blend = saturate((Off - Of.Near) / Of.Span), Close = 1.0f - Blend;
		const float Count = Of.Share * 0.64f * Chip::lerp(1.0f, Of.FarCount, Blend), Bright = Chip::lerp(1.0f, Of.FarShare, Blend), Hold = 0.1f + 1.8f * Blend; // (0.64: the gusts' share in the middling wind)
		auto Row = [&](int From, int To)
		{
			Chip::SeaFoamFns Ink;
			for (int Y = From; Y < To; ++Y)
			{
				for (int X = 0; X < Points; ++X)
				{
					const float2 At(static_cast<float>(X) * Metre + 3000.0f, static_cast<float>(Y) * Metre + 1000.0f);
					const float Slow = Lace.Level(At * (1.0f / 640.0f), 0.0f).w;
					float Head = 0.0f, Tail = 0.0f;
					for (int K = 0; K < 2; ++K)
					{
						const double Long = K ? 190.0 * Of.SizeB : 160.0 * Of.SizeA, Period = K ? 17.0 : 13.0;
						const float One = static_cast<float>(1.0 / Long);
						const float4 Is = Foam.Grad(float2(At.x * One - static_cast<float>(std::fmod(Now * (K ? 1.0 : 0.8) / Long, 1.0)), At.y * One), float2(Metre * One, 0.0f), float2(0.0f, Metre * One));
						const double Turn = Now / Period + Is.y + 4.0 * Slow;
						const float Cycle = static_cast<float>((Turn - std::floor(Turn)) * Period), Age = Cycle - Is.z * 1.8f * Close + (Is.w - 0.5f) * 0.3f * Close;
						const float Fresh = saturate(1.0f - (Age - Hold) / Of.HeadFade), Rank = Is.y * 13.37f - std::floor(Is.y * 13.37f);
						const float Heady = saturate((Is.z / std::max(Is.x, 0.04f) - 0.75f) * 5.0f), Cover = Chip::lerp(Is.x, saturate((Is.x - 0.2f) * 1.25f) * Heady, Blend);
						const float Laid = Cover * saturate(Age * 12.0f) * saturate((Count - Rank) * 6.0f), Mottle = saturate(Is.w * 1.6f - 0.2f);
						const float Laced = Chip::lerp(1.0f, Mottle, saturate(Age / 0.08f) * Close), Life = (3.0f + 3.0f * (Is.y * 7.31f - std::floor(Is.y * 7.31f))) * Of.TailLife;
						Head = 1.0f - (1.0f - Head) * (1.0f - Laid * Fresh * saturate(Cycle * 2.5f) * Laced * Bright);
						Tail = 1.0f - (1.0f - Tail) * (1.0f - Laid * saturate(1.0f - Age / Life) * saturate((Age - 0.1f) * 3.3f) * Mottle * 0.5f);
					}
					const float2 Made = Ink.Capped(At, float2(Metre, 0.0f), float2(0.0f, Metre), Head, Tail, Of.Torn * Close, 0.0f, Lace);
					Out[static_cast<size_t>(Y) * Points + static_cast<size_t>(X)] = 1.0f - (1.0f - Of.HeadTone * Made.x) * (1.0f - Of.TailTone * Made.y * Of.TailShare);
				}
			}
		};
		std::vector<std::thread> At;
		for (int K = 0; K < 4; ++K) { At.emplace_back(Row, Points * K / 4, Points * (K + 1) / 4); }
		for (std::thread& One : At) { One.join(); }
		return Out;
	}

	/** The white places of a picture: how many to the hectare, how much of the sea they cover, their sizes, how solid, and how
	 * much paler foam there is about them, to each point of white. */
	struct Said
	{
		double Bright = 0.0, Foam = 0.0, Small = 0.0, Great = 0.0, Solid = 0.0, Pale = 0.0;
	};
	Said Places(const std::vector<float>& Of)
	{
		constexpr float Seen = 0.3f;
		Said Out;
		std::vector<char> Done(Of.size(), 0);
		const double Each = Metre * Metre, Hectares = Points * Metre * (Points * Metre) / 10000.0;
		double Fills = 0.0, Whites = 0.0, Pales = 0.0;
		for (size_t From = 0; From < Of.size(); ++From)
		{
			Out.Bright += Of[From] > 0.5f ? 1.0 / static_cast<double>(Of.size()) : 0.0;
			Out.Foam += Of[From] > 0.08f ? 1.0 / static_cast<double>(Of.size()) : 0.0;
			Whites += Of[From] >= Seen ? 1.0 : 0.0;
			Pales += Of[From] >= 0.05f && Of[From] < Seen ? 1.0 : 0.0;
			if (Done[From] || Of[From] < Seen) { continue; }
			std::vector<size_t> Todo(1, From);
			Done[From] = 1;
			int L = Points, R = 0, T = Points, B = 0;
			size_t Many = 0;
			while (!Todo.empty())
			{
				const size_t At = Todo.back();
				Todo.pop_back();
				const int X = static_cast<int>(At % Points), Y = static_cast<int>(At / Points);
				L = std::min(L, X); R = std::max(R, X); T = std::min(T, Y); B = std::max(B, Y);
				++Many;
				for (int K = 0; K < 9; ++K)
				{
					const int Nx = X + K % 3 - 1, Ny = Y + K / 3 - 1;
					if (Nx < 0 || Ny < 0 || Nx >= Points || Ny >= Points) { continue; }
					const size_t Next = static_cast<size_t>(Ny) * Points + static_cast<size_t>(Nx);
					if (!Done[Next] && Of[Next] >= Seen) { Done[Next] = 1; Todo.push_back(Next); }
				}
			}
			const double Size = static_cast<double>(Many) * Each;
			if (Size < 2.0) { Out.Small += 1.0 / Hectares; continue; }
			Out.Great += 1.0 / Hectares;
			Fills += static_cast<double>(Many) / ((R - L + 1.0) * (B - T + 1.0));
		}
		Out.Solid = Out.Great > 0.0 ? Fills / (Out.Great * Hectares) : 0.0;
		Out.Pale = Whites > 0.0 ? Pales / Whites : 0.0;
		return Out;
	}

	std::string Read(const std::string& File)
	{
		std::ifstream In(File);
		std::ostringstream All;
		All << In.rdbuf();
		return All.str();
	}

	void TheScene(const std::string& Root)
	{
		std::printf("== the scene's side\n");
		const std::string Stage = Read(Root + "/Battle/AirStage.cpp"), Battle = Read(Root + "/Battle/AirBattle.cpp"), Fleet = Read(Root + "/Battle/SeaBattle.cpp"), Made = Read(Root + "/../../Tools/build_content.py");
		const size_t At = Stage.find("void AAirStage::AirWaves(bool bBreakers)");
		const std::string Waves = At == std::string::npos ? std::string() : Stage.substr(At, Stage.find("\n}\n", At) - At);
		bool bAll = !Waves.empty();
		for (const char* const Name : { "FoamA", "FoamB", "FoamNear", "FoamSpan", "FarShare", "FarCount", "HeadFade", "TailLife", "LaceUnits", "CapShare", "TailShare", "CapLace", "HeadColour", "TailColour", "Foam" })
		{
			// (a number the material does not know by that name is set without a word)
			const std::string Quoted = std::string("\"") + Name + "\"";
			if (Waves.find("TEXT(" + Quoted + ")") == std::string::npos || (Made.find("scalar(m, " + Quoted) == std::string::npos && Made.find("caps(" + Quoted) == std::string::npos && Made.find("vector(m, " + Quoted) == std::string::npos && Made.find("picture(m, " + Quoted) == std::string::npos))
			{
				std::printf("  not on both sides: %s\n", Name);
				bAll = false;
			}
		}
		Check(bAll, "every number it sets is one of the material's");
		const size_t Calls = Battle.find("Stage->AirWaves(!FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirCutCaps\")));"), Off = Battle.find("TEXT(\"TheaterAirOldCaps\")");
		Check(Calls != std::string::npos && Off != std::string::npos && Off < Calls && Calls - Off < 80, "an air battle asks for it as it raises its stage, but for -TheaterAirOldCaps, and with the waves of item 178, but for -TheaterAirCutCaps");
		Check(Fleet.find("AirWaves") == std::string::npos, "and a sea battle does not: its waves are its own wind's");
	}

	/** The breaking waves' picture itself (Battle/AirBreakers.h). */
	void ThePicture(const std::vector<uint8_t>& Of)
	{
		constexpr int Side = AirCaps::BreakersSide;
		std::printf("== the breaking waves' picture, %d points for %.0f m\n", Side, AirCaps::BreakersMetres);
		Check(Of.size() == static_cast<size_t>(Side) * Side * 4 && Of == AirBreakers::Paint(Side, AirCaps::BreakersMetres, AirCaps::Breakers), "it is the same each time it is painted");
		auto Red = [&Of](int U, int V) { return static_cast<int>(Of[(static_cast<size_t>((V + Side) % Side) * Side + static_cast<size_t>((U + Side) % Side)) * 4]); };
		auto Green = [&Of](int U, int V) { return static_cast<int>(Of[(static_cast<size_t>((V + Side) % Side) * Side + static_cast<size_t>((U + Side) % Side)) * 4 + 1]); };
		double Any = 0.0, White = 0.0, Ahead = 0.0, Behind = 0.0;
		int Mixed = 0, Seam = 0, Inside = 0;
		for (int V = 0; V < Side; ++V)
		{
			for (int U = 0; U < Side; ++U)
			{
				const int Is = Red(U, V), Next = Red(U + 1, V);
				Any += Is > 20 ? 1.0 / Side / Side : 0.0;
				White += Is > 150 ? 1.0 / Side / Side : 0.0;
				// (two waves' foam side by side would break at two times)
				Mixed += (Is > 0 && Next > 0 && Green(U, V) != Green(U + 1, V)) || (Is > 0 && Red(U, V + 1) > 0 && Green(U, V) != Green(U, V + 1)) ? 1 : 0;
				(U == Side - 1 ? Seam : Inside) = std::max(U == Side - 1 ? Seam : Inside, std::abs(Is - Next));
				// (how quickly it comes at a crest's front, downwind, and goes behind it: the foam of a wave's last and first metre)
				if (Is > 150)
				{
					Ahead += Red(U + 8, V);
					Behind += Red(U - 8, V);
				}
			}
		}
		std::printf("  foam on %.2f%% of it, thick on %.2f%%; 1.2 m before thick foam %.2f of it is left, 1.2 m behind it %.2f\n", 100.0 * Any, 100.0 * White, Ahead / (White * Side * Side * 255.0), Behind / (White * Side * Side * 255.0));
		Check(Any > 0.02 && Any < 0.12 && White > 0.002 && White < 0.3 * Any, "a wave is foam that thins out for the most part, thick white only where it topples");
		Check(Behind > 2.0 * Ahead, "its foam lies behind its crest, not before it");
		Check(Mixed == 0, "no two waves touch");
		Check(Seam <= Inside, "it goes on over its edge without a seam");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc > 2 && std::string(Argv[1]) == "--source")
	{
		TheScene(Argv[2]);
		std::printf("%s\n", bFailed ? "FAILED" : "all pass");
		return bFailed ? 1 : 0;
	}
	std::vector<uint8_t> LaceBytes;
	FleetSwell::MakeLace(512, LaceBytes);
	const std::vector<uint8_t> Breakers = AirBreakers::Paint(AirCaps::BreakersSide, AirCaps::BreakersMetres, AirCaps::Breakers);
	ThePicture(Breakers);
	const Chip::Picture Foam = Loaded(SeaFace::MakeFoam(512, 160.0), 512), Lace = Loaded(LaceBytes, 512), Waves = Loaded(Breakers, AirCaps::BreakersSide);
	auto Mean = [&](const Sea& Of, const Chip::Picture& Caps, std::vector<float>& Last)
	{
		Said All;
		for (int K = 0; K < 4; ++K)
		{
			Last = White(Of, Caps, Lace, 200.0 + 37.0 * K, 400.0f);
			const Said One = Places(Last);
			All.Bright += 0.25 * One.Bright; All.Foam += 0.25 * One.Foam; All.Small += 0.25 * One.Small; All.Great += 0.25 * One.Great; All.Solid += 0.25 * One.Solid; All.Pale += 0.25 * One.Pale;
		}
		return All;
	};
	std::vector<float> Old, New, Broke, Whole;
	const Said Was = Mean(Sea(), Foam, Old), Now = Mean(InTheAir(true), Foam, New), Plain = Mean(InTheAir(false), Foam, Whole), Real = Mean(Breaking(true), Waves, Broke), RealWhole = Mean(Breaking(false), Waves, Whole);
	std::printf("== white places on 9 hectares of open sea, 400 m off, a mean of four moments\n");
	for (const auto& One : { std::make_pair("as the sea was made", Was), std::make_pair("item 159, torn", Now), std::make_pair("the same, a material that cannot tear", Plain), std::make_pair("item 178, as waves break", Real), std::make_pair("the same, a material that cannot tear", RealWhole) })
	{
		std::printf("  %-38s bright %.3f%% of the sea, any foam %.2f%%; to the hectare %.1f under 2 m2 and %.1f over, those %.2f full; %.1f of pale foam to each of white\n", One.first, 100.0 * One.second.Bright, 100.0 * One.second.Foam, One.second.Small, One.second.Great, One.second.Solid, One.second.Pale);
	}
	Check(Now.Great < 0.5 * Was.Great, "less than half as many white places the size of a boat: they no longer lie like cut paper");
	Check(Now.Small / Now.Great > 1.5 * Was.Small / Was.Great, "and many more small ones to each of them: many sizes");
	Check(Now.Solid < 0.9 * Was.Solid, "torn: a great one fills less of its own frame");
	Check(Now.Foam > 0.002 && Now.Foam < 0.012, "the sea is not bare: some thousandths of it are foam, as in a fresh breeze");
	Check(Plain.Great < 0.8 * Was.Great && Plain.Foam > 0.002, "and fewer, not none, where the material cannot tear them");
	Check(Real.Pale > 2.0 * Now.Pale && RealWhole.Pale > 2.0 * Now.Pale, "item 178: each white crest lies in more than twice the pale foam that a torn chip did, torn or not");
	Check(Real.Foam > 0.002 && Real.Foam < Now.Foam && Real.Bright < Now.Bright, "and the sea is not bare: its foam some thousandths of it, no more than the chips were, and less of it white");
	Check(Real.Small + Real.Great > 1.5 && Real.Great < 0.5 * Now.Great, "with white crests to be seen, few of them the size of a boat");
	if (Argc > 1)
	{
		std::ofstream Out(Argv[1], std::ios::binary);
		const std::vector<float>* const Shown[3] = { &Old, &New, &Broke };
		constexpr int Each = Points + 8;
		Out << "P6\n" << 3 * Each - 8 << ' ' << Points << "\n255\n";
		for (int Y = 0; Y < Points; ++Y)
		{
			for (int X = 0; X < 3 * Each - 8; ++X)
			{
				const float W = X % Each >= Points ? 1.0f : (*Shown[X / Each])[static_cast<size_t>(Y) * Points + static_cast<size_t>(X % Each)];
				const float Deep[3] = { 26.0f, 66.0f, 84.0f };
				for (const float D : Deep) { Out.put(static_cast<char>(static_cast<unsigned char>(D + (236.0f - D) * W))); }
			}
		}
	}
	std::printf("%s\n", bFailed ? "FAILED" : "all pass");
	return bFailed ? 1 : 0;
}
