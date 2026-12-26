#include "Battle/SeaDamage.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace SeaDamage
{
	namespace
	{
		constexpr double Rad = 3.14159265358979 / 180.0;
		/** A picture is 1.7 times as wide as it is tall, or a little less. */
		constexpr double Aspect = 1.7;
		constexpr int Wide = SeaRush::Wide, Tall = SeaRush::Tall;
		constexpr double Cell = SeaRush::Cell;
		/** Men stand so far one behind the other on a hose (ShipCrew::Crew::Muster). */
		constexpr double Apart = 1.15;
		/** What a picture loses straight into the sun, with nothing of her in the sun, in the smoke, with something standing in
		 * its middle, and with bare steel close before it. */
		constexpr double Shade = 0.35, Dark = 0.45, Choked = 0.9, Bars = 2.6, Blank = 1.8;
		/** Half as thick as a great gun's barrel, and a little. */
		constexpr double Bore = 0.5;
		/** A man nearer than that fills the picture. */
		constexpr double TooNear = 2.6;

		double FarAt(const SeaRush::Stand& From, double Round, double Up)
		{
			const int C = static_cast<int>(std::floor(Round / Cell + 0.5 * Wide)), R = static_cast<int>(std::floor((Up - SeaRush::Low) / Cell));
			if (C < 0 || C >= Wide || R < 0 || R >= Tall) return -1.0;
			return SeaRush::Metres(From.Far[static_cast<size_t>(R) * static_cast<size_t>(Wide) + static_cast<size_t>(C)]);
		}
		/** 1 well inside Half, 0 past its edge. */
		double Inside(double Off, double Half) { return std::clamp((1.02 * Half - std::fabs(Off)) / (0.28 * Half), 0.0, 1.0); }
		double Mix(double A, double B, double U) { return A + (B - A) * U; }
		double UpOf(const Vec& Off) { return std::atan2(Off.Z, std::hypot(Off.X, Off.Y)) / Rad; }

		/** What of her stands every way from a place: once for all the ways it might look. */
		struct Steel
		{
			const SeaRush::Stand& From;
			std::vector<float> Close, Wall, Hers, Shone, Post; // 0 to 1 each, by the cell (Shone: of every other one, below 0 where it was not asked)

			Steel(const SeaRush::Stand& Stand, const Vec& Sun, const Floor& Her)
				: From(Stand), Close(SeaRush::Cells), Wall(SeaRush::Cells), Hers(SeaRush::Cells), Shone(SeaRush::Cells, -1.0f), Post(SeaRush::Cells)
			{
				const bool bSun = Sun.Length() > 0.5;
				for (int R = 0; R < Tall; ++R)
					for (int C = 0; C < Wide; ++C)
					{
						const size_t At = static_cast<size_t>(R * Wide + C);
						const double Yaw = (C + 0.5 - 0.5 * Wide) * Cell, Tilt = SeaRush::Low + (R + 0.5) * Cell, Far = FarAt(From, Yaw, Tilt);
						if (Far < 0.0 || Far > 34.0) continue;
						const Vec Way = SeaRush::WayOf(From.Yaw + Yaw, Tilt), P = From.Eye + Way * (Far - 0.25);
						Hers[At] = 1.0f;
						Close[At] = Far < 1.9 ? 1.0f : Far < 3.4 ? 0.4f : 0.0f;
						Wall[At] = Tilt < 0.0 ? 0.0f : Far < 9.0 ? 1.0f : Far < 16.0 ? 0.4f : 0.0f;
						const double Under = Her(P.X, P.Y);
						const bool bFlat = Way.Z < -0.1 && P.Z - Under < 0.7;
						if (bSun && (R + C) % 2 == 0) Shone[At] = static_cast<float>(SeaSoak::SunAt(P, Sun, Her) * (bFlat ? std::clamp(0.2 + 1.2 * Sun.Z, 0.0, 1.0) : 1.0));
						// (what stands up off her deck, or hangs over it, close by: a boat in its chocks, a mast, a ventilator)
						const Vec Before = From.Eye + Way * (Far - 0.6), Behind = From.Eye + Way * (Far + 0.5), Is = From.Eye + Way * Far;
						if (Far < 19.0 && std::max(std::fabs(Her(Before.X, Before.Y) - Is.Z), std::fabs(Her(Behind.X, Behind.Y) - Is.Z)) > 0.7) Post[At] = static_cast<float>(std::clamp((19.0 - Far) / 5.0, 0.0, 1.0));
					}
			}

			struct Sum
			{
				double Close = 0.0, Wall = 0.0, Hers = 0.0, Lit = 0.0, Post = 0.0;
			};
			Sum Of(double Yaw, double Tilt, double Half, double HalfUp) const
			{
				Sum Out;
				double Asked = 0.0, Above = 0.0, Middle = 0.0, Sunned = 0.0;
				for (int R = 0; R < Tall; ++R)
				{
					const double Up = SeaRush::Low + (R + 0.5) * Cell;
					if (std::fabs(Up - Tilt) > HalfUp) continue;
					for (int C = 0; C < Wide; ++C)
					{
						const double Aside = std::fabs((C + 0.5 - 0.5 * Wide) * Cell - Yaw) / Half;
						if (Aside > 1.0) continue;
						const size_t At = static_cast<size_t>(R * Wide + C);
						const double Counts = 1.0 - 0.8 * Aside * Aside; // (at its edge a post is a frame, and does no harm)
						Asked += 1.0;
						Middle += Counts;
						Above += Up > 0.0 ? 1.0 : 0.0;
						Out.Close += static_cast<double>(Close[At]);
						Out.Wall += static_cast<double>(Wall[At]);
						Out.Hers += static_cast<double>(Hers[At]);
						if (Shone[At] >= 0.0f)
						{
							Out.Lit += static_cast<double>(Shone[At]);
							Sunned += 1.0;
						}
						Out.Post += Counts * static_cast<double>(Post[At]);
					}
				}
				Out.Lit = Sunned > 0.0 ? Out.Lit / Sunned : 1.0;
				Out.Close /= std::max(Asked, 1.0);
				Out.Hers /= std::max(Asked, 1.0);
				Out.Wall /= std::max(Above, 1.0);
				Out.Post /= std::max(Middle, 1.0);
				return Out;
			}
		};

		/** How far along Way (of length 1) from Eye one of her houses stands, turned as it is now; Miss: not that way. */
		constexpr double Miss = 1.0e9;
		double Meets(const House& Of, const Vec& Eye, const Vec& Way)
		{
			const Vec Off = Eye - Of.Pivot;
			const double Cw = std::cos(Of.Way * Rad), Sw = std::sin(Of.Way * Rad);
			const double At[3] = { Off.X * Cw + Off.Y * Sw, Off.Y * Cw - Off.X * Sw, Eye.Z }, Goes[3] = { Way.X * Cw + Way.Y * Sw, Way.Y * Cw - Way.X * Sw, Way.Z };
			const double From[3] = { -Of.Behind, -Of.Side, Of.Foot }, To[3] = { Of.Ahead, Of.Side, Of.Roof };
			double In = 0.0, Out = Miss;
			for (int K = 0; K < 3; ++K)
			{
				if (std::fabs(Goes[K]) < 1.0e-6)
				{
					if (At[K] < From[K] || At[K] > To[K]) return Miss;
					continue;
				}
				const double A = (From[K] - At[K]) / Goes[K], B = (To[K] - At[K]) / Goes[K];
				In = std::max(In, std::min(A, B));
				Out = std::min(Out, std::max(A, B));
			}
			return In < Out ? In : Miss;
		}
		/** The same for a barrel. */
		double Meets(const Barrel& Of, const Vec& Eye, const Vec& Way)
		{
			const Vec Off = Of.Muzzle - Eye;
			const double Slant = -(Way.X * Of.Way.X + Way.Y * Of.Way.Y + Way.Z * Of.Way.Z), D = Off.X * Way.X + Off.Y * Way.Y + Off.Z * Way.Z, E = -(Off.X * Of.Way.X + Off.Y * Of.Way.Y + Off.Z * Of.Way.Z);
			const double Square = 1.0 - Slant * Slant, Back = std::clamp(Square > 1.0e-4 ? (Slant * D - E) / Square : 0.0, 0.0, Of.Long);
			const Vec P = Off - Of.Way * Back;
			const double Along = P.X * Way.X + P.Y * Way.Y + P.Z * Way.Z;
			return Along > 0.3 && (P - Way * Along).Length() < Bore ? Along : Miss;
		}
		/** Something seen from a place, by a ball about it: most ways miss that, and need not be asked about the thing itself. */
		struct Ball
		{
			Vec To;
			double Least = -1.0; // (the cosine of half as wide as it looks)

			Ball(const Vec& Off, double Round)
			{
				const double Far = Off.Length();
				To = Off * (1.0 / std::max(Far, 1.0e-6));
				Least = Far <= Round ? -2.0 : Far - Round > 40.0 ? 2.0 : std::sqrt(1.0 - Round * Round / (Far * Far)); // (so far off nothing is asked of it)
			}
			bool Meets(const Vec& Way) const { return To.X * Way.X + To.Y * Way.Y + To.Z * Way.Z >= Least; }
		};

		/** What stands every way from a place, with her great guns as they lie now: the place was tried with all of them stowed. */
		SeaRush::Stand Among(const SeaRush::Stand& From, const Guns& Great)
		{
			SeaRush::Stand Out = From;
			std::vector<std::pair<Ball, const House*>> Houses;
			std::vector<std::pair<Ball, const Barrel*>> Barrels;
			for (const House& One : Great.Houses)
			{
				const double Tall_ = 0.5 * (One.Roof - One.Foot);
				const Ball Is({ One.Pivot.X - From.Eye.X, One.Pivot.Y - From.Eye.Y, One.Foot + Tall_ - From.Eye.Z }, std::hypot(std::max(One.Ahead, One.Behind), One.Side, Tall_));
				if (Is.Least <= 1.0) Houses.emplace_back(Is, &One);
			}
			for (const std::vector<Barrel>* Some : { &Great.Barrels, &Great.Masts })
				for (const Barrel& One : *Some)
					if (const Ball Is(One.Muzzle - One.Way * (0.5 * One.Long) - From.Eye, 0.5 * One.Long + Bore); Is.Least <= 1.0) Barrels.emplace_back(Is, &One);
			for (int R = 0; R < Tall; ++R)
				for (int C = 0; C < Wide; ++C)
				{
					const Vec Way = SeaRush::WayOf(From.Yaw + (C + 0.5 - 0.5 * Wide) * Cell, SeaRush::Low + (R + 0.5) * Cell);
					double Near = Miss;
					for (const auto& [Is, One] : Houses)
						if (Is.Meets(Way)) Near = std::min(Near, Meets(*One, From.Eye, Way));
					for (const auto& [Is, One] : Barrels)
						if (Is.Meets(Way)) Near = std::min(Near, Meets(*One, From.Eye, Way));
					uint8_t& Far = Out.Far[static_cast<size_t>(R * Wide + C)];
					if (Near < SeaRush::Metres(Far)) Far = SeaRush::CodeOf(Near);
				}
			return Out;
		}

		/** How deep in the smoke of a fire a place stands: it leans away down the wind and rises, broader the farther it has gone. */
		double Smoked(const Vec& Eye, const Vec& Fire, const Vec& Lee, double Foot)
		{
			const double Goes = std::hypot(Lee.X, Lee.Y);
			if (Goes < 0.5) return 0.0;
			const double Dx = Lee.X / Goes, Dy = Lee.Y / Goes, X = Eye.X - Fire.X, Y = Eye.Y - Fire.Y, Along = X * Dx + Y * Dy;
			if (Along < -1.0) return 0.0;
			// (hot, it goes up at some four metres a second, slower than any wind over a ship under way)
			const double Rises = Along * std::min(4.0 / Goes, 1.2), Reach = Foot + 0.28 * Along;
			const double Off = std::hypot(X * Dy - Y * Dx, 0.8 * (Eye.Z - Fire.Z - 1.0 - Rises));
			return std::clamp(1.5 - Off / Reach, 0.0, 1.0);
		}
	}

	double Safe(double Hard) { return 9.0 + 3.0 * std::clamp(Hard, 0.0, 4.0); }

	Guns GunsOf(const std::vector<Barrel>& Barrels, const Floor& Her)
	{
		Guns Out;
		Out.Barrels = Barrels;
		for (const Barrel& G : Barrels)
		{
			House One;
			One.Pivot = G.Pivot;
			One.Way = std::atan2(G.Way.Y, G.Way.X) / Rad;
			if (std::any_of(Out.Houses.begin(), Out.Houses.end(), [&One](const House& Has) { return std::hypot(Has.Pivot.X - One.Pivot.X, Has.Pivot.Y - One.Pivot.Y) < 1.0; })) continue;
			One.Roof = Her(G.Pivot.X, G.Pivot.Y);
			// (how far it reaches each way, measured where it lies stowed)
			double Lowest = One.Roof;
			const auto Reach = [&](double Off)
			{
				const Vec Way = SeaRush::WayOf(G.Rest + Off, 0.0);
				for (double S = 0.5; S < 9.0; S += 0.25)
					if (const double Is = Her(G.Pivot.X + Way.X * S, G.Pivot.Y + Way.Y * S); Is < One.Roof - 0.9)
					{
						Lowest = std::min(Lowest, Is);
						return S;
					}
				return 0.0;
			};
			One.Ahead = Reach(0.0);
			One.Behind = Reach(180.0);
			One.Side = std::max(Reach(90.0), Reach(-90.0));
			One.Foot = Lowest;
			if (One.Ahead + One.Behind < 1.0 || One.Side < 0.4)
			{
				// (an open mount behind its shield: her decks' heights go right under it)
				One.Ahead = One.Side = 1.7;
				One.Behind = 1.3;
				One.Foot = G.Muzzle.Z - 1.7;
				One.Roof = G.Muzzle.Z + 0.8;
			}
			// (as good as stowed: it stands where those heights have it)
			else if (std::fabs(std::remainder(One.Way - G.Rest, 360.0)) < 6.0) continue;
			Out.Houses.push_back(One);
		}
		return Out;
	}

	double Turned(Part What, double Seconds)
	{
		// (at the burst first, and it holds there a breath too long; beside a hose it follows the water slowly to the fire)
		const double Holds = What == Part::Blow ? 1.5 : 0.8, Turns = What == Part::Blow ? 2.8 : 4.8;
		const double U = std::clamp((Seconds - Holds) / Turns, 0.0, 1.0);
		return U * U * (3.0 - 2.0 * U);
	}

	SeaRush::Stand Around(const Vec& Eye, double Yaw, const Floor& Her, const Floor& Bulk)
	{
		SeaRush::Stand Out;
		Out.Eye = Eye;
		Out.Yaw = Yaw;
		std::vector<std::pair<double, double>> Rises; // (how high she stands along one way over the deck, once for every tilt)
		for (int C = 0; C < Wide; ++C)
		{
			const Vec Flat = SeaRush::WayOf(Yaw + (C + 0.5 - 0.5 * Wide) * Cell, 0.0);
			Rises.clear();
			for (double S = 0.3; S < 50.0; S += S < 8.0 ? 0.25 : S < 20.0 ? 0.5 : 1.0)
			{
				const Vec P = Eye + Flat * S;
				if (std::fabs(P.Y) > 22.0) break;
				// (farther off what stands about hides little, and the yards of a mast, which count as standing on the deck, much)
				Rises.emplace_back(S, S < 7.0 ? Bulk(P.X, P.Y) : Her(P.X, P.Y));
			}
			for (int R = 0; R < Tall; ++R)
			{
				const double Tilt = (SeaRush::Low + (R + 0.5) * Cell) * Rad, Climbs = std::tan(Tilt);
				const auto Hit = std::find_if(Rises.begin(), Rises.end(), [&Eye, Climbs](const auto& At) { return At.second > Eye.Z + Climbs * At.first; });
				Out.Far[static_cast<size_t>(R * Wide + C)] = SeaRush::CodeOf(Hit == Rises.end() ? 60.0 : Hit->first / std::cos(Tilt));
			}
		}
		return Out;
	}

	void Places(const Scene& Of, const SeaRush::Crew& Then, const Floor& Her, const Floor& Bulk, std::vector<SeaRush::Stand>& Out)
	{
		const Vec Off{ Of.Back.X - Of.Front.X, Of.Back.Y - Of.Front.Y, 0.0 }, To{ Of.Front.X - Of.Fire.X, Of.Front.Y - Of.Fire.Y, 0.0 };
		// (no deck behind him: away from the fire)
		const Vec Back = Off.Length() > 1.0 ? Off.Unit() : To.Unit(), Right{ -Back.Y, Back.X, 0.0 };
		const double Last = Apart * std::max(Of.Hands - 1, 0);
		struct Way
		{
			double Behind, Aside, Up;
		};
		static constexpr Way Tries[] = {
			// Behind the last of them, over one shoulder or the other, and from down by the hose.
			{ 1.9, 0.9, 1.55 }, { 2.8, 1.2, 1.65 }, { 3.8, 1.7, 1.75 }, { 2.4, 1.3, 0.75 },
			// Beside them, a little behind the nozzle: the water crosses the picture into the fire.
			{ -1.0, 2.6, 1.45 }, { 0.4, 3.4, 1.60 }, { -0.6, 4.6, 1.60 }, { 1.0, 2.6, 0.80 }
		};
		for (const Way& One : Tries)
			for (const double Hand : { -1.0, 1.0 })
			{
				Vec Eye = Of.Front + Back * (Last + One.Behind) + Right * (Hand * One.Aside);
				const double Deck = Her(Eye.X, Eye.Y);
				// (on the same deck as they, or a step from it, and room about the glass)
				if (std::fabs(Deck - Of.Front.Z) > 0.9) continue;
				Eye.Z = Deck + One.Up;
				bool bRoom = true;
				for (int I = -1; I <= 1; ++I)
					for (int J = -1; J <= 1; ++J) bRoom = bRoom && Bulk(Eye.X + 0.5 * I, Eye.Y + 0.5 * J) < Eye.Z - 0.35;
				if (!bRoom || SeaRush::Passes(Eye, Then) < SeaRush::Clear) continue;
				// (what stands every way is dear to find: not where a wall hides the man at the nozzle, or right by the fire)
				const Vec Sees = Of.Front + Vec{ 0.0, 0.0, 1.35 } - Eye;
				bool bSees = std::hypot(Of.Fire.X - Eye.X, Of.Fire.Y - Eye.Y) > 5.0;
				for (double U = 0.1; U < 0.95 && bSees; U += 0.1) bSees = Bulk(Eye.X + Sees.X * U, Eye.Y + Sees.Y * U) < Eye.Z + Sees.Z * U;
				if (!bSees) continue;
				const Vec Looks = (Of.Fire + Of.Front) * 0.5 - Eye;
				Out.push_back(Around(Eye, std::atan2(Looks.Y, Looks.X) / Rad, Her, Bulk));
			}
	}

	Shot Judge(const SeaRush::Stand& Stowed, const SeaRush::Crew& Then, const Scene& Of, const Guns& Great, const Vec& Sun, const Floor& Her)
	{
		Shot Best;
		const Vec& Eye = Stowed.Eye;
		Best.Eye0 = Best.Eye1 = Eye;
		const bool bBlow = Of.What == Part::Blow;
		const double Half = 0.5 * Lens(Of.What), HalfUp = std::atan(std::tan(Half * Rad) / Aspect) / Rad;
		const Vec ToFire = Of.Fire - Eye;
		const double Away = std::hypot(ToFire.X, ToFire.Y);
		// (a light shell's burst is a spark across her length)
		if (Away > (bBlow ? 1.5 * Safe(Of.Hard) + 14.0 : 24.0) || Away < (bBlow ? Safe(Of.Hard) : 5.0)) return Best;
		for (const House& One : Great.Houses)
		{
			const Vec Off = Eye - One.Pivot;
			const double Cw = std::cos(One.Way * Rad), Sw = std::sin(One.Way * Rad), X = Off.X * Cw + Off.Y * Sw, Y = Off.Y * Cw - Off.X * Sw;
			if (X > -One.Behind - 0.8 && X < One.Ahead + 0.8 && std::fabs(Y) < One.Side + 0.8 && Eye.Z < One.Roof + 0.5) return Best;
		}
		for (const Barrel& G : Great.Barrels)
		{
			const Vec Off = Eye - G.Muzzle;
			const double Along = std::clamp(Off.X * G.Way.X + Off.Y * G.Way.Y + Off.Z * G.Way.Z, -G.Long, G.Long);
			if ((Off - G.Way * Along).Length() < 1.6 + (Along > 0.0 ? 0.35 * Along : 0.0)) return Best;
			// (a hose is filmed for longer than a burst, and the gun trains on meanwhile: nowhere on its way round, at its own height)
			const double Reach = std::hypot(G.Muzzle.X - G.Pivot.X, G.Muzzle.Y - G.Pivot.Y) + 1.2;
			if (!bBlow && std::hypot(Eye.X - G.Pivot.X, Eye.Y - G.Pivot.Y) < Reach && std::fabs(Eye.Z - G.Muzzle.Z) < 1.3) return Best;
		}
		for (const Barrel& M : Great.Masts)
		{
			const Vec Off = Eye - M.Muzzle;
			const double Along = std::clamp(Off.X * M.Way.X + Off.Y * M.Way.Y + Off.Z * M.Way.Z, -M.Long, 0.0);
			if ((Off - M.Way * Along).Length() < 1.3) return Best;
		}
		if (SeaRush::Passes(Eye, Then) < SeaRush::Clear) return Best;
		const auto Round = [&Stowed](const Vec& Off) { return std::remainder(std::atan2(Off.Y, Off.X) / Rad - Stowed.Yaw, 360.0); };

		// How much of the burst or the fire is seen: from its foot up to where it stands over everything.
		const Vec Aside{ -ToFire.Y / Away, ToFire.X / Away, 0.0 };
		const auto Shows = [&](const SeaRush::Stand& In)
		{
			double Sum = 0.0, Asked = 0.0;
			for (const double Z : { 0.8, 1.8, 3.2, 5.5 })
				for (const double Y : { -1.6, 0.0, 1.6 })
				{
					const Vec Off = ToFire + Aside * Y + Vec{ 0.0, 0.0, Z };
					const double Far = FarAt(In, Round(Off), UpOf(Off)), Weighs = Z < 2.5 ? 1.5 : 1.0;
					// (above what is known of her there is nothing of her any more)
					Sum += Weighs * (Far < 0.0 ? 0.5 : Far > Off.Length() - (bBlow ? 3.0 : 2.0) ? 1.0 : 0.0);
					Asked += Weighs;
				}
			return Sum / Asked;
		};
		// (her guns only ever hide more of it: most places are done with before those are asked about)
		const double Enough = bBlow ? 0.45 : 0.55;
		if (Shows(Stowed) < Enough) return Best;
		const SeaRush::Stand From = Among(Stowed, Great);
		double Fire = Shows(From);
		if (Fire < Enough) return Best;
		const double FireAt = Round(ToFire), FireUp = UpOf(ToFire + Vec{ 0.0, 0.0, bBlow ? 3.0 : 1.4 });
		const double Smoke = Smoked(From.Eye, Of.Fire, Of.Lee, bBlow ? 3.0 + Of.Hard : 2.2);
		if (Smoke > 0.75) return Best;

		// The men who hold the hose.
		double Team = 0.0, Nozzle = 0.0, FrontAt = 0.0, FrontAway = 0.0, Near = 1.0e9, Highest = -90.0;
		std::vector<double> Backs, Halves; // where each of them stands in the view, and half as wide as he looks
		if (!bBlow)
		{
			const Vec Off{ Of.Back.X - Of.Front.X, Of.Back.Y - Of.Front.Y, 0.0 }, Back = Off.Length() > 1.0 ? Off.Unit() : Vec{};
			for (int K = 0; K < std::max(Of.Hands, 1); ++K)
			{
				const Vec Is = Of.Front + Back * (Apart * K) + Vec{ 0.0, 0.0, 1.35 } - From.Eye;
				const double Far = Is.Length(), At = Round(Is), Seen = FarAt(From, At, UpOf(Is)) > Far - 0.5 ? 1.0 : 0.0;
				Near = std::min(Near, std::hypot(Is.X, Is.Y));
				Highest = std::max(Highest, UpOf(Is + Vec{ 0.0, 0.0, 0.4 }));
				Backs.push_back(At);
				Halves.push_back(std::atan2(0.3, std::hypot(Is.X, Is.Y)) / Rad);
				if (K == 0)
				{
					Nozzle = Seen;
					FrontAt = At;
					FrontAway = Far;
				}
				Team += Seen * std::pow(std::min(1.0, 5.0 / Far), 0.8);
			}
			// (the one at the nozzle, not hidden by the fire's being straight behind him, and nobody's back against the glass)
			const double Between = std::fabs(std::remainder(FireAt - FrontAt, 360.0));
			if (Nozzle < 0.5 || Near < 1.8 || FrontAway > 14.0 || Between > 1.7 * Half) return Best;
			// (the water free to be seen all the way to the fire)
			const Vec Nozzled = Of.Front + Vec{ 0.0, 0.0, 1.5 } - From.Eye, Lands = ToFire + Vec{ 0.0, 0.0, 0.9 };
			double Stream = 0.0;
			for (double U = 0.1; U < 1.0; U += 0.1)
			{
				const Vec Is = Nozzled * (1.0 - U) + Lands * U + Vec{ 0.0, 0.0, 2.4 * U * (1.0 - U) };
				const double Far = FarAt(From, Round(Is), UpOf(Is));
				Stream += Far < 0.0 || Far > Is.Length() - 0.5 ? 1.0 / 9.0 : 0.0;
			}
			if (Stream < 0.75) return Best;
			// (and the fire beside them, not behind their backs)
			double Open = 0.0;
			for (double Y = -2.0; Y < 2.1; Y += 0.5)
			{
				const double At = Round(ToFire + Aside * Y);
				bool bFree = true;
				for (size_t K = 0; K < Backs.size(); ++K) bFree = bFree && std::fabs(std::remainder(At - Backs[K], 360.0)) > Halves[K];
				Open += bFree ? 1.0 / 9.0 : 0.0;
			}
			if (Open < 0.3) return Best;
			Fire *= 0.4 + 0.6 * std::min(1.0, Open / 0.7);
			Team *= std::clamp(Between / 7.0, 0.35, 1.0) * std::clamp((1.9 * Half - Between) / (0.6 * Half), 0.0, 1.0);
		}

		// Her men all the while: the ones thrown down, the ones who run.
		struct Seen
		{
			double T, Round, Up, Worth;
		};
		std::vector<Seen> Men, Close;
		int Looked = 0;
		for (size_t K = 1; K < Then.size(); K += 3, ++Looked)
			for (const ShipCrew::Foreseen& Man : Then[K])
			{
				const Vec Off = Vec{ Man.Feet.X, Man.Feet.Y, Man.Feet.Z + 0.68 * static_cast<double>(Man.High) } - From.Eye;
				const double Far = Off.Length(), At = Round(Off);
				// (a head right before the glass hides what the picture is of)
				if (Far < TooNear) Close.push_back({ static_cast<double>(K) * Every, At, UpOf(Off), std::min((TooNear - Far) / 1.2, 1.0) });
				if (Far < 1.4 || Far > 26.0 || FarAt(From, At, UpOf(Off)) < Far - 0.45) continue;
				const bool bLit = Sun.Length() <= 0.5 || SeaSoak::SunAt(From.Eye + Off, Sun, Her) > 0.5;
				Men.push_back({ static_cast<double>(K) * Every, At, UpOf(Off), std::pow(std::min(1.0, 5.0 / Far), 1.0) * (Far < 2.2 ? 0.3 : 1.0) * (bLit ? 1.0 : 0.6) });
			}

		const Steel Is(From, Sun, Her);
		const double Edge = 0.5 * Wide * Cell - 0.7 * Half;
		// (up at the burst and down again to the men; at the hose along the water)
		double Up0 = std::clamp(bBlow ? 0.5 * FireUp + 3.0 : FireUp + 1.0, -9.0, 10.0), Up1 = std::clamp(bBlow ? 0.35 * FireUp - 1.0 : FireUp + 2.0, -9.0, 8.0);
		if (!bBlow)
		{
			// (no man of them without his head: from low down it looks up at them, as long as the fire stays in the picture)
			const double Lifts = std::max(0.0, Highest + 1.5 - (Up0 + HalfUp));
			if (FireUp - (Up0 + Lifts) < 1.5 - HalfUp) return Best;
			Up0 += Lifts;
			Up1 = std::max(Up1, Up0);
		}
		static constexpr double Offs[] = { 0.0, -8.0, 8.0, -16.0, 16.0 }, Swings[] = { 0.0, -9.0, 9.0, -18.0, 18.0, -27.0, 27.0 };
		for (const double A0 : Offs)
		{
			const double A = (bBlow ? FireAt : 0.5 * (FireAt + FrontAt)) + A0;
			if (std::fabs(A) > Edge || Inside(FireAt - A, Half) < 0.5 || (!bBlow && Inside(FrontAt - A, Half) < 0.6)) continue;
			const Steel::Sum S0 = Is.Of(A, Up0, Half, HalfUp);
			for (const double Swing : Swings)
			{
				const double B = A + (bBlow ? Swing : 0.33 * Swing);
				if (std::fabs(B) > Edge || (!bBlow && (Inside(FireAt - B, Half) < 0.5 || Inside(FrontAt - B, Half) < 0.6))) continue;
				const Steel::Sum S1 = Is.Of(B, Up1, Half, HalfUp);
				double M = 0.0;
				for (const Seen& One : Men)
				{
					const double U = Turned(Of.What, One.T);
					M += One.Worth * Inside(One.Round - Mix(A, B, U), Half) * Inside(One.Up - Mix(Up0, Up1, U), HalfUp);
				}
				M /= std::max(Looked, 1);
				double Hides = 0.0;
				for (const Seen& One : Close)
				{
					const double U = Turned(Of.What, One.T);
					Hides += One.Worth * Inside(One.Round - Mix(A, B, U), Half);
				}
				Hides /= std::max(Looked, 1);
				double Worth = 0.0;
				if (bBlow)
				{
					// (near enough to fill a third of the picture, and never at its very edge)
					const double Best_ = 1.5 * Safe(Of.Hard), Size = std::clamp(1.0 - 0.55 * std::fabs(Away - Best_) / Best_, 0.25, 1.0);
					Worth = 0.55 * Fire * Size * Inside(FireAt - A, Half) + 0.45 * M / (M + 0.6) * 1.35;
					// (it does not turn its back on the fire)
					Worth -= 0.10 * (1.0 - Inside(FireAt - B, 1.2 * Half));
					Worth -= 0.22 * std::max(0.0, 1.0 - M / 0.5);
				}
				else
				{
					// (from its first look to its last they stand in it, and not cut off by its edge)
					const double Size = std::clamp(1.25 - 0.09 * std::fabs(FrontAway - 4.2), 0.3, 1.0), Hold = Team * Inside(FrontAt - A, Half) * Inside(FrontAt - B, Half);
					Worth = 0.45 * Fire + 0.50 * Size * Hold / (Hold + 0.8) * 1.5 + 0.10 * M / (M + 1.0);
				}
				// (a turret's bare side before the glass is a blank picture, whatever happens beside it)
				Worth -= Blank * (std::max(0.0, S0.Close - 0.12) + 0.6 * std::max(0.0, S1.Close - 0.12));
				Worth -= 0.45 * (std::max(0.0, S0.Wall - 0.38) + std::max(0.0, S1.Wall - 0.42));
				const double Barred = 0.5 * (S0.Post + S1.Post);
				Worth -= Bars * std::max(0.0, Barred - (bBlow ? 0.22 : 0.26));
				Worth -= Choked * Smoke + 0.35 * Hides;
				if (Sun.Length() > 0.5)
				{
					const Vec Way = SeaRush::WayOf(From.Yaw + 0.5 * (A + B), 0.0);
					Worth -= Shade * std::max(0.0, (Way.X * Sun.X + Way.Y * Sun.Y) / std::max(std::hypot(Sun.X, Sun.Y), 0.05) - 0.2);
					Worth -= Dark * std::max(0.0, 1.0 - 0.5 * (S0.Lit + S1.Lit) / 0.35);
				}
				Worth -= 0.0008 * std::fabs(B - A);
				if (Worth <= std::max(Best.Worth, Least)) continue;
				Best.Worth = Worth;
				Best.Yaw0 = From.Yaw + A;
				Best.Yaw1 = From.Yaw + B;
				Best.Up0 = Up0;
				Best.Up1 = Up1;
				Best.Fire = Fire;
				Best.Men = bBlow ? M : Team;
				Best.Steel = 0.5 * (S0.Hers + S1.Hers);
				Best.Lit = 0.5 * (S0.Lit + S1.Lit);
				Best.Smoke = Smoke;
				Best.Barred = Barred;
			}
		}
		if (Best.Worth > 0.0 && !bBlow)
		{
			// (a step nearer, while there is room for one)
			const Vec Way = SeaRush::WayOf(Best.Yaw1, 0.0), On = From.Eye + Way * 0.45;
			const double Before = FarAt(From, std::remainder(Best.Yaw1 - From.Yaw, 360.0), 0.0);
			if ((Before < 0.0 || Before > 2.5) && Near > 1.9 && SeaRush::Passes(On, Then) >= SeaRush::Clear && std::fabs(Her(On.X, On.Y) - Her(From.Eye.X, From.Eye.Y)) < 0.3) Best.Eye1 = On;
		}
		return Best;
	}
}
