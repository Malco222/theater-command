#include "Battle/AirRough.h"

#include <algorithm>
#include <cmath>

namespace
{
	using Vec = AirShow::Vec;
	constexpr double Pi = 3.14159265358979323846, Deg = Pi / 180.0;

	/** The rising and sinking air: swells of so many metres from crest to crest, each lying its own way of the compass, lifting
	 * a heavy bomber so many metres. They stand in the air; the aircraft fly through them. */
	struct Swell
	{
		double Long, Way, Lift;
	};
	constexpr Swell Swells[] = { { 940.0, 12.0, 0.90 }, { 560.0, 71.0, 0.52 }, { 330.0, -38.0, 0.30 }, { 175.0, 118.0, 0.10 }, { 78.0, 33.0, 0.03 } };
	/** How much more of the air's slope from wing to wing she rolls by than lies in it: she is carried up one wing first, and
	 * goes on past it until her pilot has her. */
	constexpr double RollOf = 3.6;

	double Smooth(double X)
	{
		X = std::clamp(X, 0.0, 1.0);
		return X * X * (3.0 - 2.0 * X);
	}

	/** An aircraft's own number between 0 and 1, the same every frame. */
	double Own(int Key, int Nth)
	{
		const double X = std::sin(Key * 12.9898 + Nth * 78.233) * 43758.5453;
		return X - std::floor(X);
	}

	/** Two slow swings that never fall in step: -1 to 1. */
	double Swing(double T, double Every, int Key, int Nth)
	{
		const double Round = 2.0 * Pi * T / (Every * (0.8 + 0.4 * Own(Key, Nth)));
		return 0.65 * std::sin(Round + 2.0 * Pi * Own(Key, Nth + 1)) + 0.35 * std::sin(1.73 * Round + 2.0 * Pi * Own(Key, Nth + 2));
	}

	/** Out within half a second and back in some three: 1 at the most, soon after Out; nothing at the burst and long after it.
	 * It starts and ends its way out at rest: a heavy bomber is shoved, she does not leap. */
	double Pushed(double T, double Out)
	{
		return T <= 0.0 ? 0.0 : 1.39 * Smooth(T / Out) * std::exp(-T / 1.6);
	}
	/** The same of a wing, which swings back past level once and a little: 1 at the most. */
	double Tipped(double T)
	{
		return T <= 0.0 ? 0.0 : 1.88 * (1.0 - std::exp(-T / 0.12)) * std::exp(-T / 1.1) * std::sin(2.0 * Pi * T / 3.2);
	}

	void Ways(const AirShow::PlaneOut& P, Vec& F, Vec& R, Vec& U)
	{
		// (as the flight core places a point on her: AirShow::Show::Local)
		const double H = P.Heading * Deg, G = P.Pitch * Deg, B = P.Bank * Deg;
		F = Vec(std::sin(H) * std::cos(G), std::cos(H) * std::cos(G), std::sin(G));
		const Vec R0(std::cos(H), -std::sin(H), 0.0), U0 = R0.Cross(F);
		R = R0 * std::cos(B) - U0 * std::sin(B);
		U = U0 * std::cos(B) + R0 * std::sin(B);
	}
}

void AirRough::Throw(const Vec& At, double Reach, double Most, const std::vector<AirShow::PlaneOut>& Planes, double AirT, int But)
{
	for (const AirShow::PlaneOut& P : Planes)
	{
		if (P.Key == But || !P.bShown || P.bFalling || P.bOnGround) continue;
		const Vec Off = P.At - At;
		const double Far = std::sqrt(Off.Dot(Off));
		if (Far >= Reach) continue;
		const auto Its = Riders.find(P.Key);
		if (Its == Riders.end()) continue;
		// (full within a sixth of the reach, and falling away fast)
		const double Hard = std::pow(std::clamp((Reach - Far) / (Reach * 5.0 / 6.0), 0.0, 1.0), 1.25) * Most * (P.bFighter ? 1.15 : 1.0);
		if (Hard < 0.05) continue;
		const Vec Way = Far > 0.5 ? Off * (1.0 / Far) : Vec(0.0, 0.0, 1.0);
		const Rider& Rode = Its->second;
		Kick K;
		K.At = AirT;
		K.Ahead = 0.4 * ThrowMost * Hard * Way.Dot(Rode.F);
		K.Right = ThrowMost * Hard * Way.Dot(Rode.R);
		K.Up = ThrowMost * Hard * Way.Dot(Rode.U);
		// (the wing toward it: up where it burst below, down where above; one level with her tips her away from it, one
		// right under her whichever way she was leaning)
		const double Side = -Way.Dot(Rode.R), Below = Way.Dot(Rode.U), Lean = Own(P.Key, static_cast<int>(AirT * 3.0)) < 0.5 ? -1.0 : 1.0;
		K.Bank = -TipMost * Hard * std::clamp(1.6 * Side * Below + 0.5 * Side + 0.35 * Lean * Below * Below, -1.0, 1.0);
		K.Pitch = 0.35 * TipMost * Hard * std::clamp(-Way.Dot(Rode.F) * Below * 1.6, -1.0, 1.0);
		std::vector<Kick>& Kicks = Its->second.Kicks;
		if (Kicks.size() >= 6) Kicks.erase(Kicks.begin());
		Kicks.push_back(K);
		++Throws;
	}
}

void AirRough::Step(const std::vector<AirShow::PlaneOut>& Planes, const std::vector<AirShow::Fx>& Effects, double AirT, const std::function<double(double, double)>& Ground)
{
	// (a replay's clock run back: afresh)
	if (Was < 0.0 || AirT < Was - 0.5)
	{
		Riders.clear();
		Was = AirT;
	}
	const double Dt = std::clamp(AirT - Was, 0.0, 1.0);
	Was = AirT;
	for (const AirShow::PlaneOut& P : Planes)
	{
		Rider& Rode = Riders[P.Key];
		Rode.Seen = AirT;
		Rode.At = P.At;
		Ways(P, Rode.F, Rode.R, Rode.U);
	}
	for (const AirShow::Fx& E : Effects)
	{
		// (a light shell is a puff to her)
		if (E.Kind == AirShow::FxKind::Flak && E.What != "light") Throw(E.At, BurstReach, E.What == "medium" ? 0.5 : 1.0, Planes, AirT, -1);
		else if (E.Kind == AirShow::FxKind::Blast) Throw(E.At, BlastReach, 1.0, Planes, AirT, E.Key);
	}
	for (const AirShow::PlaneOut& P : Planes)
	{
		Rider& Rode = Riders[P.Key];
		const bool bUp = P.bShown && !P.bFalling && !P.bOnGround;
		const double Over = P.At.Z - (Ground ? Ground(P.At.X, P.At.Y) : 0.0);
		// (hauled round hard she is flown, not carried: a third of it)
		const double Hard = 1.0 - 0.67 * Smooth((std::max(std::fabs(P.Bank), 1.6 * std::fabs(P.Pitch)) - 20.0) / 25.0);
		// (and on her bomb run she is held steady for the sight)
		const double Want = bUp ? Smooth((Over - LowNone) / (LowAll - LowNone)) * Hard * (1.0 - 0.5 * std::clamp(P.Bay, 0.0, 1.0)) : 0.0;
		Rode.Share += (Want - Rode.Share) * (1.0 - std::exp(-Dt / 0.9));
		Rock R;
		if (Rode.Share < 1e-4)
		{
			Rode.Kicks.clear();
			Rode.Now = R;
			continue;
		}
		// The gusts, rougher about the clouds' tops than high over them.
		const double High = Top > 0.0 ? P.At.Z - Top : 2500.0;
		const double Rougher = 1.25 - 0.5 * Smooth((High - 500.0) / 3500.0), Light = P.bFighter ? 0.55 : 1.0;
		double Lift = 0.0, Along = 0.0, Across = 0.0;
		for (const Swell& S : Swells)
		{
			const double K = 2.0 * Pi / S.Long, Kx = K * std::sin(S.Way * Deg), Ky = K * std::cos(S.Way * Deg);
			// (its own phase a height, a thousand metres to a turn, so that two layers are not lifted as one)
			const double Now = Kx * P.At.X + Ky * P.At.Y + P.At.Z * 2.0 * Pi / 1000.0 + S.Way;
			const double Slope = S.Lift * std::cos(Now);
			Lift += S.Lift * std::sin(Now);
			Along += Slope * (Kx * Rode.F.X + Ky * Rode.F.Y);
			Across += Slope * (Kx * Rode.R.X + Ky * Rode.R.Y);
		}
		R.Up = HeaveMost * std::tanh(Lift * Rougher / HeaveMost) * Light;
		R.Pitch = std::atan(Along * Rougher) / Deg;
		// (the air rising to her right lifts that wing)
		R.Bank = -std::atan(Across * Rougher * RollOf) / Deg;
		// Her pilot at his wheel.
		const double Hands = P.bFighter ? 0.5 : 1.0;
		R.Ahead = DriftMost * Hands * Swing(AirT, 17.0, P.Key, 1);
		R.Right = 0.75 * DriftMost * Hands * Swing(AirT, 12.0, P.Key, 4);
		R.Bank += 1.5 * Swing(AirT, P.bFighter ? 3.5 : 5.5, P.Key, 7);
		R.Yaw = 0.45 * Hands * Swing(AirT, 7.0, P.Key, 10);
		R.Bank = std::clamp(R.Bank, -RollMost, RollMost);
		// The bursts.
		for (const Kick& K : Rode.Kicks)
		{
			const double T = AirT - K.At, Out = Pushed(T, ThrowS), Tip = Tipped(T);
			R.Ahead += K.Ahead * Out;
			R.Right += K.Right * Out;
			R.Up += K.Up * Out;
			R.Bank += K.Bank * Tip;
			R.Pitch += K.Pitch * Tip;
		}
		Rode.Kicks.erase(std::remove_if(Rode.Kicks.begin(), Rode.Kicks.end(), [AirT](const Kick& K) { return AirT - K.At > 9.0; }), Rode.Kicks.end());
		const double Off = std::sqrt(R.Ahead * R.Ahead + R.Right * R.Right + R.Up * R.Up);
		// (never farther than OffMost, and no corner where it gets there)
		const double Held = Off > 1e-6 ? OffMost * std::tanh(Off / OffMost) / Off * Rode.Share : 0.0;
		R.Ahead *= Held;
		R.Right *= Held;
		R.Up *= Held;
		R.Bank = BankMost * std::tanh(R.Bank / BankMost) * Rode.Share;
		R.Pitch *= Rode.Share;
		R.Yaw *= Rode.Share;
		Rode.Now = R;
	}
	for (auto It = Riders.begin(); It != Riders.end();) It = AirT - It->second.Seen > 1.0 ? Riders.erase(It) : std::next(It);
}

const AirRough::Rock* AirRough::Of(int Key) const
{
	const auto Its = Riders.find(Key);
	return Its == Riders.end() || Its->second.Share < 1e-4 ? nullptr : &Its->second.Now;
}

AirRough::Pose AirRough::Laid(const AirShow::PlaneOut& P) const
{
	Pose As{ P.At, P.Heading, P.Pitch, P.Bank };
	const Rock* const R = Of(P.Key);
	if (!R) return As;
	Vec F, Right, Up;
	Ways(P, F, Right, Up);
	As.At = P.At + F * R->Ahead + Right * R->Right + Up * R->Up;
	As.Heading += R->Yaw;
	As.Pitch += R->Pitch;
	As.Bank += R->Bank;
	return As;
}

Vec AirRough::Carry(const AirShow::Fx& E) const
{
	int Key = -1;
	switch (E.Kind)
	{
	case AirShow::FxKind::Gun:
		// (an aircraft's gun: her key times 64 and its number; the troops' and the ships' streams are above them all)
		if (E.Key >= 0 && E.Key < AirShow::MarkGunBase) Key = E.Key / 64;
		break;
	case AirShow::FxKind::Hit:
		if (E.Key > 0 && E.Text != "ground" && E.Text != "water") Key = E.Key;
		break;
	case AirShow::FxKind::TrailStart:
	case AirShow::FxKind::TrailMove:
		if (E.Key > 0 && E.Text != "piece") Key = E.Key / 8;
		break;
	default:
		break;
	}
	const auto Its = Key >= 0 ? Riders.find(Key) : Riders.end();
	if (Its == Riders.end() || Its->second.Share < 1e-4) return E.At;
	// (its place on her, and that place on her as she is drawn)
	const Rider& Rode = Its->second;
	const Vec Off = E.At - Rode.At;
	// (a piece torn off her leaves its own trail, under one of her numbers: not hers once it is away)
	if (Off.Dot(Off) > 60.0 * 60.0) return E.At;
	const double X = Off.Dot(Rode.F), Y = Off.Dot(Rode.R), Z = Off.Dot(Rode.U);
	const double B = Rode.Now.Bank * Deg, G = Rode.Now.Pitch * Deg, W = Rode.Now.Yaw * Deg;
	// (small angles: turned about her nose, then her wings, then upright)
	const double Y1 = Y * std::cos(B) + Z * std::sin(B), Z1 = Z * std::cos(B) - Y * std::sin(B);
	const double X2 = X * std::cos(G) - Z1 * std::sin(G), Z2 = Z1 * std::cos(G) + X * std::sin(G);
	const double X3 = X2 * std::cos(W) - Y1 * std::sin(W), Y3 = Y1 * std::cos(W) + X2 * std::sin(W);
	return Rode.At + Rode.F * (X3 + Rode.Now.Ahead) + Rode.R * (Y3 + Rode.Now.Right) + Rode.U * (Z2 + Rode.Now.Up);
}
