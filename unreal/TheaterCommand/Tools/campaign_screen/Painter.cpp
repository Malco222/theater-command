// Puts what the game's screen drew (FSlateWindowElementList) on a picture, the way the engine's shader does: every color is
// kept in light, turned into the screen's own numbers, and only then laid over what is there.
#include "Painter.h"
#include <png.h>

namespace
{
	float ToScreenPlain(float L) { return L < 0.0031308f ? L * 12.92f : 1.055f * std::pow(L, 1 / 2.4f) - 0.055f; }
	/** Light into the screen's own numbers: a table over the light's root, which is fine enough where it is dark. */
	float ToScreen(float L)
	{
		constexpr int N = 2048;
		static float T[N + 2];
		static const bool bMade = [] {
			for (int I = 0; I <= N + 1; ++I) T[I] = ToScreenPlain((float)I / N * I / N);
			return true;
		}();
		(void)bMade;
		if (L <= 0) return 0;
		if (L >= 1) return 1;
		const float X = std::sqrt(L) * N;
		const int I = (int)X;
		return T[I] + (T[I + 1] - T[I]) * (X - I);
	}
	const float* FromScreen()
	{
		static float T[256];
		static const bool bMade = [] {
			for (int I = 0; I < 256; ++I)
			{
				const float S = I / 255.0f;
				T[I] = S <= 0.04045f ? S / 12.92f : std::pow((S + 0.055f) / 1.055f, 2.4f);
			}
			return true;
		}();
		(void)bMade;
		return T;
	}
	/** A picture ready to be sampled: its points in light, and its smaller copies, each half the one before. */
	struct FSheet
	{
		struct FLevel
		{
			int W = 0, H = 0;
			std::vector<FLinearColor> P;
		};
		std::vector<FLevel> L;
		int Changes = -1;
		FLinearColor At(double U, double V, double Texels) const // (U and V run from 0 to 1; Texels: how many points of the picture fall on one of the screen's)
		{
			const double Want = Texels > 1 ? std::log2(Texels) : 0;
			const int K = std::min((int)L.size() - 1, (int)std::floor(Want));
			const FLinearColor A = One(L[K], U, V);
			const float Mix = (float)(Want - K);
			if (Mix <= 0.01f || K + 1 >= (int)L.size()) return A;
			const FLinearColor B = One(L[K + 1], U, V);
			return A * (1 - Mix) + B * Mix;
		}
		static FLinearColor One(const FLevel& M, double U, double V)
		{
			const double X = U * M.W - 0.5, Y = V * M.H - 0.5;
			const int X0 = (int)std::floor(X), Y0 = (int)std::floor(Y);
			const float FX = (float)(X - X0), FY = (float)(Y - Y0);
			const auto P = [&](int A, int B) -> const FLinearColor& { return M.P[(size_t)std::clamp(B, 0, M.H - 1) * M.W + std::clamp(A, 0, M.W - 1)]; };
			return (P(X0, Y0) * (1 - FX) + P(X0 + 1, Y0) * FX) * (1 - FY) + (P(X0, Y0 + 1) * (1 - FX) + P(X0 + 1, Y0 + 1) * FX) * FY;
		}
	};
	const FSheet* SheetOf(const UObject* Res)
	{
		static std::unordered_map<const UObject*, FSheet> Kept;
		const UTexture2D* T = dynamic_cast<const UTexture2D*>(Res);
		if (!T || !T->Data || !T->Data->Mips.Num()) return nullptr;
		FSheet& S = Kept[Res];
		if (S.Changes == T->Changes && !S.L.empty()) return &S;
		S.Changes = T->Changes;
		S.L.clear();
		const FTexture2DMipMap& M = T->Data->Mips[0];
		const uint8* P = (const uint8*)M.BulkData.LockReadOnly();
		const bool bGrey = T->Data->PixelFormat == PF_G8, bFlip = T->Data->PixelFormat == PF_R8G8B8A8;
		if (!P || M.SizeX < 1 || M.SizeY < 1 || M.BulkData.GetBulkDataSize() < (int64)M.SizeX * M.SizeY * (bGrey ? 1 : 4)) return nullptr;
		FSheet::FLevel Whole;
		Whole.W = M.SizeX;
		Whole.H = M.SizeY;
		Whole.P.resize((size_t)Whole.W * Whole.H);
		const float* In = FromScreen();
		for (size_t I = 0; I < Whole.P.size(); ++I)
		{
			const auto V = [&](uint8 C) { return T->SRGB ? In[C] : C / 255.0f; };
			if (bGrey) Whole.P[I] = FLinearColor(V(P[I]), V(P[I]), V(P[I]), 1);
			else if (bFlip) Whole.P[I] = FLinearColor(V(P[I * 4]), V(P[I * 4 + 1]), V(P[I * 4 + 2]), P[I * 4 + 3] / 255.0f);
			else Whole.P[I] = FLinearColor(V(P[I * 4 + 2]), V(P[I * 4 + 1]), V(P[I * 4]), P[I * 4 + 3] / 255.0f);
		}
		S.L.push_back(std::move(Whole));
		while (S.L.back().W > 1 && S.L.back().H > 1 && S.L.size() < 12)
		{
			const FSheet::FLevel& A = S.L.back();
			FSheet::FLevel B;
			B.W = std::max(1, A.W / 2);
			B.H = std::max(1, A.H / 2);
			B.P.resize((size_t)B.W * B.H);
			for (int Y = 0; Y < B.H; ++Y)
				for (int X = 0; X < B.W; ++X)
				{
					const size_t I = (size_t)Y * 2 * A.W + X * 2;
					B.P[(size_t)Y * B.W + X] = (A.P[I] + A.P[I + 1] + A.P[I + A.W] + A.P[I + A.W + 1]) * 0.25f;
				}
			S.L.push_back(std::move(B));
		}
		return &S;
	}
	FLinearColor Dull(const FLinearColor& C, ESlateDrawEffect E)
	{
		if (!EnumHasAnyFlags(E, ESlateDrawEffect::DisabledEffect)) return C;
		const float Grey = C.R * 0.3f + C.G * 0.59f + C.B * 0.11f;
		const auto Of = [&](float V) { return (V + (Grey - V) * 0.8f) * 0.6f + 0.1f * 0.4f; };
		return FLinearColor(Of(C.R), Of(C.G), Of(C.B), C.A);
	}
	/** The rectangle of the screen that a clip leaves, in whole points. */
	struct FRoom
	{
		int X0, Y0, X1, Y1;
		FRoom(const FPicture& P, const FDrawn& D, double L, double T, double R, double B)
		{
			if (D.bClip)
			{
				L = std::max(L, std::round((double)D.Clip.Left));
				T = std::max(T, std::round((double)D.Clip.Top));
				R = std::min(R, std::round((double)D.Clip.Right));
				B = std::min(B, std::round((double)D.Clip.Bottom));
			}
			X0 = std::max(0, (int)std::floor(L));
			Y0 = std::max(0, (int)std::floor(T));
			X1 = std::min(P.W, (int)std::ceil(R));
			Y1 = std::min(P.H, (int)std::ceil(B));
		}
	};
	/** How much of a point lies inside a box with rounded corners (its middle at 0): the shader's own measure. */
	double Outside(double X, double Y, double HalfW, double HalfH, const double R[4])
	{
		const double Q = X < 0 ? (Y < 0 ? R[0] : R[3]) : (Y < 0 ? R[1] : R[2]);
		const double DX = std::abs(X) - HalfW + Q, DY = std::abs(Y) - HalfH + Q;
		return std::min(std::max(DX, DY), 0.0) + std::hypot(std::max(DX, 0.0), std::max(DY, 0.0)) - Q;
	}
	void Bounds(const FPaintGeometry& G, double& L, double& T, double& R, double& B)
	{
		L = T = 1e9;
		R = B = -1e9;
		for (int K = 0; K < 4; ++K)
		{
			const FSlateVec P = G.Turn.TransformPoint({K & 1 ? G.Size.X : 0, K & 2 ? G.Size.Y : 0});
			L = std::min(L, (double)P.X);
			R = std::max(R, (double)P.X);
			T = std::min(T, (double)P.Y);
			B = std::max(B, (double)P.Y);
		}
	}
	bool IsStraight(const FPaintGeometry& G)
	{
		const FSlateVec A = G.Turn.TransformVector({1, 0}), B = G.Turn.TransformVector({0, 1});
		return std::abs(A.Y) < 1e-4 && std::abs(B.X) < 1e-4 && A.X > 0 && B.Y > 0;
	}

	void PaintBox(FPicture& Pic, const FDrawn& D)
	{
		const FSlateBrush& Br = D.Brush;
		double L, T, R, B;
		Bounds(D.On, L, T, R, B);
		const bool bStraight = IsStraight(D.On);
		if (bStraight && !EnumHasAnyFlags(D.Effect, ESlateDrawEffect::NoPixelSnapping))
		{
			L = std::round(L);
			T = std::round(T);
			R = std::round(R);
			B = std::round(B);
		}
		if (R <= L || B <= T) return;
		const FSlateVec Ax = D.On.Turn.TransformVector({1, 0}), Ay = D.On.Turn.TransformVector({0, 1});
		const double SX = std::hypot(Ax.X, Ax.Y), SY = std::hypot(Ay.X, Ay.Y);
		const double PW = D.On.Size.X * SX, PH = D.On.Size.Y * SY; // (its own size, in the screen's points)
		const FSheet* Sheet = SheetOf(Br.Res);
		if (Br.Res && !Sheet) // (a picture the graphics chip makes: a model, a flag in the wind)
		{
			Pic.Unknown[TCHAR_TO_UTF8(*Br.Res->GetName())]++;
			if (!dynamic_cast<const UTexture2D*>(Br.Res)) return;
		}
		const FLinearColor Ink = Dull(D.Ink, D.Effect);
		const bool bRound = Br.DrawAs == ESlateBrushDrawType::RoundedBox;
		double Corner[4] = {0, 0, 0, 0}, Rim = 0;
		FLinearColor RimInk;
		if (bRound)
		{
			const FSlateBrushOutlineSettings& O = Br.OutlineSettings;
			const double Half = std::min(PW, PH) / 2;
			const double Given[4] = {O.CornerRadii.X * SX, O.CornerRadii.Y * SX, O.CornerRadii.Z * SX, O.CornerRadii.W * SX};
			for (int K = 0; K < 4; ++K) Corner[K] = std::min(Half, O.RoundingType == ESlateBrushRoundingType::HalfHeightRadius ? PH / 2 : Given[K]);
			Rim = O.Width * SX;
			RimInk = O.Color.C;
			if (O.bUseBrushTransparency) RimInk.A = D.Ink.A;
			RimInk = Dull(RimInk, D.Effect);
		}
		const bool bNine = Sheet && (Br.DrawAs == ESlateBrushDrawType::Box || Br.DrawAs == ESlateBrushDrawType::Border) && (Br.Margin.Left > 0 || Br.Margin.Top > 0 || Br.Margin.Right > 0 || Br.Margin.Bottom > 0);
		double U0 = 0, V0 = 0, U1 = 1, V1 = 1;
		if (Br.UVRegion.bIsValid)
		{
			U0 = Br.UVRegion.Min.X;
			V0 = Br.UVRegion.Min.Y;
			U1 = Br.UVRegion.Max.X;
			V1 = Br.UVRegion.Max.Y;
		}
		const FRoom Room(Pic, D, L, T, R, B);
		const FSlateRenderTransform Back = D.On.Turn.Inverse();
		const double TexW = Sheet ? Sheet->L[0].W : 1, TexH = Sheet ? Sheet->L[0].H : 1;
		const bool bAcross = Br.Tiling == ESlateBrushTileType::Both || Br.Tiling == ESlateBrushTileType::Horizontal, bDown = Br.Tiling == ESlateBrushTileType::Both || Br.Tiling == ESlateBrushTileType::Vertical;
		const double TileX = std::max(1.0, Br.ImageSize.X * SX), TileY = std::max(1.0, Br.ImageSize.Y * SY);
		const double Texels = !Sheet ? 1 : std::max((U1 - U0) * TexW / (bAcross ? TileX : std::max(1.0, PW)), (V1 - V0) * TexH / (bDown ? TileY : std::max(1.0, PH)));
		if (!Sheet && !bRound && bStraight)
		{
			for (int Y = Room.Y0; Y < Room.Y1; ++Y) Pic.Row(Room.X0, Room.X1, Y, Ink);
			return;
		}
		for (int Y = Room.Y0; Y < Room.Y1; ++Y)
			for (int X = Room.X0; X < Room.X1; ++X)
			{
				double PX, PY; // (where in the box, in the screen's points)
				if (bStraight)
				{
					PX = (X + 0.5 - L) * PW / (R - L);
					PY = (Y + 0.5 - T) * PH / (B - T);
				}
				else
				{
					const FSlateVec Q = Back.TransformPoint({X + 0.5, Y + 0.5});
					PX = Q.X * SX;
					PY = Q.Y * SY;
				}
				double Cover = 1;
				if (!bStraight && !bRound) Cover = std::clamp(0.5 + std::min({PX, PY, PW - PX, PH - PY}), 0.0, 1.0);
				FLinearColor C = Ink;
				if (Sheet)
				{
					double U, V;
					if (bNine)
					{
						const double ML = Br.Margin.Left, MT = Br.Margin.Top, MR = Br.Margin.Right, MB = Br.Margin.Bottom;
						const double EL = ML * Br.ImageSize.X * SX, ER = MR * Br.ImageSize.X * SX, ET = MT * Br.ImageSize.Y * SY, EB = MB * Br.ImageSize.Y * SY;
						const auto Nine = [](double P, double Size, double A, double Z, double MA, double MZ) {
							if (A + Z > Size) { const double K = Size / (A + Z); A *= K; Z *= K; }
							return P < A ? P / std::max(A, 1e-6) * MA : P > Size - Z ? 1 - (Size - P) / std::max(Z, 1e-6) * MZ : MA + (P - A) / std::max(Size - A - Z, 1e-6) * (1 - MA - MZ);
						};
						U = Nine(PX, PW, EL, ER, ML, MR);
						V = Nine(PY, PH, ET, EB, MT, MB);
					}
					else
					{
						U = bAcross ? std::fmod(PX / TileX, 1.0) : PX / PW;
						V = bDown ? std::fmod(PY / TileY, 1.0) : PY / PH;
					}
					if (Br.Mirroring == ESlateBrushMirrorType::Horizontal || Br.Mirroring == ESlateBrushMirrorType::Both) U = 1 - U;
					if (Br.Mirroring == ESlateBrushMirrorType::Vertical || Br.Mirroring == ESlateBrushMirrorType::Both) V = 1 - V;
					const FLinearColor P = Sheet->At(U0 + (U1 - U0) * U, V0 + (V1 - V0) * V, Texels);
					C = EnumHasAnyFlags(D.Effect, ESlateDrawEffect::DisabledEffect) ? Dull(P * D.Ink, D.Effect) : P * Ink;
					if (EnumHasAnyFlags(D.Effect, ESlateDrawEffect::IgnoreTextureAlpha)) C.A = Ink.A;
				}
				if (bRound)
				{
					const double Away = Outside(PX - PW / 2, PY - PH / 2, PW / 2, PH / 2, Corner);
					Cover = std::clamp(0.5 - Away, 0.0, 1.0);
					if (Rim > 0 && RimInk.A > 0)
					{
						const float In = (float)std::clamp(Away + Rim + 0.5, 0.0, 1.0);
						// (the rim is laid over the fill, as the shader mixes the two by how far the point lies in the rim)
						C = C * (1 - In) + RimInk * In;
					}
				}
				if (Cover > 0) Pic.Lay(X, Y, C, (float)Cover);
			}
	}

	void PaintWords(FPicture& Pic, const FDrawn& D)
	{
		const FSlateVec Ax = D.On.Turn.TransformVector({1, 0}), Ay = D.On.Turn.TransformVector({0, 1});
		const float Scale = D.On.DrawScale;
		const bool bStraight = IsStraight(D.On) && std::abs(Ax.X - Scale) < 0.02 * Scale;
		const FLinearColor Ink = Dull(D.Ink, D.Effect);
		const FSlateVec At = D.On.Turn.TransformPoint({0, 0});
		double Pen = 0;
		const int Base = BaselineOf(D.Font, Scale);
		const FGlyph* Was = nullptr;
		const float Space = SpacingOf(D.Font, Scale);
		const std::wstring& S = D.Words.S;
		for (size_t I = 0; I < S.size(); ++I)
		{
			const FGlyph* G = GlyphOf(D.Font, Scale, (uint32)S[I]);
			Pen += KernOf(D.Font, Scale, Was, G);
			if (G->W > 0 && bStraight)
			{
				const int X = (int)std::lround(At.X + Pen) + G->Left, Y = (int)std::lround(At.Y) + Base - G->Top;
				const FRoom Room(Pic, D, X, Y, X + G->W, Y + G->H);
				for (int V = Room.Y0; V < Room.Y1; ++V)
					for (int U = Room.X0; U < Room.X1; ++U)
						if (const uint8 Cover = G->Ink[(size_t)(V - Y) * G->W + (U - X)]) Pic.Lay(U, V, Ink, Cover / 255.0f);
			}
			else if (G->W > 0)
			{
				// (turned or stretched words: each letter's picture is carried by the same turn)
				const double GX = Pen + G->Left, GY = Base - G->Top;
				const FSlateVec One(Ax.X / Scale, Ax.Y / Scale), Two(Ay.X / Scale, Ay.Y / Scale);
				double L = 1e9, T = 1e9, R = -1e9, B = -1e9;
				for (int K = 0; K < 4; ++K)
				{
					const double PX = GX + (K & 1 ? G->W : 0), PY = GY + (K & 2 ? G->H : 0);
					const double QX = At.X + One.X * PX + Two.X * PY, QY = At.Y + One.Y * PX + Two.Y * PY;
					L = std::min(L, QX);
					R = std::max(R, QX);
					T = std::min(T, QY);
					B = std::max(B, QY);
				}
				const FRoom Room(Pic, D, L, T, R, B);
				const double Det = One.X * Two.Y - One.Y * Two.X;
				if (std::abs(Det) < 1e-9) continue;
				for (int V = Room.Y0; V < Room.Y1; ++V)
					for (int U = Room.X0; U < Room.X1; ++U)
					{
						const double DX = U + 0.5 - At.X, DY = V + 0.5 - At.Y;
						const double PX = (DX * Two.Y - DY * Two.X) / Det - GX - 0.5, PY = (DY * One.X - DX * One.Y) / Det - GY - 0.5;
						const int X0 = (int)std::floor(PX), Y0 = (int)std::floor(PY);
						const double FX = PX - X0, FY = PY - Y0;
						const auto P = [&](int A, int C) { return A < 0 || C < 0 || A >= G->W || C >= G->H ? 0.0 : G->Ink[(size_t)C * G->W + A] / 255.0; };
						const double Cover = (P(X0, Y0) * (1 - FX) + P(X0 + 1, Y0) * FX) * (1 - FY) + (P(X0, Y0 + 1) * (1 - FX) + P(X0 + 1, Y0 + 1) * FX) * FY;
						if (Cover > 0.004) Pic.Lay(U, V, Ink, (float)Cover);
					}
			}
			Pen += G->Advance + Space;
			Was = G;
		}
	}

	void PaintLines(FPicture& Pic, const FDrawn& D)
	{
		const FLinearColor Ink = Dull(D.Ink, D.Effect);
		const double Half = std::max(D.Thick, 0.1f) / 2;
		std::vector<FSlateVec> P;
		double L = 1e9, T = 1e9, R = -1e9, B = -1e9;
		for (const FSlateVec& A : D.Points)
		{
			P.push_back(D.On.Turn.TransformPoint(A));
			L = std::min(L, (double)P.back().X);
			R = std::max(R, (double)P.back().X);
			T = std::min(T, (double)P.back().Y);
			B = std::max(B, (double)P.back().Y);
		}
		const FRoom Room(Pic, D, L - Half - 1, T - Half - 1, R + Half + 1, B + Half + 1);
		if (Room.X1 <= Room.X0 || Room.Y1 <= Room.Y0) return;
		const int W = Room.X1 - Room.X0;
		std::vector<float> Cover((size_t)W * (Room.Y1 - Room.Y0), 0.0f);
		for (size_t I = 1; I < P.size(); ++I)
		{
			const double AX = P[I - 1].X, AY = P[I - 1].Y, WX = P[I].X - AX, WY = P[I].Y - AY, Long2 = WX * WX + WY * WY;
			const double Out = Half + 1;
			const int X0 = std::max(Room.X0, (int)std::floor(std::min(AX, AX + WX) - Out)), X1 = std::min(Room.X1, (int)std::ceil(std::max(AX, AX + WX) + Out));
			const int Y0 = std::max(Room.Y0, (int)std::floor(std::min(AY, AY + WY) - Out)), Y1 = std::min(Room.Y1, (int)std::ceil(std::max(AY, AY + WY) + Out));
			for (int Y = Y0; Y < Y1; ++Y)
				for (int X = X0; X < X1; ++X)
				{
					const double DX = X + 0.5 - AX, DY = Y + 0.5 - AY;
					const double K = Long2 > 0 ? std::clamp((DX * WX + DY * WY) / Long2, 0.0, 1.0) : 0;
					const float C = (float)std::clamp(Half + 0.5 - std::hypot(DX - WX * K, DY - WY * K), 0.0, std::min(1.0, 2 * Half));
					float& Cell = Cover[(size_t)(Y - Room.Y0) * W + (X - Room.X0)];
					if (C > Cell) Cell = C;
				}
		}
		for (int Y = Room.Y0; Y < Room.Y1; ++Y)
			for (int X = Room.X0; X < Room.X1; ++X)
				if (const float C = Cover[(size_t)(Y - Room.Y0) * W + (X - Room.X0)]; C > 0) Pic.Lay(X, Y, Ink, C);
	}

	void PaintGradient(FPicture& Pic, const FDrawn& D)
	{
		if (D.Stops.Num() < 1) return;
		double L, T, R, B;
		Bounds(D.On, L, T, R, B);
		L = std::round(L);
		T = std::round(T);
		R = std::round(R);
		B = std::round(B);
		const FRoom Room(Pic, D, L, T, R, B);
		const bool bAcross = D.Way == Orient_Vertical; // (the engine names the way the bands stand, not the way they follow)
		const double S = D.On.DrawScale, HW = (R - L) / 2, HH = (B - T) / 2;
		const double Corner[4] = {std::min(HH, D.Round.X * S), std::min(HH, D.Round.Y * S), std::min(HH, D.Round.Z * S), std::min(HH, D.Round.W * S)};
		const bool bRound = D.Round.X > 0 || D.Round.Y > 0 || D.Round.Z > 0 || D.Round.W > 0;
		for (int Y = Room.Y0; Y < Room.Y1; ++Y)
			for (int X = Room.X0; X < Room.X1; ++X)
			{
				const double At = bAcross ? (X + 0.5 - L) / (R - L) * D.On.Size.X : (Y + 0.5 - T) / (B - T) * D.On.Size.Y;
				const auto Where = [&](int I) { return bAcross ? (double)D.Stops[I].Position.X : (double)D.Stops[I].Position.Y; };
				int I = 0;
				while (I + 1 < D.Stops.Num() && Where(I + 1) < At) ++I;
				FLinearColor C = D.Stops[I].Color;
				if (I + 1 < D.Stops.Num())
				{
					const double Room2 = Where(I + 1) - Where(I);
					C = C + (D.Stops[I + 1].Color - C) * (float)(Room2 > 0 ? std::clamp((At - Where(I)) / Room2, 0.0, 1.0) : 0.0);
				}
				const double Cover = bRound ? std::clamp(0.5 - Outside(X + 0.5 - L - HW, Y + 0.5 - T - HH, HW, HH, Corner), 0.0, 1.0) : 1.0;
				if (Cover > 0) Pic.Lay(X, Y, Dull(C, D.Effect), (float)Cover);
			}
	}

	void PaintCorners(FPicture& Pic, const FDrawn& D)
	{
		const FSheet* Sheet = SheetOf(D.Brush.Res);
		const float* In = FromScreen();
		for (int I = 0; I + 2 < D.Order3.Num(); I += 3)
		{
			const FSlateVertex* V[3];
			bool bGood = true;
			for (int K = 0; K < 3; ++K)
			{
				bGood &= D.Order3[I + K] < (uint32)D.Corners.Num();
				if (bGood) V[K] = &D.Corners[(int32)D.Order3[I + K]];
			}
			if (!bGood) continue;
			const double Det = (V[1]->Position.X - V[0]->Position.X) * (V[2]->Position.Y - V[0]->Position.Y) - (V[2]->Position.X - V[0]->Position.X) * (V[1]->Position.Y - V[0]->Position.Y);
			if (std::abs(Det) < 1e-9) continue;
			const FRoom Room(Pic, D, std::min({V[0]->Position.X, V[1]->Position.X, V[2]->Position.X}), std::min({V[0]->Position.Y, V[1]->Position.Y, V[2]->Position.Y}), std::max({V[0]->Position.X, V[1]->Position.X, V[2]->Position.X}) + 1,
				std::max({V[0]->Position.Y, V[1]->Position.Y, V[2]->Position.Y}) + 1);
			FLinearColor C[3];
			for (int K = 0; K < 3; ++K) C[K] = FLinearColor(In[V[K]->Color.R], In[V[K]->Color.G], In[V[K]->Color.B], V[K]->Color.A / 255.0f);
			for (int Y = Room.Y0; Y < Room.Y1; ++Y)
				for (int X = Room.X0; X < Room.X1; ++X)
				{
					const double PX = X + 0.5 - V[0]->Position.X, PY = Y + 0.5 - V[0]->Position.Y;
					const double B1 = (PX * (V[2]->Position.Y - V[0]->Position.Y) - PY * (V[2]->Position.X - V[0]->Position.X)) / Det;
					const double B2 = (PY * (V[1]->Position.X - V[0]->Position.X) - PX * (V[1]->Position.Y - V[0]->Position.Y)) / Det;
					const double B0 = 1 - B1 - B2;
					if (B0 < 0 || B1 < 0 || B2 < 0 || (B1 == 0 && Det > 0) || (B2 == 0 && Det < 0)) continue;
					FLinearColor Q = C[0] * (float)B0 + C[1] * (float)B1 + C[2] * (float)B2;
					if (Sheet)
						Q = Q * Sheet->At(V[0]->TexCoords.X * B0 + V[1]->TexCoords.X * B1 + V[2]->TexCoords.X * B2, V[0]->TexCoords.Y * B0 + V[1]->TexCoords.Y * B1 + V[2]->TexCoords.Y * B2, 1);
					Pic.Lay(X, Y, Dull(Q, D.Effect), 1);
				}
		}
	}
}

FPicture::FPicture(int InW, int InH, const FLinearColor& Ground) : W(InW), H(InH), P((size_t)InW * InH * 3)
{
	const uint8 C[3] = {(uint8)std::lround(ToScreen(Ground.R) * 255), (uint8)std::lround(ToScreen(Ground.G) * 255), (uint8)std::lround(ToScreen(Ground.B) * 255)};
	for (size_t I = 0; I < P.size(); ++I) P[I] = C[I % 3];
}
void FPicture::Lay(int X, int Y, const FLinearColor& C, float Cover)
{
	const float A = std::clamp(C.A, 0.0f, 1.0f) * Cover;
	if (A <= 0) return;
	uint8* Q = &P[((size_t)Y * W + X) * 3];
	const float In[3] = {ToScreen(C.R), ToScreen(C.G), ToScreen(C.B)};
	for (int K = 0; K < 3; ++K) Q[K] = (uint8)std::lround(Q[K] + (In[K] * 255 - Q[K]) * A);
}
void FPicture::Row(int X0, int X1, int Y, const FLinearColor& C)
{
	const float A = std::clamp(C.A, 0.0f, 1.0f);
	if (A <= 0 || X1 <= X0) return;
	const float In[3] = {ToScreen(C.R) * 255 * A, ToScreen(C.G) * 255 * A, ToScreen(C.B) * 255 * A};
	uint8* Q = &P[((size_t)Y * W + X0) * 3];
	for (int X = X0; X < X1; ++X, Q += 3)
		for (int K = 0; K < 3; ++K) Q[K] = (uint8)(Q[K] * (1 - A) + In[K] + 0.5f);
}
void FPicture::Paint(const FSlateWindowElementList& List)
{
	std::vector<const FDrawn*> In;
	In.reserve(List.All.size());
	for (const FDrawn& D : List.All) In.push_back(&D);
	std::stable_sort(In.begin(), In.end(), [](const FDrawn* A, const FDrawn* B) { return A->Layer < B->Layer; });
	for (const FDrawn* D : In)
	{
		switch (D->Kind)
		{
			case FDrawn::Box: PaintBox(*this, *D); break;
			case FDrawn::Text: PaintWords(*this, *D); break;
			case FDrawn::Lines: PaintLines(*this, *D); break;
			case FDrawn::Gradient: PaintGradient(*this, *D); break;
			case FDrawn::Verts: PaintCorners(*this, *D); break;
		}
	}
}
bool FPicture::Save(const std::string& File) const
{
	FILE* F = std::fopen(File.c_str(), "wb");
	if (!F) return false;
	png_structp Png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
	png_infop Info = png_create_info_struct(Png);
	png_init_io(Png, F);
	png_set_compression_level(Png, 2);
	png_set_IHDR(Png, Info, (png_uint_32)W, (png_uint_32)H, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
	png_write_info(Png, Info);
	for (int Y = 0; Y < H; ++Y) png_write_row(Png, const_cast<uint8*>(&P[(size_t)Y * W * 3]));
	png_write_end(Png, nullptr);
	png_destroy_write_struct(&Png, &Info);
	std::fclose(F);
	return true;
}
