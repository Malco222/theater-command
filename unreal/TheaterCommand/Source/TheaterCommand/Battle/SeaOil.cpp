#include "Battle/SeaOil.h"

#include <algorithm>
#include <cmath>

namespace SeaOil
{
	namespace
	{
		constexpr double TwoPi = 6.28318530717958647692;

		double Ease(double A, double B, double X)
		{
			const double T = std::clamp((X - A) / (B - A), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}

		/** A number from 0 to 1 that wanders smoothly along a line, the same each time. */
		double Stray(double X, int Seed)
		{
			auto Dealt = [Seed](long long I)
			{
				uint32_t H = static_cast<uint32_t>(I) * 374761393u + static_cast<uint32_t>(Seed) * 2246822519u + 668265263u;
				H = (H ^ (H >> 13)) * 1274126177u;
				H ^= H >> 16;
				return static_cast<double>(H & 0xFFFFFFu) / 16777215.0;
			};
			const double F = std::floor(X), T = X - F, A = Dealt(static_cast<long long>(F)), B = Dealt(static_cast<long long>(F) + 1);
			return A + (B - A) * T * T * (3.0 - 2.0 * T);
		}

		/** How much oil runs out of one of her sides at a time, out of the holes that lie at least so far forward (a share of her
		 * length from amidships): 1, a torpedo's hole. */
		double Runs(const std::vector<const SeaShow::OilLeak*>& Hers, int Side, double Least, double T)
		{
			double Sum = 0.0;
			for (const SeaShow::OilLeak* L : Hers)
			{
				if ((L->Side > 0.0) == (Side > 0) && L->Along >= Least)
				{
					// (it wells up, none before she was holed; and dies away in some seconds once she goes down, not at once)
					const bool bStopped = L->Until >= 0.0 && T >= L->Until;
					SeaShow::OilLeak Whole;
					Whole.From = L->From;
					Whole.Rate0 = L->Rate0;
					Whole.Life = L->Life;
					Sum += Whole.RateAt(T) * Ease(-0.5, 3.0, T - L->From) * (bStopped ? Ease(8.0, 0.0, T - L->Until) : 1.0);
				}
			}
			return std::min(Sum, 1.6);
		}

		/** One band across a row: so much oil a second let go at so many metres a second, so long ago; its breadth
		 * and its middle wander by the place's own point of her way, the more the older it is (its edges are no ruled lines). [EST] */
		void Band(Row& Into, int Side, double Rate, double Speed, double Hull, int Key)
		{
			if (Rate <= 0.002)
			{
				return;
			}
			const double Dense = Rate * std::clamp(9.0 / std::max(Speed, 1.5), 0.5, 4.0), Much = std::sqrt(Dense), Left = Ease(TrailLife, TrailGoes, Into.Age);
			const double Strays = Ease(2.0, 40.0, Into.Age), Broad = Stray(Into.Along / 55.0, Key * 2 + Side) + 0.6 * Stray(Into.Along / 23.0, Key * 2 + Side + 40), Sways = Stray(Into.Along / 80.0, Key * 2 + Side + 80) - 0.5;
			const double Half = (1.0 + 1.9 * Much * std::sqrt(Into.Age + 0.5)) * (1.0 + Strays * (0.75 * Broad - 0.50));
			Into.Half[Side] = Half;
			Into.Middle[Side] = (Side > 0 ? 1.0 : -1.0) * (Hull + 0.35 * Half) + 0.9 * Strays * Sways * Half;
			Into.Thick[Side] = std::min(1.15 * std::pow(Dense, 0.4), 1.0) * (0.42 + 0.58 * std::exp(-Into.Age / 90.0)) * Left;
			Into.Thin[Side] = std::min(1.5 * Much, 1.0) * (0.55 + 0.45 * Ease(0.0, 12.0, Into.Age)) * Left;
		}
	}

	double Row::From() const
	{
		const bool bPort = Half[0] > 0.0, bStarboard = Half[1] > 0.0;
		return bPort ? (bStarboard ? std::min(Middle[0] - Half[0], Middle[1] - Half[1]) : Middle[0] - Half[0]) : bStarboard ? Middle[1] - Half[1] : 0.0;
	}
	double Row::To() const
	{
		const bool bPort = Half[0] > 0.0, bStarboard = Half[1] > 0.0;
		return bPort ? (bStarboard ? std::max(Middle[0] + Half[0], Middle[1] + Half[1]) : Middle[0] + Half[0]) : bStarboard ? Middle[1] + Half[1] : 0.0;
	}
	void Row::At(double Off, double& OutThick, double& OutThin) const
	{
		double Bare = 1.0, Clean = 1.0;
		for (int K = 0; K < 2; ++K)
		{
			if (Half[K] > 0.0)
			{
				const double Q = std::fabs(Off - Middle[K]) / Half[K];
				Bare *= 1.0 - Thick[K] * Ease(0.98, 0.0, Q);
				Clean *= 1.0 - Thin[K] * Ease(1.0, 0.55, Q);
			}
		}
		OutThick = 1.0 - Bare;
		OutThin = 1.0 - Clean;
	}

	void TrailOf(const FleetWake::Ship& Her, const std::vector<SeaShow::OilLeak>& Leaks, const Wind& Blow, double Now, std::vector<Row>& Rows, std::vector<Oval>& Pools)
	{
		Rows.clear();
		Pools.clear();
		std::vector<const SeaShow::OilLeak*> Hers;
		for (const SeaShow::OilLeak& L : Leaks)
		{
			if (L.Ship == Her.Key && L.From < Now)
			{
				Hers.push_back(&L);
			}
		}
		if (Hers.empty() || Her.Path.empty())
		{
			return;
		}
		const FleetWake::Step& Last = Her.Path.back();
		const bool bHere = std::fabs(Now - Last.T) < 0.05; // (she is still there, this piece of her way ends at her stern)
		const double Long = std::max(Her.Long, 10.0), Beam = std::max(Her.Beam, 3.0);
		// Along her sides: from the foremost hole aft to her stern, as the water runs past her.
		if (bHere && Her.Speed > 1.0)
		{
			double Most = -0.48;
			for (const SeaShow::OilLeak* L : Hers)
			{
				Most = std::max(Most, L->Along);
			}
			constexpr int Stations = 7;
			for (int K = Stations - 1; K > 0; --K)
			{
				const double Along = -0.48 + (Most + 0.48) * K / (Stations - 1), Aft = std::max((Along + 0.48) * Long, 0.0);
				Row R;
				R.X = Her.X + Her.AheadX * Along * Long;
				R.Y = Her.Y + Her.AheadY * Along * Long;
				R.Ox = Her.AheadY;
				R.Oy = -Her.AheadX;
				R.Age = std::max((Most - Along) * Long / Her.Speed, 0.0);
				R.Along = Last.Along + Aft;
				const double Hull = FleetWake::HullHalf(Long, Beam, (0.5 - Along) * Long);
				for (int Side = 0; Side < 2; ++Side)
				{
					Band(R, Side, Runs(Hers, Side, Along - 0.01, Now), Her.Speed, Hull, Her.Key);
				}
				if (Rows.empty() || std::hypot(Rows.back().X - R.X, Rows.back().Y - R.Y) > 1.0)
				{
					Rows.push_back(R);
				}
			}
		}
		// Astern of her: her stern's places, those a boat's length apart that she made way over; where she lay still, a pool.
		const double Clear = Rows.empty() ? 0.0 : Rows.back().Age; // (the oil by her stern has come along her side)
		double Still = 0.0, StillRate = 0.0, StillX = 0.0, StillY = 0.0, StillAge = 0.0;
		auto Pooled = [&]()
		{
			if (Still > 4.0 && StillRate > 0.01)
			{
				// (what ran out while she lay there, spreading since)
				Oval P;
				const double Rate = StillRate / Still, Spread = 0.45 * Beam + 6.0 * std::sqrt(Rate * (Still + 0.35 * StillAge));
				P.A = std::min(Spread, 95.0) * (1.15 + 0.02 * std::hypot(Blow.X, Blow.Y));
				P.B = std::min(Spread, 95.0) * 0.88;
				P.X = StillX / Still + Blow.X * Goes * (StillAge + 0.5 * std::min(Still, 60.0));
				P.Y = StillY / Still + Blow.Y * Goes * (StillAge + 0.5 * std::min(Still, 60.0));
				const double Force = std::hypot(Blow.X, Blow.Y);
				P.WayX = Force > 0.1 ? Blow.X / Force : 1.0;
				P.WayY = Force > 0.1 ? Blow.Y / Force : 0.0;
				P.Age = StillAge + 0.5 * Still;
				const double Left = Ease(TrailLife, TrailGoes, StillAge) * Ease(4.0, 20.0, Still);
				P.Thick = std::min(1.1 * std::pow(Rate, 0.35), 1.0) * Left;
				P.Thin = Left;
				P.Seed = Her.Key * 7 + static_cast<int>(Pools.size());
				Pools.push_back(P);
			}
			Still = StillRate = StillX = StillY = 0.0;
		};
		double Wx = 0.0, Wy = 0.0;
		for (size_t K = Her.Path.size(); K-- > 0;)
		{
			const FleetWake::Step& P = Her.Path[K];
			const double Age = std::max(Now - P.T, 0.0);
			if (Age > TrailLife)
			{
				break;
			}
			if (K > 0)
			{
				const FleetWake::Step& Before = Her.Path[K - 1];
				const double Gone = std::hypot(P.X - Before.X, P.Y - Before.Y), Took = std::max(P.T - Before.T, 1e-3);
				if (Gone / Took < 1.2 && Took < 10.0)
				{
					if (Still <= 0.0) { StillAge = Age; }
					const double Rate = Runs(Hers, 0, -1.0, P.T) + Runs(Hers, 1, -1.0, P.T);
					Still += Took;
					StillRate += Rate * Took;
					// (round her middle while she is there)
					StillX += Took * (P.X + (bHere ? Her.AheadX * 0.48 * Long : 0.0));
					StillY += Took * (P.Y + (bHere ? Her.AheadY * 0.48 * Long : 0.0));
				}
				else
				{
					Pooled();
				}
			}
			// (which way she went there: from the place before it to the one after, or as she lies)
			const FleetWake::Step& A = Her.Path[K > 0 ? K - 1 : K];
			const FleetWake::Step& B = Her.Path[K + 1 < Her.Path.size() ? K + 1 : K];
			const double Dx = B.X - A.X, Dy = B.Y - A.Y, D = std::hypot(Dx, Dy);
			if (D > 0.5) { Wx = Dx / D; Wy = Dy / D; }
			else if (Wx == 0.0 && Wy == 0.0) { Wx = Her.AheadX; Wy = Her.AheadY; }
			Row R;
			R.Age = Age + Clear;
			R.Along = P.Along;
			R.X = P.X + Blow.X * Goes * Age;
			R.Y = P.Y + Blow.Y * Goes * Age;
			R.Ox = Wy;
			R.Oy = -Wx;
			if (!Rows.empty() && std::hypot(Rows.back().X - R.X, Rows.back().Y - R.Y) < 4.0)
			{
				continue;
			}
			const double Speed = std::max(P.Speed, 0.5), Hull = FleetWake::HullHalf(Long, Beam, 0.98 * Long) * Ease(60.0, 0.0, Age);
			for (int Side = 0; Side < 2; ++Side)
			{
				Band(R, Side, Runs(Hers, Side, -1.0, P.T), Speed, Hull, Her.Key);
			}
			Rows.push_back(R);
		}
		Pooled();
	}

	Oval OvalOf(const SeaShow::SlickOut& Slick)
	{
		Oval Made;
		Made.X = Slick.At.X;
		Made.Y = Slick.At.Y;
		Made.WayX = std::sin(Slick.Heading);
		Made.WayY = std::cos(Slick.Heading);
		// (its sheen reaches further than the show's oval, which is its thick oil's)
		Made.A = 0.55 * std::max(Slick.Long, 1.0);
		Made.B = 0.58 * std::max(Slick.Wide, 1.0);
		Made.Thick = std::clamp(1.95 * Slick.Dark, 0.0, 1.0);
		Made.Thin = std::clamp(3.5 * Slick.Dark, 0.0, 1.0);
		Made.Age = Slick.Age;
		Made.Seed = Slick.Key * 7 + 1;
		return Made;
	}

	void Trails::Box::Take(double X, double Y, double Reach)
	{
		Left = std::min(Left, X - Reach);
		Right = std::max(Right, X + Reach);
		Low = std::min(Low, Y - Reach);
		High = std::max(High, Y + Reach);
	}
	void Trails::Take(const FleetWake::Scene& Of, const std::vector<SeaShow::OilLeak>& Leaks, const Wind& Blow)
	{
		Held.clear();
		for (const FleetWake::Ship& Her : Of.Ships)
		{
			Line One;
			TrailOf(Her, Leaks, Blow, Of.Now, One.Rows, One.Pools);
			One.Eights.resize((One.Rows.size() + Eight - 1) / Eight);
			for (size_t K = 0; K < One.Rows.size(); ++K)
			{
				const Row& R = One.Rows[K];
				if (R.To() > R.From())
				{
					// (as far as its band goes to a side, and half of the longest gap between two rows ahead and astern)
					const double Reach = std::max(std::fabs(R.From()), std::fabs(R.To())) + 30.0;
					One.Eights[K / Eight].Take(R.X, R.Y, Reach);
					One.All.Take(R.X, R.Y, Reach);
				}
			}
			if (One.All.Left < One.All.Right || !One.Pools.empty())
			{
				Held.push_back(std::move(One));
			}
		}
	}
	double Trails::ThickAt(double X, double Y) const
	{
		double Most = 0.0;
		for (const Line& L : Held)
		{
			if (!L.All.Holds(X, Y))
			{
				continue;
			}
			for (size_t Part = 0; Part < L.Eights.size(); ++Part)
			{
				if (!L.Eights[Part].Holds(X, Y))
				{
					continue;
				}
				// (the row of these it lies nearest to; one of the next eight's or the last eight's that lies nearer has its own turn)
				const size_t First = Part * Eight, End = std::min(First + Eight, L.Rows.size());
				double Best = 1.0e18;
				size_t Near = First;
				for (size_t K = First > 0 ? First - 1 : 0; K < std::min(End + 1, L.Rows.size()); ++K)
				{
					const double D = (X - L.Rows[K].X) * (X - L.Rows[K].X) + (Y - L.Rows[K].Y) * (Y - L.Rows[K].Y);
					if (D < Best) { Best = D; Near = K; }
				}
				const Row& R = L.Rows[Near];
				if (Near >= First && Near < End && R.To() > R.From())
				{
					const double Aside = (X - R.X) * R.Ox + (Y - R.Y) * R.Oy, Ahead = (Y - R.Y) * R.Ox - (X - R.X) * R.Oy;
					// (past the first and the last of them, where no row comes to meet it, the band ends: a ship that lies still turns, and
					// her last row with her)
					const bool bMet = Ahead > 0.0 ? Near > 0 : Near + 1 < L.Rows.size();
					double Thick = 0.0, Thin = 0.0;
					R.At(Aside, Thick, Thin);
					Most = std::max(Most, Thick * Ease(bMet ? 60.0 : 12.0, bMet ? 20.0 : 2.0, std::fabs(Ahead)));
				}
			}
		}
		return Most;
	}

	void Lay(const Trails& Of, const std::vector<SeaShow::SlickOut>& Slicks, double EyeX, double EyeY, Sheet& Out)
	{
		Out.Clear();
		auto Place = [&Out](double X, double Y, double Thick, double Thin, double Old)
		{
			Out.Points.push_back({ X, Y, static_cast<float>(std::clamp(Thick, 0.0, 1.0)), static_cast<float>(std::clamp(Thin, 0.0, 1.0)), static_cast<float>(std::clamp(Old, 0.0, 1.0)) });
		};
		auto Four = [&Out](int32_t A, int32_t B, int32_t C, int32_t D)
		{
			for (const int32_t K : { A, B, C, A, C, D })
			{
				Out.Index.push_back(K);
			}
		};
		auto LayOval = [&](const Oval& O)
		{
			if (O.Thin <= 0.01 || O.A < 1.0 || O.B < 1.0)
			{
				return;
			}
			static constexpr double Rings[6] = { 0.0, 0.30, 0.55, 0.80, 1.05, 1.35 }, Thicks[6] = { 1.0, 0.95, 0.76, 0.45, 0.16, 0.0 }, Thins[6] = { 1.0, 1.0, 0.92, 0.66, 0.32, 0.0 };
			const double Off = std::hypot(O.X - EyeX, O.Y - EyeY);
			const int Round = Off < 6.0 * O.A + 900.0 ? 40 : 20;
			const int32_t First = static_cast<int32_t>(Out.Points.size());
			const double Old = O.Age / 600.0;
			// (no true oval: a few slow lobes, the same all through it; the ink tears its edge)
			for (int Ring = 0; Ring < 6; ++Ring)
			{
				for (int K = 0; K < Round; ++K)
				{
					const double Turn = TwoPi * K / Round;
					const double Lobe = 1.0 + 0.10 * std::sin(2.0 * Turn + 1.7 * O.Seed) + 0.08 * std::sin(3.0 * Turn + 2.9 * O.Seed + O.Age * 0.004) + 0.05 * std::sin(5.0 * Turn + 0.7 * O.Seed);
					const double Along = std::cos(Turn) * O.A * Rings[Ring] * Lobe, Aside = std::sin(Turn) * O.B * Rings[Ring] * Lobe;
					Place(O.X + O.WayX * Along + O.WayY * Aside, O.Y + O.WayY * Along - O.WayX * Aside, O.Thick * Thicks[Ring], O.Thin * Thins[Ring], Old);
				}
			}
			for (int Ring = 0; Ring < 5; ++Ring)
			{
				for (int K = 0; K < Round; ++K)
				{
					const int32_t A = First + Ring * Round + K, B = First + Ring * Round + (K + 1) % Round;
					Four(B, A, A + Round, B + Round);
				}
			}
		};
		for (const SeaShow::SlickOut& S : Slicks)
		{
			LayOval(OvalOf(S));
		}
		constexpr int Across = 11;
		for (const Trails::Line& Hers : Of.Lines())
		{
			const std::vector<Row>& Rows = Hers.Rows;
			for (const Oval& O : Hers.Pools)
			{
				LayOval(O);
			}
			int32_t Held = -1; // (the first point of the row laid before this one)
			for (size_t K = 0; K < Rows.size(); ++K)
			{
				const Row& R = Rows[K];
				const double Off = std::hypot(R.X - EyeX, R.Y - EyeY);
				// (far off one row in every so many metres of her way will do, the same ones as she goes on: but never without
				// those along her sides, nor the first and last of the oil)
				const double Every = Off < 900.0 ? 0.0 : Off < 3000.0 ? 60.0 : 150.0;
				const bool bEnds = K < 8 || K + 1 == Rows.size() || Rows[K + 1].To() <= Rows[K + 1].From() || Rows[K - 1].To() <= Rows[K - 1].From();
				if (R.To() <= R.From())
				{
					Held = -1;
					continue;
				}
				if (!bEnds && Every > 0.0 && std::floor(R.Along / Every) == std::floor(Rows[K + 1].Along / Every))
				{
					continue;
				}
				const int32_t First = static_cast<int32_t>(Out.Points.size());
				for (int J = 0; J < Across; ++J)
				{
					const double Aside = R.From() + (R.To() - R.From()) * J / (Across - 1);
					double Thick = 0.0, Thin = 0.0;
					R.At(Aside, Thick, Thin);
					Place(R.X + R.Ox * Aside, R.Y + R.Oy * Aside, Thick, Thin, R.Age / 600.0);
				}
				if (Held >= 0)
				{
					for (int J = 0; J + 1 < Across; ++J)
					{
						Four(Held + J, Held + J + 1, First + J + 1, First + J);
					}
				}
				Held = First;
			}
		}
	}
}
