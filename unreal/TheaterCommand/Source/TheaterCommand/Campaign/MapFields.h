#pragma once

#include <cmath>
#include <cstdint>

/**
 * (Release 2, tc.Map.TrueFields; Brian, 24 December 2026, of all the game's graphics: "Make it look great".) EUROPE'S
 * FARMLAND AS IT LIES FROM THE AIR. The fields' picture had one point to a field, read without smoothing: every field a
 * block of one flat tone, laid like bricks, and on the Mac's pictures the plains read as camouflage netting or a tiled
 * floor. Here is a picture of farmland instead: villages' lands, each ploughed its own way, parted by pale tracks; in
 * each, strips of many widths cut into fields of many lengths; hedges between some of them, broken and uneven; furrows,
 * damp places and worn headlands inside. Plain numbers without Unreal; TrueLand::FieldsSheet lays them into a
 * picture that repeats without a seam, and M_Land reads it where it read the old one.
 */
namespace TheaterMapFields
{
	constexpr double Span = 64.0; // the picture is this many of the old fields wide (M_Land reads it at a sixty-fourth)
	constexpr int Parishes = 10;  // villages' lands along a side

	inline float Throw(uint32_t A, uint32_t B, uint32_t C = 0)
	{
		uint32_t H = A * 0x9E3779B1u ^ (B + 0x7F4A7C15u) * 0x85EBCA77u ^ (C + 0x165667B1u) * 0xC2B2AE3Du;
		H ^= H >> 15; H *= 0x2C1B3C6Du; H ^= H >> 12; H *= 0x297A2D39u; H ^= H >> 15;
		return static_cast<float>(H & 0xFFFFFF) / 16777216.0f;
	}
	inline float Ease(float A, float B, float X) { const float T = X <= A ? 0.0f : X >= B ? 1.0f : (X - A) / (B - A); return T * T * (3.0f - 2.0f * T); }
	/** A soft unevenness, 0 to 1, that repeats with the picture: `Many` rises along its side. */
	inline float Uneven(double X, double Y, int Many, uint32_t Seed)
	{
		const double U = X / Span * Many, V = Y / Span * Many, FU = std::floor(U), FV = std::floor(V);
		const float A = Ease(0.0f, 1.0f, static_cast<float>(U - FU)), B = Ease(0.0f, 1.0f, static_cast<float>(V - FV));
		const int I = ((static_cast<int>(FU) % Many) + Many) % Many, J = ((static_cast<int>(FV) % Many) + Many) % Many, I1 = (I + 1) % Many, J1 = (J + 1) % Many;
		const float Top = Throw(static_cast<uint32_t>(I), static_cast<uint32_t>(J), Seed) * (1.0f - A) + Throw(static_cast<uint32_t>(I1), static_cast<uint32_t>(J), Seed) * A;
		const float Low = Throw(static_cast<uint32_t>(I), static_cast<uint32_t>(J1), Seed) * (1.0f - A) + Throw(static_cast<uint32_t>(I1), static_cast<uint32_t>(J1), Seed) * A;
		return Top + (Low - Top) * B;
	}
	/** Where a line cut into uneven pieces about one long is cut: which piece `At` lies in, and how far to its two ends. */
	struct FPiece { int Number; float Back, On; };
	inline FPiece Cut(double At, uint32_t Seed)
	{
		auto Edge = [Seed](int N) { return N + 0.62 * (Throw(static_cast<uint32_t>(N + 5000), Seed, 71u) - 0.5); };
		int N = static_cast<int>(std::floor(At));
		if (At < Edge(N)) { --N; }
		else if (At >= Edge(N + 1)) { ++N; }
		return FPiece{ N, static_cast<float>(At - Edge(N)), static_cast<float>(Edge(N + 1) - At) };
	}

	// (the picture's own mean, as Tools/true_land measures it: light is averaged, so it is a little over the middle crop)
	constexpr float MeanR = 131.0f, MeanG = 124.0f, MeanB = 82.0f;
	struct FShare { float R, G, B; }; // how the ground there stands to the plain's mean, as light: 1 is no change

	inline FShare At(double X, double Y)
	{
		// (no line in a landscape is ruled: everything is laid on ground that leans a little this way and that)
		const double WX = X + 0.75 * (Uneven(X, Y, 14, 1u) - 0.5) + 0.22 * (Uneven(X, Y, 61, 2u) - 0.5), WY = Y + 0.75 * (Uneven(X, Y, 14, 3u) - 0.5) + 0.22 * (Uneven(X, Y, 61, 4u) - 0.5);
		constexpr double Cell = Span / Parishes;
		const int CI = static_cast<int>(std::floor(WX / Cell)), CJ = static_cast<int>(std::floor(WY / Cell));
		double Best = 1.0e9, Next = 1.0e9, AtX = 0.0, AtY = 0.0;
		uint32_t Own = 0;
		for (int J = CJ - 1; J <= CJ + 1; ++J)
		{
			for (int I = CI - 1; I <= CI + 1; ++I)
			{
				const uint32_t OnI = static_cast<uint32_t>(((I % Parishes) + Parishes) % Parishes), OnJ = static_cast<uint32_t>(((J % Parishes) + Parishes) % Parishes);
				const double SX = (I + 0.12 + 0.76 * Throw(OnI, OnJ, 5u)) * Cell, SY = (J + 0.12 + 0.76 * Throw(OnI, OnJ, 6u)) * Cell;
				const double Far = std::sqrt((WX - SX) * (WX - SX) + (WY - SY) * (WY - SY));
				if (Far < Best) { Next = Best; Best = Far; AtX = WX - SX; AtY = WY - SY; Own = OnI * 131u + OnJ * 17u + 9u; }
				else if (Far < Next) { Next = Far; }
			}
		}
		const float Border = static_cast<float>(0.5 * (Next - Best));
		// The village's land lies its own way; its strips are of many widths, and each is cut into fields of its own lengths.
		const double Lie = 3.1415927 * Throw(Own, 11u), C = std::cos(Lie), S = std::sin(Lie);
		const double Along = C * AtX + S * AtY, Across = -S * AtX + C * AtY;
		const double Broad = 0.62 + 0.55 * Throw(Own, 12u);
		const FPiece Strip = Cut(Across / Broad + 40.0, Own);
		const uint32_t OfStrip = Own * 211u + static_cast<uint32_t>(Strip.Number);
		const double Long = 0.95 + 1.5 * Throw(OfStrip, 13u);
		const FPiece Field = Cut(Along / Long + 40.0 + Throw(OfStrip, 14u), OfStrip);
		const uint32_t OfField = OfStrip * 307u + static_cast<uint32_t>(Field.Number);
		const float ToSide = static_cast<float>(Broad) * std::fmin(Strip.Back, Strip.On), ToEnd = static_cast<float>(Long) * std::fmin(Field.Back, Field.On);

		// What grows there: (as an eye sees it, 0 to 255; dull, for a film's autumn)
		struct FCrop { float Up, R, G, B, Rough; };
		static const FCrop Crops[] = { { 0.20f, 108, 122, 76, 0.5f }, { 0.34f, 90, 108, 66, 0.4f }, { 0.50f, 134, 134, 86, 0.6f }, { 0.64f, 170, 152, 100, 1.0f }, { 0.74f, 184, 164, 108, 1.0f }, { 0.88f, 116, 97, 72, 1.5f }, { 1.01f, 142, 122, 86, 1.3f } };
		const float Dice = Throw(OfField, 15u);
		const FCrop* Crop = Crops;
		while (Dice >= Crop->Up) { ++Crop; }
		const float Own2 = 0.9f + 0.2f * Throw(OfField, 16u);
		float R = Crop->R * Own2, G = Crop->G * Own2, B = Crop->B * Own2;
		// Furrows, along the strip in most and across it in some; a damp or a thin place; the headland where the plough turned.
		const bool bAcross = Throw(OfField, 17u) < 0.2f;
		const double Furrow = (bAcross ? Along : Across) * 9.5;
		const float Ridge = 0.055f * Crop->Rough * static_cast<float>(std::sin(6.2831853 * Furrow));
		const float Patch = 0.30f * (Uneven(X, Y, 83, 18u) - 0.5f) + 0.20f * (Uneven(X, Y, 190, 19u) - 0.5f) + 0.10f * (Uneven(X, Y, 420, 20u) - 0.5f);
		const float Head = 0.09f * (1.0f - Ease(0.05f, 0.14f, std::fmin(ToEnd, ToSide)));
		const float Light = 1.0f + Ridge + Patch * (0.6f + 0.4f * Crop->Rough) + Head;
		R *= Light; G *= Light; B *= Light;
		// Hedges: between some fields and not others, thick and thin, with gaps; a grass balk or a bare line where there is none.
		const uint32_t SideOf = Own * 977u + static_cast<uint32_t>(Strip.Number + (Strip.Back < Strip.On ? 0 : 1)), EndOf = OfStrip * 977u + static_cast<uint32_t>(Field.Number + (Field.Back < Field.On ? 0 : 1));
		const float Ragged = 0.45f + 1.1f * Uneven(X, Y, 260, 21u);
		auto Hedge = [Ragged](float To, float Have) { return Have > 0.0f ? (1.0f - Ease(0.35f, 1.0f, To / (0.058f * Have * Ragged))) : 0.0f; };
		const float Leafy = Throw(Own, 22u); // (hedged country, and open country)
		const float HaveSide = Throw(SideOf, 23u) < 0.25f + 0.55f * Leafy ? 0.75f + 0.6f * Throw(SideOf, 24u) : 0.42f, HaveEnd = Throw(EndOf, 25u) < 0.2f + 0.5f * Leafy ? 0.75f + 0.6f * Throw(EndOf, 26u) : 0.36f;
		const float Gap = Ease(0.24f, 0.36f, Uneven(X, Y, 118, 27u));
		const float Dark = std::fmax(Hedge(ToSide, HaveSide), Hedge(ToEnd, HaveEnd)) * (0.35f + 0.65f * Gap);
		auto Toward = [](float A, float To, float T) { return A + (To - A) * T; };
		R = Toward(R, 54.0f, 0.86f * Dark); G = Toward(G, 62.0f, 0.86f * Dark); B = Toward(B, 40.0f, 0.86f * Dark);
		// The track between one village's land and the next's: pale, with a dark verge.
		const float Verge = (1.0f - Ease(0.045f, 0.12f, Border)) * Gap, Track = (1.0f - Ease(0.018f, 0.045f, Border)) * (0.5f + 0.5f * Gap);
		R = Toward(R, 66.0f, 0.7f * Verge); G = Toward(G, 74.0f, 0.7f * Verge); B = Toward(B, 48.0f, 0.7f * Verge);
		R = Toward(R, 172.0f, 0.75f * Track); G = Toward(G, 154.0f, 0.75f * Track); B = Toward(B, 116.0f, 0.75f * Track);
		// (as light, against the mean of the picture, so that the plain is no darker and no lighter than it was)
		auto Share = [](float Seen, float Mean) { const float V = Seen / Mean; return V <= 0.0f ? 0.0f : std::pow(V, 2.2f); };
		return FShare{ Share(R, MeanR), Share(G, MeanG), Share(B, MeanB) };
	}
}
