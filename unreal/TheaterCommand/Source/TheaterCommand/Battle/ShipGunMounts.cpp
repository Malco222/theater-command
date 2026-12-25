#include "Battle/ShipGunMounts.h"

#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>

namespace ShipGunMounts
{
	namespace
	{
		constexpr double Degrees = 180.0 / 3.14159265358979323846;
		/** The highest any of them is laid. */
		constexpr double MostLift = 82.0;
		/** A way round whose sill is higher is no way to point. */
		constexpr double Barred = 60.0;

		/** An angle as -180 to 180. */
		double Short(double Angle)
		{
			return std::remainder(Angle, 360.0);
		}

		/** How fast a mount is swung round and lifted, degrees a second: a man's shoulders on the 20 mm, handwheels on the 25 mm
		 * and the rest, a motor on the 40 mm. */
		struct Pace
		{
			double Train = 40.0, Lift = 30.0;
		};
		Pace PaceOf(const std::string& Kind)
		{
			return Kind == "oerlikon" ? Pace{ 85.0, 60.0 } : Kind == "bofors" ? Pace{ 32.0, 27.0 } : Kind == "type96" ? Pace{ 40.0, 28.0 } : Pace{ 48.0, 36.0 };
		}

		/** An angle brought toward another as a hand does it: gathering way, at its pace (Held: a share of it), and slowing before
		 * it gets there. */
		void Swing(double& Angle, double& Rate, double Left, double Pace, double Dt, double Held = 1.0)
		{
			const double Most = Pace * Held, Heave = Pace * 5.0 * Dt;
			const double Wish = std::clamp(Left * 7.0, -Most, Most);
			Rate += std::clamp(Wish - Rate, -Heave, Heave);
			const double Go = Rate * Dt;
			if (Go * Left > 0.0 && std::fabs(Go) >= std::fabs(Left) && std::fabs(Go - Left) <= Heave * Dt)
			{
				Angle += Left;
				Rate = Left / Dt;
				return;
			}
			Angle += Go;
		}

		/** The turn it is to take for a bearing: the nearest it can be laid to it. */
		double TurnFor(const Mount& Of, double Bearing)
		{
			const double Asked = Short(Bearing - Of.Bearing);
			if (Of.bRound || (Asked >= -Of.Port && Asked <= Of.Starboard))
			{
				return Asked;
			}
			return std::fabs(Short(Asked + Of.Port)) < std::fabs(Short(Asked - Of.Starboard)) ? -Of.Port : Of.Starboard;
		}

		double LeftToTurn(const Lay& It, const Mount& Of)
		{
			const double Goal = TurnFor(Of, It.WantBearing);
			return Of.bRound ? Short(Goal - It.Turn) : Goal - It.Turn; // (one that cannot go all the way round goes back the way it came)
		}

		bool ReadRuns(const LandJson::Json& From, uint32_t Points, Runs& Out)
		{
			for (const LandJson::Json& One : From.Items)
			{
				const double First = One.At(0).Num(-1.0), Many = One.At(1).Num(-1.0);
				if (First < 0.0 || Many < 1.0 || First + Many > static_cast<double>(Points))
				{
					return false;
				}
				Out.emplace_back(static_cast<uint32_t>(First), static_cast<uint32_t>(Many));
			}
			return true;
		}
	}

	bool Read(const std::string& Text, File& Out)
	{
		Out = File();
		LandJson::Json Told;
		std::string Error;
		if (!LandJson::Parse(Text, Told, Error) || !(Told["near"].Num() > 0.0))
		{
			return false;
		}
		File Read;
		Read.Near = static_cast<uint32_t>(Told["near"].Num());
		for (const LandJson::Json& One : Told["mounts"].Items)
		{
			const LandJson::Json &At = One["at"], &Axis = One["axis"], &Sill = One["sill"];
			Mount M;
			M.N = One["n"].Int();
			M.Kind = One["kind"].Str();
			if (M.N <= 0 || At.Items.size() != 3 || Axis.Items.size() != 2 || Sill.Items.size() != M.Sill.size()
				|| !ReadRuns(One["turns"], Read.Near, M.Turns) || !ReadRuns(One["lifts"], Read.Near, M.Lifts) || M.Lifts.empty())
			{
				return false;
			}
			M.Fore = At.Items[0].Num();
			M.Right = At.Items[1].Num();
			M.Up = At.Items[2].Num();
			M.AxisFore = Axis.Items[0].Num();
			M.AxisRight = Axis.Items[1].Num();
			M.Bearing = One["bearing"].Num();
			M.Lift = One["lift"].Num();
			M.Long = One["long"].Num(2.0);
			for (size_t K = 0; K < M.Sill.size(); ++K)
			{
				M.Sill[K] = Sill.Items[K].Num();
			}
			const int Round = static_cast<int>(M.Sill.size());
			int Right = 0, Left = 0;
			while (Right < Round && M.Sill[static_cast<size_t>(Right)] <= Barred)
			{
				++Right;
			}
			while (Left < Round && M.Sill[static_cast<size_t>((Round - Left) % Round)] <= Barred)
			{
				++Left;
			}
			M.bRound = Right >= Round;
			M.Starboard = M.bRound ? 180.0 : std::max(0, Right - 1) * 10.0;
			M.Port = M.bRound ? 180.0 : std::max(0, Left - 1) * 10.0;
			if (M.bRound || M.Port + M.Starboard > 0.0)
			{
				Read.Mounts.push_back(M); // (one that is shut in on both sides stays part of her)
			}
		}
		Out = std::move(Read);
		return true;
	}

	double LeastLift(const Mount& Of, double Turn)
	{
		const double Step = (Short(Turn) + 360.0) / 10.0;
		const int Before = static_cast<int>(std::floor(Step + 1.0e-9)), After = static_cast<int>(std::ceil(Step - 1.0e-9));
		const int Round = static_cast<int>(Of.Sill.size());
		return std::max(Of.Sill[static_cast<size_t>(Before % Round)], Of.Sill[static_cast<size_t>(After % Round)]);
	}

	double Beyond(const Mount& Of, double Bearing, double Lift)
	{
		const double Turn = TurnFor(Of, Bearing);
		// (round counts for less the higher it looks)
		return std::hypot(Short(Bearing - Of.Bearing - Turn) * std::cos(std::clamp(Lift, 0.0, 90.0) / Degrees), std::max(0.0, LeastLift(Of, Turn) - Lift));
	}

	bool Claims(Lay& It, int Whose, bool bFires, double Now)
	{
		constexpr double Still = 0.5;
		if (It.Whose != Whose && std::fabs(Now - It.WhoseAt) <= Still && !(bFires && std::fabs(Now - It.WhoseFiredAt) > Still))
		{
			return false;
		}
		It.WhoseFiredAt = bFires ? Now : It.Whose == Whose ? It.WhoseFiredAt : -1.0e9;
		It.Whose = Whose;
		It.WhoseAt = Now;
		return true;
	}

	void Follow(Lay& It, const Mount& Of, double Fore, double Right, double Up, double Now)
	{
		const double Level = std::hypot(Fore, Right);
		if (!std::isfinite(Level + Up) || Level + std::fabs(Up) < 1.0e-6)
		{
			return;
		}
		if (Level > 0.02 * std::fabs(Up)) // (straight overhead there is no bearing to follow: it keeps the one it has)
		{
			It.WantBearing = std::atan2(Right, Fore) * Degrees;
		}
		else if (!It.bAway)
		{
			It.WantBearing = Of.Bearing;
		}
		It.WantLift = std::atan2(Up, Level) * Degrees;
		It.ToldAt = Now;
		It.bAway = true;
	}

	void Settle(Lay& It, const Mount& Of)
	{
		if (!It.bAway)
		{
			return;
		}
		It.Turn = TurnFor(Of, It.WantBearing);
		It.Raise = std::min(std::max(It.WantLift, LeastLift(Of, It.Turn)), MostLift) - Of.Lift;
		It.Turning = It.Raising = 0.0;
	}

	void Move(Lay& It, const Mount& Of, double Dt, double Now)
	{
		if (!It.bAway || !(Dt > 0.0))
		{
			return;
		}
		const bool bHome = Now > It.ToldAt + IdleS;
		if (bHome)
		{
			It.WantBearing = Of.Bearing;
			It.WantLift = Of.Lift;
		}
		Pace By = PaceOf(Of.Kind);
		By.Train *= bHome ? 0.35 : 1.0;
		By.Lift *= bHome ? 0.35 : 1.0;
		// (a battle run fast gives long steps: they are taken a twentieth of a second at a time)
		const int Steps = std::clamp(static_cast<int>(std::ceil(Dt / 0.05)), 1, 60);
		for (int K = 0; K < Steps; ++K)
		{
			const double Left = LeftToTurn(It, Of);
			// (over whatever it is about to pass as well as what it is over)
			const double Ahead = It.Turn + std::clamp(Left, -12.0, 12.0);
			const double Low = std::max({ LeastLift(Of, It.Turn), LeastLift(Of, Ahead), bHome ? -90.0 : It.WantLift });
			const double Goal = bHome && std::fabs(Left) < 1.0 ? Of.Lift : std::min(bHome ? std::max(Low, Of.Lift) : Low, MostLift);
			Swing(It.Raise, It.Raising, Goal - Of.Lift - It.Raise, By.Lift, Dt / Steps);
			// (it waits for its barrels to come up before it swings them over a rail)
			const double Under = std::max(LeastLift(Of, It.Turn), LeastLift(Of, Ahead)) - (Of.Lift + It.Raise);
			Swing(It.Turn, It.Turning, Left, By.Train, Dt / Steps, std::clamp((9.0 - Under) / 6.0, 0.0, 1.0));
		}
		if (Of.bRound)
		{
			It.Turn = Short(It.Turn);
		}
		if (bHome && std::fabs(It.Turn) < 0.05 && std::fabs(It.Raise) < 0.05)
		{
			const double Told = It.ToldAt;
			It = Lay();
			It.ToldAt = Told;
		}
	}

	double Off(const Lay& It, const Mount& Of)
	{
		if (!It.bAway)
		{
			return 0.0;
		}
		const double Goal = std::clamp(std::max(It.WantLift, LeastLift(Of, TurnFor(Of, It.WantBearing))), -90.0, MostLift);
		const double Lift = Of.Lift + It.Raise;
		// (round counts for less the higher they point)
		return std::hypot(LeftToTurn(It, Of) * std::cos(std::max(Goal, Lift) / Degrees), Goal - Lift);
	}

	bool Fires(Lay& It, const Mount& Of)
	{
		It.bFires = Off(It, Of) <= FiresWithin * (It.bFires ? 1.5 : 1.0) && Beyond(Of, It.WantBearing, It.WantLift) <= BeyondMost;
		return It.bFires;
	}

	void Goes(const Lay& It, const Mount& Of, double& InOutFore, double& InOutRight, double& InOutUp)
	{
		const double Far = std::sqrt(InOutFore * InOutFore + InOutRight * InOutRight + InOutUp * InOutUp);
		const double Past = std::clamp((Off(It, Of) - OnIt) / (OffIt - OnIt), 0.0, 1.0), Share = Past * Past * (3.0 - 2.0 * Past);
		if (!(Share > 0.0) || !(Far > 1.0e-6))
		{
			return;
		}
		double F = 0.0, R = 0.0, U = 0.0;
		Way(It, Of, F, R, U);
		F = F * Share + InOutFore / Far * (1.0 - Share);
		R = R * Share + InOutRight / Far * (1.0 - Share);
		U = U * Share + InOutUp / Far * (1.0 - Share);
		const double Long = std::max(1.0e-6, std::sqrt(F * F + R * R + U * U));
		InOutFore = F / Long * Far;
		InOutRight = R / Long * Far;
		InOutUp = U / Long * Far;
	}

	void Way(const Lay& It, const Mount& Of, double& OutFore, double& OutRight, double& OutUp)
	{
		const double Round = (Of.Bearing + It.Turn) / Degrees, High = (Of.Lift + It.Raise) / Degrees;
		OutFore = std::cos(Round) * std::cos(High);
		OutRight = std::sin(Round) * std::cos(High);
		OutUp = std::sin(High);
	}

	void Muzzle(const Lay& It, const Mount& Of, double Beside, double& OutFore, double& OutRight, double& OutUp)
	{
		double F = 0.0, R = 0.0, U = 0.0;
		Way(It, Of, F, R, U);
		const double Turn = It.Turn / Degrees, Round = (Of.Bearing + It.Turn) / Degrees;
		const double OffFore = Of.Fore - Of.AxisFore, OffRight = Of.Right - Of.AxisRight;
		OutFore = Of.AxisFore + OffFore * std::cos(Turn) - OffRight * std::sin(Turn) + F * Of.Long - std::sin(Round) * Beside;
		OutRight = Of.AxisRight + OffFore * std::sin(Turn) + OffRight * std::cos(Turn) + R * Of.Long + std::cos(Round) * Beside;
		OutUp = Of.Up + U * Of.Long;
	}

	Stance Stands(const Lay& It, const Mount& Of, bool bGuns)
	{
		// (her bow is the drawn frame's -X and her starboard its -Y: a turn to starboard is one from X toward Y, and the barrels,
		// at -cos, -sin of the way they were built, lift about the axis that stands across them, sin and -cos turned over)
		const double Half = It.Turn / Degrees * 0.5, HalfUp = bGuns ? It.Raise / Degrees * 0.5 : 0.0;
		const double Built = Of.Bearing / Degrees;
		const double TurnZ = std::sin(Half), TurnW = std::cos(Half);
		const double LiftX = -std::sin(Built) * std::sin(HalfUp), LiftY = std::cos(Built) * std::sin(HalfUp), LiftW = std::cos(HalfUp);
		Stance Out;
		// the turn after the lift: Turn * Lift
		Out.QX = TurnW * LiftX - TurnZ * LiftY;
		Out.QY = TurnW * LiftY + TurnZ * LiftX;
		Out.QZ = TurnZ * LiftW;
		Out.QW = TurnW * LiftW;
		// what the trunnions' middle does (it only goes round), less what the turn makes of it
		const double Px = -Of.Fore, Py = -Of.Right, Pz = Of.Up, Ax = -Of.AxisFore, Ay = -Of.AxisRight;
		const double Cos = std::cos(It.Turn / Degrees), Sin = std::sin(It.Turn / Degrees);
		const double Ox = Ax + (Px - Ax) * Cos - (Py - Ay) * Sin, Oy = Ay + (Px - Ax) * Sin + (Py - Ay) * Cos;
		// (q p q*, written out)
		const double Tx = 2.0 * (Out.QY * Pz - Out.QZ * Py), Ty = 2.0 * (Out.QZ * Px - Out.QX * Pz), Tz = 2.0 * (Out.QX * Py - Out.QY * Px);
		Out.X = Ox - (Px + Out.QW * Tx + Out.QY * Tz - Out.QZ * Ty);
		Out.Y = Oy - (Py + Out.QW * Ty + Out.QZ * Tx - Out.QX * Tz);
		Out.Z = Pz - (Pz + Out.QW * Tz + Out.QX * Ty - Out.QY * Tx);
		return Out;
	}

	void Choose(std::vector<Near>& Guns, int Most, double Reach)
	{
		auto Counts = [](const Near& Of)
		{
			return Of.bNow ? Of.Away / 1.2 : Of.Away;
		};
		Guns.erase(std::remove_if(Guns.begin(), Guns.end(), [&Counts, Reach](const Near& Of) { return !(Counts(Of) <= Reach); }), Guns.end());
		std::sort(Guns.begin(), Guns.end(), [&Counts](const Near& A, const Near& B)
		{
			const double First = Counts(A), Second = Counts(B);
			return First < Second || (First == Second && A.Key < B.Key);
		});
		if (Guns.size() > static_cast<size_t>(std::max(0, Most)))
		{
			Guns.resize(static_cast<size_t>(std::max(0, Most)));
		}
	}
}
