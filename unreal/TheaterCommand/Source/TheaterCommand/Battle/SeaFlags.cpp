#include "Battle/SeaFlags.h"

#include "Battle/ShipDecks.h"

#include <algorithm>
#include <cmath>

namespace SeaFlags
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		double Hash(uint32_t Seed, uint32_t K)
		{
			uint32_t H = Seed * 2654435761u + K * 2246822519u + 374761393u;
			H = (H ^ (H >> 15)) * 2246822519u;
			H = (H ^ (H >> 13)) * 3266489917u;
			H ^= H >> 16;
			return static_cast<double>(H) / 4294967296.0;
		}

		double Turned(double Angle)
		{
			return std::remainder(Angle, 2.0 * Pi);
		}

		/** How far along the whole fly row J still reaches: its end is shot and blown away unevenly, more at the corners. */
		double Reach(const Cloth& Of, double Torn, int J)
		{
			const double Corner = std::abs(2.0 * J / Down - 1.0);
			return 1.0 - std::clamp(Torn, 0.0, 1.0) * (0.08 + 0.42 * Hash(Of.Seed, 40u + static_cast<uint32_t>(J)) + 0.14 * Corner);
		}
	}

	std::string FlagOf(const std::string& Nation, const std::string& Class)
	{
		if (Nation == "JPN")
		{
			return "JAP";
		}
		if (Nation == "GBR" || Nation == "UK")
		{
			return Class == "mv" ? "UK.trade" : "UK.navy";
		}
		return Nation;
	}

	bool Flies(const std::string& Class)
	{
		return Class != "ss";
	}

	Spot HoistOf(const std::string& Class, double Long, const P3& Ensign, const ShipDecks::Grid* Decks)
	{
		Spot Out;
		Out.Head = Ensign;
		// (three by two, as the table's flags all are; a battle ensign was the biggest she had: some 7 m on a battleship,
		// 4 m on a destroyer. [EST] by her length)
		Out.Fly = std::clamp(1.6 + 0.023 * Long, 3.6, 7.2);
		if (Class == "mv")
		{
			Out.Fly = std::min(Out.Fly, 4.2); // (no more than her stern's staff holds clear of the rail)
		}
		else if (Decks && Decks->Good())
		{
			// (a model's socket hangs clear abaft the mast, where few of them have a gaff to reach it, and a flag there floats in
			// the air; or it is on the staff on her stern. The flag is bent on to a mast itself: the one the socket belongs to, or,
			// for a small ship, the tallest she has, at its head)
			const bool bStern = Ensign.X > 0.35 * Long;
			const ShipDecks::Pole* On = nullptr;
			double Best = 1.0e9;
			for (const ShipDecks::Pole& Pole : Decks->Poles)
			{
				double X = 0.0, Y = 0.0;
				Pole.At(Ensign.Z, X, Y);
				const double Before = Ensign.X - X;
				const double Worth = bStern ? (Pole.Z[1] > Ensign.Z + 3.0 ? -Pole.Z[1] : 1.0e9)
					: Before > -1.0 && Before < 6.5 && std::abs(Y - Ensign.Y) < 1.0 && Pole.Z[0] < Ensign.Z - 1.0 && Pole.Z[1] > Ensign.Z - 4.0 ? std::abs(Before) + std::max(0.0, Ensign.Z - Pole.Z[1]) : 1.0e9;
				if (Worth < Best)
				{
					Best = Worth;
					On = &Pole;
				}
			}
			if (On)
			{
				Out.Head.Z = bStern ? On->Z[1] - 0.2 : std::min(Ensign.Z, On->Z[1] - 0.2);
				On->At(Out.Head.Z, Out.Head.X, Out.Head.Y);
				Out.bMast = true;
				Out.bMasthead = bStern;
			}
		}
		if (Class != "mv" && !Out.bMasthead && Decks && Decks->Good())
		{
			// (a mast low over her after upperworks takes a smaller one: its foot clear of the highest deck or roof it streams over)
			double Highest = -1.0e6;
			for (double Off = 1.5; Off <= Out.Fly; Off += 0.5)
			{
				for (double Side = -0.7 * Off; Side <= 0.7 * Off; Side += 0.5)
				{
					const double C = std::floor((Out.Head.X + Off - Decks->X0) / Decks->Cell), R = std::floor((Out.Head.Y + Side - Decks->Y0) / Decks->Cell);
					if (C >= 0.0 && R >= 0.0 && C < Decks->Cols && R < Decks->Rows)
					{
						const double Deck = Decks->Deck[static_cast<size_t>(R) * static_cast<size_t>(Decks->Cols) + static_cast<size_t>(C)];
						Highest = Deck < Out.Head.Z - 1.0 ? std::max(Highest, Deck) : Highest;
					}
				}
			}
			Out.Fly = std::clamp(1.5 * (Out.Head.Z - Highest - 0.6), 3.6, Out.Fly);
		}
		Out.Hoist = Out.Fly / 1.5;
		return Out;
	}

	void Step(Cloth& Of, double AirX, double AirY, double Fly, double Dt)
	{
		const double Took = std::isfinite(Dt) ? std::clamp(Dt, 0.0, 0.25) : 0.0;
		const double Wide = std::max(Fly, 0.5);
		if (!std::isfinite(AirX) || !std::isfinite(AirY))
		{
			AirX = AirY = 0.0;
		}
		Of.Age += Took;
		// (the wind is never steady: gusts of some seconds, each ship's her own)
		const double Mine = Hash(Of.Seed, 1u) * 2.0 * Pi;
		const double Gust = 1.0 + 0.13 * std::sin(0.61 * Of.Age + Mine) + 0.08 * std::sin(1.57 * Of.Age + 2.3 * Mine);
		const double Blows = std::min(std::hypot(AirX, AirY), 40.0) * Gust;
		const double Veer = 0.10 * std::sin(0.43 * Of.Age + 1.7 * Mine);
		const double Want = Blows > 0.2 ? std::atan2(AirY, AirX) + Veer : Of.Yaw;
		if (!Of.bSet)
		{
			Of.bSet = true;
			Of.Yaw = Turned(Want);
			Of.Speed = Blows;
			Of.Wave = Hash(Of.Seed, 2u) * 2.0 * Pi;
			Of.Ripple = Hash(Of.Seed, 3u) * 2.0 * Pi;
		}
		Of.Speed += (Blows - Of.Speed) * (1.0 - std::exp(-Took / 0.7));
		Of.Yaw = Turned(Of.Yaw + Turned(Want - Of.Yaw) * (1.0 - std::exp(-Took * std::clamp(Of.Speed / Wide, 0.15, 3.0))));
		// (a wave runs down the cloth at about half the air's speed, its length about the fly's: a battleship's flag beats
		// about once a second in 14 m/s of air, a destroyer's twice)
		const double Beats = std::clamp(0.5 * Of.Speed / Wide, 0.12, 3.0);
		Of.Wave = Turned(Of.Wave + 2.0 * Pi * Beats * Took);
		Of.Ripple = Turned(Of.Ripple + 2.0 * Pi * 1.73 * Beats * Took);
	}

	void Lay(const Cloth& Of, const P3& Head, const P3& Up, double Hoist, double Fly, double Torn, float* At, float* Facing, float* Shade)
	{
		const double Speed = Of.Speed;
		// (stretched out in a stiff breeze, hanging down in a light one)
		const double Hangs = Speed > 0.05 ? std::atan(std::pow(3.4 / Speed, 2.0)) : 0.5 * Pi;
		const double Slack = Hangs / (0.5 * Pi);
		// (the steepest the cloth stands across the wind: a long roll and a quicker ripple on it, both growing toward the fly)
		const double Roll = 0.50 + 0.30 * Slack, Rip = 0.26 - 0.10 * Slack;
		const double DX = std::cos(Of.Yaw), DY = std::sin(Of.Yaw);
		// (the folds lean: the foot of the cloth runs a little behind its head. Each piece's angles once for all the rows, the
		// rows' share turned on to them, so that a fleet's flags cost a tenth of a millisecond a frame and not a third)
		struct Piece
		{
			double Roll[2], Ripple[2], Out, Drop; // (the sine and cosine of each wave, and how far it goes out and down)
		};
		Piece Pieces[Along + 1];
		for (int I = 1; I <= Along; ++I)
		{
			const double S = (I - 0.5) / Along, Grows = 0.30 + 0.70 * S, Hung = Hangs * (0.55 + 0.45 * S);
			const double First = 2.0 * Pi * 1.05 * S - Of.Wave, Second = 2.0 * Pi * 2.30 * S - Of.Ripple;
			Pieces[I] = { { Grows * Roll * std::sin(First), Grows * Roll * std::cos(First) }, { Grows * Rip * std::sin(Second), Grows * Rip * std::cos(Second) }, std::cos(Hung), std::sin(Hung) };
		}
		P3 Laid[Down + 1][Along + 1];
		double Slope[Down + 1][Along + 1];
		for (int J = 0; J <= Down; ++J)
		{
			const double V = static_cast<double>(J) / Down;
			const double Long = Fly * Reach(Of, Torn, J);
			P3 P{ Head.X - Up.X * Hoist * V, Head.Y - Up.Y * Hoist * V, Head.Z - Up.Z * Hoist * V };
			Laid[J][0] = P;
			Slope[J][0] = 0.0;
			const double RollS = std::sin(0.8 * V), RollC = std::cos(0.8 * V), RipS = std::sin(1.5 * V), RipC = std::cos(1.5 * V), Step1 = Long / Along;
			for (int I = 1; I <= Along; ++I)
			{
				const Piece& At1 = Pieces[I];
				const double Across = At1.Roll[0] * RollC + At1.Roll[1] * RollS + At1.Ripple[0] * RipC + At1.Ripple[1] * RipS;
				// (a sine by its series, true to a thousandth at the steepest it stands, 1 radian; its cosine from it, so that
				// the piece keeps its length)
				const double Two = Across * Across, Side = Across * (1.0 - Two / 6.0 * (1.0 - Two / 20.0)), Level = std::sqrt(std::max(0.0, 1.0 - Side * Side));
				P.X += (DX * Level * At1.Out - DY * Side) * Step1;
				P.Y += (DY * Level * At1.Out + DX * Side) * Step1;
				P.Z -= Level * At1.Drop * Step1;
				Laid[J][I] = P;
				Slope[J][I] = Across;
			}
		}
		for (int J = 0; J <= Down; ++J)
		{
			for (int I = 0; I <= Along; ++I)
			{
				const P3 &A = Laid[J][std::max(I - 1, 0)], &B = Laid[J][std::min(I + 1, Along)], &C = Laid[std::max(J - 1, 0)][I], &D = Laid[std::min(J + 1, Down)][I];
				const P3 Out{ B.X - A.X, B.Y - A.Y, B.Z - A.Z }, Foot{ D.X - C.X, D.Y - C.Y, D.Z - C.Z };
				P3 N{ Out.Y * Foot.Z - Out.Z * Foot.Y, Out.Z * Foot.X - Out.X * Foot.Z, Out.X * Foot.Y - Out.Y * Foot.X };
				const double Size = std::sqrt(N.X * N.X + N.Y * N.Y + N.Z * N.Z);
				N = Size > 1.0e-9 ? P3{ N.X / Size, N.Y / Size, N.Z / Size } : P3{ -DY, DX, 0.0 };
				const int K = J * (Along + 1) + I;
				At[3 * K] = static_cast<float>(Laid[J][I].X);
				At[3 * K + 1] = static_cast<float>(Laid[J][I].Y);
				At[3 * K + 2] = static_cast<float>(Laid[J][I].Z);
				Facing[3 * K] = static_cast<float>(N.X);
				Facing[3 * K + 1] = static_cast<float>(N.Y);
				Facing[3 * K + 2] = static_cast<float>(N.Z);
				// (salt and funnel soot, worst at the fly and the foot, and blacker on a ship that has been hit)
				const double S = static_cast<double>(I) / Along, V = static_cast<double>(J) / Down;
				const double Grime = 0.10 * S + 0.05 * V + 0.06 * Hash(Of.Seed, 100u + static_cast<uint32_t>(K)) + 0.45 * std::clamp(Torn, 0.0, 1.0) * (0.35 + 0.65 * S);
				const double Fold = 0.16 * std::abs(Slope[J][I]);
				Shade[K] = static_cast<float>(std::clamp(0.95 - Grime - Fold, 0.15, 1.0));
			}
		}
	}

	void Picture(const Cloth& Of, double Torn, int I, int J, float& OutU, float& OutV)
	{
		OutU = static_cast<float>(static_cast<double>(I) / Along * Reach(Of, Torn, J));
		OutV = static_cast<float>(static_cast<double>(J) / Down);
	}

	void Triangles(uint32_t First, uint32_t* Into)
	{
		for (int J = 0; J < Down; ++J)
		{
			for (int I = 0; I < Along; ++I)
			{
				const uint32_t A = First + static_cast<uint32_t>(J * (Along + 1) + I), B = A + 1, C = A + static_cast<uint32_t>(Along + 1), D = C + 1;
				// (the engine's front is the side from which the corners run the other way round to their cross's)
				for (const uint32_t Corner : { A, C, B, B, C, D })
				{
					*Into++ = Corner;
				}
			}
		}
	}
}
