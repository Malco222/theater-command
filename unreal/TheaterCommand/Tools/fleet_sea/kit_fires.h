#pragma once
// The game's own fires in the cloud's pictures of the sea (Tools/fleet_sea/look.cpp): the effects kit (Effects/TheaterFxCore,
// with the game's recipe) lays its flames and smoke, and they are drawn as M_SeaFire draws them (Tools/build_content.py:
// SEA_FIRE_WHERE_HLSL and SEA_FIRE_LOOK_HLSL are this file's Look, in C++) out of Tools/sea_fire/T_SeaFire.png. A shell's
// column of water is M_SeaFilm's (SEA_FILM_LOOK_HLSL), out of Tools/sea_splash/T_SeaSplash.png.
#include "../fx_lamps/fx_lamps_recipe.h"
#include "chip.h"

#include <zlib.h>

#include <array>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace KitFires
{
	using TheaterFx::Battle;
	using TheaterFx::Vec;

	/** A sheet of pictures, eight bits a channel with its cover (a plain PNG of that kind and no other). */
	struct Sheet
	{
		int Wide = 0, High = 0;
		std::vector<uint8_t> At;
		bool Read(const std::string& Path)
		{
			std::ifstream In(Path, std::ios::binary);
			const std::vector<uint8_t> File((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
			auto Four = [&File](size_t I) { return (static_cast<uint32_t>(File[I]) << 24) | (static_cast<uint32_t>(File[I + 1]) << 16) | (static_cast<uint32_t>(File[I + 2]) << 8) | File[I + 3]; };
			std::vector<uint8_t> Packed;
			for (size_t I = 8; I + 12 <= File.size();)
			{
				const size_t Long = Four(I);
				if (I + 12 + Long > File.size()) { return false; }
				if (std::memcmp(&File[I + 4], "IHDR", 4) == 0)
				{
					Wide = static_cast<int>(Four(I + 8));
					High = static_cast<int>(Four(I + 12));
					if (File[I + 16] != 8 || File[I + 17] != 6 || File[I + 20] != 0 || Wide < 8 || High < 8 || Wide > 16384 || High > 16384) { return false; }
				}
				else if (std::memcmp(&File[I + 4], "IDAT", 4) == 0) { Packed.insert(Packed.end(), File.begin() + static_cast<std::ptrdiff_t>(I + 8), File.begin() + static_cast<std::ptrdiff_t>(I + 8 + Long)); }
				I += 12 + Long;
			}
			const size_t Row = static_cast<size_t>(Wide) * 4;
			std::vector<uint8_t> Raw((Row + 1) * static_cast<size_t>(High));
			uLongf Got = Raw.size();
			if (Wide == 0 || uncompress(Raw.data(), &Got, Packed.data(), Packed.size()) != Z_OK || Got != Raw.size()) { return false; }
			At.assign(Row * static_cast<size_t>(High), 0);
			for (size_t Y = 0; Y < static_cast<size_t>(High); ++Y)
			{
				const uint8_t Kind = Raw[Y * (Row + 1)], *From = &Raw[Y * (Row + 1) + 1];
				uint8_t* To = &At[Y * Row];
				for (size_t X = 0; X < Row; ++X)
				{
					const int A = X >= 4 ? To[X - 4] : 0, B = Y > 0 ? At[(Y - 1) * Row + X] : 0, C = X >= 4 && Y > 0 ? At[(Y - 1) * Row + X - 4] : 0;
					const int P = A + B - C, Pa = std::abs(P - A), Pb = std::abs(P - B), Pc = std::abs(P - C);
					const int Told = Kind == 1 ? A : Kind == 2 ? B : Kind == 3 ? (A + B) / 2 : Kind == 4 ? (Pa <= Pb && Pa <= Pc ? A : Pb <= Pc ? B : C) : 0;
					To[X] = static_cast<uint8_t>(From[X] + Told);
				}
			}
			return true;
		}
		std::array<float, 4> Texel(int X, int Y) const
		{
			const uint8_t* T = &At[(static_cast<size_t>(std::clamp(Y, 0, High - 1)) * static_cast<size_t>(Wide) + static_cast<size_t>(std::clamp(X, 0, Wide - 1))) * 4];
			return { static_cast<float>(T[0]) / 255.0f, static_cast<float>(T[1]) / 255.0f, static_cast<float>(T[2]) / 255.0f, static_cast<float>(T[3]) / 255.0f };
		}
		std::array<float, 4> Sample(float U, float V) const
		{
			const float X = U * static_cast<float>(Wide) - 0.5f, Y = V * static_cast<float>(High) - 0.5f;
			const int X0 = static_cast<int>(std::floor(X)), Y0 = static_cast<int>(std::floor(Y));
			const float Fx = X - static_cast<float>(X0), Fy = Y - static_cast<float>(Y0);
			const std::array<float, 4> A = Texel(X0, Y0), B = Texel(X0 + 1, Y0), C = Texel(X0, Y0 + 1), D = Texel(X0 + 1, Y0 + 1);
			std::array<float, 4> Out{};
			for (size_t K = 0; K < 4; ++K) { Out[K] = (A[K] * (1.0f - Fx) + B[K] * Fx) * (1.0f - Fy) + (C[K] * (1.0f - Fx) + D[K] * Fx) * Fy; }
			return Out;
		}
	};

	/** A point of a filmed column of water, as Look has the rest: Of is the water's own sheet. And of what a hit flings out
	 * round it (Film[0] 9), out of T_SeaFling.png. */
	inline Chip::float4 WaterLook(const Sheet& Of, float U, float V, const float (&Paint)[4], const float* Film, float Brightness)
	{
		const float OwnU = std::clamp(U, 0.004f, 0.996f), OwnV = std::clamp(V, 0.004f, 0.996f), Frame = Film[1] + 0.01f;
		const bool bFling = Film[0] > 8.5f;
		const float Across = bFling ? 8.0f : 16.0f, Count = 8.0f * Across, Low = bFling ? 1.5f : 1.0f, Broad = bFling ? 2.667f : 1.0f;
		const float One = std::fmod(std::floor(Frame), Count), Two = std::fmod(One + 1.0f, Count), Part = Frame - std::floor(Frame);
		auto At = [&](float Which) { return Of.Sample((std::fmod(Which, Across) + OwnU) / Across, (std::floor(Which / Across) + OwnV) / 8.0f); };
		const std::array<float, 4> A = At(One), B = At(Two);
		float S[4];
		for (size_t K = 0; K < 4; ++K) { S[K] = A[K] + (B[K] - A[K]) * Part; }
		const float Side = std::fabs(Film[2]);
		const float Lights = std::clamp(1.12f * std::pow((Side * (Film[2] >= 0.0f ? S[0] : S[2]) + Film[3] * S[1] + (1.0f - Side - Film[3]) * 0.5f * (S[0] + S[2])), 1.9f), 0.0f, 1.0f);
		constexpr float Shade[3] = { 0.15f, 0.20f, 0.25f };
		float Lit[3];
		for (size_t K = 0; K < 3; ++K) { Lit[K] = std::pow(std::max(Paint[K], 0.0f), 2.2f) * Brightness * (Shade[K] + (1.0f - Shade[K]) * Lights); }
		const float Thin = 1.0f - std::clamp((S[3] - Film[4]) / std::max(1.0f - Film[4], 0.02f), 0.0f, 1.0f);
		const float Gone = 1.0f - std::clamp((1.0f - OwnV) * 6.0f / Low, 0.0f, 1.0f);
		const float Edge = 2.0f * OwnU - 1.0f, Rag = 0.5f + 0.3f * std::sin(17.0f * Broad * OwnU + 0.21f * Frame) + 0.2f * std::sin(41.0f * Broad * OwnU - 0.33f * Frame);
		const float Stands = std::clamp((1.0f - OwnV - 0.015f * Low) / (Low * (0.012f + (0.06f + 0.08f * Edge * Edge) * Rag)), 0.0f, 1.0f);
		return Chip::float4(Lit[0], Lit[1], Lit[2], std::clamp(Paint[3] * (1.0f - Thin * std::sqrt(Thin)) * (1.0f - Film[5] * Gone * Gone) * Stands * Stands * (3.0f - 2.0f * Stands), 0.0f, 1.0f));
	}

	constexpr float WreckGain = 1.6f; // (build_sea_film's)

	/** The same of a blast's debris (Film[0] 7) and of a great piece of it turning over (8), out of T_ShipDebris.png. */
	inline Chip::float4 WreckLook(const Sheet& Of, float U, float V, const float (&Paint)[4], const float* Film, float Brightness)
	{
		const float OwnU = std::clamp(U, 0.004f, 0.996f), OwnV = std::clamp(V, 0.004f, 0.996f), Frame = Film[1] + 0.01f, Is = std::floor(Frame), Part = Frame - Is;
		const bool bPiece = Film[0] > 7.5f;
		const float Row = bPiece ? std::floor(Is / 32.0f) * 32.0f : 0.0f;
		auto At = [&](float Which)
		{
			return bPiece ? Of.Sample((std::fmod(Which, 32.0f) + OwnU) / 32.0f, (std::floor(Which / 32.0f) + OwnV) / 32.0f + 0.875f) : Of.Sample((std::fmod(Which, 8.0f) + OwnU) / 8.0f, (std::floor(Which / 8.0f) + OwnV) / 8.0f);
		};
		const std::array<float, 4> A = At(Is), B = At(bPiece ? Row + std::fmod(Is - Row + 1.0f, 32.0f) : std::min(Is + 1.0f, 55.0f));
		float S[4];
		for (size_t K = 0; K < 4; ++K) { S[K] = A[K] + (B[K] - A[K]) * Part; }
		const float Side = std::fabs(Film[2]);
		const float Lights = Side * (Film[2] >= 0.0f ? S[0] : S[2]) + Film[3] * S[1] + (1.0f - Side - Film[3]) * 0.5f * (S[0] + S[2]);
		float Lit[3];
		for (size_t K = 0; K < 3; ++K) { Lit[K] = std::pow(std::max(Paint[K], 0.0f), 2.2f) * Brightness * Lights * WreckGain; }
		return Chip::float4(Lit[0], Lit[1], Lit[2], std::clamp(Paint[3] * S[3], 0.0f, 1.0f));
	}

	/** What a point of a piece shows: Spot its place on the piece's picture, Paint its colour and cover as the kit wrote them,
	 * Film the six numbers told of the piece. Out: the light, and how much of what is behind it hides. */
	inline Chip::float4 Look(const Sheet& Of, float U, float V, const float (&Paint)[4], const float* Film, float Brightness)
	{
		const float Ink[3] = { std::pow(std::max(Paint[0], 0.0f), 2.2f) * Brightness, std::pow(std::max(Paint[1], 0.0f), 2.2f) * Brightness, std::pow(std::max(Paint[2], 0.0f), 2.2f) * Brightness };
		if (Film[0] < 0.5f)
		{
			return Chip::float4(Ink[0], Ink[1], Ink[2], std::clamp(Paint[3], 0.0f, 1.0f));
		}
		const bool bSmoke = Film[0] > 1.5f;
		const float OwnU = std::clamp(U, 0.004f, 0.996f), OwnV = std::clamp(V, 0.004f, 0.996f), Frame = Film[1] + 0.01f;
		const float Count = bSmoke ? 128.0f : 64.0f, High = bSmoke ? 0.0625f : 0.125f, From = bSmoke ? 0.5f : 0.0f;
		const float One = std::fmod(std::floor(Frame), Count), Two = std::fmod(One + 1.0f, Count), Part = Frame - std::floor(Frame);
		auto At = [&](float Which) { return Of.Sample((std::fmod(Which, 16.0f) + OwnU) / 16.0f, (std::floor(Which / 16.0f) + OwnV) * High + From); };
		const std::array<float, 4> A = At(One), B = At(Two);
		float S[4];
		for (size_t K = 0; K < 4; ++K) { S[K] = A[K] + (B[K] - A[K]) * Part; }
		if (bSmoke)
		{
			const float Aside = Film[2] >= 0.0f ? S[0] : std::clamp(S[1] + S[2] - S[0], 0.0f, 1.0f), Thin = 1.0f - std::clamp((S[3] - Film[4]) / (1.0f - 0.4f * Film[4]), 0.0f, 1.0f);
			const float Share = std::pow(std::max(1.0f - std::fabs(Film[2]) * (1.0f - Aside) - Film[3] * (1.0f - S[1]), 0.0f), 1.4f), Glow = S[2] * std::sqrt(S[2]) * Film[5];
			return Chip::float4(std::max(Ink[0] * Share + 0.55f * Glow, 0.0f), std::max(Ink[1] * Share + 0.15f * Glow, 0.0f), std::max(Ink[2] * Share + 0.022f * Glow, 0.0f), std::clamp(Paint[3] * (1.0f - Thin * Thin * Thin), 0.0f, 1.0f));
		}
		constexpr float FlameGain = 3.0f;
		const float Fire[3] = { std::pow(std::max(S[0], 0.0f), 2.2f), std::pow(std::max(S[1], 0.0f), 2.2f), std::pow(std::max(S[2], 0.0f), 2.2f) };
		const float Dim = std::clamp((Fire[2] - 0.17f * Fire[0]) * 1.35f, 0.0f, 1.0f) * (1.0f - Film[2]);
		return Chip::float4(Ink[0] * std::max(Fire[0] - Dim, 0.0f) * FlameGain, Ink[1] * std::max(Fire[1] - 0.94f * Dim, 0.0f) * FlameGain, Ink[2] * std::max(Fire[2] - 0.89f * Dim, 0.0f) * FlameGain, std::clamp(Paint[3] * S[3], 0.0f, 1.0f));
	}

	/** The kit over the look's sea. The look's board is x east, y north; the kit's the engine's: x north, y east. */
	class Scene
	{
	public:
		bool Begin(const std::string& Recipe, const std::string& Picture, std::function<double(double, double)> InHeight, double WindEast, double WindNorth, const std::string& Over = std::string())
		{
			std::ifstream File(Recipe);
			std::stringstream Text;
			Text << File.rdbuf();
			LandJson::Json Parsed;
			std::string Error;
			if (!LandJson::Parse(Text.str(), Parsed, Error) || !Pictures.Read(Picture)) { return false; }
			Book.Walk(Parsed, "");
			std::string One;
			for (std::stringstream Each(Over); std::getline(Each, One, ',');)
			{
				// (the recipes laid over it, each over the last, as FBattleEffects::LayOver lays them)
				std::ifstream File2(One);
				std::stringstream Text2;
				Text2 << File2.rdbuf();
				LandJson::Json Laid2;
				if (!LandJson::Parse(Text2.str(), Laid2, Error)) { return false; }
				Book.Walk(Laid2, "");
			}
			Up = std::move(InHeight);
			Kit.Setup(&Book, [](void*, double, double) { return 0.0; }, nullptr, 23);
			Kit.SetSrgbBytes(true);
			Kit.UseSea();
			Kit.SetWind(Vec(WindNorth, WindEast, 0.0));
			Kit.SetFilm(true, true);
			Kit.SetSeaUp([this](double X, double Y) { return Up(Y, X); });
			return true;
		}
		/** Burning oil at a place of the board, already burning for Since seconds. */
		void Oil(int Id, double East, double North, double Reach, const char* Kind, double Since) { Kit.OilFire(0.0, Id, Vec(North, East, 0.0), Reach, Kind, 1.0e6, Since); }
		/** The half axes of the oval that fire's flames stand on, on the board. */
		bool Stands(int Id, double& Ax, double& Ay, double& Bx, double& By) const
		{
			Vec Long, Wide;
			if (!Kit.OilSlick(Id, Long, Wide)) { return false; }
			Ax = Long.Y; Ay = Long.X; Bx = Wide.Y; By = Wide.X;
			return true;
		}
		/** A burning place on a ship at rest. */
		void Deck(int Id, double East, double North, double High, double Across, double Lasts = 1.0e6) { Kit.Burn(0.0, Vec(North, East, High), Across, Lasts, Id, true); }
		int Draw(double Now, const Battle::View& Eye) { return Laid = Kit.Draw(Now, Eye); }
		/** The columns of water as moving pictures out of this sheet. */
		bool Film(const std::string& Of)
		{
			if (!Water.Read(Of)) { return false; }
			Kit.SetFilmWater(true);
			return true;
		}
		/** What a hit in the sea flings out on every side as moving pictures out of this one. */
		bool FilmFling(const std::string& Of)
		{
			if (!Fling.Read(Of)) { return false; }
			Kit.SetFilmFling(true);
			return true;
		}
		/** What a blast throws off a ship as moving pictures out of this one. */
		bool FilmWreck(const std::string& Of)
		{
			if (!Wreck.Read(Of)) { return false; }
			Kit.SetFilmWreck(true);
			return true;
		}
		/** What a point of the last Draw's puff shows (Told: its FilmTold numbers). */
		Chip::float4 Look(float U, float V, const float (&Paint)[4], const float* Told) const
		{
			const float Bright = static_cast<float>(Kit.PictureGain());
			return Told[0] > 8.5f ? WaterLook(Fling, U, V, Paint, Told, Bright) : Told[0] > 6.5f ? WreckLook(Wreck, U, V, Paint, Told, Bright) : Told[0] > 4.5f ? WaterLook(Water, U, V, Paint, Told, Bright) : KitFires::Look(Pictures, U, V, Paint, Told, Bright);
		}

		Battle Kit;
		Sheet Pictures, Water, Wreck, Fling;
		int Laid = 0;

	private:
		FxLamps::JsonRecipe Book;
		std::function<double(double, double)> Up;
	};
}
