#include "Battle/ShipGunMounts.h"

#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>

namespace ShipGunMounts
{
	namespace
	{
		constexpr double Degrees = 180.0 / 3.14159265358979323846;
		/** A way round whose sill is higher is no way to point. */
		constexpr double Barred = 60.0;

		/** An angle as -180 to 180. */
		double Short(double Angle)
		{
			return std::remainder(Angle, 360.0);
		}

		/** How fast a mount is swung round and lifted, degrees a second: a man's shoulders on the 20 mm, handwheels on the 25 mm
		 * and the rest, a motor on the 40 mm; the second battery's slower the bigger they are, those shut in casemates by hand. */
		struct Pace
		{
			double Train = 40.0, Lift = 30.0;
		};
		Pace PaceOf(const Mount& Of)
		{
			if (!Of.Gun.empty())
			{
				return Of.Mm >= 180.0 ? Pace{ 4.0, 4.0 } : Of.Mm >= 140.0 ? Pace{ 9.0, 8.0 } : Of.Mm >= 125.0 ? Pace{ 18.0, 14.0 } : Pace{ 20.0, 16.0 };
			}
			const std::string& Kind = Of.Kind;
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

	namespace
	{
		/** How many steps of ten degrees round from the way it was built (that one the first) it can point, one way round. */
		int FreeSteps(const Mount& Of, int By, int From = 0)
		{
			const int Round = static_cast<int>(Of.Sill.size());
			int Out = 0;
			while (Out < Round && Of.Sill[static_cast<size_t>(((From + Out) * By % Round + Round) % Round)] <= Barred)
			{
				++Out;
			}
			return Out;
		}

		/**
		 * A mount lies free the way it was built, whatever was measured there: some makers have laid a gun with its barrels in the
		 * shield of the next one, or a boat's against her periscopes. One that would be shut in by that (at most three steps of
		 * it, on the side where it has the more room beyond) swings out through them with its barrels lifted.
		 */
		void FreeFromRest(Mount& M)
		{
			M.Sill[0] = M.Sill[0] > Barred ? std::clamp(M.Lift, 0.0, Barred) : M.Sill[0];
			if (FreeSteps(M, 1) + FreeSteps(M, -1) > 2)
			{
				return;
			}
			const int Round = static_cast<int>(M.Sill.size());
			int Best = 0, Room = 0;
			for (const int By : { 1, -1 })
			{
				int Shut = 1;
				while (Shut < 4 && FreeSteps(M, By, Shut) == 0)
				{
					++Shut;
				}
				if (Shut < 4 && FreeSteps(M, By, Shut) > Room)
				{
					Room = FreeSteps(M, By, Shut);
					Best = By * (Shut - 1);
				}
			}
			for (int K = 1; Room > 1 && K <= std::abs(Best); ++K)
			{
				M.Sill[static_cast<size_t>(((Best < 0 ? -K : K) + Round) % Round)] = std::clamp(M.Lift, 15.0, 45.0);
			}
		}

		/** One mount out of a file: false for one that does not add up. bSecond: of her second battery. */
		bool ReadMount(const LandJson::Json& One, bool bSecond, uint32_t Points, Mount& Out)
		{
			const LandJson::Json &At = One["at"], &Axis = One["axis"], &Sill = One["sill"];
			Mount M;
			if (bSecond)
			{
				M.Kind = "second";
				M.Gun = One["gun"].Str();
				M.Mm = One["mm"].Num();
				M.Apart = One["apart"].Num();
				M.Most = One["most"].Num(M.Most);
			}
			else
			{
				M.N = One["n"].Int();
				M.Kind = One["kind"].Str();
			}
			if ((bSecond ? M.Gun.empty() || !(M.Mm > 0.0) : M.N <= 0) || At.Items.size() != 3 || Axis.Items.size() != 2 || Sill.Items.size() != M.Sill.size()
				|| !ReadRuns(One["turns"], Points, M.Turns) || !ReadRuns(One["lifts"], Points, M.Lifts) || M.Lifts.empty())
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
			FreeFromRest(M);
			const int Round = static_cast<int>(M.Sill.size()), Right = FreeSteps(M, 1), Left = FreeSteps(M, -1);
			M.bRound = Right >= Round;
			M.Starboard = M.bRound ? 180.0 : std::max(0, Right - 1) * 10.0;
			M.Port = M.bRound ? 180.0 : std::max(0, Left - 1) * 10.0;
			Out = std::move(M);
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
		for (const bool bSecond : { false, true })
		{
			for (const LandJson::Json& One : Told[bSecond ? "second" : "mounts"].Items)
			{
				Mount M;
				if (!ReadMount(One, bSecond, Read.Near, M))
				{
					return false;
				}
				if (M.bRound || M.Port + M.Starboard > 0.0)
				{
					(bSecond ? Read.Second : Read.Mounts).push_back(M); // (one that is shut in on both sides stays part of her)
				}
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
		// (and a light gun that is asked higher than it goes is laid as high as it can be: what flies there will not stay there)
		const double TooLow = std::max(0.0, LeastLift(Of, Turn) - Lift), Over = Of.Gun.empty() ? 0.0 : std::max(0.0, Lift - Of.Most);
		return std::hypot(Short(Bearing - Of.Bearing - Turn) * std::cos(std::clamp(Lift, 0.0, 90.0) / Degrees), std::max(TooLow, Over));
	}

	bool Claims(Lay& It, int Whose, bool bFires, double Now)
	{
		constexpr double Still = 0.5;
		if (It.bOut)
		{
			return false; // (it has no crew any more)
		}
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
		It.Raise = std::min(std::max(It.WantLift, LeastLift(Of, It.Turn)), Of.Most) - Of.Lift;
		It.Turning = It.Raising = 0.0;
	}

	void PutOut(Lay& It, const Mount& Of, double Chance)
	{
		if (It.bOut)
		{
			return;
		}
		const auto Part = [Chance](double Of1) { const double Each = Chance * Of1; return Each - std::floor(Each); };
		const double Aside = (Part(2.0) < 0.5 ? -1.0 : 1.0) * (8.0 + 22.0 * Part(17.0));
		It.OutTurn = Of.bRound ? Short(It.Turn + Aside) : std::clamp(It.Turn + Aside, -Of.Port, Of.Starboard);
		double Least = LeastLift(Of, It.OutTurn);
		if (Least >= 89.0) // (built over there: where it stood)
		{
			It.OutTurn = It.Turn;
			Least = LeastLift(Of, It.OutTurn);
		}
		It.OutRaise = std::min(Least + (Part(5.0) < 0.33 ? 25.0 + 30.0 * Part(29.0) : 0.0), Of.Most) - Of.Lift;
		It.Turning = It.Raising = 0.0;
		It.bOut = It.bAway = true;
		It.bFires = false;
	}

	void Move(Lay& It, const Mount& Of, double Dt, double Now)
	{
		if (!It.bAway || !(Dt > 0.0))
		{
			return;
		}
		if (It.bOut)
		{
			// (thrown round at once, its barrels falling after)
			It.Turn = Short(It.Turn + std::clamp(Short(It.OutTurn - It.Turn), -120.0 * Dt, 120.0 * Dt));
			It.Raise += std::clamp(It.OutRaise - It.Raise, -70.0 * Dt, 70.0 * Dt);
			return;
		}
		const bool bHome = Now > It.ToldAt + IdleS;
		if (bHome)
		{
			It.WantBearing = Of.Bearing;
			It.WantLift = Of.Lift;
		}
		Pace By = PaceOf(Of);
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
			const double Goal = bHome && std::fabs(Left) < 1.0 ? Of.Lift : std::min(bHome ? std::max(Low, Of.Lift) : Low, Of.Most);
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
		const double Goal = std::clamp(std::max(It.WantLift, LeastLift(Of, TurnFor(Of, It.WantBearing))), -90.0, Of.Most);
		const double Lift = Of.Lift + It.Raise;
		// (round counts for less the higher they point)
		return std::hypot(LeftToTurn(It, Of) * std::cos(std::max(Goal, Lift) / Degrees), Goal - Lift);
	}

	bool Fires(Lay& It, const Mount& Of)
	{
		It.bFires = !It.bOut && Off(It, Of) <= (Of.Gun.empty() ? FiresWithin : SecondWithin) * (It.bFires ? 1.5 : 1.0) && Beyond(Of, It.WantBearing, It.WantLift) <= (Of.Gun.empty() ? BeyondMost : SecondBeyond);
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
