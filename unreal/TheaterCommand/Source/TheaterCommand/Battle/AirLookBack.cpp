#include "Battle/AirLookBack.h"

#include <algorithm>
#include <cmath>

namespace
{
	using Vec = AirShow::Vec;

	double Long(const Vec& V)
	{
		return std::sqrt(V.Dot(V));
	}

	/** The middle of the fires alight, a quarter of a kilometre up: the lower part of their smoke. */
	bool FiresAt(const AirCityFire::City& City, double Air, Vec& OutAt)
	{
		Vec Sum;
		int N = 0;
		for (const AirCityFire::Fire& F : City.Fires())
		{
			if (F.LitAt <= Air)
			{
				Sum = Sum + Vec(F.X, F.Y, 0.0);
				++N;
			}
		}
		if (N < AirLookBack::FiresLeast)
		{
			return false;
		}
		OutAt = Sum * (1.0 / N) + Vec(0.0, 0.0, 250.0);
		return true;
	}
}

namespace
{
	/** The way from a bomber to the fires, and the picture's right and up about it. */
	struct Line
	{
		Vec Down, Right, Up;
		Line(const Vec& From, const Vec& To)
		{
			const Vec L = To - From;
			Down = L * (1.0 / std::max(1.0, Long(L)));
			const double Flat = std::max(1.0, std::hypot(L.X, L.Y));
			Right = Vec(L.Y / Flat, -L.X / Flat, 0.0);
			Up = Vec(Right.Y * Down.Z - Right.Z * Down.Y, Right.Z * Down.X - Right.X * Down.Z, Right.X * Down.Y - Right.Y * Down.X);
		}
	};

	Vec EyeBy(const Vec& Hers, const Vec& Fires, double Span, double Side)
	{
		const Line L(Hers, Fires);
		return Hers - L.Down * (AirLookBack::Beyond * Span) + L.Right * (Side * AirLookBack::Aside * Span) + L.Up * (AirLookBack::Above * Span);
	}

	/** How many of Them stand in the opening picture from Eye toward Fires; -1 where one is too near it. */
	int InPicture(const std::vector<const AirShow::PlaneOut*>& Them, const Vec& Eye, const Vec& Fires, double Span)
	{
		const Line L(Eye, Fires);
		const double Half = 0.95 * std::tan(0.5 * AirLookBack::LensFrom * 3.14159265358979323846 / 180.0);
		int N = 0;
		for (const AirShow::PlaneOut* P : Them)
		{
			const Vec D = P->At - Eye;
			if (Long(D) < AirLookBack::Clear * Span)
			{
				return -1;
			}
			const double Away = D.Dot(L.Down);
			N += Away > 0.0 && std::fabs(D.Dot(L.Right)) < Away * Half && std::fabs(D.Dot(L.Up)) < Away * Half * 9.0 / 16.0 ? 1 : 0;
		}
		return N;
	}
}

void AirLookBack::GiveUp()
{
	bOver = true;
	if (From >= 0.0 && Till < 0.0)
	{
		Till = LastAir;
	}
	Out = AirDesk::BombEye::Shot();
}

void AirLookBack::Watch(const AirShow::Show& Show, int MySide, const AirCityFire::City& City, const Told& Now)
{
	const double Air = Show.AirNow();
	const double Step = LastAir < 0.0 ? 0.0 : std::max(0.0, Air - LastAir);
	LastAir = Air;
	Out.bCut = false;
	if (bOver)
	{
		Out = AirDesk::BombEye::Shot();
		return;
	}
	const bool bWas = Plane >= 0;
	if (!bWas)
	{
		// (is it time: the fires' smoke high, his hand off the camera, nothing else on it)
		if (!Now.bFree || Now.QuietFor < QuietS || City.Fires().empty() || !FiresAt(City, Air, Fires)
			|| Air - City.Fires().front().LitAt < (Now.bHomeward ? SmokeLeastS : SmokeS))
		{
			return;
		}
		auto Level = [](const AirShow::Group& G) { return !G.bFighter && G.Strike != "dive" && G.Strike != "torpedo"; };
		bool bHis = false;
		for (const auto& [Id, G] : Show.Groups())
		{
			bHis = bHis || (Level(G) && G.Side == MySide);
		}
		// (the raid's foremost, those farthest from the city, so that the others lie between her and it)
		std::vector<const AirShow::PlaneOut*> Them;
		double Most = 0.0;
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			const auto G = Show.Groups().find(P.Group);
			if (P.bFighter || !P.bShown || P.bFalling || P.bOnGround || G == Show.Groups().end() || !Level(G->second) || (bHis && P.Side != MySide))
			{
				continue;
			}
			Them.push_back(&P);
			const double Far = std::hypot(P.At.X - Fires.X, P.At.Y - Fires.Y);
			Most = Far <= FarM ? std::max(Most, Far) : Most;
		}
		int Best = 0;
		double BestFar = 0.0;
		for (const AirShow::PlaneOut* P : Them)
		{
			const double Far = std::hypot(P->At.X - Fires.X, P->At.Y - Fires.Y);
			const double H = P->Heading * 3.14159265358979323846 / 180.0;
			const bool bAway = std::sin(H) * (P->At.X - Fires.X) + std::cos(H) * (P->At.Y - Fires.Y) > 0.0;
			if (!bAway || Far < NearM || Far > FarM || Far < Most - Foremost || (Now.Seen && !Now.Seen(P->At, Fires)))
			{
				continue;
			}
			const double Wide = std::max(LeastSpan, P->Span);
			for (const double Way : { 1.0, -1.0 })
			{
				const int N = InPicture(Them, EyeBy(P->At, Fires, Wide, Way), Fires, Wide);
				if (N > Best || (N == Best && N > 0 && Far > BestFar))
				{
					Best = N;
					BestFar = Far;
					Plane = P->Key;
					Span = Wide;
					Side = Way;
					At = P->At;
					Going = Vec(std::sin(H), std::cos(H), 0.0) * P->Speed;
				}
			}
		}
		if (Plane < 0)
		{
			return;
		}
		From = Air;
		Out.bCut = true;
	}
	else
	{
		Shown += std::max(0.0, Now.Real);
		if (Shown >= HoldS || !Now.bFree)
		{
			GiveUp();
			return;
		}
		// (her own way while she flies; shot down in the picture, the eye flies on as she was flying and she falls out of it)
		const AirShow::PlaneOut* Hers = nullptr;
		for (const AirShow::PlaneOut& P : Show.Planes())
		{
			if (P.Key == Plane && P.bShown && !P.bFalling && !P.bOnGround)
			{
				Hers = &P;
			}
		}
		if (Hers)
		{
			if (Step > 1e-6)
			{
				Going = (Hers->At - At) * (1.0 / Step);
			}
			At = Hers->At;
		}
		else
		{
			At = At + Going * Step;
		}
	}
	const double K = std::clamp(Shown / HoldS, 0.0, 1.0);
	Out.What = AirDesk::BombEye::Part::Fall;
	Out.Plane = Plane;
	Out.Eye = EyeBy(At, Fires, Span, Side);
	Out.Look = Fires;
	Out.Lens = LensFrom + (LensTo - LensFrom) * K * K * (3.0 - 2.0 * K);
}
