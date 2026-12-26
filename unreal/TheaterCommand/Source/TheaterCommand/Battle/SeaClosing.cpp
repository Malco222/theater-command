#include "Battle/SeaClosing.h"

#include "Battle/ShipDecks.h"

#include <algorithm>
#include <cmath>

namespace SeaClosing
{
	namespace
	{
		float Ease(float A, float B, float X)
		{
			const float T = std::clamp((X - A) / (B - A), 0.0f, 1.0f);
			return T * T * (3.0f - 2.0f * T);
		}
		uint32_t Dice(int32_t I, int32_t J, uint32_t Seed)
		{
			uint32_t H = static_cast<uint32_t>(I) * 374761393u + static_cast<uint32_t>(J) * 668265263u + Seed * 2246822519u;
			H = (H ^ (H >> 13)) * 1274126177u;
			return H ^ (H >> 16);
		}
		/** 0 to 1, wandering smoothly over a plane. */
		float Stray(float X, float Y, uint32_t Seed)
		{
			auto At = [Seed](int32_t I, int32_t J) { return static_cast<float>(Dice(I, J, Seed) & 0xFFFFu) / 65535.0f; };
			const float Fx = std::floor(X), Fy = std::floor(Y), U = X - Fx, V = Y - Fy, Su = U * U * (3.0f - 2.0f * U), Sv = V * V * (3.0f - 2.0f * V);
			const int32_t I = static_cast<int32_t>(Fx), J = static_cast<int32_t>(Fy);
			const float A = At(I, J) + (At(I + 1, J) - At(I, J)) * Su, B = At(I, J + 1) + (At(I + 1, J + 1) - At(I, J + 1)) * Su;
			return A + (B - A) * Sv;
		}
		/** How far under or over the sea a point of her is and still in the broken water (metres). [EST] */
		constexpr double Band = 0.9;
		/** How far the net reaches past her (metres), and how much of her height it holds should she roll over. [EST] */
		constexpr double Past = 12.0, Tall = 16.0;
		/** How long new foam stays thick and old foam lies (seconds), and how fast they spread (square metres a second). [EST] */
		constexpr float NewLasts = 3.2f, OldLasts = 20.0f, NewSpreads = 1.6f, OldSpreads = 1.5f;
		/** How much of what the sea does at her side it does a net's cell further out. [EST] */
		constexpr float Reaches = 0.74f;
		/** The longest step it takes at once (seconds), the longest leap it follows, and how long a ship seen late has lain so. */
		constexpr double Longest = 0.1, Leap = 3.0, Lately = 5.0;
		/** How quickly the white comes where the sea reaches her (seconds). [EST] */
		constexpr float Whitens = 0.3f;
		/** Along her edge the sea leaps up in about every such stretch (metres) once in so long (seconds), if it comes fast enough to
		 * throw it this high (metres). [EST] */
		constexpr double Stretch = 2.7, Turn = 1.05;
		constexpr float Least = 0.35f;
		/** The sea before what of her faces the way she goes counts as coming up her this fast (metres a second) for each square of a
		 * metre a second she makes: a bow wave stands as high as her way squared. [EST] */
		constexpr double Pushes = 0.09;
		/** So fast it is a whole bow wave: how much less of it there is a net's cell further out, for how many cells, how quickly it
		 * comes (seconds), for it runs before her and is under her in a moment, and how high it stands (metres). [EST] */
		constexpr double Whole = 1.6;
		constexpr float RunsOut = 0.17f, RamsIn = 0.07f, RamsUp = 1.2f;
		constexpr int RunsFor = 5;
		/** How far aft of where she broke her rest shows its open end to the sea (metres). */
		constexpr double OpenEnd = 1.8;
		/** The net turns with her once she lies so far across it (the sine of it), as long as she lies so level that she has a way (the cosine). */
		constexpr double TurnsAt = 0.10, LevelBy = 0.35;
		/** Foam she leaves behind is gone when the net's edge comes to it: over so many metres. [EST] */
		constexpr double Hem = 9.0;
		/** How long water thrown up so high is in the air (seconds). */
		double Airborne(float High) { return 2.0 * std::sqrt(2.0 * High / 9.81); }
	}

	void Take(const ShipDecks::Grid& Of, Skin& Out)
	{
		Out = Skin();
		if (!Of.Good() || Of.Side[0].empty() || Of.Side[1].empty())
		{
			return;
		}
		const int Every = std::max(1, static_cast<int>(std::lround(1.0 / Of.Cell)));
		const float Step = static_cast<float>(Every * Of.Cell);
		auto Put = [&Out](double X, double Y, double Z, float FacesAhead, float FacesRight, float FacesUp)
		{
			Out.Ahead.push_back(static_cast<float>(-X));
			Out.Right.push_back(static_cast<float>(-Y));
			Out.Up.push_back(static_cast<float>(Z));
			Out.FacesAhead.push_back(FacesAhead);
			Out.FacesRight.push_back(FacesRight);
			Out.FacesUp.push_back(FacesUp);
		};
		// Her decks and roofs, and the walls between two that lie at different heights.
		auto TopAt = [&Of](int C, int R) { return C >= 0 && R >= 0 && C < Of.Cols && R < Of.Rows ? Of.Deck[static_cast<size_t>(R) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(C)] : ShipDecks::Grid::Nothing; };
		for (int R = 0; R < Of.Rows; R += Every)
		{
			for (int C = 0; C < Of.Cols; C += Every)
			{
				const float Here = TopAt(C, R);
				if (Here <= ShipDecks::Grid::Nothing)
				{
					continue;
				}
				const double X = Of.X0 + (C + 0.5) * Of.Cell, Y = Of.Y0 + (R + 0.5) * Of.Cell;
				Put(X, Y, Here, 0.0f, 0.0f, 1.0f);
				const float Bow = TopAt(C - Every, R), Starboard = TopAt(C, R - Every), Port = TopAt(C, R + Every);
				float Low = Here;
				for (const float Beside : { Bow, TopAt(C + Every, R), Starboard, Port })
				{
					Low = Beside > ShipDecks::Grid::Nothing ? std::min(Low, Beside) : Low;
				}
				for (float Z = Here - Step; Z > Low + 0.5f * Step; Z -= Step)
				{
					// (a wall faces the side on which the deck beside it is lower)
					const bool bAhead = Bow < Z;
					Put(X, Y, Z, bAhead ? 1.0f : 0.0f, bAhead ? 0.0f : (Starboard < Z ? 1.0f : 0.0f) - (Port < Z ? 1.0f : 0.0f), 0.0f);
				}
			}
		}
		// Her sides from her keel up, and her bottom between them; her sides face ahead as far as she widens from her stem there.
		auto Ahead = [&Of, Every, Step](int Hand, int L, int C)
		{
			auto OutAt = [&Of, Hand, L](int At)
			{
				const float Is = At >= 0 && At < Of.Cols ? Of.Side[Hand][static_cast<size_t>(L) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(At)] : ShipDecks::Grid::Nothing;
				return Is <= ShipDecks::Grid::Nothing ? 0.0f : std::fabs(Is);
			};
			const float Widens = (OutAt(C + 2 * Every) - OutAt(C - 2 * Every)) / (4.0f * Step);
			return Widens / std::sqrt(1.0f + Widens * Widens);
		};
		double Fore = 1.0e9, Aft = -1.0e9;
		for (int C = 0; C < Of.Cols; C += Every)
		{
			const double X = Of.X0 + (C + 0.5) * Of.Cell;
			bool bBottom = false;
			for (int L = 0; L < Of.Tall; L += Every)
			{
				const double Z = Of.Z0 + (L + 0.5) * Of.Cell;
				const float Left = Of.Side[0][static_cast<size_t>(L) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(C)], Right = Of.Side[1][static_cast<size_t>(L) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(C)];
				if (Left <= ShipDecks::Grid::Nothing || Right <= ShipDecks::Grid::Nothing)
				{
					continue;
				}
				if (!bBottom)
				{
					bBottom = true;
					for (double Y = -std::fabs(Right); Y < std::fabs(Left); Y += Step)
					{
						Put(X, Y, Z, 0.0f, 0.0f, -1.0f);
					}
				}
				const float OnLeft = Ahead(0, L, C), OnRight = Ahead(1, L, C);
				Put(X, std::fabs(Left), Z, OnLeft, -std::sqrt(1.0f - OnLeft * OnLeft), 0.0f);
				Put(X, -std::fabs(Right), Z, OnRight, std::sqrt(1.0f - OnRight * OnRight), 0.0f);
				if (Z < 2.0)
				{
					Out.Out = std::max({ Out.Out, static_cast<double>(std::fabs(Left)), static_cast<double>(std::fabs(Right)) });
				}
				Fore = std::min(Fore, X);
				Aft = std::max(Aft, X);
			}
		}
		Out.Long = std::max(Aft - Fore, 0.0);
		if (Out.Long < 10.0)
		{
			Out = Skin();
		}
	}

	void Water::Begin(const Skin& Hers, const Pose& Is)
	{
		// The net: along her as she lies now, a point a metre or two apart, and round her as far as her upperworks reach on their side.
		Lies = FleetWake::Closing();
		Lies.Cell = std::clamp(Hers.Long / 140.0, 0.9, 1.7);
		const double Flat = std::max(std::hypot(Is.Rest.Ahead[0], Is.Rest.Ahead[1]), 1.0e-3);
		Lies.WayX = Is.Rest.Ahead[0] / Flat;
		Lies.WayY = Is.Rest.Ahead[1] / Flat;
		Lies.Down = static_cast<int>(std::ceil((Hers.Long + 2.0 * Past) / Lies.Cell)) + 1;
		Lies.Over = static_cast<int>(std::ceil(2.0 * (std::max(Hers.Out, 4.0) + Tall) / Lies.Cell)) + 1;
		const double Along = 0.5 * (Lies.Down - 1) * Lies.Cell, Across = 0.5 * (Lies.Over - 1) * Lies.Cell;
		Lies.X = Is.Rest.At[0] - Lies.WayX * Along - Lies.WayY * Across;
		Lies.Y = Is.Rest.At[1] - Lies.WayY * Along + Lies.WayX * Across;
		const size_t Many = static_cast<size_t>(Lies.Down) * static_cast<size_t>(Lies.Over);
		for (std::vector<float>* One : { &Lies.Fresh, &Lies.Old, &Lies.Up, &Meets, &Comes, &Rams, &Spare, &Before })
		{
			One->assign(Many, 0.0f);
		}
		Flies.clear();
		GoneOn = GoneOver = 0;
		Goes = 0.0;
		bBegun = true;
		bAny = false;
	}

	void Water::Swing(const Pose& Is)
	{
		// (many go round as they go down, their rudder jammed: the net turns with her a little at a time, or her bow would stand out
		// of it over bare water; what lies on the sea stays where it is)
		const double Flat = std::hypot(Is.Rest.Ahead[0], Is.Rest.Ahead[1]);
		if (Flat < LevelBy)
		{
			return;
		}
		const double Ax = Is.Rest.Ahead[0] / Flat, Ay = Is.Rest.Ahead[1] / Flat;
		if (Ax * Lies.WayX + Ay * Lies.WayY > 0.0 && std::fabs(Ax * Lies.WayY - Ay * Lies.WayX) < TurnsAt)
		{
			return;
		}
		const double Along = 0.5 * (Lies.Down - 1) * Lies.Cell, Across = 0.5 * (Lies.Over - 1) * Lies.Cell;
		const double X = Lies.X + Lies.WayX * Along + Lies.WayY * Across - Ax * Along - Ay * Across, Y = Lies.Y + Lies.WayY * Along - Lies.WayX * Across - Ay * Along + Ax * Across;
		for (std::vector<float>* One : { &Lies.Fresh, &Lies.Old, &Lies.Up })
		{
			std::fill(Spare.begin(), Spare.end(), 0.0f);
			for (int R = 1; R + 1 < Lies.Down; ++R)
			{
				for (int C = 1; C + 1 < Lies.Over; ++C)
				{
					const double Dx = X + (Ax * R + Ay * C) * Lies.Cell - Lies.X, Dy = Y + (Ay * R - Ax * C) * Lies.Cell - Lies.Y;
					const double Row = (Dx * Lies.WayX + Dy * Lies.WayY) / Lies.Cell, Column = (Dx * Lies.WayY - Dy * Lies.WayX) / Lies.Cell;
					const int R0 = static_cast<int>(std::floor(Row)), C0 = static_cast<int>(std::floor(Column));
					if (R0 < 1 || C0 < 1 || R0 + 2 >= Lies.Down || C0 + 2 >= Lies.Over)
					{
						continue;
					}
					// (a cubic, not a straight line between points: it keeps the white as crisp as it was)
					auto Cubic = [](const float* P, int Step, float F)
					{
						const float A = P[-Step], B = P[0], D = P[Step], E = P[2 * Step];
						return B + 0.5f * F * (D - A + F * (2.0f * A - 5.0f * B + 4.0f * D - E + F * (3.0f * (B - D) + E - A)));
					};
					const float Fr = static_cast<float>(Row - R0), Fc = static_cast<float>(Column - C0);
					float Rows[4];
					for (int K = 0; K < 4; ++K)
					{
						Rows[K] = Cubic(One->data() + (R0 + K - 1) * Lies.Over + C0, 1, Fc);
					}
					Spare[static_cast<size_t>(R * Lies.Over + C)] = std::clamp(Cubic(Rows + 1, 1, Fr), 0.0f, One == &Lies.Up ? 12.0f : 1.0f);
				}
			}
			One->swap(Spare);
		}
		Lies.X = X;
		Lies.Y = Y;
		Lies.WayX = Ax;
		Lies.WayY = Ay;
	}

	void Water::Follow(const Pose& Is)
	{
		// (she still has some way on: the net goes with her by whole points, and what lies on the water stays where it is)
		const double Cx = Lies.X + (Lies.WayX * 0.5 * (Lies.Down - 1) + Lies.WayY * 0.5 * (Lies.Over - 1)) * Lies.Cell, Cy = Lies.Y + (Lies.WayY * 0.5 * (Lies.Down - 1) - Lies.WayX * 0.5 * (Lies.Over - 1)) * Lies.Cell;
		const double Dx = Is.Rest.At[0] - Cx, Dy = Is.Rest.At[1] - Cy;
		const int R = static_cast<int>(std::lround((Dx * Lies.WayX + Dy * Lies.WayY) / Lies.Cell)), C = static_cast<int>(std::lround((Dx * Lies.WayY - Dy * Lies.WayX) / Lies.Cell));
		if (std::abs(R) < 3 && std::abs(C) < 3)
		{
			return;
		}
		Lies.X += (Lies.WayX * R + Lies.WayY * C) * Lies.Cell;
		Lies.Y += (Lies.WayY * R - Lies.WayX * C) * Lies.Cell;
		GoneOn += R;
		GoneOver += C;
		for (std::vector<float>* One : { &Lies.Fresh, &Lies.Old, &Lies.Up })
		{
			for (int Y = 0; Y < Lies.Down; ++Y)
			{
				for (int X = 0; X < Lies.Over; ++X)
				{
					const int Y0 = Y + R, X0 = X + C;
					const bool bInside = Y > 0 && X > 0 && Y + 1 < Lies.Down && X + 1 < Lies.Over; // (its edge stays bare)
					Spare[static_cast<size_t>(Y * Lies.Over + X)] = bInside && Y0 >= 0 && X0 >= 0 && Y0 < Lies.Down && X0 < Lies.Over ? (*One)[static_cast<size_t>(Y0 * Lies.Over + X0)] : 0.0f;
				}
			}
			One->swap(Spare);
		}
	}

	void Water::Touch(const Skin& Hers, const Pose& Was, const Pose& Is, double Passed, double Bare)
	{
		const bool bPushes = Bare > 0.0 && Passed > 0.0 && Was.bBroken == Is.bBroken;
		std::fill(Rams.begin(), Rams.end(), 0.0f);
		std::fill(Meets.begin(), Meets.end(), 0.0f);
		std::fill(Comes.begin(), Comes.end(), 0.0f);
		const float Per = static_cast<float>(1.0 / Lies.Cell);
		for (size_t K = 0; K < Hers.Ahead.size(); ++K)
		{
			const double A = Hers.Ahead[K], S = Hers.Right[K], U = Hers.Up[K];
			const bool bFore = Is.bBroken && A > Is.Cut;
			const Lie& Now = bFore ? Is.Fore : Is.Rest;
			const double Z = Now.At[2] + Now.Ahead[2] * A + Now.Right[2] * S + Now.Up[2] * U;
			if (Z > Band || Z < -Band)
			{
				continue;
			}
			const Lie& Then = bFore && Was.bBroken ? Was.Fore : Was.Rest;
			const double Z0 = Then.At[2] + Then.Ahead[2] * A + Then.Right[2] * S + Then.Up[2] * U;
			const double Dx = Now.At[0] + Now.Ahead[0] * A + Now.Right[0] * S + Now.Up[0] * U - Lies.X, Dy = Now.At[1] + Now.Ahead[1] * A + Now.Right[1] * S + Now.Up[1] * U - Lies.Y;
			const float Y = static_cast<float>(Dx * Lies.WayX + Dy * Lies.WayY) * Per, X = static_cast<float>(Dx * Lies.WayY - Dy * Lies.WayX) * Per;
			const int R = static_cast<int>(std::floor(Y)), C = static_cast<int>(std::floor(X));
			if (R < 1 || C < 1 || R + 2 >= Lies.Down || C + 2 >= Lies.Over)
			{
				continue;
			}
			// (how fast it goes over the sea there, and how squarely into it: her bows, a wall, her deck as her bow goes under, the open
			// end where she broke, and her side as she goes round)
			double Push = 0.0;
			if (bPushes)
			{
				const bool bOpen = Is.bBroken && !bFore && A > Is.Cut - OpenEnd;
				const double Fa = bOpen ? 1.0 : Hers.FacesAhead[K], Fr = bOpen ? 0.0 : Hers.FacesRight[K], Fu = bOpen ? 0.0 : Hers.FacesUp[K];
				double Makes[2], Into = 0.0;
				for (int I = 0; I < 2; ++I)
				{
					Makes[I] = (Now.At[I] - Then.At[I] + (Now.Ahead[I] - Then.Ahead[I]) * A + (Now.Right[I] - Then.Right[I]) * S + (Now.Up[I] - Then.Up[I]) * U) / Passed;
					Into += Makes[I] * (Now.Ahead[I] * Fa + Now.Right[I] * Fr + Now.Up[I] * Fu);
				}
				Push = Pushes * Bare * std::min(std::hypot(Makes[0], Makes[1]), 20.0) * std::clamp(Into, 0.0, 20.0);
			}
			const float Near = 1.0f - static_cast<float>(std::fabs(Z) / Band), Rate = static_cast<float>((Passed > 0.0 ? std::fabs(Z0 - Z) / Passed : 0.0) + Push), Ram = static_cast<float>(std::min(Push / Whole, 1.0)), Fy = Y - static_cast<float>(R), Fx = X - static_cast<float>(C);
			const float Shares[4] = { (1.0f - Fy) * (1.0f - Fx), (1.0f - Fy) * Fx, Fy * (1.0f - Fx), Fy * Fx };
			const size_t First = static_cast<size_t>(R * Lies.Over + C), At[4] = { First, First + 1, First + static_cast<size_t>(Lies.Over), First + static_cast<size_t>(Lies.Over) + 1 };
			for (int I = 0; I < 4; ++I)
			{
				const float Has = Near * std::min(2.2f * Shares[I], 1.0f);
				if (Has > Meets[At[I]])
				{
					Meets[At[I]] = Has;
					Comes[At[I]] = Rate;
				}
				Rams[At[I]] = std::max(Rams[At[I]], std::min(2.2f * Shares[I], 1.0f) * std::min(1.6f * Near, 1.0f) * Ram);
			}
		}
		// (and a few metres out from her, less and less)
		const int Over = Lies.Over;
		for (int Pass = 0; Pass < 2; ++Pass)
		{
			Spare = Meets;
			Before = Comes;
			for (int R = 1; R + 1 < Lies.Down; ++R)
			{
				const float* const Has = Spare.data() + R * Over;
				const float* const Rose = Before.data() + R * Over;
				float* const Near = Meets.data() + R * Over;
				float* const Rises = Comes.data() + R * Over;
				for (int C = 1; C + 1 < Over; ++C)
				{
					const float Most = Reaches * std::max(std::max(Has[C - 1], Has[C + 1]), std::max(Has[C - Over], Has[C + Over]));
					const float Fast = std::max(std::max(Rose[C - 1], Rose[C + 1]), std::max(Rose[C - Over], Rose[C + Over]));
					Rises[C] = Most > Near[C] ? std::max(Rises[C], Fast) : Rises[C];
					Near[C] = std::max(Near[C], Most);
				}
			}
		}
		for (int Pass = 0; bPushes && Pass < RunsFor; ++Pass)
		{
			Spare = Rams;
			for (int R = 1; R + 1 < Lies.Down; ++R)
			{
				const float* const Has = Spare.data() + R * Over;
				float* const Runs = Rams.data() + R * Over;
				for (int C = 1; C + 1 < Over; ++C)
				{
					const float Beside = std::max(std::max(Has[C - 1], Has[C + 1]), std::max(Has[C - Over], Has[C + Over]));
					const float Askew = std::max(std::max(Has[C - Over - 1], Has[C - Over + 1]), std::max(Has[C + Over - 1], Has[C + Over + 1]));
					Runs[C] = std::max(Runs[C], std::max(Beside - RunsOut, Askew - 1.41f * RunsOut));
				}
			}
		}
	}

	void Water::Go(double Passed)
	{
		// (each point: what the sea throws white where it comes over her now; what is there already spreads and fades)
		const float Dt = static_cast<float>(Passed), Clock = static_cast<float>(T - std::floor(T / 4096.0) * 4096.0), Cell = static_cast<float>(Lies.Cell), Runs = Dt / (Cell * Cell);
		const float KeepNew = std::exp(-Dt / NewLasts), KeepOld = std::exp(-Dt / OldLasts), Sinks = std::exp(-Dt / 0.45f), Grows = 1.0f - std::exp(-Dt / Whitens), RunsUp = 1.0f - std::exp(-Dt / RamsIn);
		const float MixNew = std::min(NewSpreads * Runs, 0.2f), MixOld = std::min(OldSpreads * Runs, 0.2f), MixUp = std::min(1.1f * Runs, 0.2f);
		const int Over = Lies.Over;
		// (what she runs away from thins out toward the net's edge, or it would end there in a line)
		const float Leaves = Dt * static_cast<float>(7.0 * std::max(Goes, 0.0) / Hem), Wide = static_cast<float>(Hem);
		auto Ends = [Leaves, Wide, Cell](int From, int Of)
		{
			const float Off = std::max(1.0f - static_cast<float>(std::min(From, Of - 1 - From)) * Cell / Wide, 0.0f);
			return Leaves * Off;
		};
		auto Spread = [&](std::vector<float>& Of, float Mix, float Keep)
		{
			for (int R = 1; R + 1 < Lies.Down; ++R)
			{
				const float* const Is = Of.data() + R * Over;
				float* const Made = Spare.data() + R * Over;
				const float KeepHere = Keep * std::exp(-Ends(R, Lies.Down));
				for (int C = 1; C + 1 < Over; ++C)
				{
					Made[C] = (Is[C] + Mix * (Is[C - 1] + Is[C + 1] + Is[C - Over] + Is[C + Over] - 4.0f * Is[C])) * KeepHere;
				}
			}
			Of.swap(Spare);
		};
		std::fill(Spare.begin(), Spare.end(), 0.0f); // (its edge stays bare)
		Spread(Lies.Fresh, MixNew, KeepNew);
		Spread(Lies.Old, MixOld, KeepOld);
		Spread(Lies.Up, MixUp, Sinks);
		float Most = 0.0f;
		for (int R = 1; R + 1 < Lies.Down; ++R)
		{
			for (int C = 1; C + 1 < Over; ++C)
			{
				const size_t K = static_cast<size_t>(R * Over + C);
				if (Meets[K] > 0.0f || Rams[K] > 0.0f)
				{
					// (it surges: now here, now there, in heaves a few metres wide that come and go in a second or two)
					const float Y = static_cast<float>(R) * Cell, X = static_cast<float>(C) * Cell, Hard = Ease(0.02f, 0.50f, Comes[K]), Fierce = Ease(0.8f, 4.0f, Comes[K]);
					const float Surge = Stray(Y / 6.5f + 0.55f * Clock, X / 6.5f - 0.35f * Clock, 11u), Finer = Stray(Y / 2.6f - 0.9f * Clock, X / 2.6f + 0.7f * Clock, 23u);
					const float Beats = std::clamp(0.30f + 1.05f * Surge + 0.5f * (Finer - 0.5f), 0.0f, 1.0f), New = Meets[K] * (0.42f + 0.78f * Hard) * Beats;
					Lies.Fresh[K] += std::max(std::min(1.15f * New, 1.0f) - Lies.Fresh[K], 0.0f) * Grows;
					Lies.Old[K] += std::max(std::min(Meets[K] * (0.40f + 0.55f * Hard) * (0.45f + 0.75f * Finer) + 0.35f * New, 1.0f) - Lies.Old[K], 0.0f) * Grows;
					const float Heaves = Meets[K] * Meets[K] * (0.25f + 1.65f * Hard + 1.4f * Fierce) * (0.10f + 1.30f * Surge * (0.3f + 1.1f * Finer));
					Lies.Up[K] += (std::max(Heaves, Lies.Up[K]) - Lies.Up[K]) * (1.0f - std::exp(-Dt / 0.22f));
					if (Rams[K] > 0.0f)
					{
						// (what she pushes before her: white to its foot, or her side would show dark between it and the sea)
						const float Ram = Rams[K], White = Ease(0.0f, 0.5f, Ram);
						Lies.Fresh[K] += std::max(std::min(1.25f * White * std::clamp(0.18f + 1.05f * Surge + 0.9f * (Finer - 0.5f), 0.0f, 1.0f), 1.0f) - Lies.Fresh[K], 0.0f) * RunsUp;
						Lies.Old[K] += std::max(White * (0.55f + 0.45f * Finer) - Lies.Old[K], 0.0f) * RunsUp;
						Lies.Up[K] = std::max(Lies.Up[K], RamsUp * Ram * Ram * std::clamp(0.30f + 1.0f * Surge + 0.6f * (Finer - 0.5f), 0.0f, 1.0f));
					}
				}
				Most = std::max({ Most, Lies.Fresh[K], Lies.Old[K] });
			}
		}
		bAny = Most > 0.012f;
	}

	void Water::Throw(double From)
	{
		// (each stretch of the sea has its own turns; where one begins and she is there and going fast, the water stands up at the
		// point where it is most at her. So it is the same water however many pictures a second there are)
		const int Side = std::max(1, static_cast<int>(std::lround(Stretch / Lies.Cell)));
		auto First = [Side](int Gone) { return ((-Gone) % Side + Side) % Side - Side; }; // (the stretches lie on the sea, the net goes with her)
		for (int R0 = First(GoneOn); R0 + 1 < Lies.Down; R0 += Side)
		{
			for (int C0 = First(GoneOver); C0 + 1 < Lies.Over; C0 += Side)
			{
				const int32_t I = (R0 + GoneOn) / Side, J = (C0 + GoneOver) / Side;
				const double Late = Turn * (Dice(I, J, 5u) & 0xFFFFu) / 65535.0, Is = std::floor((T + Late) / Turn);
				if (Is <= std::floor((From + Late) / Turn))
				{
					continue;
				}
				float Most = 0.0f;
				size_t Best = 0;
				for (int R = std::max(R0, 1); R < std::min(R0 + Side, Lies.Down - 1); ++R)
				{
					for (int C = std::max(C0, 1); C < std::min(C0 + Side, Lies.Over - 1); ++C)
					{
						const size_t K = static_cast<size_t>(R * Lies.Over + C);
						if (Meets[K] > Most)
						{
							Most = Meets[K];
							Best = K;
						}
					}
				}
				if (Most < 0.45f)
				{
					continue;
				}
				const uint32_t Seed = Dice(I, J, 31u + static_cast<uint32_t>(static_cast<int64_t>(Is)));
				const float Luck = static_cast<float>(Seed & 0xFFu) / 255.0f, Fast = Comes[Best];
				Thrown One;
				One.Tall = Most * (1.1f * Ease(0.05f, 0.50f, Fast) + 0.9f * Ease(0.4f, 2.0f, Fast) + 1.1f * Ease(1.5f, 6.0f, Fast)) * (0.35f + 1.45f * Luck * Luck);
				if (One.Tall < Least)
				{
					continue;
				}
				const double R = static_cast<double>(static_cast<int>(Best) / Lies.Over) + static_cast<double>((Seed >> 8) & 0xFFu) / 255.0 - 0.5, C = static_cast<double>(static_cast<int>(Best) % Lies.Over) + static_cast<double>((Seed >> 16) & 0xFFu) / 255.0 - 0.5;
				One.X = Lies.X + (Lies.WayX * R + Lies.WayY * C) * Lies.Cell;
				One.Y = Lies.Y + (Lies.WayY * R - Lies.WayX * C) * Lies.Cell;
				One.Born = Is * Turn - Late;
				One.Wide = (1.9f + 2.0f * static_cast<float>(Seed >> 24) / 255.0f) * (0.6f + 0.4f * std::min(One.Tall, 2.0f));
				One.Seed = Seed;
				Flies.push_back(One);
			}
		}
		std::erase_if(Flies, [this](const Thrown& Of) { return T - Of.Born >= Airborne(Of.Tall); });
		Lies.Leaps.clear();
		for (const Thrown& Of : Flies)
		{
			const float Since = static_cast<float>(std::max(T - Of.Born, 0.0) / Airborne(Of.Tall));
			Lies.Leaps.push_back({ Of.X, Of.Y, Of.Tall * 4.0f * Since * (1.0f - Since), Of.Wide * (0.65f + 0.55f * Since), Ease(0.0f, 0.12f, Since) * Ease(1.0f, 0.55f, Since), Of.Seed });
		}
	}

	double Bares(const std::string& How, double Been)
	{
		const double Falls = How == "break" ? 5.0 : How == "explode" ? 6.0 : How == "capsize" ? 15.0 : 0.0;
		const double Left = Falls > 0.0 ? std::clamp(1.0 - Been / Falls, 0.0, 1.0) : 1.0;
		return 1.0 - Left * Left; // (at half its height a bow wave hardly breaks)
	}

	void Water::Step(double Now, const Skin& Hers, const Pose& Is, double Been, double Bare)
	{
		if (!Hers.Good())
		{
			return;
		}
		const double Gone = Now - T;
		if (!bBegun || Gone < 0.0 || Gone > Leap)
		{
			// (seen for the first time, or after a leap of the clock: as if she had lain so for a while)
			Begin(Hers, Is);
			const int Runs = static_cast<int>(std::clamp(Been, 0.0, Lately) / 0.1);
			T = Now - 0.1 * Runs;
			Last = Is;
			for (int K = 0; K < Runs; ++K)
			{
				T += 0.1;
				if (K % 5 == 0)
				{
					Touch(Hers, Is, Is, 0.0, 0.0);
				}
				Go(0.1);
			}
			T = Now;
			Throw(Now); // (its leaps begin with the next picture: how fast she goes isn't known yet)
			return;
		}
		if (Gone < 1.0e-6)
		{
			return;
		}
		Swing(Is);
		Follow(Is);
		Goes = std::clamp(((Is.Rest.At[0] - Last.Rest.At[0]) * Lies.WayX + (Is.Rest.At[1] - Last.Rest.At[1]) * Lies.WayY) / Gone, 0.0, 20.0);
		Touch(Hers, Last, Is, Gone, std::clamp(Bare, 0.0, 1.0));
		const int Many = std::max(1, static_cast<int>(std::ceil(Gone / Longest)));
		const double Began = T;
		for (int K = 0; K < Many; ++K)
		{
			T = Began + Gone * (K + 1) / Many;
			Go(Gone / Many);
		}
		T = Now;
		Last = Is;
		Throw(Began);
	}

	void Water::Fade(double Now)
	{
		const double Gone = Now - T;
		if (!bBegun || Gone < 0.0 || Gone > 60.0)
		{
			bBegun = bAny = false;
			return;
		}
		std::fill(Meets.begin(), Meets.end(), 0.0f);
		std::fill(Rams.begin(), Rams.end(), 0.0f);
		Goes = 0.0;
		const int Many = std::max(1, static_cast<int>(std::ceil(Gone / 0.5)));
		for (int K = 0; K < Many && bAny; ++K)
		{
			T += Gone / Many;
			Go(Gone / Many);
		}
		T = Now;
		Throw(Now);
	}
}
