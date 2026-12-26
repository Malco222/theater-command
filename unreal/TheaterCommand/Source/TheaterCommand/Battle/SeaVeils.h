#pragma once

#include "Battle/FreeEye.h"
#include "Battle/SeaDeluge.h"
#include "Battle/SeaShow.h"
#include "Battle/SeaSplashRows.h"
#include "Battle/ShipEnd.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

/**
 * Where smoke stands over a sea battle, and falling water, for whoever places a camera in it (SeaDirector): the brown cloud a
 * salvo leaves before her guns, the black band down the wind of a ship afire, a screen being laid. In short, and by what the show
 * tells alone: the effects kit draws its thousands of puffs for itself (battle-fx.json: naval_*, fire), and what counts here is
 * only whether a ship can be seen from a place. SEA-GRAND.md, "Smoke in the way". No engine in it: Tools/sea_director tests it.
 */
namespace SeaVeils
{
	using FreeEye::Vec;

	/** A ball of smoke: its middle and its reach (metres), and how much of what lies behind its middle it hides, 0 to 1. */
	struct Puff
	{
		Vec At;
		double Reach = 0.0, Hides = 0.0;
	};

	class Air
	{
	public:
		/** What happened this frame (battle seconds). */
		void Note(const std::vector<SeaShow::Fx>& Effects, double T)
		{
			Clouds.erase(std::remove_if(Clouds.begin(), Clouds.end(), [T](const Cloud& C) { return T > C.T + CloudLasts || T < C.T - 1.0; }), Clouds.end());
			Fires.erase(std::remove_if(Fires.begin(), Fires.end(), [T](const Fire& F) { return T > F.T + FireLasts || T < F.T - 1.0; }), Fires.end());
			Spouts.erase(std::remove_if(Spouts.begin(), Spouts.end(), [T](const Spout& S) { return T > S.T + SpoutLasts || T < S.T - 1.0; }), Spouts.end());
			Slicks.erase(std::remove_if(Slicks.begin(), Slicks.end(), [T](const Oil& O) { return T > O.Until || T < O.T - 1.0; }), Slicks.end());
			for (const SeaShow::Fx& E : Effects)
			{
				if (E.Kind == SeaShow::FxKind::Salvo && E.Size >= 90.0 && Clouds.size() < Most)
				{
					const double Dx = E.Aim.X - E.At.X, Dy = E.Aim.Y - E.At.Y, Far = std::max(std::hypot(Dx, Dy), 1.0);
					Clouds.push_back({ E.Key, T, E.At.X, E.At.Y, Dx / Far, Dy / Far, E.Size });
				}
				else if (E.Kind == SeaShow::FxKind::ShellHit || E.Kind == SeaShow::FxKind::BombHit || E.Kind == SeaShow::FxKind::TorpedoHit)
				{
					// (as often as her looks light one for such a hit: ShipLooks)
					const double Lights = E.Kind != SeaShow::FxKind::ShellHit ? 0.8 : E.What == "shell_heavy" ? 0.75 : E.What == "shell_medium" ? 0.45 : 0.18;
					if (Fires.size() < Most) Fires.push_back({ E.Key, T, E.At.X, E.At.Y, Lights, false });
				}
				else if (E.Kind == SeaShow::FxKind::Splash || E.Kind == SeaShow::FxKind::NearMiss)
				{
					const double High = SeaDeluge::HighOf(E.Kind == SeaShow::FxKind::Splash ? SeaSplashRows::Shell(E.What, E.Size, true) : SeaSplashRows::NearMiss(E.What, true));
					if (Spouts.size() < Most) Spouts.push_back({ T, E.At.X, E.At.Y, High });
				}
				else if (E.Kind == SeaShow::FxKind::OilFire && E.What != "sunk" && Slicks.size() < Most)
				{
					// (oil the show itself sets alight, on the way a struck ship has come: it stays where it is lit, a wall of flames
					// for a camera astern of her. Her own, where she goes under, is Settle's)
					Slicks.push_back({ E.Key, T - E.Since, E.At.X, E.At.Y, E.Size, E.Until });
				}
			}
		}

		/**
		 * Once a frame, after Note: where on her each new fire burns, the oil that burns on the water where a ship goes down, and
		 * whether she burns as she goes. Alight, where the scene can say it: whether a ship of that key has a fire aboard now.
		 */
		void Settle(const SeaShow::Show& Show, double T, const std::function<bool(int Key)>& Alight = nullptr)
		{
			Ends.clear();
			for (const SeaShow::ShipOut& Ship : Show.Ships())
			{
				if (Ship.Doing != SeaShow::Fate::Sinking || Ship.Under >= 0.9 || Ship.Class == "ss") continue;
				// (one that breaks, blows up or burns end to end smokes for certain; of the others one in two is set alight as she
				// begins to go, AAirStage::Sink, and the scene may light her a frame after the show says so)
				const bool bCertain = Ship.How == "break" || Ship.How == "explode" || Ship.How == "burn";
				const double Burns = bCertain || (Alight && Alight(Ship.Key)) ? 1.0 : !Alight || Ship.Down < 0.02 ? 0.5 : 0.0;
				Ends.push_back({ Ship.Key, Burns });
			}
			Oils.erase(std::remove_if(Oils.begin(), Oils.end(), [T](const Oil& O) { return T < O.T - 1.0; }), Oils.end());
			for (const SeaShow::ShipOut& Ship : Show.Ships())
			{
				// (as the stage lights it, AAirStage::BurnOil: once her way is off her, beside her on the lee side, until the battle ends)
				if (!Ship.bLies || Ship.Doing != SeaShow::Fate::Sinking || Ship.Class == "ss" || Oils.size() >= MostOils) continue;
				if (std::any_of(Oils.begin(), Oils.end(), [&Ship](const Oil& O) { return O.Key == Ship.Key; })) continue;
				const double H = Ship.Heading * Rad, Wide = 0.6 * Ship.Long, Off = ShipEnd::OilSide(H, Show.WindFrom()) * ShipEnd::OilOff(Ship.Beam, Ship.Long, 0.2 * Wide);
				Oils.push_back({ Ship.Key, T, Ship.At.X + std::cos(H) * Off, Ship.At.Y - std::sin(H) * Off, Wide, 0.0 });
			}
			for (Fire& F : Fires)
			{
				if (F.bAboard) continue;
				F.bAboard = true;
				const SeaShow::ShipOut* Ship = Show.Ship(F.Key);
				if (!Ship) continue;
				const double H = Ship->Heading * Rad;
				F.X = std::clamp((F.X - Ship->At.X) * std::sin(H) + (F.Y - Ship->At.Y) * std::cos(H), -0.4 * Ship->Long, 0.4 * Ship->Long);
				F.Y = 0.0;
			}
		}

		/** All the smoke there is at T, or will be Ahead seconds later as ships and wind go now. */
		void Stands(const SeaShow::Show& Show, double T, double Ahead, std::vector<Puff>& Out) const
		{
			Out.clear();
			const Vec Wind{ Show.Wind().X, Show.Wind().Y, 0.0 };
			for (const Cloud& C : Clouds)
			{
				const double Age = T + Ahead - C.T, Big = C.Calibre >= 280.0 ? 1.0 : C.Calibre >= 150.0 ? 0.55 : 0.28;
				const double Thick = 0.85 * std::clamp((CloudLasts * (0.45 + 0.55 * Big) - Age) / (0.6 * CloudLasts), 0.0, 1.0);
				if (Age < 0.0 || Thick <= 0.02) continue;
				// (her turrets stand along her: the cloud is as long as the ship between them, and one ball does not make it)
				const SeaShow::ShipOut* Ship = Show.Ship(C.Key);
				const double H = Ship ? Ship->Heading * Rad : 0.0, Half = Ship ? 0.26 * Ship->Long : 0.0, Off = 38.0 * Big, Reach = Big * (24.0 + 22.0 * std::min(Age / 4.0, 1.0));
				for (int I = -1; I < 2; ++I)
					Out.push_back({ Vec{ C.X + C.WayX * Off + Wind.X * Age + I * Half * std::sin(H), C.Y + C.WayY * Off + Wind.Y * Age + I * Half * std::cos(H), 0.45 * Reach + 8.0 }, Reach, Thick });
			}
			// (burning oil: a fat black column that stands up off the slick and bends over down the wind)
			for (const std::vector<Oil>* Lit : { &Oils, &Slicks })
				for (const Oil& O : *Lit)
					for (const double Age : { 0.0, 1.5, 3.0, 5.0, 8.0, 12.0, 17.0, 24.0, 34.0 })
					{
						if (Age > T + Ahead - O.T) break;
						const double Up = std::pow(Age, 0.85);
						Out.push_back({ Vec{ O.X + Wind.X * Age, O.Y + Wind.Y * Age, 8.0 + 8.0 * Up }, 0.35 * O.Wide + 2.5 * Up, 0.95 * std::clamp((52.0 - Age) / 30.0, 0.0, 1.0) });
					}
			for (const SeaShow::ShipOut& Ship : Show.Ships())
			{
				if (!Ship.bShown || Ship.Doing == SeaShow::Fate::Gone || Ship.Class == "ss") continue;
				if (Ship.Doing == SeaShow::Fate::Sinking && Ship.Under >= 0.9) continue; // (the sea has put her fires out)
				if (Ship.bBurning || Ship.bScreen) Band(Ship, 0.05 * Ship.Long, Ahead, Ship.bScreen ? 0.95 : 0.9, Wind, Out);
				// (going down she burns where she broke, or over her engines)
				const auto End = std::find_if(Ends.begin(), Ends.end(), [&Ship](const Dying& D) { return D.Key == Ship.Key; });
				if (End != Ends.end()) Band(Ship, 0.0, Ahead, 0.9 * End->Burns, Wind, Out);
				else if (!Ship.bBurning && Ship.Speed > 2.0 && Ship.Long > 150.0) Plume(Ship, Ahead, Wind, Out);
				for (const Fire& F : Fires)
					if (F.Key == Ship.Key && F.bAboard && !Ship.bBurning) Band(Ship, F.X, Ahead, std::max(F.Lights, End != Ends.end() ? 0.4 + 0.4 * End->Burns : 0.0) * std::clamp((FireLasts - T - Ahead + F.T) / 20.0, 0.0, 1.0), Wind, Out);
			}
		}

		/** How much of what stands at To smoke hides from Eye, 0 to 1. */
		static double Hides(const std::vector<Puff>& Of, const Vec& Eye, const Vec& To)
		{
			const Vec Way = To - Eye;
			const double Long2 = std::max(Way.X * Way.X + Way.Y * Way.Y + Way.Z * Way.Z, 1.0);
			double Through = 1.0;
			for (const Puff& P : Of)
			{
				const Vec D = P.At - Eye;
				const double K = std::clamp((D.X * Way.X + D.Y * Way.Y + D.Z * Way.Z) / Long2, 0.0, 1.0);
				const double Dx = D.X - K * Way.X, Dy = D.Y - K * Way.Y, Dz = D.Z - K * Way.Z, Off2 = (Dx * Dx + Dy * Dy + Dz * Dz) / (P.Reach * P.Reach);
				if (Off2 < 1.0) Through *= 1.0 - P.Hides * std::min(1.0, 1.4 * (1.0 - Off2));
			}
			return 1.0 - Through;
		}

		/** Whether a column of water stands over a camera at Eye, or comes down on it, Ahead seconds after T. */
		bool Drowns(double T, double Ahead, const Vec& Eye) const
		{
			return std::any_of(Spouts.begin(), Spouts.end(), [&](const Spout& S) { return T + Ahead - S.T < SpoutLasts && Eye.Z < S.High && std::hypot(Eye.X - S.X, Eye.Y - S.Y) < 0.32 * S.High + 10.0; });
		}

		/** Whether oil the show has set alight burns at T on the water between Eye and To. */
		bool Flames(double T, const Vec& Eye, const Vec& To) const
		{
			const double X = To.X - Eye.X, Y = To.Y - Eye.Y, Long2 = std::max(X * X + Y * Y, 1.0);
			return std::any_of(Slicks.begin(), Slicks.end(), [&](const Oil& O)
			{
				const double K = std::clamp(((O.X - Eye.X) * X + (O.Y - Eye.Y) * Y) / Long2, 0.0, 1.0);
				return T >= O.T && T < O.Until && std::hypot(Eye.X + K * X - O.X, Eye.Y + K * Y - O.Y) < 0.42 * O.Wide;
			});
		}

	private:
		static constexpr double Rad = 3.14159265358979323846 / 180.0;
		/** Seconds a battleship's cloud is more than a haze (naval_heavy: thick 3 s, gone after 45), a fire set by a hit burns (a
		 * minute or three), and a column stands and falls. */
		static constexpr double CloudLasts = 22.0, FireLasts = 130.0, SpoutLasts = 8.0;
		static constexpr size_t Most = 96, MostOils = 8; // (AAirStage::MostOilFires)

		/** The smoke of a fire so far ahead of her middle: she leaves it astern and the wind takes it, and it rises and spreads. */
		static void Band(const SeaShow::ShipOut& Ship, double Along, double Ahead, double Thick, const Vec& Wind, std::vector<Puff>& Out)
		{
			if (Thick < 0.1) return;
			const double H = Ship.Heading * Rad, S = std::sin(H), C = std::cos(H);
			const double X = Ship.At.X + S * (Ship.Speed * Ahead + Along), Y = Ship.At.Y + C * (Ship.Speed * Ahead + Along);
			for (const double Age : { 0.7, 2.0, 3.6, 5.6, 8.0, 11.0, 15.0, 20.0, 27.0, 36.0 })
			{
				const double Up = std::pow(Age, 0.9);
				Out.push_back({ Vec{ X + (Wind.X - S * Ship.Speed) * Age, Y + (Wind.Y - C * Ship.Speed) * Age, 0.4 * Ship.Beam + 4.0 + 4.0 * Up }, 0.3 * Ship.Beam + 3.5 + 3.0 * Up, Thick * std::clamp((48.0 - Age) / 30.0, 0.0, 1.0) });
			}
		}

		/** What a great ship's funnels leave: a veil at first over her masts, and down on the sea once it has spread. */
		static void Plume(const SeaShow::ShipOut& Ship, double Ahead, const Vec& Wind, std::vector<Puff>& Out)
		{
			const double H = Ship.Heading * Rad, S = std::sin(H), C = std::cos(H), X = Ship.At.X + S * Ship.Speed * Ahead, Y = Ship.At.Y + C * Ship.Speed * Ahead;
			for (const double Age : { 5.0, 9.0, 14.0, 20.0, 28.0 })
				Out.push_back({ Vec{ X + (Wind.X - S * Ship.Speed) * Age, Y + (Wind.Y - C * Ship.Speed) * Age, 0.14 * Ship.Long }, 5.0 + 1.5 * Age, 0.55 * std::clamp((44.0 - Age) / 24.0, 0.0, 1.0) });
		}

		struct Cloud
		{
			int Key = -1;
			double T = 0.0, X = 0.0, Y = 0.0, WayX = 0.0, WayY = 0.0, Calibre = 0.0;
		};
		/** X, Y: the place struck, on the board; once aboard X is metres ahead of her middle. */
		struct Fire
		{
			int Key = -1;
			double T = 0.0, X = 0.0, Y = 0.0, Lights = 0.0;
			bool bAboard = false;
		};
		/** Burning oil on the water: whose, since when, its middle, how far it reaches and (Slicks) until when it burns. */
		struct Oil
		{
			int Key = -1;
			double T = 0.0, X = 0.0, Y = 0.0, Wide = 0.0, Until = 0.0;
		};
		struct Spout
		{
			double T = 0.0, X = 0.0, Y = 0.0, High = 0.0;
		};
		/** A ship going down, and how likely it is that she burns, 0 to 1. */
		struct Dying
		{
			int Key = -1;
			double Burns = 0.0;
		};
		std::vector<Dying> Ends;
		std::vector<Cloud> Clouds;
		std::vector<Fire> Fires;
		std::vector<Spout> Spouts;
		std::vector<Oil> Oils, Slicks; // (beside a ship that goes under, as the stage lights it; and what the show lights)
	};
}
