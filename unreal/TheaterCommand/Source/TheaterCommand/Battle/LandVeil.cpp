#include "Battle/LandVeil.h"

#include <algorithm>
#include <cmath>

namespace LandVeil
{
	namespace
	{
		double Mix(double A, double B, double T) { return A + (B - A) * T; }

		uint8_t Byte(double Of) { return static_cast<uint8_t>(std::lround(255.0 * std::clamp(Of, 0.0, 1.0))); }

		void Put(const Card& C, const View& V, std::vector<Point>& Out)
		{
			double At[4][3], U[4], W[4];
			Corners(C, V, At, U, W);
			Point P;
			P.Of = static_cast<float>(static_cast<int>(C.Of));
			P.Picture = static_cast<float>(C.Picture);
			P.Side = static_cast<float>(C.Side);
			P.Above = static_cast<float>(C.Above);
			P.Worn = static_cast<float>(C.Worn);
			const double Gain = std::max({ C.Ink[0], C.Ink[1], C.Ink[2], 1e-3 });
			P.Gain = static_cast<float>(Gain);
			P.R = Byte(C.Ink[0] / Gain);
			P.G = Byte(C.Ink[1] / Gain);
			P.B = Byte(C.Ink[2] / Gain);
			P.A = Byte(C.Alpha);
			for (int K = 0; K < 4; ++K)
			{
				P.X = static_cast<float>(At[K][0]);
				P.Y = static_cast<float>(At[K][1]);
				P.Z = static_cast<float>(At[K][2]);
				P.U = static_cast<float>(U[K]);
				P.V = static_cast<float>(W[K]);
				Out.push_back(P);
			}
		}

		void Fold(double X, double Y, double Z, std::vector<Point>& Out)
		{
			Point P;
			P.X = static_cast<float>(X);
			P.Y = static_cast<float>(Y);
			P.Z = static_cast<float>(Z);
			for (int K = 0; K < 4; ++K) Out.push_back(P);
		}
	}

	bool OfPiece(const LandFront::Piece& P, double Seconds, const View& V, Card& Out)
	{
		const LandFront::Seen Is = LandFront::At(P, Seconds, V.X, V.Y, V.Sight);
		if (!Is.bShown) return false;
		Out = Card();
		Out.X = Is.X;
		Out.Y = Is.Y;
		Out.Z = Is.Z;
		Out.HalfWide = Is.HalfWide;
		Out.HalfHigh = Is.HalfHigh;
		Out.Roll = P.Roll;
		Out.Of = P.Of == LandFront::Kind::Burst ? Show::Burst : P.Of == LandFront::Kind::Smoke ? Show::Smoke : Show::Soft;
		Out.bUpright = P.Of == LandFront::Kind::Burst;
		Out.Picture = Is.Picture;
		Out.Worn = Is.Worn;
		Out.Side = P.Side;
		Out.Above = P.Above;
		for (int K = 0; K < 3; ++K) Out.Ink[K] = P.Ink[K];
		Out.Alpha = std::min(1.0, Is.Alpha);
		return true;
	}

	bool OfBank(const LandPall::Bank& B, int Part, double Ground, const View& V, Card& Out)
	{
		const double Along = Part == 0 ? 0.0 : (Part == 1 ? 0.62 : -0.62) * B.HalfWide, Share = Part == 0 ? 1.0 : 0.82;
		const double X = B.X + B.LieX * Along, Y = B.Y + B.LieY * Along;
		const double Dx = X - V.X, Dy = Y - V.Y, Off = std::hypot(Dx, Dy);
		const double Near = std::clamp((Off - LandPall::Pall::NearGone) / (LandPall::Pall::NearWhole - LandPall::Pall::NearGone), 0.0, 1.0);
		const double Alpha = B.Alpha * Near;
		if (Alpha < 0.004) return false;
		Out = Card();
		Out.X = X;
		Out.Y = Y;
		Out.HalfWide = 0.62 * Share * B.HalfWide;
		Out.HalfHigh = Share * B.HalfHigh * (Part == 2 ? 0.86 : 1.0);
		Out.Z = Ground + 0.60 * Out.HalfHigh;
		Out.bUpright = true;
		Out.bFlip = B.bFlip != (Part == 1);
		Out.Of = Show::Smoke;
		// (old smoke: the last pictures of the film, thin and torn, there and back)
		Out.Picture = (Part == 1 ? 64.0 : 0.0) + 44.0 + 9.3 * (1.0 - std::cos(B.Turn + 2.1 * Part));
		Out.Worn = 0.10;
		// (the haze between: its own light and shade go with its colour)
		const double Keep = std::exp(-Off / std::max(1.0, V.Sight));
		const double L = std::max(1.0, Off), Side = std::clamp((V.SunX * Dy - V.SunY * Dx) / L, -1.0, 1.0), Above = std::clamp(V.SunZ, 0.0, 1.0), Most = std::max(1.0, std::fabs(Side) + Above);
		Out.Side = 0.7 * Keep * Side / Most;
		Out.Above = 0.7 * Keep * Above / Most;
		const double Dust[3] = { 0.56, 0.52, 0.465 }, Soot = Mix(1.0, 0.25, B.Black);
		for (int K = 0; K < 3; ++K) Out.Ink[K] = Mix(AsHaze, Dust[K] * Soot, Keep);
		Out.Alpha = Alpha;
		return true;
	}

	void Corners(const Card& C, const View& V, double (&Out)[4][3], double (&OutU)[4], double (&OutV)[4])
	{
		// (the way to it, its right and its up: the field's x is east, y north, z up)
		const double Dx = C.X - V.X, Dy = C.Y - V.Y, Dz = C.Z - V.Z, Flat = std::max(1e-6, std::hypot(Dx, Dy)), Long = std::max(1e-6, std::hypot(Flat, Dz));
		const double Rx = Dy / Flat, Ry = -Dx / Flat;
		double Ux = 0.0, Uy = 0.0, Uz = 1.0;
		if (!C.bUpright)
		{
			Ux = -Dx / Flat * Dz / Long;
			Uy = -Dy / Flat * Dz / Long;
			Uz = Flat / Long;
		}
		const double Cs = std::cos(C.Roll), Sn = std::sin(C.Roll);
		const double Su[4] = { -1.0, 1.0, 1.0, -1.0 }, Sv[4] = { 1.0, 1.0, -1.0, -1.0 };
		for (int K = 0; K < 4; ++K)
		{
			const double A = (Su[K] * Cs - Sv[K] * Sn) * C.HalfWide, B = (Su[K] * Sn + Sv[K] * Cs) * C.HalfHigh;
			Out[K][0] = C.X + Rx * A + Ux * B;
			Out[K][1] = C.Y + Ry * A + Uy * B;
			Out[K][2] = C.Z + Uz * B;
			OutU[K] = (Su[K] > 0.0) != C.bFlip ? 1.0 : 0.0;
			OutV[K] = Sv[K] > 0.0 ? 0.0 : 1.0;
		}
	}

	void LayFront(const std::vector<LandFront::Piece>& Front, double Seconds, const View& V, std::vector<Point>& Out)
	{
		Out.clear();
		Out.reserve(4 * Front.size());
		Card C;
		for (const LandFront::Piece& P : Front)
		{
			if (OfPiece(P, Seconds, V, C)) Put(C, V, Out);
			else Fold(P.X, P.Y, P.Z, Out);
		}
	}

	void PallCards(const LandPall::Pall& P, double (*Ground)(const void*, double, double), const void* Of, const View& V, std::vector<Card>& Out)
	{
		Out.clear();
		const std::vector<LandPall::Bank>& Banks = P.Banks();
		int Order[LandPall::Pall::Most];
		double Off[LandPall::Pall::Most];
		int N = 0;
		for (int K = 0; K < static_cast<int>(Banks.size()) && K < LandPall::Pall::Most; ++K)
		{
			const LandPall::Bank& B = Banks[static_cast<size_t>(K)];
			if (B.Alpha < 0.004) continue;
			Off[K] = std::hypot(B.X - V.X, B.Y - V.Y);
			Order[N++] = K;
		}
		std::sort(Order, Order + N, [&Off](int A, int B) { return Off[A] > Off[B]; });
		// (how much of a picture each covers, what it is worth for that, and the way it lies from the eye)
		constexpr double Turn = 3.14159265358979;
		constexpr size_t Room = static_cast<size_t>(LandPall::Pall::Most) * static_cast<size_t>(Parts);
		double Covers[Room], Worth[Room], Way[Room], Half[Room], All = 0.0;
		size_t Bank[Room];
		const double Upright = 2.0 * std::tan(0.5 * std::clamp(V.Lens, 4.0, 100.0) * Turn / 180.0), Picture = Upright * Upright * 16.0 / 9.0;
		const double Side = std::atan(0.5 * Upright * 16.0 / 9.0);
		Card C;
		for (int K = 0; K < N; ++K)
		{
			const LandPall::Bank& B = Banks[static_cast<size_t>(Order[K])];
			const double Z = Ground ? Ground(Of, B.X, B.Y) : 0.0;
			// (a bank's cards go and come together: one left standing alone shows its round edge)
			const size_t First = Out.size();
			double Is = 0.0, Thick = 0.0;
			for (int Part = Parts - 1; Part >= 0; --Part)
			{
				if (!OfBank(B, Part, Z, V, C)) continue;
				const size_t At = Out.size();
				const double Far = std::max(1.0, std::hypot(C.X - V.X, C.Y - V.Y));
				Covers[At] = std::min(1.0, 4.0 * C.HalfWide * C.HalfHigh / (Far * Far * Picture));
				Way[At] = std::atan2(C.Y - V.Y, C.X - V.X);
				Half[At] = std::atan(C.HalfWide / Far);
				Bank[At] = static_cast<size_t>(K);
				Is += Covers[At] / Parts;
				Thick += C.Alpha / Parts;
				Out.push_back(C);
			}
			// (and one that would fill a good part of the picture by itself costs as much half thinned out as whole: it goes)
			double Shows = std::clamp((WholeGone - Is) / (WholeGone - WholeTo), 0.0, 1.0);
			Shows *= Shows * (3.0 - 2.0 * Shows);
			if (Thick * Shows < 0.001)
			{
				Out.resize(First);
				continue;
			}
			for (size_t At = First; At < Out.size(); ++At)
			{
				Out[At].Alpha *= Shows;
				Worth[At] = Thick * Shows / std::sqrt(Is + 0.002);
				All += Covers[At];
			}
		}
		if (All <= Coats) return;
		// (for each bank, the least worth it takes to be drawn whole, so that what is left in a picture with that bank at its
		// middle covers no more than that: halved toward it. What stands behind his back takes nothing from what he sees.)
		const auto Left = [](double Is, double Whole) { return std::clamp(2.0 * Is / Whole - 1.0, 0.0, 1.0); };
		double Most = 1e-6;
		for (size_t K = 0; K < Out.size(); ++K) Most = std::max(Most, 2.0 * Worth[K]);
		double Alphas[Room];
		for (size_t From = 0, To = 0; From < Out.size(); From = To)
		{
			while (To < Out.size() && Bank[To] == Bank[From]) ++To;
			const LandPall::Bank& B = Banks[static_cast<size_t>(Order[Bank[From]])];
			const double Middle = std::atan2(B.Y - V.Y, B.X - V.X);
			double Here[Room], Sum = 0.0;
			for (size_t K = 0; K < Out.size(); ++K)
			{
				double Aside = std::fabs(Way[K] - Middle);
				if (Aside > Turn) Aside = 2.0 * Turn - Aside;
				Here[K] = Covers[K] * std::clamp((Side + Half[K] + 0.2 - Aside) / 0.2, 0.0, 1.0);
				Sum += Here[K];
			}
			double Low = 0.0, High = Sum <= Coats ? 0.0 : Most;
			for (int Go = 0; Go < 16 && High > 0.0; ++Go)
			{
				const double Mid = 0.5 * (Low + High);
				double Is = 0.0;
				for (size_t K = 0; K < Out.size(); ++K) if (Here[K] > 0.0) Is += Here[K] * Left(Worth[K], Mid);
				(Is > Coats ? Low : High) = Mid;
			}
			for (size_t K = From; K < To; ++K) Alphas[K] = High > 0.0 ? Out[K].Alpha * Left(Worth[K], High) : Out[K].Alpha;
		}
		size_t Kept = 0;
		for (size_t K = 0; K < Out.size(); ++K)
		{
			if (Alphas[K] < 0.002) continue;
			if (Kept != K) Out[Kept] = Out[K];
			Out[Kept++].Alpha = Alphas[K];
		}
		Out.resize(Kept);
	}

	void LayPall(const LandPall::Pall& P, double (*Ground)(const void*, double, double), const void* Of, const View& V, std::vector<Point>& Out)
	{
		Out.clear();
		constexpr size_t All = 4 * static_cast<size_t>(LandPall::Pall::Most) * static_cast<size_t>(Parts);
		Out.reserve(All);
		static thread_local std::vector<Card> Cards;
		PallCards(P, Ground, Of, V, Cards);
		for (const Card& C : Cards) Put(C, V, Out);
		while (Out.size() < All) Fold(V.X, V.Y, V.Z - 50.0, Out);
	}
}
