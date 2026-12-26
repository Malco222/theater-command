#include "Battle/AirView.h"

#include <algorithm>
#include <cmath>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Pi = 3.14159265358979323846;
	/** The strategy camera's lens: 55 degrees across, on a picture 16 to 9. */
	constexpr double Lens = 27.5 * Pi / 180.0;

	double Round(double Degrees)
	{
		return Degrees - 360.0 * std::floor((Degrees + 180.0) / 360.0);
	}

	/** One angle's way from Shown to Want, never faster than Most, its speed eased: no step, no jerk, no swing past it. */
	void Ease(double& Shown, double& Vel, double Want, double Most, double Soon, double Real)
	{
		const double Off = Want - Shown;
		// (critically damped, its speed held)
		const double K = 2.0 / Soon;
		double Pull = K * K * Off - 2.0 * K * Vel;
		Pull = std::clamp(Pull, -Most / Soon * 1.5, Most / Soon * 1.5);
		Vel = std::clamp(Vel + Pull * Real, -Most, Most);
		Shown += Vel * Real;
	}

	/** So far from the middle, held under Most: as it is up to From, and on from there ever more slowly. */
	double Within(double At, double From, double Most)
	{
		const double Far = std::fabs(At);
		return Far <= From ? At : std::copysign(From + (Most - From) * std::tanh((Far - From) / (Most - From)), At);
	}
}

double AirView::Worth(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now, double Yaw, double Pitch)
{
	const double H = Yaw * Pi / 180.0, P = Pitch * Pi / 180.0, Half = std::tan(Lens);
	const Vec F(std::sin(H) * std::cos(P), std::cos(H) * std::cos(P), std::sin(P)), R(std::cos(H), -std::sin(H), 0.0);
	const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X), Eye = Now.Look - F * Now.Away;
	// (how much of a thing so far across is to be seen at this place: 0 out of the picture, or too small)
	const auto Seen = [&](const Vec& At, double Across) {
		const Vec D = At - Eye;
		const double Z = D.Dot(F);
		if (Z < 30.0) return 0.0;
		const double Edge = std::max(std::fabs(D.Dot(R)) / (Z * Half), std::fabs(D.Dot(U)) / (Z * Half * 9.0 / 16.0));
		const double Pixels = Across * 1920.0 / (2.0 * Half * Z);
		if (Edge >= 1.0 || Pixels <= LeastPixels) return 0.0;
		return std::sqrt(std::min(1.0, (Pixels - LeastPixels) / (FullPixels - LeastPixels))) * std::min(1.0, (1.0 - Edge) / 0.25);
	};
	double Sum = 0.0;
	for (const AirShow::PlaneOut& Q : Planes)
	{
		if (Q.bShown && !Q.bOnGround) Sum += Seen(Q.At, Q.Span > 1.0 ? Q.Span : 12.0) * (Q.bFalling ? 1.5 : Q.bFiring ? 1.25 : 1.0) * (Now.bBox && Q.bFighter && Q.Side != Now.Side ? FoeCounts : 1.0);
	}
	for (const Vec& At : Now.Ships) Sum += ShipCounts * Seen(At, ShipM);
	const double Z = Now.Sun.Dot(F);
	if (Z > 0.0 && std::fabs(Now.Sun.Dot(R)) < Z * Half && std::fabs(Now.Sun.Dot(U)) < Z * Half * 9.0 / 16.0) Sum *= SunCounts;
	if (Now.bBox) Sum *= 1.0 - LightCounts * Z;
	return Sum;
}

AirView::Turn AirView::Best(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now, double From, double Tilted, double Within, double Step, double& OutWorth)
{
	Turn Top;
	Top.Yaw = From;
	Top.Pitch = Tilted;
	OutWorth = Worth(Planes, Now, From, Tilted);
	for (double Off = -Within; Off <= Within + 1e-9; Off += Step)
	{
		for (const double Tilt : Tilts)
		{
			const double Got = Worth(Planes, Now, From + Off, Tilt) * (1.0 - TurnCost * std::fabs(Off));
			if (Got > OutWorth)
			{
				OutWorth = Got;
				Top.Yaw = From + Off;
				Top.Pitch = Tilt;
			}
		}
	}
	return Top;
}

std::vector<AirShow::PlaneOut> AirView::Soon(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now)
{
	const auto Goes = [](const AirShow::PlaneOut& Q) {
		const double H = Q.Heading * Pi / 180.0, P = Q.Pitch * Pi / 180.0;
		return Vec(std::sin(H) * std::cos(P), std::cos(H) * std::cos(P), std::sin(P)) * Q.Speed;
	};
	Vec With;
	int Many = 0;
	for (const AirShow::PlaneOut& Q : Planes)
	{
		if (Q.bShown && !Q.bOnGround && !Q.bFighter && !Q.bFalling && (Q.At - Now.Look).Length() < 600.0)
		{
			With += Goes(Q);
			++Many;
		}
	}
	With = With * (1.0 / std::max(1, Many));
	std::vector<AirShow::PlaneOut> Out;
	for (const AirShow::PlaneOut& Q : Planes)
	{
		if (!Q.bShown || Q.bOnGround || (Q.At - Now.Look).Length() > 4000.0) continue;
		for (const double After : SoonS)
		{
			Out.push_back(Q);
			Out.back().At += (Goes(Q) - With) * After;
			if (!Q.bFighter) break; // (they stay where they are among one another)
		}
	}
	return Out;
}

const AirView::Turn& AirView::Step(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now)
{
	const double Real = std::clamp(Now.Real, 0.0, 0.1);
	if (Now.bHand)
	{
		// (his way of looking from here on: what was laid over it he has taken into his own, the scene's part)
		Out = Want = Turn();
		VelYaw = VelPitch = BetterFor = 0.0;
		bHis = bHisBox = true;
		return Out;
	}
	if (Now.bCut)
	{
		bHis = bGoing = false;
	}
	const bool bBox = Now.Plane < 0 && Now.bBox && !bHisBox;
	if (Now.Plane < 0 && !bBox)
	{
		// (bombers, or nothing: his own way of looking, at once where the picture is cut and eased back where not)
		// (the short way back, however often it has gone round)
		Want = Turn();
		Out.Yaw = Round(Out.Yaw);
		bStarted = false;
		if (Now.bCut)
		{
			Out = Turn();
			VelYaw = VelPitch = 0.0;
		}
	}
	else if (!bHis && (Now.bCut || !bStarted))
	{
		double Got = 0.0;
		const std::vector<AirShow::PlaneOut> Ahead = bBox ? Soon(Planes, Now) : std::vector<AirShow::PlaneOut>();
		const std::vector<AirShow::PlaneOut>& Seen = bBox ? Ahead : Planes;
		Turn To = Best(Seen, Now, Now.Yaw + Out.Yaw, Now.Pitch + Out.Pitch, 180.0, Apart, Got);
		if (bBox && Got < BoxBetter * Worth(Seen, Now, Now.Yaw, Now.Pitch))
		{
			To.Yaw = Now.Yaw;
			To.Pitch = Now.Pitch;
		}
		Want.Yaw = Round(To.Yaw - Now.Yaw);
		Want.Pitch = To.Pitch - Now.Pitch;
		if (Now.bCut)
		{
			Out = Want;
			VelYaw = VelPitch = 0.0;
		}
		else
		{
			Want.Yaw = Out.Yaw + Round(Want.Yaw - Out.Yaw);
			bGoing = true;
		}
		bStarted = true;
		Since = BetterFor = Stood = 0.0;
	}
	else if (!bHis && !bBox)
	{
		Since += Real;
		Stood += Real;
		if (Since >= LookS)
		{
			// (from the way it looks, or on its way round from the one it goes to)
			bGoing = bGoing && std::fabs(Want.Yaw - Out.Yaw) > 2.0;
			const Turn& Has = bGoing ? Want : Out;
			const double Yaw = Now.Yaw + Has.Yaw, Pitch = Now.Pitch + Has.Pitch, Here = Worth(Planes, Now, Yaw, Pitch);
			const bool bBare = Here < Bare;
			double Got = 0.0;
			const Turn To = Best(Planes, Now, Yaw, Pitch, 180.0, Apart, Got);
			BetterFor = Got > Here * Better + 0.5 ? BetterFor + Since : 0.0;
			Since = 0.0;
			if (BetterFor >= (bBare ? BareBetterS : BetterS) && Stood >= (bBare ? BareStayS : StayS))
			{
				Want.Yaw = Out.Yaw + Round(To.Yaw - Now.Yaw - Out.Yaw);
				Want.Pitch = To.Pitch - Now.Pitch;
				BetterFor = Stood = 0.0;
				bGoing = true;
				++Rounds;
			}
			else if (!bGoing)
			{
				const Turn Near = Best(Planes, Now, Yaw, Pitch, DriftWide, 0.5 * Apart, Got);
				if (Got > Here * DriftBetter)
				{
					Want.Yaw = Near.Yaw - Now.Yaw;
					Want.Pitch = Near.Pitch - Now.Pitch;
				}
			}
		}
	}
	const double Most = bGoing || Now.Plane < 0 ? TurnMost : DriftMost;
	Ease(Out.Yaw, VelYaw, Want.Yaw, Most, TurnEase, Real);
	Ease(Out.Pitch, VelPitch, Want.Pitch, 0.5 * Most, TurnEase, Real);
	return Out;
}

const Vec& AirView::Keep(const std::vector<AirShow::PlaneOut>& Planes, const Told& Now)
{
	const double H = Now.Yaw * Pi / 180.0, P = Now.Pitch * Pi / 180.0, Half = std::tan(Lens), Tall = Half * 9.0 / 16.0;
	const Vec F(std::sin(H) * std::cos(P), std::cos(H) * std::cos(P), std::sin(P)), R(std::cos(H), -std::sin(H), 0.0);
	const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X);
	Vec Asked;
	for (const AirShow::PlaneOut& Q : Planes)
	{
		if (Now.Plane < 0 || Q.Key != Now.Plane || !Q.bShown || Q.bFalling || Q.bOnGround) continue;
		const Vec D = Q.At - (Now.Look - F * Now.Away);
		// (one that passes close by the eye, or behind it, as from a third of the way off)
		const double Z = std::max(D.Dot(F), 0.35 * Now.Away), X = D.Dot(R) / (Z * Half), Y = D.Dot(U) / (Z * Tall);
		Asked = R * ((X - Within(X, KeepFrom, KeepAcross)) * Z * Half) + U * ((Y - Within(Y, KeepFrom, KeepUp)) * Z * Tall);
		break;
	}
	if (Now.bCut)
	{
		Moved = Asked;
		MovedVel = Vec();
		return Moved;
	}
	// (critically damped, never faster than KeepMost: on the step of the exact sum, so that a long frame never swings past)
	const double K = 2.0 / KeepS, T = std::max(Now.Real, 0.0), X = K * T, Share = 1.0 / (1.0 + X + 0.48 * X * X + 0.235 * X * X * X), Most = KeepMost * Now.Away * Half * KeepS;
	Vec Off = Moved - Asked;
	if (Off.Length() > Most) Off = Off * (Most / Off.Length());
	const Vec To = Moved - Off, Pull = (MovedVel + Off * K) * T;
	MovedVel = (MovedVel - Pull * K) * Share;
	Moved = To + (Off + Pull) * Share;
	return Moved;
}
