#include "Battle/LandArmourSkin.h"

#include "Battle/LandArmourChip.h"

#include <algorithm>
#include <cmath>

namespace LandArmour
{
	namespace
	{
		uint32_t Stir(uint32_t H)
		{
			H ^= H >> 16;
			H *= 0x85EBCA6Bu;
			H ^= H >> 13;
			H *= 0xC2B2AE35u;
			H ^= H >> 16;
			return H;
		}

		/** Chance by a number and a use, 0 to 1. */
		double Chance(uint32_t Seed, uint32_t Use) { return Stir(Seed * 0x9E3779B1u + Use * 0x7F4A7C15u + 0x51u) / 4294967296.0; }

		double Between(double A, double B, double T) { return A + (B - A) * T; }

		bool Starts(const std::string& S, const char* With) { return S.rfind(With, 0) == 0; }
	}

	int StuffOf(const std::string& PaintName)
	{
		if (PaintName == "track" || PaintName == "steel" || PaintName == "bright" || PaintName == "link" || PaintName == "wire") return Track;
		if (PaintName == "rubber") return Rubber;
		if (Starts(PaintName, "canvas") || Starts(PaintName, "cloth") || PaintName == "leather" || PaintName == "rope" || PaintName == "webbing") return Cloth;
		if (PaintName == "glass" || PaintName == "lamp") return Glass;
		if (Starts(PaintName, "wood")) return Wood;
		if (PaintName == "rust") return Pipe;
		if (Starts(PaintName, "upper") || Starts(PaintName, "shade") || PaintName == "white" || PaintName == "red" || PaintName == "yellow" || PaintName == "blue"
			|| Starts(PaintName, "box") || PaintName == "mount" || PaintName == "flute") return Coat;
		return Plain;
	}

	double WhiteOf(double Lying)
	{
		// (a dusting is not worth a crew's brushes; from a cover of 0.45 on the open ground is white but for its tufts, and
		// they all have had the order: at 0.4 a grey tank stood alone on a white steppe)
		return std::clamp((Lying - 0.25) / 0.20, 0.0, 1.0);
	}

	float Told(double Tone, double Whitewash)
	{
		return static_cast<float>(Tone + 4.0 * std::floor(std::clamp(Whitewash, 0.0, 1.0) * 7.0 + 0.5));
	}

	double WhitewashOf(float Told) { return std::floor(static_cast<double>(Told) * 0.25) / 7.0; }
	double ToneOf(float Told) { return static_cast<double>(Told) - 28.0 * WhitewashOf(Told); }

	Own OwnOf(uint32_t Seed, const std::string& Kind, const Field& On)
	{
		Own O;
		// How long she has been in it: a new one from the depot now and then, most a month or two in the line, some worn out.
		const double Age = std::pow(Chance(Seed, 1), 0.85);
		const double Wet = std::clamp(On.Wet, 0.0, 1.0), Snow = std::clamp(On.Snow, 0.0, 1.0);
		const bool bLow = Kind == "car" || Kind == "bike" || Kind == "gun";
		// One army's vehicles share a coat and a road, so all of them are worn and none is a wreck beside a new one: the spread
		// between two of a kind lies in where the dirt sits (Shift) and in her gear more than in how much of it there is.
		// Mud: by the ground she last crossed, not by her age.
		const double Crossed = Chance(Seed, 2);
		double High = Between(0.70, 1.60, Crossed) * (bLow ? 0.62 : 1.0) + 0.35 * Wet;
		double Mud = Between(0.50, 0.90, 0.65 * Crossed + 0.35 * Chance(Seed, 3)) + 0.25 * Wet;
		double Dust = Between(0.28, 0.85, Chance(Seed, 4) * Chance(Seed, 11)) * (1.0 - 0.7 * Wet) * (1.0 - 0.75 * Snow);
		// (nor does anything dry to dust where snow lies deep enough for whitewash, whatever the sky does: a clear January
		// day gave a tank a cream back under a green turret)
		Dust *= 1.0 - 0.92 * std::clamp(On.White, 0.0, 1.0);
		if (On.bDesert)
		{
			High *= 0.6;
			Mud *= 0.45;
			Dust = std::min(1.0, Dust * 1.35 + 0.15);
		}
		const double Chips = Between(0.40, 0.90, 0.7 * Age + 0.3 * Chance(Seed, 5)) * (On.bDesert ? 1.15 : 1.0);
		// (rust: a tank in use is muddy, not rusty. It stays in the runs under bolts and in old chips; with twice as much, a third
		// of them came out red brown from end to end, as wrecks years in the weather are)
		const double Rust = Between(0.06, 0.36, 0.75 * Age + 0.25 * Chance(Seed, 6)) * (On.bDesert ? 0.6 : 1.0);
		const double Streaks = Between(0.55, 0.95, 0.5 * Age + 0.5 * Chance(Seed, 7)) * (On.bDesert ? 0.55 : 1.0);
		const double Bleach = Between(0.25, 0.65, 0.6 * Age + 0.4 * Chance(Seed, 8));
		// (each batch of paint its own: a few in a hundred darker or paler)
		const double Tone = Between(0.88, 1.00, Chance(Seed, 9));
		const double Dirt = std::clamp(On.Dirt, 0.0, 2.0);
		O.Mine[0] = static_cast<float>(High);
		O.Mine[1] = static_cast<float>(std::min(Mud * Dirt, 1.0));
		O.Mine[2] = static_cast<float>(std::min(Dust * Dirt, 1.0));
		O.Mine[3] = static_cast<float>(std::min(Chips * Dirt, 1.0));
		O.Also[0] = static_cast<float>(std::min(Rust * Dirt, 1.0));
		O.Also[1] = static_cast<float>(std::min(Streaks * Dirt, 1.0));
		O.Also[2] = static_cast<float>(Bleach);
		// Whitewash where snow lies (the row "whitewash"): nearly every tank, half the lorries and guns; some done this week,
		// most a month or two old and half worn off.
		const double Whitewash = On.White > 0.0 && Chance(Seed, 12) < On.White * (bLow || Kind == "lorry" ? 0.55 : 0.92) ? Between(0.42, 0.86, Chance(Seed, 13)) : 0.0;
		O.Also[3] = Told(Tone * std::clamp(On.Tone, 0.5, 1.6), Whitewash);
		for (uint32_t K = 0; K < 4; ++K)
		{
			O.Shift[K] = static_cast<float>(Chance(Seed, 20 + K));
		}
		return O;
	}

	void PointsOf(const LandKit::Model& M, const LandKit::Body& B, const LandKit::Mesh& Near, Points& Out)
	{
		const size_t N = Near.Count();
		for (std::vector<float>& P : Out.Pair)
		{
			P.assign(N * 2, 0.0f);
		}
		std::vector<int> Of(M.PaintNames.size());
		for (size_t I = 0; I < Of.size(); ++I)
		{
			Of[I] = StuffOf(M.PaintNames[I]);
		}
		const bool bPlaces = Near.Spots.size() == N * 2;
		const bool bRolls = std::find(M.Wheels.begin(), M.Wheels.end(), B.Part) != M.Wheels.end();
		const float Hub = B.bTrack ? 0.30f : static_cast<float>(B.Pivot.Z) * 0.85f;
		for (size_t K = 0; K < N; ++K)
		{
			Out.Pair[0][K * 2] = bPlaces ? Near.Spots[K * 2] * 2.0f - 1.0f : -1.0f;
			Out.Pair[0][K * 2 + 1] = bPlaces ? Near.Spots[K * 2 + 1] * 2.0f - 1.0f : -1.0f;
			Out.Pair[1][K * 2] = Near.Points[K * 3] + static_cast<float>(B.Pivot.X);
			Out.Pair[1][K * 2 + 1] = Near.Points[K * 3 + 1] + static_cast<float>(B.Pivot.Y);
			Out.Pair[2][K * 2] = Near.Points[K * 3 + 2] + static_cast<float>(B.Pivot.Z);
			// (a point past the file's own is a mark's: paint)
			const size_t Paint = K < Near.Paints.size() ? Near.Paints[K] : 0;
			Out.Pair[2][K * 2 + 1] = static_cast<float>(K < Near.Paints.size() && Paint < Of.size() ? Of[Paint] : static_cast<int>(Marks));
			Out.Pair[3][K * 2] = bPlaces ? static_cast<float>(Near.Smoke[K]) / 255.0f : 0.0f;
			Out.Pair[3][K * 2 + 1] = bRolls || B.bTrack ? Hub : Out.Pair[2][K * 2];
		}
	}

	void PointsOf(const LandKit::Body& B, const LandKit::Mesh& Added, const std::vector<uint8_t>& StuffAt, Points& Out)
	{
		const size_t N = Added.Count();
		for (std::vector<float>& P : Out.Pair)
		{
			P.assign(N * 2, 0.0f);
		}
		for (size_t K = 0; K < N; ++K)
		{
			Out.Pair[0][K * 2] = Out.Pair[0][K * 2 + 1] = -1.0f; // (the sheet's plain corner)
			Out.Pair[1][K * 2] = Added.Points[K * 3] + static_cast<float>(B.Pivot.X);
			Out.Pair[1][K * 2 + 1] = Added.Points[K * 3 + 1] + static_cast<float>(B.Pivot.Y);
			Out.Pair[2][K * 2] = Out.Pair[3][K * 2 + 1] = Added.Points[K * 3 + 2] + static_cast<float>(B.Pivot.Z);
			Out.Pair[2][K * 2 + 1] = static_cast<float>(K < StuffAt.size() ? StuffAt[K] : static_cast<uint8_t>(Plain));
		}
	}

	void PointsOf(const LandKit::Model& M, const LandKit::FarSplit& Split, const LandKit::FarPiece& Piece, Points& Out, std::vector<uint8_t>& OutColours)
	{
		for (std::vector<float>& P : Out.Pair)
		{
			P.clear();
		}
		OutColours.clear();
		Points One;
		for (const int B : Piece.Bodies)
		{
			const LandKit::Mesh& Drawn = Split.Level(M, B);
			const bool bNear = Split.StandIn[static_cast<size_t>(B)] != 0;
			PointsOf(M, M.Bodies[static_cast<size_t>(B)], Drawn, One);
			const std::vector<uint8_t>& Paint = Drawn.Clean.size() == Drawn.Colours.size() ? Drawn.Clean : Drawn.Colours;
			for (size_t K = 0; K < Drawn.Count(); ++K)
			{
				// (a point past the file's own is a mark's)
				const bool bMark = K >= Drawn.Paints.size();
				const bool bLies = !bNear && !bMark && Drawn.Spots.size() > K * 2 + 1 && (Drawn.Spots[K * 2] > 0.0f || Drawn.Spots[K * 2 + 1] > 0.0f);
				OutColours.insert(OutColours.end(), { Paint[K * 4], Paint[K * 4 + 1], Paint[K * 4 + 2], static_cast<uint8_t>(bLies ? 255 : bMark ? 114 : 57) });
			}
			for (size_t P = 0; P < 4; ++P)
			{
				Out.Pair[P].insert(Out.Pair[P].end(), One.Pair[P].begin(), One.Pair[P].end());
			}
		}
	}

	void FarPictures(const LandKit::Model& M, std::vector<std::vector<uint8_t>> (&Out)[3])
	{
		std::vector<uint8_t> Lean = M.Flat.Lean;
		std::vector<uint8_t> Of(256, static_cast<uint8_t>(Plain));
		for (size_t I = 0; I < std::min<size_t>(M.PaintNames.size(), Of.size()); ++I)
		{
			Of[I] = static_cast<uint8_t>(StuffOf(M.PaintNames[I]));
		}
		for (size_t K = 3; K < Lean.size(); K += 4)
		{
			Lean[K] = Of[Lean[K]];
		}
		Out[0] = LandFarSkin::Copies(M.Flat.Size, M.Flat.Paint, false);
		Out[1] = LandFarSkin::Copies(M.Flat.Size, M.Flat.Dirt, false);
		Out[2] = LandFarSkin::Copies(M.Flat.Size, Lean, true);
	}

	void DirtFar(LandKit::Model& Look, const Field& On)
	{
		using namespace LandArmourChipCpp;
		// (a middling one of her kind: the mean of forty)
		Own Mean;
		for (float& V : Mean.Mine) V = 0.0f;
		for (float& V : Mean.Also) V = 0.0f;
		constexpr uint32_t Many = 40;
		double Tones = 0.0, Whites = 0.0;
		for (uint32_t K = 0; K < Many; ++K)
		{
			const Own One = OwnOf(K * 7919u + 13u, Look.Kind, On);
			for (int I = 0; I < 4; ++I)
			{
				Mean.Mine[I] += One.Mine[I] / static_cast<float>(Many);
				Mean.Also[I] += One.Also[I] / static_cast<float>(Many);
			}
			Tones += ToneOf(One.Also[3]) / Many;
			Whites += WhitewashOf(One.Also[3]) / Many;
		}
		Mean.Also[3] = Told(Tones, Whites);
		std::vector<int> Of(Look.PaintNames.size());
		for (size_t I = 0; I < Of.size(); ++I)
		{
			Of[I] = StuffOf(Look.PaintNames[I]);
		}
		const auto ToLight = [](uint8_t V)
		{
			const double C = V / 255.0;
			return static_cast<float>(std::pow(C, 2.2)); // (as the inks do, build_content.py)
		};
		const auto ToByte = [](float V) { return static_cast<uint8_t>(std::clamp(std::pow(static_cast<double>(V), 1.0 / 2.2), 0.0, 1.0) * 255.0 + 0.5); };
		FLandArmour Skin;
		Skin.Pad = 0.0f;
		const float3 None(0.0f, 0.0f, 0.0f), Soil(static_cast<float>(On.Soil[0]), static_cast<float>(On.Soil[1]), static_cast<float>(On.Soil[2]));
		const float4 Mine(Mean.Mine[0], Mean.Mine[1], Mean.Mine[2], Mean.Mine[3]), Also(Mean.Also[0], Mean.Also[1], Mean.Also[2], Mean.Also[3]);
		for (LandKit::Body& B : Look.Bodies)
		{
			LandKit::Mesh& M = B.Far;
			if (!Look.Flat.Empty())
			{
				M.Clean = M.Colours; // (what has no place on her far sheet is dirtied by the chip, from this)
			}
			const bool bRolls = B.bTrack || std::find(Look.Wheels.begin(), Look.Wheels.end(), B.Part) != Look.Wheels.end();
			const float Hub = B.bTrack ? 0.30f : static_cast<float>(B.Pivot.Z) * 0.85f;
			for (size_t K = 0; K < M.Count(); ++K)
			{
				const size_t Paint = K < M.Paints.size() ? M.Paints[K] : 0;
				const float Kind = static_cast<float>(K < M.Paints.size() && Paint < Of.size() ? Of[Paint] : static_cast<int>(Marks));
				const float High = bRolls ? Hub : M.Points[K * 3 + 2] + static_cast<float>(B.Pivot.Z);
				const float3 Painted(ToLight(M.Colours[K * 4]), ToLight(M.Colours[K * 4 + 1]), ToLight(M.Colours[K * 4 + 2]));
				// (eight spots of the pictures, each number run through its whole range in an order of its own)
				float3 Sum(0.0f, 0.0f, 0.0f);
				constexpr int Spots = 8;
				for (int S = 0; S < Spots; ++S)
				{
					const auto At = [S](int Step, int From) { return (static_cast<float>((S * Step + From) % Spots) + 0.5f) / static_cast<float>(Spots); };
					const float4 Sheet(0.35f * At(5, 2) * At(5, 2), 0.80f, 0.55f * At(3, 1), 0.35f * At(7, 4));
					const FLandArmourSpot One = Skin.Skin(Painted, Kind, High, M.Normals[K * 3 + 2], Sheet, float4(0.5f, 0.5f, At(1, 0), At(3, 5)), None,
						float4(0.5f, 0.5f, At(5, 3), At(7, 1)), None, At(3, 6), At(7, 3), At(5, 6), Mine, Also, Soil, 0.0f, static_cast<float>(On.Wet), static_cast<float>(On.Snow), 0.0f, 1.0f);
					Sum = Sum + One.Colour * (1.0f / static_cast<float>(Spots));
				}
				M.Colours[K * 4] = ToByte(Sum.x);
				M.Colours[K * 4 + 1] = ToByte(Sum.y);
				M.Colours[K * 4 + 2] = ToByte(Sum.z);
			}
		}
	}
}
