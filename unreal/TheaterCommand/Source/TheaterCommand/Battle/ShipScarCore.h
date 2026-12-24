#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

/**
 * What the hits she has taken leave on a finer ship (the row "shipscars"; the owner: gritty "unless they are hit", and every
 * hit shows on what it struck): where each shell and bomb tore her open, how far its soot reaches, and how a fire blackens
 * her as it burns. The numbers alone, handed to M_ShipSteel (Battle/ShipGritInk.inl's Struck and Scarred), a few a ship.
 * Looks only: nothing the battle counts reads them. Plain C++, no engine: Tools/ship_grit holds it to its word.
 *
 * Metres, in the ink's frame: x toward her bow, y to starboard, z up from her waterline; on a turret, from its own pivot (z
 * from the waterline still), as she lies stowed.
 */
namespace ShipScarCore
{
	/** Four numbers, as the material takes them: the place, and Packed's one. */
	struct Four
	{
		float X = 0.0f, Y = 0.0f, Z = 0.0f, W = -1.0f; // (W under 0: no scar)
	};

	inline constexpr int Most = 12;              // on one ship at once: the pins the material has
	inline constexpr int Pieces = 126;           // (as ShipGritCore's)
	inline constexpr float HoleStep = 0.125f;    // metres
	inline constexpr float HoleMost = 62 * HoleStep;
	inline constexpr float BurntOut = 63 * HoleStep; // in a hole's place: no hole, but soot that leaves no paint to be seen
	inline constexpr float SootMost = 31.0f;

	/** One scar's sizes in one number, which a 32-bit float holds to 3 cm of soot: 64 times its piece, the torn hole's radius
	 * in eighths of a metre, and over the point the soot's reach as a share of 32 m. */
	inline float Packed(int Piece, float Hole, float Soot)
	{
		const float Steps = std::floor((Hole == BurntOut ? BurntOut : std::clamp(Hole, 0.0f, HoleMost)) / HoleStep + 0.5f);
		return 64.0f * static_cast<float>(std::clamp(Piece, 0, Pieces)) + Steps + std::clamp(Soot, 0.0f, SootMost) / 32.0f;
	}

	/** How big a burst's marks are: the torn hole's radius and the reach of its soot, metres. */
	struct Size
	{
		float Hole = 0.0f, Soot = 0.0f;
	};
	/** Row: the effects kit's size row her look bursts there (Content/Data/Battle/fates.json's "sizes"). bHolds: it burst on
	 * armour that held, which it blackens and does not open. Chance, 0 to 1: no two alike. */
	inline Size BurstOf(const std::string& Row, bool bHolds, double Chance)
	{
		const Size Of = Row == "bomb500" ? Size{ 2.4f, 9.0f } : Row == "bomb250" ? Size{ 1.8f, 7.0f } : Row == "how150" ? Size{ 1.0f, 4.6f }
			: Row == "how105" ? Size{ 0.6f, 3.0f } : Row == "light" || Row == "grenade" ? Size{ 0.0f, 1.4f } : Size{ 0.5f, 2.5f };
		const float Much = 0.8f + 0.45f * static_cast<float>(std::clamp(Chance, 0.0, 1.0));
		return { bHolds ? 0.0f : Of.Hole * Much, Of.Soot * (bHolds ? 0.75f : 1.0f) * Much };
	}
	/** Where a shell goes in at her side, under the burst on her deck: a smaller hole than it tears inside her. */
	inline Size EntryOf(const Size& Burst) { return { 0.75f * Burst.Hole, 0.85f * Burst.Soot }; }
	/** How high over the water that is, under a deck DeckHigh metres up: anywhere between the wash and the deck's edge. */
	inline double EntryHigh(double DeckHigh, double Chance)
	{
		const double Low = 1.4, Top = std::clamp(DeckHigh - 1.2, Low, 12.0);
		return Low + (Top - Low) * std::clamp(Chance, 0.0, 1.0);
	}
	/** How far inside the place ShipDecks::Plating finds a hole's middle lies: that is the outermost steel of its half metre,
	 * and where she flares the rest of it stands a little farther in. */
	inline constexpr double SideIn = 0.12;
	/** A torpedo's: a cave of a hole, most of it under the sea, and little soot. */
	inline Size TorpedoOf(double Chance) { return { 3.2f + 1.2f * static_cast<float>(std::clamp(Chance, 0.0, 1.0)), 5.5f }; }
	inline constexpr float TorpedoDeep = 1.3f; // metres under her waterline that hole's middle lies
	/** What a fire Across metres wide has blackened in the end, and how long it takes to: it spreads fast at first. */
	inline Size FireOf(double Across) { return { 0.0f, static_cast<float>(std::clamp(2.0 + 1.3 * Across, 2.5, 16.0)) }; }
	/** What one that has her from end to end leaves, a mark of many along her (the air battle's lost ships): burnt out Reach
	 * metres about it, black, with a ragged edge. */
	inline Size BurntOf(double Reach) { return { BurntOut, std::clamp(static_cast<float>(Reach), 2.5f, SootMost) }; }
	inline constexpr double FireSpreads = 45.0; // seconds to about two thirds of it

	/** Whether a place on her is on a turret whose house's box is Low to High: a hand's breadth out, since a burst stands on a
	 * roof and not in it. */
	inline bool OnHouse(float X, float Y, float Z, const float (&Low)[3], const float (&High)[3])
	{
		constexpr float Out = 0.4f;
		return X > Low[0] - Out && X < High[0] + Out && Y > Low[1] - Out && Y < High[1] + Out && Z > Low[2] - Out && Z < High[2] + Out;
	}
	inline int HouseOf(int K) { return 1 + 2 * K; } // (her hull 0, turret K's house 1 + 2K, its guns 2 + 2K: ShipFineCore::Mesh)
	/** What a burst on a turret leaves on the deck round it: soot alone. */
	inline Size RoundOf(const Size& Burst) { return { 0.0f, 0.8f * Burst.Soot }; }

	/** One ship's scars. */
	class Scars
	{
	public:
		/** A mark at (X, Y, Z) on one of her pieces. Spreads: seconds its soot takes to reach about two thirds of its size, 0
		 * for all of it at once. One on top of another makes it bigger; with no room left it takes the place of the least of
		 * them, if that is less than it. */
		void Take(float X, float Y, float Z, int Piece, const Size& Of, double Now, double Spreads = 0.0)
		{
			if (!(std::isfinite(X) && std::isfinite(Y) && std::isfinite(Z)) || !(Of.Hole > 0.0f || Of.Soot > 0.0f))
			{
				return;
			}
			Mark* Into = nullptr;
			for (int K = 0; K < Held; ++K)
			{
				Mark& Old = All[K];
				if ((Old.Is.Hole == BurntOut) != (Of.Hole == BurntOut))
				{
					continue; // (a hole stays a hole in what is burnt out about it)
				}
				const float Dx = Old.X - X, Dy = Old.Y - Y, Dz = Old.Z - Z;
				const float Near = 0.5f * std::max(Of.Hole == BurntOut ? 0.0f : Old.Is.Hole + Of.Hole, 0.35f * (Old.Is.Soot + Of.Soot));
				if (Old.Piece == Piece && Dx * Dx + Dy * Dy + Dz * Dz < Near * Near)
				{
					Into = &Old;
					break;
				}
			}
			if (Into)
			{
				const float Has = SootAt(*Into, Now);
				Into->Is.Hole = Of.Hole == BurntOut ? BurntOut : std::min(std::sqrt(Into->Is.Hole * Into->Is.Hole + Of.Hole * Of.Hole), HoleMost);
				const float Was = Into->Is.Soot;
				Into->Is.Soot = std::min(std::max(Was, Of.Soot) + 0.2f * std::min(Was, Of.Soot), SootMost);
				Into->Had = Spreads > 0.0 ? Has : std::max(Has, std::min(Of.Soot, Into->Is.Soot));
				Into->Spreads = std::max(Spreads, Into->Had < Into->Is.Soot ? 8.0 : 0.0);
				Into->From = Now;
				bNew = true;
				return;
			}
			if (Held < Most)
			{
				Into = &All[Held++];
			}
			else
			{
				Into = std::min_element(All, All + Held, [](const Mark& A, const Mark& B) { return Weight(A.Is) < Weight(B.Is); });
				if (Weight(Into->Is) >= Weight(Of))
				{
					return;
				}
			}
			*Into = { X, Y, Z, std::clamp(Piece, 0, Pieces), Of, Spreads > 0.0 ? 0.0f : Of.Soot, Now, Spreads };
			bNew = true;
		}

		/** Whether the numbers have changed enough to be handed on again (a new mark, or soot that has spread a hand's breadth
		 * or more since they last were), and that they now are. */
		bool Stir(double Now)
		{
			bool bMore = bNew;
			for (int K = 0; K < Held && !bMore; ++K)
			{
				bMore = std::fabs(SootAt(All[K], Now) - Said[K]) > 0.12f;
			}
			if (bMore)
			{
				for (int K = 0; K < Held; ++K)
				{
					Said[K] = SootAt(All[K], Now);
				}
				bNew = false;
			}
			return bMore;
		}

		/** Mark K as it was at the last Stir that said yes; past the last, none. */
		Four Of(int K) const
		{
			return K < 0 || K >= Held ? Four() : Four{ All[K].X, All[K].Y, All[K].Z, Packed(All[K].Piece, All[K].Is.Hole, Said[K]) };
		}
		int Num() const { return Held; }

	private:
		struct Mark
		{
			float X = 0.0f, Y = 0.0f, Z = 0.0f;
			int Piece = 0;
			Size Is;                // in the end
			float Had = 0.0f;       // its soot's reach at From
			double From = 0.0, Spreads = 0.0;
		};
		static float Weight(const Size& Of) { return (Of.Hole == BurntOut ? 0.0f : 3.0f * Of.Hole) + Of.Soot; }
		static float SootAt(const Mark& Of, double Now)
		{
			return Of.Spreads <= 0.0 ? Of.Is.Soot : Of.Is.Soot + (Of.Had - Of.Is.Soot) * static_cast<float>(std::exp(-std::max(Now - Of.From, 0.0) / Of.Spreads));
		}
		Mark All[Most];
		float Said[Most] = {};
		int Held = 0;
		bool bNew = false;
	};
}
