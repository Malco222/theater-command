#include "Battle/SeaGrand.h"

#include "Battle/SeaDayCore.h"
#include "Battle/ShipTurrets.h"

#include <algorithm>
#include <cmath>

namespace SeaGrand
{
	using SeaShow::Fx;
	using SeaShow::FxKind;

	namespace
	{
		constexpr double Pi = 3.14159265358979323846;
		/** Below this many degrees nobody sees it. */
		constexpr double Least = 0.02;
		constexpr int Most = 40;

		double Cube(double X) { return X * X * X; }
		/** 0 to 1 from a number, the same one every time. */
		double Dice(uint64_t N)
		{
			N = (N + 0x9E3779B97F4A7C15ULL) * 0xBF58476D1CE4E5B9ULL;
			N ^= N >> 27;
			N *= 0x94D049BB133111EBULL;
			N ^= N >> 31;
			return static_cast<double>(N >> 11) / 9007199254740992.0;
		}
	}

	double ChargeOf(const Fx& E)
	{
		// A 406 mm gun burns 300 kg of powder a round, and a gun's charge goes as the cube of its bore; most of that pushes the
		// shell, the rest is the blast. A shell carries about a fifteenth of it as its burst. What bursts in the water or inside
		// a hull gives the air a part of itself.
		const double Bore = Cube(std::max(E.Size, 0.0) / 406.0);
		switch (E.Kind)
		{
		case FxKind::Salvo: return E.What == "ss" || E.What == "mv" ? 60.0 * Bore : 150.0 * Bore; // (a gun's; her turrets, Hear)
		case FxKind::Splash: return 14.0 * Bore;
		case FxKind::ShellHit: return 60.0 * Bore;
		case FxKind::BombHit: return E.What == "torpedo" ? 180.0 : 130.0;
		case FxKind::NearMiss: return E.What == "bomb500" ? 110.0 : 60.0;
		case FxKind::TorpedoHit: return 220.0;
		case FxKind::ChargeBurst: return 40.0;
		case FxKind::Sink: return E.Size > 0.5 || E.What == "explode" ? 20000.0 : 0.0; // (her magazines)
		default: return 0.0;
		}
	}

	double KnockOf(double Charge, double Metres)
	{
		// (far off, a blast's pressure goes as the cube root of its charge over the distance; the ear and the hand take less and
		// less notice of more and more)
		if (Charge <= 0.0) return 0.0;
		return 3.9 * std::pow(std::cbrt(Charge) / std::max(Metres, 12.0), 0.62);
	}

	void Body::Hear(const std::vector<Fx>& Effects, double BattleT)
	{
		for (const Fx& E : Effects)
		{
			const double Charge = ChargeOf(E);
			if (Charge <= 0.0) continue;
			// (a warship's salvo is three or four turrets, one after another, two or three guns each)
			const bool bGuns = E.Kind == FxKind::Salvo && E.What != "ss" && E.What != "mv";
			const int Turrets = bGuns ? E.What == "bb" ? 4 : 3 : 1;
			const double Apart = bGuns ? ShipTurrets::RippleOf(E.What == "bb", E.What == "dd") : 0.0;
			for (int K = 0; K < Turrets; ++K)
			{
				Blow B;
				B.At = Vec{ E.At.X, E.At.Y, E.At.Z };
				B.T = BattleT + Apart * K;
				B.Charge = bGuns ? 2.5 * Charge : Charge;
				B.Seed = Dice(++Count_);
				B.Knock = KnockOf(B.Charge, (B.At - Stood).Length());
				if (static_cast<int>(Blows.size()) >= Most)
				{
					// (the one he feels least makes room, if this one is felt more)
					const auto Small = std::min_element(Blows.begin(), Blows.end(), [](const Blow& L, const Blow& R) { return L.Knock < R.Knock; });
					if (Small->Knock >= B.Knock) continue;
					*Small = B;
				}
				else Blows.push_back(B);
			}
		}
	}

	Jolt Body::Feel(const Vec& Eye, double BattleT, double RealDt, double Lens, double Strength)
	{
		const double Dt = std::isfinite(RealDt) ? std::clamp(RealDt, 0.0, 0.25) : 0.0;
		// (what a wide lens shows as a jolt would throw a long one's picture right out of the frame)
		const double Cap = 0.02 * std::clamp(Lens, 5.0, 90.0);
		Stood = Eye;
		Jolt Out;
		for (size_t K = 0; K < Blows.size();)
		{
			Blow& B = Blows[K];
			const double Longer = std::clamp(std::cbrt(B.Charge) / 8.0, 1.0, 2.4);
			if (B.Age < 0.0)
			{
				const double Far = (B.At - Eye).Length(), Late = BattleT - B.T - Far / Sound;
				B.Knock = KnockOf(B.Charge, Far);
				// (never felt: too weak from here; the battle went back; or a cut has put him nearer, past the moment it came by)
				if (B.Knock < Least || BattleT < B.T - 5.0 || Late > 0.6)
				{
					Blows.erase(Blows.begin() + static_cast<long>(K));
					continue;
				}
				if (Late < 0.0) { ++K; continue; }
				B.Age = 0.0;
			}
			else B.Age += Dt;
			if (B.Age > 3.0 * Longer)
			{
				Blows.erase(Blows.begin() + static_cast<long>(K));
				continue;
			}
			// A knock that is over at once, and the sway it leaves in the hands.
			const double T = B.Age, Hit = std::exp(-T / (0.11 * Longer)) * std::min(1.0, (T + 0.004) / 0.012), Sway = 0.42 * std::exp(-T / (0.5 * Longer)) * std::min(1.0, T / 0.08);
			const double A = B.Seed * 2.0 * Pi, W = 2.0 * Pi * (8.0 + 2.5 * B.Seed) / std::sqrt(Longer), V = 2.0 * Pi * (1.5 + 0.7 * B.Seed) / std::sqrt(Longer);
			Out.Pitch += B.Knock * (Hit * std::cos(W * T + 0.3) + Sway * std::sin(V * T));
			Out.Yaw += 0.55 * B.Knock * (Hit * std::sin(0.83 * W * T + A) + Sway * std::sin(0.8 * V * T + 2.0 * A));
			Out.Roll += 0.6 * B.Knock * (Hit * std::sin(0.71 * W * T + 3.0 * A) + Sway * std::sin(0.7 * V * T + A));
			++K;
		}
		auto Held = [Cap](double X) { return Cap * std::tanh(X / Cap); };
		// (and he breathes: no picture taken at sea stands quite still; the battle held, it does)
		if (BattleT > LastT) Breath += Dt;
		LastT = BattleT;
		const double Alive = 0.0011 * std::clamp(Lens, 5.0, 90.0);
		Out.Pitch = Strength * (Held(Out.Pitch) + Alive * (std::sin(1.9 * Breath) + 0.5 * std::sin(3.3 * Breath + 1.0)));
		Out.Yaw = Strength * (Held(Out.Yaw) + Alive * (std::sin(1.3 * Breath + 2.0) + 0.5 * std::sin(2.9 * Breath)));
		Out.Roll = Strength * std::clamp(Out.Roll, -1.0, 1.0);
		return Out;
	}

	void Body::Still()
	{
		Blows.clear();
	}

	double KeyOf(double SunUp)
	{
		return 1.0 + 0.35 * std::clamp((12.0 - SunUp) / 6.0, 0.0, 1.0);
	}

	double FillOf(double SunUp)
	{
		return 1.0 + 0.6 * std::clamp((24.0 - SunUp) / 14.0, 0.0, 1.0);
	}

	double HourOf(uint64_t Seed, double Latitude, int Month0)
	{
		const double Which = Dice(Seed * 3 + 1), When = Dice(Seed * 3 + 2);
		const bool bEvening = Dice(Seed * 3 + 3) < 0.5;
		if (Which >= 0.6) return 8.0 + 8.0 * When;
		const double Wants = LeastSun + 1.0 + 9.0 * When;
		double Noon = 0.0, From = 0.0;
		SeaDay::SunAt(Latitude, Month0, 12.0, From, Noon);
		if (Noon <= Wants) return 12.0;
		// (from noon to midnight she only sinks: halved until the hour is found; the morning is the evening's mirror)
		double Lo = 12.0, Hi = 24.0;
		for (int K = 0; K < 40; ++K)
		{
			const double Mid = 0.5 * (Lo + Hi);
			double Up = 0.0;
			SeaDay::SunAt(Latitude, Month0, Mid, From, Up);
			(Up > Wants ? Lo : Hi) = Mid;
		}
		const double Hour = std::min(0.5 * (Lo + Hi), 19.0);
		return bEvening ? Hour : std::max(24.0 - Hour, 5.0);
	}
}
