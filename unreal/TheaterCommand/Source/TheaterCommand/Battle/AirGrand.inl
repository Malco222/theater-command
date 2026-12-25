// The big shots of an air battle (AIR-SCENE.md item 183): what Battle/AirGrand.h says of them. Read by Battle/AirDesk.cpp, whose
// opening they are, and so wherever that is.

#include "Battle/AirGrand.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace AirGrand
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;
		double Len(const Vec& V) { return std::sqrt(V.Dot(V)); }
		Vec Unit(const Vec& V, const Vec& Else)
		{
			const double L = Len(V);
			return L > 1e-9 && std::isfinite(L) ? V * (1.0 / L) : Else;
		}
		Vec Mix(const Vec& A, const Vec& B, double T) { return A + (B - A) * T; }
		/** From rest to rest, its pull gentle at both ends. */
		double Ease(double T)
		{
			T = std::clamp(T, 0.0, 1.0);
			return T * T * T * (T * (T * 6.0 - 15.0) + 10.0);
		}
		const Vec Up(0.0, 0.0, 1.0);
		/** The end of the pull-out: from the raid's middle, ahead of it, to the side and over it. */
		constexpr double OutAhead = 0.90, OutUp = 0.34;
		/** Where the raid lies in that picture, as shares of its half height and half width: its foot, its head, its sides. */
		constexpr double FootAt = 0.80, HeadAt = 0.42, WideMost = 0.74;
		/** The second shot's eye, metres under the lowest of them. */
		constexpr double UnderBy = 185.0, UnderWide = 0.24;
		/** The start: from her middle, metres for a span of 31.6. */
		constexpr double NearAhead = 21.0, NearSide = 15.0, NearUp = 3.4;
	}

	bool Opening::Shown(const AirShow::PlaneOut& P) const
	{
		return !P.bFighter && P.bShown && !P.bFalling && !P.bOnGround && std::find(Groups.begin(), Groups.end(), P.Group) != Groups.end();
	}

	Opening::Crowd Opening::Of(const std::vector<AirShow::PlaneOut>& Planes) const
	{
		Crowd C;
		Vec Way;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (!Shown(P)) continue;
			C.At.push_back(P.At);
			C.Mid = C.Mid + P.At;
			if (P.Group == Groups.front())
			{
				C.Lead.push_back(P.At);
				C.LeadMid = C.LeadMid + P.At;
			}
			const double H = P.Heading * Pi / 180.0;
			Way = Way + Vec(std::sin(H), std::cos(H), 0.0);
			if (P.Key == Star)
			{
				C.StarAt = P.At;
				C.bStar = true;
			}
		}
		if (C.At.empty()) return C;
		C.Mid = C.Mid * (1.0 / static_cast<double>(C.At.size()));
		if (C.Lead.empty()) // (its biggest group gone: those left)
		{
			C.Lead = C.At;
			C.LeadMid = C.Mid;
		}
		else C.LeadMid = C.LeadMid * (1.0 / static_cast<double>(C.Lead.size()));
		C.Ahead = Unit(Way, Vec(0.0, 1.0, 0.0));
		C.Right = Vec(C.Ahead.Y, -C.Ahead.X, 0.0);
		return C;
	}

	bool Opening::Begin(const std::vector<AirShow::PlaneOut>& Planes, int Raid, const Vec& InSun, double InCloudTop)
	{
		Star = -1;
		Sun = InSun;
		CloudTop = InCloudTop;
		Out = 0.0;
		bLast = bSkyEye = false;
		Groups.assign(1, Raid);
		Crowd C = Of(Planes);
		if (C.At.size() < 3) return false;
		// (the raid's other bombers, where they fly beside its biggest group: all of it in one picture)
		std::map<int, std::pair<Vec, int>> Others;
		int Flag = -1;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (P.Group == Raid) Flag = P.Side;
		}
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (P.Group == Raid || P.Side != Flag || P.bFighter || !P.bShown || P.bFalling || P.bOnGround) continue;
			auto& Sum = Others[P.Group];
			Sum.first = Sum.first + P.At;
			Sum.second += 1;
		}
		for (const auto& Other : Others)
		{
			const Vec D = Other.second.first * (1.0 / Other.second.second) - C.Mid;
			if (std::hypot(D.X, D.Y) <= Beside && std::fabs(D.Z) <= BesideUp) Groups.push_back(Other.first);
		}
		if (Groups.size() > 1) C = Of(Planes);
		// It starts on the side of the raid the sun is on, so that her near side is lit, and ends ahead of the raid where the
		// light comes across it (some 65 degrees from the eye's own way): from straight behind the eye it is flat, and her
		// round sides and the trails' are modelled by it.
		Side = C.Right.Dot(Sun) >= 0.0 ? 1.0 : -1.0;
		const double SunAt = std::atan2(C.Right.Dot(Sun), C.Ahead.Dot(Sun));
		double Best = 1e18;
		for (int K = -34; K <= 34; K += 2)
		{
			const double A = K * Pi / 180.0, Off = std::fabs(std::remainder(A - SunAt, 2.0 * Pi)) * 180.0 / Pi;
			const double Cost = std::fabs(Off - 65.0) + (std::abs(K) < 14 ? 0.6 * (14 - std::abs(K)) : 0.0);
			if (Cost < Best)
			{
				Best = Cost;
				EndAcross = std::tan(A) * OutAhead;
			}
		}
		// She it starts beside: well out on that side and well forward, with the raid behind her.
		Best = -1e18;
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (P.Group != Raid || !Shown(P)) continue;
			const Vec D = P.At - C.Mid;
			double Score = D.Dot(C.Right) * Side + 0.9 * D.Dot(C.Ahead) + 0.35 * D.Z;
			// (nobody in the way of the eye's first place or of its way out)
			for (const Vec& Q : C.At)
			{
				const Vec E = Q - P.At;
				const double A = E.Dot(C.Ahead), R = E.Dot(C.Right) * Side;
				if (Len(E) > 1.0 && A > -5.0 && A < 220.0 && R > -20.0 && R < 170.0 && std::fabs(E.Z) < 75.0) Score -= 400.0;
			}
			if (Score > Best)
			{
				Best = Score;
				Star = P.Key;
				Span = P.Span > 1.0 ? P.Span : 30.0;
			}
		}
		return Star >= 0;
	}

	Shot Opening::At(double T, const std::vector<AirShow::PlaneOut>& Planes, double Aspect)
	{
		Shot S;
		if (Star < 0 || T < 0.0 || T >= Long()) return S;
		Crowd C = Of(Planes);
		if (C.At.empty())
		{
			if (!bLast) return S;
			C = Last;
		}
		// (she shot down as it starts: her place in the raid as it was)
		if (!C.bStar) C.StarAt = bLast ? C.Mid + (Last.StarAt - Last.Mid) : C.Mid;
		Last = C;
		bLast = true;
		if (T < ArmadaLong)
		{
			S.Index = 0;
			S.Lens = 50.0;
			const double Tan = std::tan(S.Lens * Pi / 360.0), TanUp = Tan * Aspect;
			const Vec Way = Unit(C.Ahead * OutAhead + C.Right * EndAcross + Up * OutUp, Up);
			// The look that has the whole raid low in the picture and its trails, running away to the horizon, over it.
			const auto Framed = [&](const Vec& Eye, bool& bAll) {
				const Vec Flat = Unit(Vec(C.Mid.X - Eye.X, C.Mid.Y - Eye.Y, 0.0), C.Ahead * -1.0);
				double Low = 9.0, High = -9.0, Wide = 0.0;
				for (const Vec& P : C.At)
				{
					const Vec D = P - Eye;
					const double Off = std::max(D.Dot(Flat), 1.0);
					const double Rise = std::atan2(D.Z, Off), Half = 0.3 * Span / std::max(Len(D), 1.0);
					Low = std::min(Low, Rise - Half);
					High = std::max(High, Rise + Half);
					Wide = std::max(Wide, (std::fabs(D.Dot(Flat.Cross(Up))) + 0.6 * Span) / Off);
				}
				const double Tilt = Low + std::atan(FootAt * TanUp);
				bAll = Wide < WideMost * Tan && High < Tilt + std::atan(HeadAt * TanUp);
				return Flat * std::cos(Tilt) + Up * std::sin(Tilt);
			};
			if (Out <= 0.0)
			{
				// (only as far out as holds every one of them)
				bool bAll = false;
				for (Out = 180.0; Out < 6000.0 && !bAll; Out *= 1.04) Framed(C.Mid + Way * Out, bAll);
			}
			const double Size = Span / 31.6;
			const Vec Near = C.Ahead * (NearAhead * Size) + C.Right * (Side * NearSide * Size) + Up * (NearUp * Size);
			// (a slow slip forward past her nose while it holds, so that the eye is never nailed to her)
			const double Hold = std::min(T, HoldLong), K = Ease((T - 0.55 * HoldLong) / (ArmadaLong - 0.75 - 0.55 * HoldLong));
			const Vec From = C.StarAt + Near + C.Ahead * (1.1 * Hold);
			// (and it never quite stops: a slow drift on outward to the cut)
			const Vec To = C.Mid + Way * (Out * (1.0 + 0.012 * std::max(0.0, T - 0.7 * ArmadaLong)));
			// (its distance grows by the same share each second, as a crane's does to the eye: near her for long, then away)
			const double D0 = Len(Near), D1 = std::max(Out, 2.0 * D0), D = D0 * std::pow(D1 / D0, K);
			const double Share = (D - D0) / (D1 - D0), Arc = std::sin(Pi * std::pow(Share, 0.6));
			S.Eye = Mix(From, To, Share) + Up * (0.10 * Out * Arc);
			const Vec LookNear = C.StarAt + C.Ahead * (2.5 * Size) + Up * (0.6 * Size);
			bool bAll = false;
			const Vec WayNear = Unit(LookNear - S.Eye, Up), WayFar = Framed(S.Eye, bAll);
			S.Look = S.Eye + Unit(Mix(WayNear, WayFar, Ease(K * 1.25 - 0.18)), WayFar) * 100.0;
			return S;
		}
		// From under them: the eye hangs in the air ahead and below, over the clouds, and the raid comes over it.
		S.Index = 1;
		S.Lens = 68.0;
		if (!bSkyEye)
		{
			double Low = 1e18, Front = -1e18, Port = 1e18, Board = -1e18;
			for (const Vec& P : C.Lead)
			{
				Low = std::min(Low, P.Z);
				Front = std::max(Front, (P - C.LeadMid).Dot(C.Ahead));
				Port = std::min(Port, (P - C.LeadMid).Dot(C.Right));
				Board = std::max(Board, (P - C.LeadMid).Dot(C.Right));
			}
			// (a formation spread wide, a carrier's squadrons, from farther down: more of it in the picture)
			const double Under = std::min(std::max(UnderBy * Span / 31.6, UnderWide * (Board - Port)), std::max(0.35 * (Low - CloudTop), 60.0));
			SkyEye = C.LeadMid + C.Ahead * (Front + 0.75 * Under) + C.Right * (-Side * 0.55 * Under);
			SkyEye.Z = Low - Under;
			bSkyEye = true;
		}
		S.Eye = SkyEye;
		const double Into = T - ArmadaLong;
		const Vec D = C.LeadMid - SkyEye;
		const Vec Flat = Unit(Vec(D.X, D.Y, 0.0), C.Ahead * -1.0);
		const double Tilt = std::atan2(D.Z, std::hypot(D.X, D.Y)) - 0.23 + 0.022 * Into;
		S.Look = S.Eye + (Flat * std::cos(Tilt) + Up * std::sin(Tilt)) * 100.0;
		return S;
	}
}
