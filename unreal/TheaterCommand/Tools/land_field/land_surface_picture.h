#pragma once

#include "Battle/LandField.h"
#include "Battle/LandRowsChip.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

/**
 * The battle's ground surface in the cloud's pictures: M_LandSurface (build_content.py, build_land_surface; with the
 * fields' map, "fieldrows", M_LandFields by the same function) worked out a pixel at a time, from the same pictures of
 * Tools/land_look and with the same numbers, so a change to them can be looked at without the Mac. The painter
 * (land_field_picture.cpp) lays it on the ground's tiles with LAND_FIELD_SURFACE=1; without that its ground is the bare
 * vertex colours, as it always was.
 *
 * Not here: the wind's sheen (the painter has its own) and the engine's own filtering to the bit. A pixel reads the
 * picture's smaller size that fits its narrow side and as many places along its long side as the engine's eight.
 */
namespace LandSurfacePicture
{
	/** A picture that repeats, with its smaller sizes, read between its pixels. */
	struct Tiled
	{
		struct Size
		{
			int N = 0;
			std::vector<uint8_t> Px; // RGBA
		};
		std::vector<Size> Sizes;
		bool Ok() const { return !Sizes.empty(); }

		using Four = std::array<double, 4>;

		Four One(double U, double V, int Level) const
		{
			const Size& S = Sizes[static_cast<size_t>(std::clamp(Level, 0, static_cast<int>(Sizes.size()) - 1))];
			const double X = (U - std::floor(U)) * S.N - 0.5, Y = (V - std::floor(V)) * S.N - 0.5;
			const int X0 = static_cast<int>(std::floor(X)), Y0 = static_cast<int>(std::floor(Y));
			const double FX = X - X0, FY = Y - Y0;
			auto Px = [&S](int I, int J, int C) { return S.Px[(static_cast<size_t>((J + S.N) % S.N) * S.N + static_cast<size_t>((I + S.N) % S.N)) * 4 + C] / 255.0; };
			Four Out{};
			for (int C = 0; C < 4; ++C)
				Out[static_cast<size_t>(C)] = (Px(X0, Y0, C) * (1.0 - FX) + Px(X0 + 1, Y0, C) * FX) * (1.0 - FY) + (Px(X0, Y0 + 1, C) * (1.0 - FX) + Px(X0 + 1, Y0 + 1, C) * FX) * FY;
			return Out;
		}
		/** The picture at (U, V), a pixel Narrow repeats across and running (AlongU, AlongV) repeats the other way. */
		Four At(double U, double V, double Narrow, double AlongU, double AlongV) const
		{
			const double Long = std::hypot(AlongU, AlongV);
			const int Taps = std::clamp(static_cast<int>(std::ceil(Long / std::max(1e-9, Narrow))), 1, 8);
			const double Level = std::log2(std::max(1.0, std::max(Narrow, Long / 8.0) * Sizes[0].N));
			const int L0 = static_cast<int>(Level);
			const double F = Level - L0;
			Four Out{};
			for (int K = 0; K < Taps; ++K)
			{
				const double T = (K + 0.5) / Taps - 0.5;
				const Four A = One(U + AlongU * T, V + AlongV * T, L0), B = One(U + AlongU * T, V + AlongV * T, L0 + 1);
				for (size_t C = 0; C < 4; ++C) Out[C] += (A[C] * (1.0 - F) + B[C] * F) / Taps;
			}
			return Out;
		}
	};

	inline Tiled Read(const std::string& Name)
	{
		Tiled Out;
		std::string Path;
		if (const char* Dir = std::getenv("LAND_LOOK_DIR")) Path = std::string(Dir) + "/" + Name;
		else
		{
			Path = __FILE__;
			const size_t Cut = Path.rfind("land_field/");
			Path = (Cut == std::string::npos ? std::string("Tools/") : Path.substr(0, Cut)) + "land_look/" + Name;
		}
		FILE* P = popen(("convert '" + Path + "' -depth 8 RGBA:- 2>/dev/null").c_str(), "r");
		if (!P) return Out;
		Tiled::Size Full;
		uint8_t Chunk[65536];
		size_t Got;
		while ((Got = std::fread(Chunk, 1, sizeof(Chunk), P)) > 0) Full.Px.insert(Full.Px.end(), Chunk, Chunk + Got);
		pclose(P);
		Full.N = static_cast<int>(std::lround(std::sqrt(static_cast<double>(Full.Px.size() / 4))));
		if (Full.N < 8 || static_cast<size_t>(Full.N) * Full.N * 4 != Full.Px.size())
		{
			std::printf("  the ground's picture %s: not read\n", Path.c_str());
			return Out;
		}
		Out.Sizes.push_back(std::move(Full));
		while (Out.Sizes.back().N > 1)
		{
			const Tiled::Size& Last = Out.Sizes.back();
			Tiled::Size Next;
			Next.N = Last.N / 2;
			Next.Px.resize(static_cast<size_t>(Next.N) * Next.N * 4);
			for (int Y = 0; Y < Next.N; ++Y)
				for (int X = 0; X < Next.N; ++X)
					for (int C = 0; C < 4; ++C)
					{
						const size_t A = (static_cast<size_t>(Y) * 2 * Last.N + static_cast<size_t>(X) * 2) * 4 + C, Row = static_cast<size_t>(Last.N) * 4;
						Next.Px[(static_cast<size_t>(Y) * Next.N + X) * 4 + C] = static_cast<uint8_t>((Last.Px[A] + Last.Px[A + 4] + Last.Px[A + Row] + Last.Px[A + Row + 4] + 2) / 4);
					}
			Out.Sizes.push_back(std::move(Next));
		}
		return Out;
	}

	/** A number of the surface, from the environment ("LAND_SURFACE_DetailFar=0.55") or the material's own. */
	inline double Number(const char* Name, double Own)
	{
		const char* E = std::getenv((std::string("LAND_SURFACE_") + Name).c_str());
		return E ? std::atof(E) : Own;
	}

	struct Surface
	{
		bool bOn = false;
		Tiled Grain, Bump, Patch, Rows, Sward;
		Tiled Over; // (what lies over the land: T_LandDrift and its like, by the map's Over)
		LandField::Ground::FieldMap Map; // (how the fields lie: empty without "fieldrows")
		double RowsHow = 0.9, HeadlandHow = 0.6, LaneHow = 1.0;
		double GrainTiling = 0.5, GrainTilingTurned = 0.365, PatchTiling = 0.025, PatchTilingTurned = 0.0103;
		double DetailFadeStart = 12.0, DetailFadeEnd = 140.0, DetailFar = 0.35, DetailGrain = 1.0, DetailBump = 0.8, DetailBumpFar = 0.15;
		double GrainRestore = 1.3, Wear = 1.0, WornMix = 0.6, PatchValue = 0.8, PatchCorn = 1.0, PatchWarmth = 1.0, PatchSnow = 0.85, PatchStrength = 1.0;
		double TussockBroad = 0.5, TussockDark = -0.4, TussockCool = -0.3, SoilWarmth = 1.6, TopLight = 0.26;
		double OverSmooth = 0.75; // (how much of the grain what lies over the land covers)
		double Faces = 0.0; // (the grain laid on steep faces too, by their own side: "bankfaces", "trenches", "riverwater")
		std::array<double, 3> WornColour{ 0.17, 0.14, 0.085 };

		/** The ground in the rain (M_LandFieldsWet; the row "falling" with "fieldrows"): how wet it is, how hard it rains, the
		 * seconds, how strong the mirror is; the sky it gives back (low, and its falling off; overhead). Rain[0] 0: dry. */
		std::array<float, 4> Rain{}, SkyLow{}, SkyHigh{};
		/** What Lay is asked besides of a wet place, and hands back: from the eye to it, the sky's light it gives back, how dull it is to the lamps. */
		struct Wet
		{
			double Ray[3] = {};
			double Shine[3] = {};
			double Rough = 1.0;
		};

		void Open()
		{
			const char* On = std::getenv("LAND_FIELD_SURFACE");
			if (!On || std::atoi(On) <= 0) return;
			Grain = Read("T_LandGrain.png");
			Bump = Read("T_LandBump.png");
			Patch = Read("T_LandPatch.png");
			bOn = Grain.Ok() && Bump.Ok() && Patch.Ok();
			// (the land worn and dirty, "gritty": LandBattle.cpp's numbers for it)
			const char* Words = std::getenv("LAND_FIELD_TRIAL");
			if (Words && std::string(Words).find("gritty") != std::string::npos)
			{
				Wear = 1.7;
				WornMix = 0.7;
				WornColour = { 0.1, 0.078, 0.05 };
				DetailFar = 0.55;
			}
			for (const char* Word : { "bankfaces", "trenches", "riverwater" })
				if (Words && std::string(Words).find(Word) != std::string::npos) Faces = 1.0;
			Numbers();
		}

		/** How the fields lie (LandField::Ground::MapFields): M_LandFields instead, the same surface with its rows, its own
		 * picture of the lie and its own numbers (build_land_surface, rows). An empty map (snow, the word off): as it was. */
		void LayRows(LandField::Ground::FieldMap&& Fields)
		{
			if (!bOn || Fields.Px.empty()) return;
			Tiled Lie = Read("T_LandLie.png");
			Rows = Read("T_LandRows.png");
			Sward = Read("T_LandSward.png");
			if (!Lie.Ok() || !Rows.Ok() || !Sward.Ok()) return;
			Patch = std::move(Lie);
			Map = std::move(Fields);
			PatchValue = 1.7 * Map.Lie;
			PatchCorn = 0.3;
			PatchWarmth = 1.3 * Map.Lie;
			TussockDark = -0.55 * Map.Lie;
			DetailFar = 0.9;
			if (Map.OverPicture) Over = Read(std::string(Map.OverPicture) + ".png");
			Numbers();
		}

		/** Any of its numbers from the environment instead. */
		void Numbers()
		{
			DetailFar = Number("DetailFar", DetailFar);
			DetailFadeEnd = Number("DetailFadeEnd", DetailFadeEnd);
			PatchValue = Number("PatchValue", PatchValue);
			PatchCorn = Number("PatchCorn", PatchCorn);
			PatchWarmth = Number("PatchWarmth", PatchWarmth);
			TussockDark = Number("TussockDark", TussockDark);
			RowsHow = Number("RowsHow", RowsHow);
			HeadlandHow = Number("HeadlandHow", HeadlandHow);
			LaneHow = Number("LaneHow", LaneHow);
			Faces = Number("Faces", Faces);
		}

		/** The fields' map at one of its points, the nearest inside it, as the chip reads it. */
		LandRowsChipCpp::float4 MapAt(int I, int J) const
		{
			const uint8_t* Px = &Map.Px[(static_cast<size_t>(std::clamp(J, 0, Map.H - 1)) * Map.W + std::clamp(I, 0, Map.W - 1)) * 4];
			return LandRowsChipCpp::float4(Px[0] / 255.0f, Px[1] / 255.0f, Px[2] / 255.0f, Px[3] / 255.0f);
		}

		/** The fields' plain tones there, X and Y in points of the map, a pixel Wide points wide: as the chip reads a picture
		 * between its points and its smaller sizes. */
		LandRowsChipCpp::float4 ToneAt(double X, double Y, double Wide) const
		{
			const double L = std::clamp(std::log2(std::max(1.0, Wide)), 0.0, static_cast<double>(Map.Paint.size() - 1));
			const size_t L0 = static_cast<size_t>(L);
			double Out[4] = {};
			for (size_t S = L0; S < std::min(L0 + 2, Map.Paint.size()); ++S)
			{
				const int W = std::max(1, Map.W >> S), H = std::max(1, Map.H >> S);
				const double Px = X / Map.W * W - 0.5, Py = Y / Map.H * H - 0.5;
				const int I = static_cast<int>(std::floor(Px)), J = static_cast<int>(std::floor(Py));
				const double Fx = Px - I, Fy = Py - J, By = S == L0 ? 1.0 - (L - static_cast<double>(L0)) : L - static_cast<double>(L0);
				for (int B = 0; B < 2; ++B)
					for (int A = 0; A < 2; ++A)
					{
						const uint8_t* Q = &Map.Paint[S][(static_cast<size_t>(std::clamp(J + B, 0, H - 1)) * W + std::clamp(I + A, 0, W - 1)) * 4];
						for (int C = 0; C < 4; ++C) Out[C] += Q[C] / 255.0 * By * (A ? Fx : 1.0 - Fx) * (B ? Fy : 1.0 - Fy);
					}
			}
			return LandRowsChipCpp::float4(static_cast<float>(Out[0]), static_cast<float>(Out[1]), static_cast<float>(Out[2]), static_cast<float>(Out[3]));
		}

		/** What the ground of a point is: what the fields' map and the rows' picture say of it, and what lies over the land there. */
		struct Found
		{
			LandRowsChipCpp::float4 Near, Said;
			Tiled::Four R{ 0.5, 0.5, 0.5, 0.5 };
			LandRowsChipCpp::float2 At, Step;
			LandRowsChipCpp::FLandLaid Laid;
		};
		/** The ground itself, the ground a vehicle's mark lies on (M_LandFieldTracks lays it first and the mark on it), or the
		 * mark, whose colour is made. */
		enum class Layer : uint8_t { Bare, UnderMark, Marked };

		/** The ground itself: the field's own tone, and what lies over the land (the game's own text, Battle/LandRowsChip.inl's
		 * Laid; build_content.py's first Custom node of M_LandFields and, under a mark, of M_LandFieldTracks). Lay's words. */
		Found LaidAt(double East, double North, double Across, double AlongE, double AlongN, float Colour[3], float Whole, Layer Of, float LitG = 0.0f, float LitR = 0.0f) const
		{
			auto Sat = [](double V) { return std::clamp(V, 0.0, 1.0); };
			namespace Chip = LandRowsChipCpp;
			Chip::FLandRows Fn;
			Fn.Pad = 0.0f;
			Found Is;
			Is.Laid.Cover = Is.Laid.Even = 0.0f;
			if (Map.Px.empty()) return Is;
			const double X = (East - Map.X0) / Map.Metre - 0.5, Y = (North - Map.Y0) / Map.Metre - 0.5;
			const int I = static_cast<int>(std::floor(X)), J = static_cast<int>(std::floor(Y));
			const float FX = static_cast<float>(X - I), FY = static_cast<float>(Y - J);
			const Chip::float4 P[4] = { MapAt(I, J), MapAt(I + 1, J), MapAt(I, J + 1), MapAt(I + 1, J + 1) };
			Is.Near = P[(FY < 0.5f ? 0 : 2) + (FX < 0.5f ? 0 : 1)];
			Is.Said = Fn.Between(P[0], P[1], P[2], P[3], FX, FY);
			const float Way = Fn.Way(Is.Near);
			Is.At = Fn.Turned(Way, static_cast<float>(East), static_cast<float>(North));
			Is.Step = Fn.Turned(Way, static_cast<float>(AlongE), static_cast<float>(AlongN));
			const double Long = std::max(Across, std::hypot(AlongE, AlongN));
			if (Fn.Grown(Is.Near) > 0.5f) Is.R = Sward.At(East / 32.0, North / 32.0, Across / 32.0, AlongE / 32.0, AlongN / 32.0);
			else if (Fn.Rowed(Is.Near) > 0.5f) Is.R = Rows.At(Is.At.x, Is.At.y, Across / 24.0, Is.Step.x, Is.Step.y);
			if (Of == Layer::Marked) return Is;
			float Natural = 1.0f - Whole;
			if (Of == Layer::UnderMark)
			{
				// (a mark's own points say nothing of where men had made the ground, a lane's floor: that is asked of the map)
				const float Half = Fn.LaneHalf(Is.Near);
				Natural = Half > 0.1f ? static_cast<float>(Sat((std::fabs(Is.Said.z * 255.0 - 128.0) / 16.0 - Half) / 0.5)) : 1.0f;
			}
			const Chip::float4 Tone = ToneAt((East - Map.X0) / Map.Metre, (North - Map.Y0) / Map.Metre, std::max(Across, 0.5 * Long) / Map.Metre);
			Tiled::Four Own{ 0.5, 0.5, 0.5, 0.5 }, Wide{ 0.5, 0.5, 0.5, 0.5 };
			const double Rim = std::min({ East - Map.X0, Map.X0 + Map.W * Map.Metre - East, North - Map.Y0, Map.Y0 + Map.H * Map.Metre - North });
			const double In = Sat((Rim - LandField::Ground::RimFrom) / LandField::Ground::RimOver);
			if (Over.Ok() && Natural > 0.0f && In > 0.0)
			{
				const Chip::float2 A = Fn.Downwind(static_cast<float>(East), static_cast<float>(North)), D = Fn.Downwind(static_cast<float>(AlongE), static_cast<float>(AlongN));
				Own = Over.At(A.x, A.y, Across / 64.0, D.x, D.y);
				if (Map.How[0] < 2.5f || Map.How[0] > 3.5f) Wide = Over.At(A.x * 0.37 + 0.31, A.y * 0.37 + 0.57, Across / 64.0 * 0.37, D.x * 0.37, D.y * 0.37);
			}
			auto Four = [](const Tiled::Four& V) { return Chip::float4(static_cast<float>(V[0]), static_cast<float>(V[1]), static_cast<float>(V[2]), static_cast<float>(V[3])); };
			auto Kept = [&](int C) { return static_cast<float>(std::pow(std::max(0.0f, Colour[C]), 1.0 / 2.2)); };
			Is.Laid = Fn.Laid(Chip::float4(Kept(0), Kept(1), Kept(2), Whole), Natural, Is.Near, Four(Is.R), Tone, Four(Own), Four(Wide), Chip::float4(Map.Under[0], Map.Under[1], Map.Under[2], Map.Under[3]),
				Chip::float4(Map.How[0], Map.How[1], Map.How[2], Map.How[3]), static_cast<float>(In), static_cast<float>(std::sqrt(Across * Long)),
				Chip::float2(LitG, LitR), Chip::float2(static_cast<float>(East), static_cast<float>(North)),
				Chip::float4(static_cast<float>(Across * AlongN / std::max(1e-9, std::hypot(AlongE, AlongN))), static_cast<float>(-Across * AlongE / std::max(1e-9, std::hypot(AlongE, AlongN))), static_cast<float>(AlongE), static_cast<float>(AlongN)), Is.Said.w);
			Colour[0] = static_cast<float>(std::pow(std::max(0.0f, Is.Laid.Paint.x), 2.2f));
			Colour[1] = static_cast<float>(std::pow(std::max(0.0f, Is.Laid.Paint.y), 2.2f));
			Colour[2] = static_cast<float>(std::pow(std::max(0.0f, Is.Laid.Paint.z), 2.2f));
			return Is;
		}

		/** A mark's own ground: Colour (as the mesh keeps it, sRGB) as the snow, the sand or a street's setts leave it at a place,
		 * a pixel of the picture (XE, XN) metres wide there and (YE, YN) high. */
		void UnderMark(double East, double North, double XE, double XN, double YE, double YN, float Colour[3]) const
		{
			if (!bOn || Map.Px.empty()) return;
			const bool bTall = std::hypot(YE, YN) >= std::hypot(XE, XN);
			const double AlongE = bTall ? YE : XE, AlongN = bTall ? YN : XN, Across = std::fabs(XE * YN - XN * YE) / std::max(1e-9, std::hypot(AlongE, AlongN));
			for (int C = 0; C < 3; ++C) Colour[C] = std::pow(std::max(0.0f, Colour[C]), 2.2f);
			LaidAt(East, North, std::max(1e-6, Across), AlongE, AlongN, Colour, 1.0f, Layer::UnderMark);
			for (int C = 0; C < 3; ++C) Colour[C] = std::pow(std::max(0.0f, Colour[C]), 1.0f / 2.2f);
		}

		/** The colour (linear) and the normal of a point of the ground: East and North in metres and High, Depth from the
		 * eye, a pixel Across metres wide there and running (AlongE, AlongN) metres over the ground the other way, or, on a
		 * steep face, Down the way the eye looks along it (east, north, up). Whole: 1 where the colour is the ground's own, 0
		 * where it is what the place's differs from its field's tone (LandField::Ground::Unpaint). LitG, LitR: under a shell's hole, its ThinPaint's; 0 and 1:
		 * a vehicle's mark. */
		void Lay(double East, double North, double High, double Depth, double Across, double AlongE, double AlongN, const double Down[3], float Colour[3], double Normal[3], float Whole = 1.0f, float LitG = 0.0f, float LitR = 0.0f, Wet* Soaked = nullptr) const
		{
			const double Level = Normal[2];
			auto Sat = [](double V) { return std::clamp(V, 0.0, 1.0); };
			auto Mix = [](double A, double B, double T) { return A + (B - A) * T; };
			namespace Chip = LandRowsChipCpp;
			Chip::FLandRows Fn;
			Fn.Pad = 0.0f;
			// (LitG none and LitR all: a vehicle's mark, laid on its ground already)
			const Found Is = LaidAt(East, North, Across, AlongE, AlongN, Colour, Whole, LitG <= 0.0f && LitR > 0.99f ? Layer::Marked : Layer::Bare, LitG, LitR);
			const Chip::float4 Near = Is.Near, Said = Is.Said;
			const Chip::float2 At = Is.At, Step = Is.Step;
			const Tiled::Four& R = Is.R;
			const Chip::FLandLaid& Ground = Is.Laid;
			const double Bare = 1.0 - Ground.Cover, Rowed = Bare * Sat(4.0 * (1.0 - Whole)); // (no rows on torn soil)
			const double SR = std::pow(std::max(0.0f, Colour[0]), 1.0 / 2.2), SG = std::pow(std::max(0.0f, Colour[1]), 1.0 / 2.2), SB = std::pow(std::max(0.0f, Colour[2]), 1.0 / 2.2);
			// (a steep face reads the same pictures by its own side: along the ground, and up it. M_LandSurface's FaceGrain)
			const double Face = Faces * Sat((0.8 - Normal[2]) * 8.0);
			const bool bFace = Face > 0.5, bEastFace = std::fabs(Normal[0]) > std::fabs(Normal[1]);
			const double OwnE = East, OwnN = North, StepE = AlongE, StepN = AlongN;
			if (bFace)
			{
				East = bEastFace ? OwnN : OwnE;
				North = High;
				AlongE = bEastFace ? Down[1] : Down[0];
				AlongN = Down[2];
			}
			const Tiled::Four GA = Grain.At(North * GrainTiling, East * GrainTiling, Across * GrainTiling, AlongN * GrainTiling, AlongE * GrainTiling);
			const Tiled::Four GB = Grain.At(East * GrainTilingTurned + 0.31, North * GrainTilingTurned + 0.57, Across * GrainTilingTurned, AlongE * GrainTilingTurned, AlongN * GrainTilingTurned);
			const Tiled::Four PA = Patch.At(North * PatchTiling, East * PatchTiling, Across * PatchTiling, AlongN * PatchTiling, AlongE * PatchTiling);
			const Tiled::Four PB = Patch.At(East * PatchTilingTurned + 0.43, North * PatchTilingTurned + 0.11, Across * PatchTilingTurned, AlongE * PatchTilingTurned, AlongN * PatchTilingTurned);
			const double Lead = PA[1] * 0.4 + 0.3;
			std::array<double, 3> Gr{};
			for (size_t C = 0; C < 3; ++C) Gr[C] = (Mix(GA[C], GB[C], Lead) - 0.5) * GrainRestore + 0.5;
			const double Up = std::max(Sat((Normal[2] - 0.55) * 4.0), Face);
			const double Fade = Sat((Depth - DetailFadeStart) / (DetailFadeEnd - DetailFadeStart));
			const double Strength = DetailGrain * Mix(1.0, DetailFar, Fade) * Up * (1.0 - OverSmooth * Ground.Cover);
			const double Green = Sat((SG - SR) * 12.0 + 0.6);
			const double Worn = Sat(PA[2] * Wear) * Green * Up * Bare;
			const double Grassy = Green * (1.0 - Worn);
			const double PV = (0.5 * (PA[0] + PB[0]) - 0.5) * PatchValue * Mix(PatchCorn, 1.0, Green), PW = (0.5 * (PA[1] + PB[1]) - 0.5) * PatchWarmth * Mix(PatchCorn, 1.0, Green);
			const double Snowy = Sat((SB - 0.7) * 8.0);
			const double On = PatchStrength * Up * (1.0 - PatchSnow * Snowy) * (1.0 - 0.6 * Ground.Even) * (1.0 - 0.8 * Ground.Cover);
			const double Lush = Sat(PB[1] * -4.0 + 3.0);
			const double Tussock = Sat((PA[3] + PB[3] * TussockBroad) * Lush) * Grassy * On;
			const double Value = PV * On + Tussock * TussockDark, Warm = PW * On + Tussock * TussockCool;
			const double Lum = Mix(Gr[1], Gr[0], Grassy);
			const double Factor = Mix(1.0, Lum * 2.0, Strength);
			const double Hue = Mix((Gr[1] - 0.5) * SoilWarmth, (Gr[2] - 0.5) * 2.0, Grassy) * Strength;
			const double PatchHue[3] = { 0.35, 0.1, -0.45 }, GrainHue[3] = { 0.3, 0.1, -0.35 };
			const double Lit = 1.0 + Sat(Normal[2]) * TopLight;
			// The field's rows, its edge, a lane's tracks: the game's own text (Battle/LandRowsChip.inl).
			double Lies[3] = { 1.0, 1.0, 1.0 };
			if (!Map.Px.empty() && Rows.Ok())
			{
				const Chip::float3 T = Fn.Tint(Near, Said, Chip::float4(static_cast<float>(R[0]), static_cast<float>(R[1]), static_cast<float>(R[2]), static_cast<float>(R[3])),
					static_cast<float>(PA[0]), static_cast<float>(PB[0]), static_cast<float>(Up * (1.0 - Face)), static_cast<float>(RowsHow * Rowed), static_cast<float>(HeadlandHow * Rowed), static_cast<float>(LaneHow), static_cast<float>(Map.LaneGreen), At.x * 24.0f, static_cast<float>(std::fabs(static_cast<double>(Step.x)) * 24.0 + Across),
					static_cast<float>(std::max(Across, std::hypot(StepE, StepN))), static_cast<float>(std::max(1.0, std::hypot(StepE, StepN) / std::max(1e-6, Across))), static_cast<float>(Depth), static_cast<float>(Worn), static_cast<float>(Lum), Ground.Even);
				Lies[0] = T.x;
				Lies[1] = T.y;
				Lies[2] = T.z;
			}
			for (int C = 0; C < 3; ++C)
			{
				double V = Mix(Colour[C], WornColour[static_cast<size_t>(C)], Worn * WornMix);
				V *= (1.0 + Value) * (1.0 + PatchHue[C] * Warm) * (1.0 + GrainHue[C] * Hue) * Factor * Lit * Lies[C];
				Colour[C] = static_cast<float>(std::max(0.0, V));
			}
			// Which way it leans: the sward's (red, green) or the soil's (blue, alpha), the turned reading's turned back.
			const Tiled::Four BA = Bump.At(North * GrainTiling, East * GrainTiling, Across * GrainTiling, AlongN * GrainTiling, AlongE * GrainTiling);
			const Tiled::Four BB = Bump.At(East * GrainTilingTurned + 0.31, North * GrainTilingTurned + 0.57, Across * GrainTilingTurned, AlongE * GrainTilingTurned, AlongN * GrainTilingTurned);
			const double AN = Mix(BA[2], BA[0], Grassy) * 2.0 - 1.0, AE = Mix(BA[3], BA[1], Grassy) * 2.0 - 1.0;
			const double BE = Mix(BB[2], BB[0], Grassy) * 2.0 - 1.0, BN = Mix(BB[3], BB[1], Grassy) * 2.0 - 1.0;
			const double How = GrainRestore * DetailBump * Mix(1.0, DetailBumpFar, Fade) * Up * (1.0 - OverSmooth * Ground.Cover);
			Normal[bFace && bEastFace ? 1 : 0] += Mix(AE, BE, Lead) * How;
			Normal[bFace ? 2 : 1] += Mix(AN, BN, Lead) * How;
			Normal[0] += Ground.Lean.x * Up;
			Normal[1] += Ground.Lean.y * Up;
			const double Len = std::max(1e-9, std::sqrt(Normal[0] * Normal[0] + Normal[1] * Normal[1] + Normal[2] * Normal[2]));
			for (int C = 0; C < 3; ++C) Normal[C] /= Len;
			// The rain on it (the game's own text again: Wetted, build_content.py's third Custom node of M_LandFieldsWet).
			if (Soaked && Rain[0] > 0.0f && !Map.Px.empty())
			{
				auto F = [](double V) { return static_cast<float>(V); };
				const double Long = std::max(Across, std::hypot(StepE, StepN));
				const Chip::FLandWet Made = Fn.Wetted(Chip::float3(Colour[0], Colour[1], Colour[2]), Chip::float3(F(Normal[0]), F(Normal[1]), F(Normal[2])), F(Level),
					Chip::float3(F(Soaked->Ray[0]), F(Soaked->Ray[1]), F(Soaked->Ray[2])), Near, Said, Chip::float4(F(R[0]), F(R[1]), F(R[2]), F(R[3])), LitG > 0.01f ? 1.0f - Whole : 1.0f,
					F(Bare > 0.0 ? 1.0 : 0.0), F(Green), F(Worn), F(Lum), F(PA[0]), Chip::float2(F(OwnE), F(OwnN)), F(std::sqrt(Across * Long)),
					Chip::float4(Rain[0], Rain[1], Rain[2], Rain[3]), Chip::float4(SkyLow[0], SkyLow[1], SkyLow[2], SkyLow[3]), Chip::float4(SkyHigh[0], SkyHigh[1], SkyHigh[2], SkyHigh[3]));
				const float Paint[3] = { Made.Paint.x, Made.Paint.y, Made.Paint.z }, Shine[3] = { Made.Shine.x, Made.Shine.y, Made.Shine.z }, Facing[3] = { Made.Facing.x, Made.Facing.y, Made.Facing.z };
				for (int C = 0; C < 3; ++C)
				{
					Colour[C] = Paint[C];
					Soaked->Shine[C] = Shine[C];
					Normal[C] = Facing[C];
				}
				Soaked->Rough = Made.Rough;
			}
		}
	};
}
