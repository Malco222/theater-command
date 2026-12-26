#pragma once

// Which of the light guns on a ship's own model each of her streams of tracer comes from (release 2, 25 December 2026; the
// owner: "how about the machine gun fire from the ships"). Battle/ShipGuns lays a ship's light guns in two even rows along
// her decks, for any hull, so seen close the fire began in the air beside the guns. The finer models carry every light gun's
// muzzle and the way it looks ("aa.1", "aa.2", ...: 1 on a submarine, 64 on Yamato). Here each mount is given one of them:
// near to where its row has it, looking toward what it fires at, and its own while there are any left. The guns are part of
// her model and do not turn, so a mount whose plane has gone round to her other side takes another gun when its next burst
// begins, or at once when it would fire over its own crew's heads. Those the stage may turn (Turns: Battle/ShipGunMounts, the
// ones near the eye) are taken for any way they can be laid. Plain C++, no engine: AAirStage::LightGunAt hands the
// scenes the muzzle, Tools/ship_guns holds this to its word. Only the picture: whom a gun fires at, and what it hits, stay
// ShipGuns' own.

#include "Battle/ShipGunMounts.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

namespace ShipGunPlaces
{
	/** A light gun's muzzle on her model, metres: Fore of her middle, Right (her starboard) of her keel, Up from her waterline;
	 * the way it looks, level (WayFore, WayRight; none known: outboard); and its number there, N of "aa.N". */
	struct Place
	{
		double Fore = 0.0, Right = 0.0, Up = 0.0;
		double WayFore = 0.0, WayRight = 0.0;
		int N = 0;
		/** What it can be laid to, while it is one that turns; null for a gun that stands as it was built. */
		const ShipGunMounts::Mount* Turns = nullptr;
		/** It has been hit, and fires no more (PutOut). */
		bool bOut = false;
	};

	/** A ship's light guns, and which of her mounts has which. */
	class Ship
	{
	public:
		/** A gun this near her keel, whose way is not known, looks to either side. */
		static constexpr double Middle = 2.0;
		/** A mount keeps its gun through a burst until the plane is this far round from the way the gun looks, and for its next
		 * burst takes another when it is this far; so long without a round, and the next is a new burst. */
		static constexpr double MostRound = 105.0, NextRound = 65.0, BurstOverS = 0.45;
		/** So long after its last round a gun is still its mount's own: the others look for one of their own first. */
		static constexpr double HeldS = 6.0;

		explicit Ship(std::vector<Place> InAll = std::vector<Place>()) : All(std::move(InAll)) {}

		const std::vector<Place>& Places() const { return All; }
		/** Gun G (an index into Places) turns from now on, or (null) stands as it was built. */
		void SetTurns(size_t G, const ShipGunMounts::Mount* Turns) { All[G].Turns = Turns; }

		/**
		 * Gun G is hit and out for the rest of the battle (26 December 2026; the owner: "if a gun is hit it is then out of
		 * commission and cant keep shooting"). The mount that had it is silent from now on (Of: Silent), as its crew has no gun; the
		 * others choose among those that still work. It is never taken back.
		 */
		void PutOut(size_t G)
		{
			if (G >= All.size() || All[G].bOut)
			{
				return;
			}
			All[G].bOut = bAnyOut = true;
			double Latest = -1.0e9;
			for (const Crew& Each : Has)
			{
				Latest = Each.Gun == static_cast<int>(G) && !Each.bOut ? std::max(Latest, Each.Held) : Latest;
			}
			for (Crew& Each : Has)
			{
				Each.bOut = Each.bOut || (Each.Gun == static_cast<int>(G) && Latest - Each.Held <= HeldS);
			}
		}
		bool AnyOut() const { return bAnyOut; }
		/** Of's word for a mount that has no gun left to fire: nothing is drawn of its stream. */
		static constexpr int Silent = -2;

		/** How many living men serve gun N, where the scene knows (a gun whose crew is gone is taken last); unset: all do. */
		std::function<int(int N)> Served;

		/** The gun mount Mount fires this frame (an index into Places), whose row has it Fore and Right of her middle and which
		 * is laid along AimFore, AimRight (level, off her bow and her starboard) and AimUp. -1 where her model has no light guns.
		 * bFires false: it only follows a plane so far, and has the gun as if it fired, but is in no burst yet. Silent: its gun is
		 * out, or none of those that still work can point there. */
		int Of(int Mount, double Fore, double Right, double AimFore, double AimRight, double Now, double AimUp = 0.0, bool bFires = true)
		{
			if (All.empty() || Mount < 0 || Mount > 4096 || !std::isfinite(Fore + Right + AimFore + AimRight + Now))
			{
				return -1;
			}
			if (static_cast<size_t>(Mount) >= Has.size())
			{
				Has.resize(static_cast<size_t>(Mount) + 1);
			}
			Crew& Mine = Has[static_cast<size_t>(Mount)];
			if (Mine.bOut)
			{
				return Silent;
			}
			const bool bNew = Now < Mine.Last || Now > Mine.Last + BurstOverS;
			bool bLost = Mine.Gun >= 0 && All[static_cast<size_t>(Mine.Gun)].bOut; // (while it was still, another mount has fired the gun it had, or it was hit)
			for (size_t M = 0; bNew && M < Has.size(); ++M)
			{
				bLost = bLost || (M != static_cast<size_t>(Mount) && Has[M].Gun == Mine.Gun && Has[M].Held > Mine.Held && std::fabs(Now - Has[M].Held) <= HeldS);
			}
			if (Mine.Gun < 0 || bLost || Round(All[static_cast<size_t>(Mine.Gun)], AimFore, AimRight, AimUp) > (bNew ? NextRound : MostRound))
			{
				// (each gun by how far along her and across her it is from the row's place, how far round it looks, and whether
				// another mount has it now: two mounts on one gun are two streams out of one muzzle, better than one that leaves
				// a barrel sideways)
				double Best = 1.0e300;
				int Pick = -1;
				for (size_t K = 0; K < All.size(); ++K)
				{
					const double Off = Round(All[K], AimFore, AimRight, AimUp);
					if (All[K].bOut || (bAnyOut && Off > MostRound))
					{
						continue; // (with some of hers gone, no gun on her other side fires through her own upperworks for them)
					}
					int Others = 0;
					for (size_t M = 0; M < Has.size(); ++M)
					{
						Others += M != static_cast<size_t>(Mount) && Has[M].Gun == static_cast<int>(K) && std::fabs(Now - Has[M].Held) <= HeldS ? 1 : 0;
					}
					const double Cost = std::fabs(All[K].Fore - Fore) + 0.5 * std::fabs(All[K].Right - Right) + 40.0 * (1.0 - std::cos(Off * Pi / 180.0))
						+ (Off > MostRound ? 1.0e6 : Off > NextRound ? 500.0 : 0.0) + 200.0 * Others + (Served && Served(All[K].N) <= 0 ? 1.0e4 : 0.0);
					if (Cost < Best)
					{
						Best = Cost;
						Pick = static_cast<int>(K);
					}
				}
				Mine.Gun = Pick;
				if (Pick < 0 && bAnyOut)
				{
					return Silent;
				}
			}
			Mine.Last = bFires ? Now : Mine.Last;
			Mine.Held = Now;
			return Mine.Gun;
		}

		/** How far round from the way gun G looks the level way AimFore, AimRight is, degrees (0 for one straight up). For one that
		 * turns, four times how far AimFore, AimRight, AimUp is from any way it can be laid, since it points no nearer. */
		static double Round(const Place& G, double AimFore, double AimRight, double AimUp = 0.0)
		{
			const double Aim = std::hypot(AimFore, AimRight);
			if (G.Turns)
			{
				return Aim < 1.0e-6 ? 0.0 : std::min(180.0, 4.0 * ShipGunMounts::Beyond(*G.Turns, std::atan2(AimRight, AimFore) * 180.0 / Pi, std::atan2(AimUp, Aim) * 180.0 / Pi));
			}
			double WayFore = G.WayFore, WayRight = G.WayRight, Way = std::hypot(WayFore, WayRight);
			if (Way < 1.0e-6)
			{
				if (std::fabs(G.Right) < Middle)
				{
					return 0.0;
				}
				WayFore = 0.0;
				WayRight = G.Right > 0.0 ? 1.0 : -1.0;
				Way = 1.0;
			}
			return Aim < 1.0e-6 ? 0.0 : std::acos(std::clamp((WayFore * AimFore + WayRight * AimRight) / (Way * Aim), -1.0, 1.0)) * 180.0 / Pi;
		}

	private:
		static constexpr double Pi = 3.14159265358979323846;
		struct Crew
		{
			int Gun = -1;
			double Last = -1.0e9; // when it fired last
			double Held = -1.0e9; // and when it last had the gun, firing it or following a plane with it
			bool bOut = false;    // its gun was hit (PutOut)
		};
		std::vector<Place> All;
		std::vector<Crew> Has; // by mount
		bool bAnyOut = false;
	};
}
