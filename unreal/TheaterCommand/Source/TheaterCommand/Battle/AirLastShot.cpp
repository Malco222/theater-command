#include "Battle/AirLastShot.h"

#include "Battle/AirRoam.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Deg = 3.14159265358979323846 / 180.0;

	/** 0 to 1 and still at both ends. */
	double Ease(double F)
	{
		F = std::clamp(F, 0.0, 1.0);
		return F * F * (3.0 - 2.0 * F);
	}

	Vec GoesOf(const AirShow::PlaneOut& P)
	{
		const double H = P.Heading * Deg, Up = P.Pitch * Deg;
		return Vec(std::sin(H) * std::cos(Up), std::cos(H) * std::cos(Up), std::sin(Up)) * P.Speed;
	}

	double SpanOf(const AirShow::PlaneOut& P)
	{
		return P.Span > 1.0 ? P.Span : 12.0;
	}

	bool Flies(const AirShow::PlaneOut& P)
	{
		return P.bShown && !P.bOnGround;
	}

	double GroundAt(const AirShow::Show& Show, const Vec& At)
	{
		return Show.Ground ? std::max(0.0, Show.Ground(At.X, At.Y)) : 0.0;
	}
}

AirLastShot::Vec AirLastShot::Stand(double T, double Span, double Near, double Hand, const Vec& Fore, const Vec& Right)
{
	const double E = Ease(T / DrawS), Drift = DriftMps * std::clamp(T - DrawS, 0.0, DriftS);
	const double Back = (BackFrom * Near + (BackTo - BackFrom * Near) * E) * Span + Drift;
	const double Side = (SideFrom * Near + (SideTo - SideFrom * Near) * E) * Span;
	const double Up = (UpFrom + (UpTo - UpFrom) * E) * Span + 0.12 * Drift;
	return Fore * -Back + Right * (Hand * Side) + Vec(0.0, 0.0, Up);
}

AirLastShot::Vec AirLastShot::Look(double T, const Vec& From, const Vec& Middle, double Hand)
{
	// (from her, somewhat off the picture's middle, to the middle of them all; then down, for them to stand over the card)
	const double E = Ease((T + 2.0) / (DrawS * 0.6)), Sinks = Ease((T - SinkFromS) / SinkS);
	const Vec ToHer = (-From).Unit(Vec(0.0, 1.0, 0.0)), ToAll = (Middle - From).Unit(ToHer);
	const double HeadA = std::atan2(ToHer.X, ToHer.Y), A = HeadA + Hand * ShiftDeg * Deg, B = std::atan2(ToAll.X, ToAll.Y);
	// (past square to her it is turned to less and less, for the middle of them may cross straight behind it, where left and right
	// change places in one frame)
	double Turn = std::remainder(B - A, 360.0 * Deg);
	Turn = std::copysign(std::min(std::fabs(Turn), 180.0 * Deg - std::fabs(Turn)), Turn);
	double Head = A + Turn * E;
	const double UpA = std::asin(std::clamp(ToHer.Z, -1.0, 1.0)), UpB = std::asin(std::clamp(ToAll.Z, -1.0, 1.0));
	double Up = UpA + (UpB - UpA) * E - SinkDeg * Deg * Sinks;
	// (and she in it all the while)
	const double Off = std::remainder(HeadA - Head, 360.0 * Deg);
	Head += Off - std::clamp(Off, -HerAcross * Deg, HerAcross * Deg);
	Up += UpA - Up - std::clamp(UpA - Up, -HerUnder * Deg, HerOver * Deg);
	return Vec(std::sin(Head) * std::cos(Up), std::cos(Head) * std::cos(Up), std::sin(Up));
}

bool AirLastShot::Begin(const AirShow::Show& Show, const Told& Now)
{
	bTried = true;
	// Whom it goes home with: his bombers, or his fighters, or the other side's (where none of the first are left, or no clear way
	// goes with them: in a cloud, say).
	struct Flier
	{
		const AirShow::PlaneOut* P = nullptr;
		Vec Goes;
	};
	std::vector<Flier> Left, Up;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		if (Flies(P))
		{
			Up.push_back({ &P, GoesOf(P) });
		}
	}
	for (int Whose = 0; Whose < 4 && !bOn; ++Whose)
	{
		Left.clear();
		for (const Flier& Of : Up)
		{
			const AirShow::PlaneOut& P = *Of.P;
			if (!P.bFalling && (P.Side == Now.Side) == (Whose < 2) && P.bFighter == (Whose % 2 == 1) && P.Speed > 20.0)
			{
				// (nor one whose squadron is down, or out of it: it is gone from the sky in a moment)
				const auto Group = Show.Groups().find(P.Group);
				if (Group != Show.Groups().end() && Group->second.Doing != AirShow::Act::Down)
				{
					Left.push_back(Of);
				}
			}
		}
		double Best = 0.0;
		for (const Flier& Of : Left)
		{
			const AirShow::PlaneOut* P = Of.P;
			const double S = SpanOf(*P);
			Vec Flown, All;
			double Many = 0.0;
			int About = 0;
			for (const Flier& Q : Left)
			{
				const Vec Off = Q.P->At - P->At;
				const double Far = Off.Length();
				if (Far < WithM)
				{
					const double Counts = 1.0 / (1.0 + (Far / MiddleM) * (Far / MiddleM));
					Flown += Q.Goes * Counts;
					All += Off * Counts;
					Many += Counts;
					About += Far < LoneM ? 1 : 0;
				}
			}
			Flown = Flown * (1.0 / Many); // (she is one of them)
			All = All * (1.0 / Many);
			if ((Of.Goes - Flown).Length() > StepMps)
			{
				continue;
			}
			const Vec Fore = Vec(Flown.X, Flown.Y, 0.0).Unit(Vec(0.0, 1.0, 0.0)), Right = Fore.Cross(Vec(0.0, 0.0, 1.0)).Unit(Vec(1.0, 0.0, 0.0));
			for (int K = 0; K < 4; ++K)
			{
				const double Side = K % 2 ? -1.0 : 1.0, Off = K < 2 ? 1.0 : FarFrom;
				double Worth = 0.0;
				for (const double T : { 0.5, 4.0, 10.0, 24.0 })
				{
					const Vec From = Stand(T, S, Off, Side, Fore, Right);
					Worth += (T < 20.0 ? 0.2 : 0.4) * AirRoam::Worth(Show, P->At + From, Flown, Look(T, From, All, Side), Lens, 0.0);
				}
				if (Worth < WorthLeast)
				{
					continue;
				}
				Worth *= P->bBurning ? BurningWorth : !P->DeadEngines.empty() ? HurtWorth : P->Struck > 0 ? StruckWorth : 1.0;
				Worth *= About < 2 && Left.size() > 1 ? LoneWorth : 1.0;
				Worth *= Now.Sun.Length() > 0.5 && (Now.Sun.Dot(Right) * Side > 0.0) ? SunWorth : 1.0;
				if (Worth <= Best)
				{
					continue;
				}
				// (its whole way clear of everybody, of the ground and of the cloud, each flying on as they fly now)
				bool bClear = true;
				for (double T = 0.0; T <= DrawS + 4.0 && bClear; T += 0.5)
				{
					const double Air = T * Now.Pace;
					const Vec Eye = P->At + Flown * Air + Stand(T, S, Off, Side, Fore, Right);
					bClear = Eye.Z > GroundAt(Show, Eye) + LowM;
					const double Top = Show.CloudTop, Is = P->At.Z + Flown.Z * Air;
					bClear = bClear && (Top <= 0.0 || (Eye.Z > Top + DeckM && Is > Top) || (Eye.Z < Now.Base - DeckM && Is < Now.Base));
					for (const Flier& Q : Up)
					{
						if (!bClear)
						{
							break;
						}
						bClear = (Q.P->At + Q.Goes * Air - Eye).Length() > std::max(ClearM, ClearSpans * SpanOf(*Q.P));
					}
				}
				if (bClear)
				{
					Best = Worth;
					bOn = true;
					Plane = P->Key;
					Span = S;
					Hand = Side;
					Near = Off;
					At = P->At;
					Goes = Flown;
					Middle = All;
				}
			}
		}
	}
	if (bOn)
	{
		Shown = 0.0;
		Lay(Show, Now);
		Out.bCut = true;
	}
	return bOn;
}

void AirLastShot::Watch(const AirShow::Show& Show, const Told& Now)
{
	if (!bOn)
	{
		return;
	}
	Shown += Now.Real;
	// (with her as she flies, the small ways she rocks and slides left out; where she goes down after all, on with the others)
	const double Air = Now.Real * Now.Pace;
	At += Goes * Air;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		if (P.Key == Plane && Flies(P) && !P.bFalling)
		{
			At += (P.At - At) * (1.0 - std::exp(-Now.Real / 1.5));
			Goes += (GoesOf(P) - Goes) * (1.0 - std::exp(-Now.Real / 3.0));
		}
	}
	Lay(Show, Now);
	Out.bCut = false;
}

AirLastShot::Vec AirLastShot::Room(const AirShow::Show& Show, const Vec& Eye) const
{
	Vec Sum;
	for (const AirShow::PlaneOut& P : Show.Planes())
	{
		if (!Flies(P))
		{
			continue;
		}
		// (where the two are nearest one another in the next moments)
		const double Want = RoomTimes * std::max(ClearM, ClearSpans * SpanOf(P));
		const Vec Off = Eye - P.At, By = Goes - GoesOf(P);
		const double Fast = By.Dot(By), When = Fast > 1.0 ? std::clamp(-Off.Dot(By) / Fast, 0.0, RoomAheadS) : 0.0;
		const Vec Then = Off + By * When;
		const double Far = Then.Length();
		if (Far < Want)
		{
			Sum += Then.Unit(Vec(0.0, 0.0, 1.0)) * (Want - Far);
		}
	}
	return Sum;
}

void AirLastShot::Lay(const AirShow::Show& Show, const Told& Now)
{
	const Vec Fore = Vec(Goes.X, Goes.Y, 0.0).Unit(Vec(0.0, 1.0, 0.0)), Right = Fore.Cross(Vec(0.0, 0.0, 1.0)).Unit(Vec(1.0, 0.0, 0.0));
	Vec From = Stand(Shown, Span, Near, Hand, Fore, Right);
	const Vec Makes = Room(Show, At + From);
	Aside = Shown > 0.0 ? Aside + (Makes - Aside) * (1.0 - std::exp(-Now.Real / RoomInS)) : Makes; // (at the cut it stands clear of them already)
	From += Aside;
	Out.What = AirDesk::BombEye::Part::Fall;
	Out.Plane = Plane;
	Out.Eye = At + From;
	if (Show.CloudTop > 0.0 && At.Z > Show.CloudTop)
	{
		Out.Eye.Z = std::max(Out.Eye.Z, Show.CloudTop + DeckM);
	}
	else if (Show.CloudTop > 0.0 && At.Z < Now.Base)
	{
		Out.Eye.Z = std::min(Out.Eye.Z, Now.Base - DeckM);
	}
	Out.Look = Out.Eye + Look(Shown, From, Middle, Hand) * 1000.0;
	Out.Lens = Lens;
	Out.OverGround = LowM;
	Out.Stops = 0.0;
}

void AirLastShot::GiveUp()
{
	bOn = false;
	Out = AirDesk::BombEye::Shot();
}
