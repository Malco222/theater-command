#include "Battle/SeaDirector.h"

#include "Battle/SeaDeluge.h"
#include "Battle/SeaDamage.h"
#include "Battle/SeaSoak.h"
#include "Battle/SeaSplashRows.h"

#include <algorithm>
#include <cmath>

namespace SeaDirector
{
	using SeaLiveEye::Seen;
	using SeaLiveEye::Shot;
	using SeaShow::Fate;
	using SeaShow::FxKind;
	using SeaShow::ShipOut;

	namespace
	{
		constexpr double Pi = 3.14159265358979323846, Rad = Pi / 180.0;

		double Turned(double A) { return std::remainder(A, 2.0 * Pi); }
		double Mix(double A, double B, double U) { return A + (B - A) * U; }
		/** 0 to 1, still at both ends. */
		double Soft(double U)
		{
			U = std::clamp(U, 0.0, 1.0);
			return U * U * (3.0 - 2.0 * U);
		}
		/** 1 where A is the way wanted, 0 at Wide from it and beyond (radians). */
		double Near(double A, double Wanted, double Wide) { return std::max(0.0, 1.0 - std::fabs(Turned(A - Wanted)) / Wide); }

		bool Capital(const ShipOut& Ship) { return Ship.Class == "bb" || Ship.Class == "cv"; }
		double Weight(const ShipOut& Ship) { return Ship.Class == "bb" ? 1.0 : Ship.Class == "cv" ? 0.95 : Ship.Class == "ca" ? 0.75 : 0.55; }
		/** Her masthead, near enough, metres (SeaLiveEye::Hulls). */
		double Mast(double Long) { return std::clamp(0.155 * Long, 8.0, 42.0); }

		/** Her guns' moment, and that of the shells that fall on her, whichever way it is shown. */
		bool Fires(Kind What) { return What == Kind::Broadside || What == Kind::Bridge || What == Kind::LowSide || What == Kind::Shoulder; }
		bool Falls(Kind What) { return What == Kind::UnderFire || What == Kind::NearMiss || What == Kind::Bracket; }
		/** Shots with a moment of their own, which the picture waits for. */
		bool Timed(Kind What) { return Fires(What) || Falls(What) || What == Kind::Torpedo || What == Kind::Strike || What == Kind::Plunge; }
		/** Shots from a boat down on the water. */
		bool Low(Kind What) { return What == Kind::Bow || What == Kind::LowSide || What == Kind::NearMiss || What == Kind::LastOf || What == Kind::Blast || What == Kind::Plunge; }
		/** From a boat that lies still. */
		bool Lying(Kind What) { return What == Kind::Passing || What == Kind::Bow || What == Kind::LastOf || What == Kind::Blast; }
		/** A ship for her own sake, while nothing is about to happen. */
		bool Portrayed(Kind What) { return What == Kind::Bow || What == Kind::Alongside || What == Kind::Passing || What == Kind::Rise || What == Kind::Column; }
		/** A ship going down, whichever way it is shown: she may be gone before the picture is. */
		bool GoingDown(Kind What) { return What == Kind::Sinking || What == Kind::LastOf || What == Kind::Blast; }
		/** From so far off that whatever lies between hides her. */
		bool LongGlass(Kind What) { return What == Kind::Shoulder || What == Kind::Bracket; }
		/** The camera stands on her, at her bridge. */
		bool Carried(Kind What) { return What == Kind::Bridge || What == Kind::Watch; }
		/** Shots among her men. */
		bool OnDeck(Kind What) { return What == Kind::GunCrew || What == Kind::OverSide || What == Kind::Drench || What == Kind::Blow || What == Kind::Hoses; }

		/** Seconds of film between two pictures of a bow in the sea, and between two of a deck drenched: seen too often neither is
		 * anything. */
		constexpr double BetweenPlunges = 28.0, BetweenDrenches = 42.0;
		/** The same between two hits seen from the deck they burst on, and between two fire parties; and between any two pictures for
		 * which another is left in the middle. */
		constexpr double BetweenBlows = 36.0, BetweenHoses = 40.0, BetweenCuts = 13.0;
		/** And between two of the same ship's: the same men at the same hose are the same picture. */
		constexpr double SameHoses = 120.0;
		/** Aboard a ship that begins to go down the camera stays so many seconds after its cut. */
		constexpr double Killed = 3.2;
		/** So long after it burst, battle seconds, a hit can still be cut to: the picture is of the burst itself. */
		constexpr double Bursting = 0.3;
		// (seconds a gun is silent before its picture is left: a crew rests up to two seconds between its bursts, ShipGuns' NextBurst)
		constexpr double Pause = 2.2;
		/** How far over she may lie, the cosine of it, for men to stand at her rail (some 55 degrees). */
		constexpr double Stood = 0.57;
		/** Seconds of film into the quiet before the first gun after which no bow is waited for, and after which every
		 * picture is a quicker one: nobody is to wait longer for the battle. */
		constexpr double QuietPlunge = 22.0, QuietLate = 24.0;
		/** A sheet lower than this is a splash at her forefoot, and no picture (metres); and how many looks running must have said
		 * that it comes, for the camera goes there on nothing but their word. */
		constexpr double Sheer = 7.5;
		constexpr int Sure = 3;
		/** How long a camera under a bow waits in all for the sea that throws one, seconds. */
		constexpr double HoldsOn = 6.2;
		/** How a film begins: which way the sweep along his flagship goes, and what the quiet shows after it (of his own ships, or of
		 * the enemy's). The last of it tells once more who is where: by then the first gun is near. */
		struct Opening
		{
			int Way = 0;
			std::array<std::pair<Kind, bool>, 3> Then;
		};
		constexpr int SweepWays = 4;
		constexpr std::array<Opening, 8> Openings{ {
			{ 0, { { { Kind::Bow, true }, { Kind::Column, true }, { Kind::Rise, true } } } },
			{ 1, { { { Kind::Column, false }, { Kind::Watch, true }, { Kind::Rise, true } } } },
			{ 2, { { { Kind::Bow, true }, { Kind::Column, false }, { Kind::Watch, true } } } },
			{ 3, { { { Kind::Column, true }, { Kind::Watch, true }, { Kind::Rise, true } } } },
			{ 0, { { { Kind::Column, false }, { Kind::Watch, true }, { Kind::Bow, true } } } },
			{ 1, { { { Kind::Watch, true }, { Kind::Column, true }, { Kind::Rise, true } } } },
			{ 2, { { { Kind::Watch, true }, { Kind::Column, true }, { Kind::Bow, true } } } },
			{ 3, { { { Kind::Column, false }, { Kind::Bow, true }, { Kind::Rise, true } } } },
		} };
		/** Battle seconds after a shell goes in beside a ship in which a cut to her deck still sees its column go up. */
		constexpr double Rising = 0.35;

		/** Battle seconds after a magazine goes up in which a cut to it still shows it. */
		double StandsFor(double Pace) { return std::clamp(1.9 * Pace, 7.0, 16.0); }

		double Dot(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }

		/** From down on the water a camera shows no sea nearer than this, metres: closer than that a sea that is one level sheet
		 * is seen for what it is. */
		constexpr double NearWater = 25.0;
		/** Radians a camera Up metres over the water has to look up at least, for that. */
		double LeastTilt(double Up, double LensDegrees, double Aspect)
		{
			return std::atan(std::tan(0.5 * LensDegrees * Rad) / std::max(Aspect, 1.0)) - std::atan(Up / NearWater);
		}
	}

	const char* NameOf(Kind What)
	{
		switch (What)
		{
		case Kind::Alongside: return "alongside";
		case Kind::Broadside: return "broadside";
		case Kind::Column: return "down the line";
		case Kind::Passing: return "passing close";
		case Kind::Rise: return "rising";
		case Kind::UnderFire: return "under fire";
		case Kind::Struck: return "struck";
		case Kind::Sinking: return "sinking";
		case Kind::Torpedo: return "torpedo";
		case Kind::Strike: return "strike";
		case Kind::Bow: return "under her bow";
		case Kind::Bridge: return "from her bridge";
		case Kind::Watch: return "on the watch";
		case Kind::LowSide: return "low broadside";
		case Kind::NearMiss: return "near miss";
		case Kind::GunCrew: return "at a gun";
		case Kind::OverSide: return "over her side";
		case Kind::Blast: return "blowing up";
		case Kind::LastOf: return "going under";
		case Kind::Shoulder: return "past her guns";
		case Kind::Bracket: return "bracketed";
		case Kind::Sweep: return "sweeping in";
		case Kind::Plunge: return "into a sea";
		case Kind::Drench: return "drenched";
		case Kind::Blow: return "struck aboard";
		case Kind::Hoses: return "fire party";
		default: return "";
		}
	}

	double Leans(const Aboard::Frame& Deck, const Vec& Eye, const Vec& Look)
	{
		const Vec F = (Look - Eye).Unit(), R = Vec{ F.Y, -F.X, 0.0 }.Unit();
		const Vec Top{ R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X };
		return std::atan2(Dot(Deck.Up, R), Dot(Deck.Up, Top)) / Rad;
	}

	double Upright(double Lean)
	{
		const double Is = std::fabs(Lean);
		return Is <= 8.0 ? Lean : std::copysign(8.0 + 3.0 * (1.0 - std::exp((8.0 - Is) / 3.0)), Lean);
	}

	const ShipOut* Director::Afloat(const Seen& In, int Key)
	{
		const ShipOut* Ship = In.Show && Key >= 0 ? In.Show->Ship(Key) : nullptr;
		return Ship && Ship->bShown && Ship->Doing != Fate::Gone ? Ship : nullptr;
	}

	double Director::LongOf(const Seen& In, const ShipOut& Ship)
	{
		return In.Long ? In.Long->DrawnLong(Ship) : Ship.Long;
	}

	// ---- What is worth a shot ------------------------------------------------------------------------------------------------

	void Director::Note(const std::vector<SeaShow::Fx>& Effects, double BattleT)
	{
		Beats.erase(std::remove_if(Beats.begin(), Beats.end(), [BattleT](const Beat& B) { return BattleT > B.Due + B.Late || BattleT < B.Due - 1.0; }), Beats.end());
		Wets.erase(std::remove_if(Wets.begin(), Wets.end(), [BattleT](const Wet& W) { return BattleT > W.T + Rising || BattleT < W.T - 1.0; }), Wets.end());
		Blows.erase(std::remove_if(Blows.begin(), Blows.end(), [BattleT](const Landed& B) { return BattleT > B.T + Bursting || BattleT < B.T - 1.0; }), Blows.end());
		if (bGrand) Smoke.Note(Effects, BattleT);
		for (const SeaShow::Fx& E : Effects)
		{
			Beat B;
			B.On = E.Key;
			B.Due = BattleT;
			B.SideX = E.Normal.X;
			B.SideY = E.Normal.Y;
			bFought = bFought || E.Kind == FxKind::Salvo || E.Kind == FxKind::Splash;
			if (bDrench && (E.Kind == FxKind::Splash || E.Kind == FxKind::NearMiss))
			{
				// (a six-inch shell's water wets a deck, and it takes an eight-inch one's to drench it)
				const double High = SeaDeluge::HighOf(E.Kind == FxKind::Splash ? SeaSplashRows::Shell(E.What, E.Size, true) : SeaSplashRows::NearMiss(E.What, true));
				if (High > 30.0 && Wets.size() < 64) Wets.push_back({ BattleT, E.At.X, E.At.Y, High });
			}
			if (bDamage && ((E.Kind == FxKind::ShellHit && E.Size >= 100.0) || E.Kind == FxKind::BombHit) && Blows.size() < 16) Blows.push_back({ E.Key, BattleT, E.Kind == FxKind::BombHit ? 280.0 : E.Size });
			if (E.Kind == FxKind::Sink)
			{
				const bool bBig = E.Size > 0.5 || E.What == "explode" || E.What == "break";
				B.What = Kind::Sinking;
				B.Late = 20.0;
				B.Worth = bBig ? 95.0 : 70.0;
				if (bEpic)
				{
					EndsAt.try_emplace(E.Key, BattleT, E.What);
					if (E.What == "explode")
					{
						// (at once, and before anything else; Look says how long, by the pace)
						B.What = Kind::Blast;
						B.Late = 24.0;
						B.Worth = 170.0;
					}
				}
			}
			else if (E.Kind == FxKind::TorpedoHit || E.Kind == FxKind::BombHit)
			{
				B.What = Kind::Struck;
				B.Late = 6.0;
				B.Worth = E.Kind == FxKind::TorpedoHit ? 82.0 : 72.0;
			}
			else if (E.Kind == FxKind::ShellHit && E.Size >= 180.0)
			{
				B.What = Kind::Struck;
				B.Late = 4.0;
				B.Worth = E.Size >= 300.0 ? 58.0 : 40.0;
			}
			else if (E.Kind == FxKind::LeaveLine)
			{
				B.What = Kind::Struck;
				B.Late = 12.0;
				B.Worth = 48.0;
			}
			else continue;
			if (Beats.size() < 64) Beats.push_back(B);
		}
	}

	void Director::Look(const Seen& In, double BattleT, std::vector<Beat>& Out) const
	{
		Out = Beats;
		// (a ship going down is what they came to see: whatever else is on, it can wait)
		if (bGrand)
			for (Beat& B : Out)
				if (B.What == Kind::Sinking) B.Worth += 20.0;
		if (bEpic)
		{
			// (a fast battle is by it before a picture that has only just opened can be left)
			for (Beat& B : Out)
				if (B.What == Kind::Blast) B.Late = StandsFor(In.Pace);
			// (the third destroyer to go is no longer the picture of the day)
			for (Beat& B : Out)
				if (const ShipOut* Ship = B.What == Kind::Sinking ? Afloat(In, B.On) : nullptr; Ship && Weight(*Ship) < 0.7) B.Worth -= 20.0 + 12.0 * std::max(SmallEnds - 1, 0);
			Dies(In, BattleT, Out);
		}
		if (bPlunge || bDrench) Seas(In, BattleT, Out);
		if (bDamage && Men) Hurts(In, Out);
		const std::vector<ShipOut>& Ships = In.Show->Ships();
		// Guns about to fire.
		for (const ShipOut& Ship : Ships)
		{
			if (!Ship.bShown || Ship.Doing != Fate::Line || Ship.NextSalvo < BattleT || !Afloat(In, Ship.Aim)) continue;
			Beat B;
			B.What = Kind::Broadside;
			B.On = Ship.Key;
			B.With = Ship.Aim;
			B.Due = Ship.NextSalvo;
			B.Lead = 2.4;
			B.Worth = Ship.Class == "bb" ? 44.0 : Ship.Class == "ca" ? 30.0 : 17.0;
			// (the first time a battleship's great guns are filmed is an occasion: little goes before it)
			if (bGrand && !bGreatGuns && Ship.Class == "bb") B.Worth += 45.0;
			Out.push_back(B);
			if (!bGrand) continue;
			// (the same moment from her bridge, where her forward guns bear, and for the big ships from down on the water)
			const ShipOut& Foe = *Afloat(In, Ship.Aim);
			const double Off = std::fabs(Turned(std::atan2(Foe.At.X - Ship.At.X, Foe.At.Y - Ship.At.Y) - Ship.Heading * Rad));
			if (Off > 18.0 * Rad && Off < 122.0 * Rad && Ship.Class != "cv")
			{
				B.What = Kind::Bridge;
				B.Worth += 6.0;
				Out.push_back(B);
				B.Worth -= 6.0;
			}
			if (Weight(Ship) > 0.7)
			{
				B.What = Kind::LowSide;
				B.Worth += 5.0;
				Out.push_back(B);
				// (and from far astern of her, down the line of fire, where the one she fires at is a ship too and not a speck)
				if (const double Far = std::hypot(Foe.At.X - Ship.At.X, Foe.At.Y - Ship.At.Y); bEpic && Far > 2200.0 && Far < 60.0 * LongOf(In, Foe))
				{
					B.What = Kind::Shoulder;
					B.Worth += 3.0;
					Out.push_back(B);
				}
			}
		}
		// Shells about to fall, all that come down on a ship within a few seconds together.
		std::vector<SeaShow::Show::Coming> Air;
		In.Show->InTheAir(Air);
		for (const ShipOut& Ship : Ships)
		{
			if (!Ship.bShown || Ship.Doing != Fate::Line) continue;
			Beat B;
			B.What = Kind::UnderFire;
			B.On = Ship.Key;
			B.Late = 0.3;
			// (the ones that strike before the heaviest, and of those the first)
			double Most = 0.0;
			bool bHits = false;
			for (const SeaShow::Show::Coming& C : Air)
				if (C.On == Ship.Key && C.Lands > BattleT && C.Calibre >= 150.0)
				{
					const double Says = C.Calibre + (C.bHits ? 1000.0 : 0.0) - 2.0 * (C.Lands - BattleT);
					if (Says <= Most) continue;
					Most = Says;
					bHits = C.bHits;
					B.Due = C.Lands;
					B.With = C.From;
					B.Worth = (C.Calibre >= 300.0 ? 24.0 : 12.0) + (bHits ? C.Calibre >= 300.0 ? 34.0 : 24.0 : 0.0);
				}
			if (Most <= 0.0) continue;
			B.Lead = bHits || bGrand ? 2.8 : 1.7;
			double Round = 0.0;
			int Wide = 0; // (those of them that will fall into the sea beside her)
			for (const SeaShow::Show::Coming& C : Air)
				if (C.On == Ship.Key && std::fabs(C.Lands - B.Due) < 4.0)
				{
					Round += C.Count * (C.Calibre >= 300.0 ? 5.0 : 2.0);
					Wide += std::max(C.Count - (C.bHits ? 1 : 0), 0);
				}
			B.Worth += std::min(Round, 26.0);
			Out.push_back(B);
			if (bGrand && Wide > 2)
			{
				B.What = Kind::NearMiss;
				B.Worth += 5.0;
				Out.push_back(B);
				if (bEpic)
				{
					B.What = Kind::Bracket;
					B.Worth += 1.0;
					Out.push_back(B);
				}
			}
		}
		// (nothing that runs is followed while the battle is rushed: it would be gone as it is seen)
		if (In.Pace > 4.5) return Idles(In, Film - RoseAt, Out);
		// A torpedo that will come within a ship's length of an enemy of its own.
		for (const SeaShow::TorpOut& Torp : In.Show->Torpedoes())
		{
			const double S = std::sin(Torp.Heading), C = std::cos(Torp.Heading);
			Beat Best;
			double Nearest = 1e9;
			for (const ShipOut& Ship : Ships)
			{
				if (!Ship.bShown || Ship.Side == Torp.Side || Ship.Doing == Fate::Gone || Ship.Doing == Fate::Sinking) continue;
				const double H = Ship.Heading * Rad;
				const double Dx = Ship.At.X - Torp.At.X, Dy = Ship.At.Y - Torp.At.Y;
				const double Vx = Ship.Speed * std::sin(H) - Torp.Speed * S, Vy = Ship.Speed * std::cos(H) - Torp.Speed * C, V2 = std::max(Vx * Vx + Vy * Vy, 1.0);
				const double When = -(Dx * Vx + Dy * Vy) / V2;
				if (When < 0.0 || When > 120.0) continue;
				const double Off = std::hypot(Dx + Vx * When, Dy + Vy * When);
				if (Off > 0.7 * Ship.Long || Off > Nearest) continue;
				Nearest = Off;
				Best.What = Kind::Torpedo;
				Best.On = Ship.Key;
				Best.Rides = Torp.Key;
				Best.Due = BattleT + When;
				Best.Lead = 6.5;
				Best.Worth = (Off < 0.45 * Ship.Long ? 64.0 : 40.0) * (0.6 + 0.4 * Weight(Ship));
				if (bGrand) Best.Worth += 10.0 * std::min(BrightFrom(H, std::atan2(-Dx, -Dy)), 0.0);
			}
			if (Best.On >= 0) Out.push_back(Best);
		}
		// Aircraft going in on a ship.
		for (const SeaShow::PlaneOut& Plane : In.Show->Planes())
		{
			if (!Plane.bShown || Plane.bFalling || Plane.Speed < 20.0) continue;
			const double H = Plane.Heading * Rad;
			for (const ShipOut& Ship : Ships)
			{
				if (!Ship.bShown || Ship.Side == Plane.Side || Ship.Doing != Fate::Line) continue;
				const double Dx = Ship.At.X - Plane.At.X, Dy = Ship.At.Y - Plane.At.Y, D = std::hypot(Dx, Dy);
				if (D < 250.0 || D > 2600.0 || Dx * std::sin(H) + Dy * std::cos(H) < 0.94 * D) continue;
				Beat B;
				B.What = Kind::Strike;
				B.On = Ship.Key;
				B.Rides = Plane.Key;
				B.Due = BattleT + D / Plane.Speed;
				B.Lead = 7.0;
				B.Worth = (Plane.Role == "level" ? 34.0 : 56.0) * (0.6 + 0.4 * Weight(Ship)) + (Plane.bToHit ? 22.0 : 0.0);
				if (bGrand)
				{
					// (they come from every side: rather with one that has the sun on what it goes at)
					const double Is = BrightFrom(Ship.Heading * Rad, std::atan2(-Dx, -Dy));
					B.Worth += Is > 0.0 ? 6.0 * Is : 16.0 * Is;
				}
				Out.push_back(B);
			}
		}
		if (bGrand && Men) Crews(In, Out);
		Idles(In, Film - RoseAt, Out);
	}

	Aboard::Water Director::WaterOn(const Seen& In, const ShipOut& Ship, double X, double Y, double High)
	{
		// (as FHeavyWeather::Deluge lays it on her in this very frame, to the drop)
		SeaDeluge::Ship Her;
		Her.X = Ship.At.X;
		Her.Y = Ship.At.Y;
		Her.Heading = Ship.Heading * Rad;
		Her.Speed = Ship.Speed;
		Her.Long = LongOf(In, Ship);
		Her.Beam = Ship.Beam;
		const uint64_t Seed = static_cast<uint64_t>(static_cast<int64_t>(X * 16.0)) * 73856093ull ^ static_cast<uint64_t>(static_cast<int64_t>(Y * 16.0)) * 19349663ull ^ static_cast<uint64_t>(Ship.Key);
		const double S = std::sin(Her.Heading), C = std::cos(Her.Heading);
		const auto Hers = [&Her, S, C](double Bx, double By) { return Vec{ (Bx - Her.X) * S + (By - Her.Y) * C, (Bx - Her.X) * C - (By - Her.Y) * S, 0.0 }; };
		Aboard::Water Is;
		Is.High = High;
		Is.Astern = Ship.Speed;
		Is.Column = Hers(X, Y);
		for (const SeaDeluge::Fall& F : SeaDeluge::Over(X, Y, High, Her, Seed)) Is.Falls.push_back({ Hers(F.X, F.Y), F.After, F.High });
		return Is;
	}

	bool Director::Gives() const
	{
		switch (Now.What)
		{
		case Kind::Alongside:
		case Kind::Column:
		case Kind::Passing:
		case Kind::Bow:
		case Kind::UnderFire:
		case Kind::NearMiss:
		case Kind::Bracket:
			return Now.T > 1.6;
		case Kind::Struck:
			return Now.T > 2.8;
		default:
			// (her own guns first, or the sea over her own bow)
			return Timed(Now.What) && Now.Rides < 0 && Now.Past > 1.6;
		}
	}

	void Director::Seas(const Seen& In, double BattleT, std::vector<Beat>& Out) const
	{
		// (a ship that bobs at twice her pace is a toy)
		if (In.Pace > 1.5) return;
		const double Pace = std::max(In.Pace, 0.25);
		// (one in the quiet before the first gun, which is not to be made longer again and again)
		if (bPlunge && (bFought ? Film - PlungeAt > BetweenPlunges : PlungeAt < -1.0e8 && Film < QuietPlunge))
			for (const ShipOut& Ship : In.Show->Ships())
			{
				SeaPlunge::Sheet Next;
				if (!Ship.bShown || Ship.Doing != Fate::Line || Ship.Speed < 6.0 || !Bows.Next(Ship.Key, Next) || Next.Top < Sheer || Next.Said < Sure || Next.At < BattleT + 1.2 * Pace) continue;
				Beat B;
				B.What = Kind::Plunge;
				B.On = Ship.Key;
				B.Due = Next.At;
				B.Lead = 2.1;
				B.Late = 0.1;
				B.Worth = (Ship.Class == "bb" || Ship.Class == "cv" ? 40.0 : Ship.Class == "ca" ? 34.0 : 28.0) + 1.6 * std::min(Next.Top, 13.0) + (PlungeAt < -1.0e8 ? 22.0 : std::min(0.3 * (Film - PlungeAt - BetweenPlunges), 14.0));
				Out.push_back(B);
			}
		if (!bDrench || !Men || Film - DrenchAt < BetweenDrenches) return;
		for (const Wet& W : Wets)
			for (const ShipOut& Ship : In.Show->Ships())
			{
				if (!Ship.bShown || Ship.Doing != Fate::Line || Ship.Class == "ss" || std::hypot(W.X - Ship.At.X, W.Y - Ship.At.Y) > 0.5 * Ship.Long + 70.0) continue;
				const Aboard::Water Is = WaterOn(In, Ship, W.X, W.Y, W.High);
				if (Is.Falls.size() < 3) continue;
				Beat B;
				B.What = Kind::Drench;
				B.On = Ship.Key;
				B.Due = W.T;
				B.Late = Rising;
				B.Worth = 58.0 + 0.3 * W.High + 3.0 * static_cast<double>(Is.Falls.size()) + (DrenchAt < -1.0e8 ? 15.0 : 0.0) - (Ship.Key == DrenchOn ? 12.0 : 0.0);
				B.WetX = W.X;
				B.WetY = W.Y;
				B.WetHigh = W.High;
				Out.push_back(B);
			}
	}

	Vec Director::LeeOf(const Seen& In, const ShipOut& Ship, double Pace)
	{
		const double S = std::sin(Ship.Heading * Rad), C = std::cos(Ship.Heading * Rad);
		const double X = In.Show->Wind().X - Ship.Speed * S, Y = In.Show->Wind().Y - Ship.Speed * C;
		return Vec{ X * S + Y * C, X * C - Y * S, 0.0 } * std::max(Pace, 0.25);
	}

	void Director::Hurts(const Seen& In, std::vector<Beat>& Out) const
	{
		// (men who run at twice their pace are a comedy)
		if (In.Pace > 1.5) return;
		if (Film - BlowAt > BetweenBlows)
			for (const Landed& One : Blows)
			{
				const ShipOut* Ship = Afloat(In, One.Key);
				if (!Ship || Ship->Doing != Fate::Line || Ship->Class == "ss") continue;
				Beat B;
				B.What = Kind::Blow;
				B.On = One.Key;
				B.Due = One.T;
				B.Late = Bursting;
				B.Worth = (One.Size >= 280.0 ? 88.0 : One.Size >= 150.0 ? 72.0 : 56.0) + (BlowAt < -1.0e8 ? 15.0 : 0.0) - (One.Key == BlowOn ? 12.0 : 0.0);
				Out.push_back(B);
			}
		if (Film - HoseAt > BetweenHoses && Film - SoughtHose > 0.5)
			for (const ShipOut& Ship : In.Show->Ships())
			{
				if (!Ship.bShown || Ship.Doing != Fate::Line || Ship.Class == "ss" || (Ship.Key == HoseOn && Film - HoseAt < SameHoses) || std::find(Hosing.begin(), Hosing.end(), Ship.Key) == Hosing.end()) continue;
				Beat B;
				B.What = Kind::Hoses;
				B.On = Ship.Key;
				// (what follows from the last picture of her: she was struck, and now they fight it)
				B.Worth = (HoseAt < -1.0e8 ? 62.0 : 44.0) + (Ship.Key == BlowOn && Film - BlowAt < 60.0 ? 12.0 : 0.0) + (bRolling && Now.On == Ship.Key && !OnDeck(Now.What) ? 10.0 : 0.0) - (Ship.Key == HoseOn ? 10.0 : 0.0);
				Out.push_back(B);
			}
	}

	bool Director::Enough(double T, double Past) const
	{
		// (the fight is lost and won: guns and shells their moment, a ship going down all of hers, whatever else a glance)
		if (Timed(Now.What)) return T >= std::min(Now.Least, Now.bOff ? 2.9 : 5.0) && (Now.bOff || Past >= Now.After);
		return T >= (GoingDown(Now.What) || OnDeck(Now.What) ? Now.For : std::min(Now.For, 4.5));
	}

	void Director::Dies(const Seen& In, double BattleT, std::vector<Beat>& Out) const
	{
		// (a ship that goes under four times as fast as a ship can is a toy's)
		if (In.Pace > 2.5) return;
		const double Pace = PaceOf(Kind::LastOf, In.Pace);
		for (const ShipOut& Ship : In.Show->Ships())
		{
			if (!Ship.bShown || Ship.Doing != Fate::Sinking || Ship.Class == "ss") continue;
			ShipEnd::Hers Is;
			double T = 0.0, Hers = 1.0;
			if (!Dying || !Dying->Goes(Ship.Key, BattleT, Is, T, Hers))
			{
				const auto Began = EndsAt.find(Ship.Key);
				if (Dying || Began == EndsAt.end()) continue; // (the stage has her under, or nobody says when it began)
				Is.How = Began->second.second;
				Is.bTorn = Is.How == "explode";
				T = BattleT - Began->second.first;
			}
			ShipEnd::Act All[2];
			const bool bGreat = Weight(Ship) > 0.7;
			const int Count = ShipEnd::Acts(Is, LongOf(In, Ship), bGreat, All);
			for (int K = 0; K < Count; ++K)
			{
				// (begun as late as a third of the way through it, and there must be enough of it to stand)
				ShipEnd::Act Of = All[K];
				const double Most = bGreat ? 15.0 : 13.0;
				if (Of.bLast) Of.From = std::max(Of.From, Of.To - Most * Pace / Hers);
				if (T > Of.From + 0.4 * (Of.To - Of.From) || std::find(Acted.begin(), Acted.end(), Ship.Key * 2 + K) != Acted.end()) continue;
				Beat B;
				B.What = Kind::LastOf;
				B.On = Ship.Key;
				B.Act = K;
				B.Due = BattleT + std::max(Of.From - T, 0.0) * Hers;
				B.Late = 1.0;
				B.Takes = std::clamp((Of.To - std::max(T, Of.From)) * Hers / Pace, 5.0, Most);
				B.Worth = Ship.Class == "bb" || Ship.Class == "cv" ? 128.0 : bGreat ? 104.0 : 84.0 - 14.0 * std::max(SmallEnds - 1, 0);
				B.Ends = Is;
				B.Since = std::max(T, Of.From);
				B.Slow = Hers;
				B.Rises = Is.How == "sink" && std::fabs(Is.Down) > 0.5 ? (Is.Down > 0.0 ? -1.0 : 1.0) : 0.0;
				B.bRolls = Is.How == "capsize" && Dying;
				B.Falls = Ship.Heading * Rad - 0.5 * Pi * (Is.Side > 0.0 ? 1.0 : -1.0); // (a list plus puts her port side down)
				Out.push_back(B);
			}
		}
	}

	double Director::People(const Seen& In, const Vec& Eye, const Vec& At, double Lens)
	{
		const Vec F = Vec{ At.X - Eye.X, At.Y - Eye.Y, 0.0 }.Unit();
		const double Wide = std::tan(0.44 * Lens * Rad);
		double Sum = 0.0;
		// (nearer than a boat's length he fills the picture, and farther than a hundred metres he is a speck)
		auto Take = [&](const SeaShow::Vec& Where, double Worth, double Least)
		{
			const double Dx = Where.X - Eye.X, Dy = Where.Y - Eye.Y, Far = Dx * F.X + Dy * F.Y, Off = std::hypot(Dx, Dy);
			if (Off < Least) { Sum -= 3.0; return; }
			if (Far < Least || Far > 110.0 || std::fabs(Dx * F.Y - Dy * F.X) > Wide * Far) return;
			Sum += Worth * (1.2 - Far / 110.0);
		};
		for (const SeaShow::ManOut& Man : In.Show->Men())
			if (Man.Doing != SeaShow::Swim::Jump) Take(Man.At, 0.10, 12.0);
		for (const SeaShow::FloatOut& One : In.Show->Floats()) Take(One.At, One.Kind == "boat" || One.Kind == "raft" ? 0.4 : 0.04, One.Kind == "boat" ? 16.0 : 12.0);
		return std::clamp(Sum, -3.0, 1.8);
	}

	void Director::Crews(const Seen& In, std::vector<Beat>& Out) const
	{
		// (men who run about at twice their pace are a comic film's)
		if (In.Pace > 1.5) return;
		const std::vector<ShipOut>& Ships = In.Show->Ships();
		// The light guns: one crew now and then, while they serve their gun. The first of the battle is worth waiting for.
		if (Film - CrewAt > 32.0)
		{
			for (const ShipOut& Ship : Ships)
			{
				if (!Ship.bShown || Ship.Doing != Fate::Line || std::none_of(Guns.begin(), Guns.end(), [&Ship](const auto& G) { return G.first == Ship.Key; })) continue;
				Beat B;
				B.What = Kind::GunCrew;
				B.On = Ship.Key;
				B.Worth = (CrewAt < -1.0e8 ? 58.0 : 42.0) + (bRolling && Now.On == Ship.Key ? 12.0 : 0.0);
				Out.push_back(B);
			}
		}
		// A ship going down that her men are leaving: once for each, best when she has just been seen from a way off.
		for (const ShipOut& Ship : Ships)
		{
			if (!Ship.bShown || Ship.Doing != Fate::Sinking || std::find(Left.begin(), Left.end(), Ship.Key) != Left.end()) continue;
			const double S = std::sin(Ship.Heading * Rad), C = std::cos(Ship.Heading * Rad);
			int Over = 0, Right = 0;
			for (const SeaShow::ManOut& Man : In.Show->Men())
				if (Man.Ship == Ship.Key && Man.Doing == SeaShow::Swim::Jump)
				{
					++Over;
					Right += (Man.At.X - Ship.At.X) * C - (Man.At.Y - Ship.At.Y) * S > 0.0 ? 1 : -1;
				}
			// (until it has been seen once, one man in the air will do: more stand at the rail, or ByRail finds no place)
			if (Over < (Left.empty() ? 1 : 2)) continue;
			Beat B;
			B.What = Kind::OverSide;
			B.On = Ship.Key;
			B.SideX = Right >= 0 ? 1.0 : -1.0; // (to starboard or to port)
			// (and the first of the battle is worth waiting for: in one without aircraft it is all one sees of the men)
			B.Worth = (Left.empty() ? 78.0 : 56.0) + (bRolling && Now.On == Ship.Key && Now.What == Kind::Sinking ? 30.0 : 0.0);
			Out.push_back(B);
		}
	}

	bool Director::Above(const ShipOut& Ship) const
	{
		return Ship.bShown && Ship.Doing != Fate::Gone && !(bEpic && Ship.Doing == Fate::Sinking && Ship.Under > 0.9);
	}

	bool Director::Stays(int Key, const Aboard::Frame& Lies, const Vec& Rail, double Secs) const
	{
		ShipEnd::Hers Is;
		double T = 0.0, Hers = 1.0;
		if (!Dying || !Dying->Goes(Key, Clock, Is, T, Hers)) return true;
		const ShipEnd::Pose Has = ShipEnd::Lies(Is, T), Will = ShipEnd::Lies(Is, T + Secs / std::max(Hers, 0.01));
		const double Sinks = Will.Depth - Has.Depth + Rail.X * (std::sin(Will.Pitch * Rad) - std::sin(Has.Pitch * Rad)) - Rail.Y * (std::sin(Will.Roll * Rad) - std::sin(Has.Roll * Rad));
		return Lies.Point(Rail).Z - Sinks > 1.0 && std::cos(Will.Roll * Rad) * std::cos(Will.Pitch * Rad) > Stood;
	}

	bool Director::Among(const Seen& In, const Beat& From, Take& Out)
	{
		Aboard::Frame Lies;
		if (!Men || !Men->Lies(From.On, Lies)) return false;
		Vec Sun;
		if (bSun)
		{
			const Vec To{ std::sin(SunFrom * Rad) * std::cos(SunUp * Rad), std::cos(SunFrom * Rad) * std::cos(SunUp * Rad), std::sin(SunUp * Rad) };
			Sun = Vec{ Dot(To, Lies.Ahead), Dot(To, Lies.Starboard), Dot(To, Lies.Up) };
		}
		Out = Take();
		Out.What = From.What;
		Out.On = From.On;
		Out.Worth = From.Worth;
		if (From.What == Kind::GunCrew)
		{
			int Tried = 0;
			// (of the six of hers that began last, and so have the most of their burst before them)
			for (const auto& [Key, Gun] : Guns)
			{
				Aboard::Stand One;
				if (Key != From.On || Tried >= 6) continue;
				++Tried;
				if (!Men->ByGun(Key, Gun, Sun, Turn, One) || One.Good <= Out.Stand.Good) continue;
				Out.Stand = One;
				Out.Stand.Gun = Gun;
			}
			if (Out.Stand.Good <= 0.0) return false;
			Out.For = 5.4;
			Out.Least = 3.2;
			Out.Most = 5.8;
			Out.Lens0 = Out.Stand.Lens;
			Out.Lens1 = 0.95 * Out.Stand.Lens;
		}
		else if (From.What == Kind::Drench)
		{
			// (every place aboard her is looked at: once for a shell, and for one shell in a frame)
			const auto Told = std::find_if(Wets.begin(), Wets.end(), [&From](const Wet& W) { return W.X == From.WetX && W.Y == From.WetY; });
			if (Told == Wets.end() || SoughtAt == Film) return false;
			SoughtAt = Film;
			Wets.erase(Told);
			const ShipOut* Ship = Afloat(In, From.On);
			Aboard::Water Is = Ship ? WaterOn(In, *Ship, From.WetX, From.WetY, From.WetHigh) : Aboard::Water();
			Is.Before = DrenchedFrom;
			if (Is.Falls.empty() || !Men->ByWater(From.On, Is, Sun, Turn, Out.Stand)) return false;
			Out.Wets = 1.0e9;
			for (const Aboard::Water::Fall& F : Is.Falls) Out.Wets = std::min(Out.Wets, F.After / std::max(In.Pace, 0.25));
			Out.For = SeaSoak::Stands;
			Out.Least = 5.0;
			Out.Most = 8.0;
			Out.Lens0 = Out.Stand.Lens;
			Out.Lens1 = 0.96 * Out.Stand.Lens;
		}
		else if (From.What == Kind::Blow || From.What == Kind::Hoses)
		{
			// (as for a shell's water: once for a hit, and one ship in a frame)
			const bool bBlow = From.What == Kind::Blow;
			const ShipOut* Ship = Afloat(In, From.On);
			if (!Ship || SoughtAt == Film) return false;
			SoughtAt = Film;
			if (bBlow) Blows.erase(std::remove_if(Blows.begin(), Blows.end(), [&From](const Landed& B) { return B.Key == From.On; }), Blows.end());
			else SoughtHose = Film;
			const Aboard::Hit Is{ LeeOf(In, *Ship, In.Pace), bBlow ? BlownFrom : HosedFrom };
			if (!(bBlow ? Men->ByBlow(From.On, Is, Sun, Turn, Out.Stand) : Men->ByHoses(From.On, Is, Sun, Turn, Out.Stand))) return false;
			Out.For = SeaDamage::Stands(bBlow ? SeaDamage::Part::Blow : SeaDamage::Part::Hoses);
			Out.Least = bBlow ? 5.0 : 4.6;
			Out.Most = Out.For + 1.0;
			Out.Lens0 = Out.Stand.Lens;
			Out.Lens1 = (bBlow ? 0.97 : 0.93) * Out.Stand.Lens;
		}
		else
		{
			if (!Men->ByRail(From.On, From.SideX > 0.0 ? 1 : -1, Sun, Turn, Out.Rail) || !Stays(From.On, Lies, Out.Rail.At, 4.0 * std::max(In.Pace, 0.25))) return false;
			Out.For = 6.5;
			Out.Least = 4.0;
			Out.Most = 8.0;
			Out.Lens0 = 46.0;
			Out.Lens1 = 44.0;
		}
		// (no other ship within a boat's length or two of it)
		const Vec Fore = Vec{ Lies.Ahead.X, Lies.Ahead.Y, 0.0 }.Unit(), Right = Vec{ Fore.Y, -Fore.X, 0.0 };
		const Vec Eye = From.What != Kind::OverSide ? Lies.Point(Out.Stand.Eye0) : Lies.Point(Out.Rail.At) + Fore * Out.Rail.Fore0 + Right * (Out.Rail.Side * Out.Rail.Out0);
		for (const Mark& M : Marks)
		{
			const double Dx = Eye.X - M.X, Dy = Eye.Y - M.Y;
			if (M.Key != From.On && std::hypot(std::max(std::fabs(Dx * M.S + Dy * M.C) - M.Half, 0.0), std::max(std::fabs(Dx * M.C - Dy * M.S) - M.Side, 0.0)) < 40.0) return false;
		}
		Deck = Lies;
		return true;
	}

	void Director::Open(const Seen& In)
	{
		// (by what the battle is, so that one played again opens as it did; and never the way the one before it did)
		uint64_t Is = 14695981039346656037ull;
		const auto Mix_ = [&Is](double Of) { Is = (Is ^ static_cast<uint64_t>(std::llround(Of))) * 1099511628211ull; };
		for (const ShipOut& Ship : In.Show->Ships())
			for (const double Of : { static_cast<double>(Ship.Key), Ship.At.X, Ship.At.Y, Ship.Long }) Mix_(Of);
		Mix_(10.0 * SunFrom);
		static int Before = -1;
		const int N = static_cast<int>(Openings.size());
		Opens = static_cast<int>((Is >> 24) % static_cast<uint64_t>(N));
		while (Before >= 0 && Openings[static_cast<size_t>(Opens)].Way == Openings[static_cast<size_t>(Before)].Way) Opens = (Opens + 1) % N;
		Before = Opens;
	}

	void Director::Idles(const Seen& In, double Since, std::vector<Beat>& Out) const
	{
		// When nothing is about to happen, the ships themselves.
		const std::vector<ShipOut>& Ships = In.Show->Ships();
		// (in the quiet before the first gun, what this film's opening has next)
		const std::pair<Kind, bool>* Next = Opens >= 0 && !bFought && !Portraits.empty() && Portraits.size() <= Openings[0].Then.size() ? &Openings[static_cast<size_t>(Opens)].Then[Portraits.size() - 1] : nullptr;
		for (const ShipOut& Ship : Ships)
		{
			if (!Ship.bShown || Ship.Doing != Fate::Line) continue;
			const double Mine = Ship.Side == In.MySide ? 1.0 : 0.72;
			auto Idle = [&](Kind What, double Worth)
			{
				Beat B;
				B.What = What;
				B.On = Ship.Key;
				B.Worth = Worth * Mine * Weight(Ship);
				double Nearest = 1e18;
				for (const ShipOut& Foe : Ships)
				{
					if (!Foe.bShown || Foe.Side == Ship.Side || Foe.Doing != Fate::Line) continue;
					const double D = std::hypot(Foe.At.X - Ship.At.X, Foe.At.Y - Ship.At.Y);
					if (D < Nearest) { Nearest = D; B.With = Foe.Key; }
				}
				if (Next && Next->first == What && Next->second == (Ship.Side == In.MySide)) B.Worth += 60.0;
				Out.push_back(B);
			};
			Idle(Kind::Alongside, 14.0);
			if (Next && Next->first == Kind::Watch && Capital(Ship)) Idle(Kind::Watch, 20.0);
			if (Ship.Slot == 0) Idle(Kind::Column, bGrand ? 20.0 : 13.0);
			if (Ship.Speed * std::max(In.Pace, 0.5) > 5.0) Idle(bGrand ? Kind::Bow : Kind::Passing, bGrand ? 26.0 : 12.0);
			// (the film opens on his flagship, or the greatest ship he has)
			if (bEpic && Shown.empty() && Ship.Side == In.MySide && In.Pace < 2.5)
			{
				// (this film's own way first, and another where there is no room for that one or she is black from there: the one that
				// comes up from astern looks into the sun when it is ahead of her)
				const double H = Ship.Heading * Rad, IntoSun = std::min(BrightFrom(H, H + Pi), 0.0);
				for (int By = 0; By < SweepWays; ++By)
				{
					Idle(Kind::Sweep, 90.0);
					Out.back().Worth += (Ship.LineAt == 0 ? 6.0 : 0.0) + (Ship.Slot == 0 ? 3.0 : 0.0) - 0.3 * By + (Opens >= 0 && By == Openings[static_cast<size_t>(Opens)].Way ? 2.0 : 0.0) + (By == 0 ? 4.0 * IntoSun : 0.0);
					Out.back().Act = By;
				}
			}
			// (the whole of it again before anyone has lost his way)
			if (Ship.Side == In.MySide && Capital(Ship)) Idle(Kind::Rise, std::min(8.0 + 0.55 * Since, 38.0));
		}
	}

	// ---- How to show it ------------------------------------------------------------------------------------------------------

	void Director::Lay(const Take& Of, double U, const Vec& Ship, double Heading, const Vec& Other, Vec& Eye, Vec& At)
	{
		const double Bear = Of.Bear + Of.Swing * U, Off = Mix(Of.Off0, Of.Off1, U);
		if (Carried(Of.What))
		{
			// (she carries it: a place on her, and a way off her bow)
			const double S = std::sin(Heading), C = std::cos(Heading), Down = Of.Down * Rad;
			Eye = Vec{ Ship.X + S * Of.Ahead + C * Of.Abeam, Ship.Y + C * Of.Ahead - S * Of.Abeam, Of.Up0 };
			At = Eye + Vec{ std::sin(Heading + Bear) * std::cos(Down), std::cos(Heading + Bear) * std::cos(Down), -std::sin(Down) } * 300.0;
			return;
		}
		if (Of.What == Kind::Sweep)
		{
			// (past her side at the height of her rail and up as he comes abreast of her masts, slower and slower; it looks along her
			// first, and in the end over her guns the way the enemy is)
			U = std::clamp(U, 0.0, 1.0);
			if (Of.Way != 0)
			{
				// (she comes on, and he rises by her bow until the ships astern of her are over her masts; or down from under the clouds
				// to the sea beside her, she in the picture all the way; or along her side from her quarter to her bow, her steel close by)
				const double Run = Of.Way == 3 ? Mix(U, Soft(U), 0.6) : 1.0 - std::pow(1.0 - U, 1.5), Lifts = Of.Way == 1 ? Soft((U - 0.3) / 0.7) : Of.Way == 2 ? 1.0 - std::pow(1.0 - U, 2.0) : U;
				const double S = std::sin(Heading), C = std::cos(Heading), Fore = Mix(Of.Fore0, Of.Fore1, Run), Beside = Mix(Of.Beside0, Of.Beside1, Soft(U)), Look = Mix(Of.Ahead, Of.Ahead1, Run);
				Eye = Vec{ Ship.X + S * Fore + C * Beside, Ship.Y + C * Fore - S * Beside, Mix(Of.Up0, Of.Up1, Lifts) };
				At = Vec{ Ship.X + S * Look, Ship.Y + C * Look, Mix(Of.LookUp0, Of.LookUp1, U) };
				return;
			}
			const double Run = 1.0 - std::pow(1.0 - U, 1.8);
			const double S = std::sin(Heading), C = std::cos(Heading), Fore = Mix(Of.Fore0, Of.Fore1, Run), Beside = Mix(Of.Beside0, Of.Beside1, Soft((U - 0.35) / 0.65)), Up = Mix(Of.Up0, Of.Up1, Soft((U - 0.12) / 0.88));
			Eye = Vec{ Ship.X + S * Fore + C * Beside, Ship.Y + C * Fore - S * Beside, Up };
			const double K = Soft((U - 0.3) / 0.7), Way = Heading + Of.Ends * K, Down = Mix(0.0, 4.6 * Rad, K);
			const Vec First = (Vec{ Ship.X + S * Of.Ahead, Ship.Y + C * Of.Ahead, 0.5 * Of.High } - Eye).Unit(), Then{ std::sin(Way) * std::cos(Down), std::cos(Way) * std::cos(Down), -std::sin(Down) };
			// (until he is by it, it is her bridge he looks at; past it a point ahead of him, which never comes nearer)
			const double By = Soft((U - 0.05) / 0.6);
			At = Eye + (First * (1.0 - By) + Then * By).Unit() * 400.0;
			return;
		}
		if (Lying(Of.What)) Eye = Vec{ Of.StillX, Of.StillY, Mix(Of.Up0, Of.Up1, U) };
		else Eye = Vec{ Ship.X + std::sin(Bear) * Off, Ship.Y + std::cos(Bear) * Off, Mix(Of.Up0, Of.Up1, Of.What == Kind::Rise ? Soft(U) : U) };
		const double Ahead = Of.What == Kind::LastOf ? Mix(Of.Ahead, Of.Ahead1, Soft(U)) : Of.Ahead;
		At = Vec{ Ship.X + std::sin(Heading) * Ahead, Ship.Y + std::cos(Heading) * Ahead, Mix(Of.LookUp0, Of.LookUp1, U) };
		const double K = Of.What == Kind::Shoulder ? Mix(Of.Toward0, Of.Toward, U) : Of.Toward * Soft(U);
		At.X += (Other.X - Ship.X) * K;
		At.Y += (Other.Y - Ship.Y) * K;
	}

	double Director::Try(const Seen& In, const Beat& From, const ShipOut& Ship, double Bear, Take& Out) const
	{
		const double Long = LongOf(In, Ship), H = Ship.Heading * Rad, High = Mast(Long), Pace = PaceOf(From.What, In.Pace);
		const ShipOut* Other = Afloat(In, From.With);
		double Enemy = H + 0.5 * Pi, EnemyFar = 6000.0;
		if (Other)
		{
			Enemy = std::atan2(Other->At.X - Ship.At.X, Other->At.Y - Ship.At.Y);
			EnemyFar = std::hypot(Other->At.X - Ship.At.X, Other->At.Y - Ship.At.Y);
		}
		const double Bow = Turned(Bear - H);
		const double Lean = Bow > 0.0 ? 1.0 : -1.0;
		Out = Take();
		Out.What = From.What;
		Out.On = From.On;
		Out.With = From.With;
		Out.Rides = From.Rides;
		Out.Due = From.Due;
		Out.Worth = From.Worth;
		Out.Bear = Bear;
		// (how much of her length shows from there: seen from ahead she is nearer, never nearer than clear of her bow)
		auto Away = [Long, Bow](double Lengths)
		{
			return std::max(Lengths * Long * (0.45 + 0.55 * std::fabs(std::sin(Bow))), 0.5 * Long * std::fabs(std::cos(Bow)) + 0.32 * Long + 12.0);
		};
		// (1 with the light on the side of her he sees, and off his shoulder; 0 against it, where she is a black shape)
		auto Lit = [this](double From_) { return bSun ? Near(std::fabs(Turned(From_ - SunFrom * Rad)), 45.0 * Rad, 1.7) : 0.5; };
		// (1 where the sun is on the side of her he sees, -1 where that side is in the shade: off the sun's shoulder it still can be,
		// where she lies across the light)
		const auto Sunny = [this, H](double From_) { return bSun ? std::clamp(2.0 * (std::sin(From_ - H) > 0.0 ? 1.0 : -1.0) * std::sin(SunFrom * Rad - H), -1.0, 1.0) : 0.0; };
		const auto Bright = [this, H](double From_) { return BrightFrom(H, From_); };
		double Good = 1.0;
		switch (From.What)
		{
		case Kind::Alongside:
			// (she steams in the foreground and the enemy's guns wink on the horizon behind her; the camera drops back along her)
			Out.For = 7.0;
			Out.Off0 = Away(1.12);
			Out.Off1 = Away(0.98);
			Out.Swing = Lean * 11.0 * Rad;
			Out.Up0 = 0.45 * High + 4.0;
			Out.Up1 = Out.Up0 + 2.0;
			Out.LookUp0 = Out.LookUp1 = 0.42 * High;
			Out.Lens0 = 46.0;
			Out.Lens1 = 43.0;
			Good += 1.0 * Near(Bear, Enemy + Pi, 1.2) + 0.6 * std::max(Near(std::fabs(Bow), 48.0 * Rad, 0.6), 0.8 * Near(std::fabs(Bow), 130.0 * Rad, 0.6));
			break;
		case Kind::Broadside:
			// (off the line of fire on the side of the target, so the fire stands out from her hull, and clear of the smoke)
			Out.For = 6.5;
			Out.After = 3.4;
			Out.Off0 = Away(1.42);
			Out.Off1 = Away(1.22);
			Out.Swing = -Lean * 4.0 * Rad;
			Out.Up0 = 0.5 * High + 3.0;
			Out.Up1 = Out.Up0 + 1.0;
			Out.LookUp0 = Out.LookUp1 = 0.4 * High;
			Out.Lens0 = 44.0;
			Out.Lens1 = 40.0;
			Good += 1.3 * std::max(Near(Bear, Enemy + 62.0 * Rad, 0.8), Near(Bear, Enemy - 62.0 * Rad, 0.8)) + 0.5 * Near(Bow, 0.0, 1.6);
			break;
		case Kind::Column:
			Out.For = 6.0;
			Out.Off0 = std::clamp(5.0 * Long, 500.0, 1300.0);
			Out.Off1 = 0.94 * Out.Off0;
			Out.Swing = Lean * 1.4 * Rad;
			Out.Up0 = 0.7 * High + 4.0;
			Out.Up1 = Out.Up0;
			Out.LookUp0 = Out.LookUp1 = 0.45 * High;
			Out.Lens0 = 12.5;
			Out.Lens1 = 12.0;
			if (!bGrand) Good += 1.6 * Near(std::fabs(Bow), 13.0 * Rad, 0.16) - (std::fabs(Bow) > 26.0 * Rad ? 3.0 : 0.0);
			else
			{
				// (from lower, so that each ship stands up out of the horizon, long enough to count them, and from wherever the
				// most of them stand one behind the other: a line of one ship is no line)
				Out.For = 8.0;
				Out.Off0 = std::clamp(6.0 * Long, 700.0, 1500.0);
				Out.Off1 = 0.95 * Out.Off0;
				Out.Up0 = Out.Up1 = 11.0;
				// (looked at over her: the horizon lies in the lower third, and the sky stands over the line)
				Out.LookUp0 = Out.LookUp1 = 0.45 * High + 0.013 * Out.Off0;
				// (she need not stand in the middle: looked past her at the others, if that shows more of them; and as long a lens
				// as still holds them, which draws the line together and lets it fill the picture)
				double Shows = -9.0, Hers = 0.0, Past = 0.0, Lens = 15.5;
				for (const double Wide : { 15.5, 13.0, 11.0 })
				{
					Out.Lens0 = Wide;
					Out.Lens1 = 0.94 * Wide;
					for (const double Ahead : { 0.0, 0.9, -0.9, 1.8, -1.8 })
					{
						Out.Ahead = Ahead * Long;
						const double Of = Line(In, Out, Ship);
						if (const double Has = Of - 0.1 * std::fabs(Ahead) - 0.09 * (Wide - 11.0); Has > Shows)
						{
							Shows = Has;
							Hers = Of;
							Past = Out.Ahead;
							Lens = Wide;
						}
					}
				}
				if (Hers < 1.05) return 0.0;
				Out.Lens0 = Lens;
				Out.Lens1 = 0.94 * Lens;
				Out.Ahead = Past;
				Good += Shows + 0.8 * std::max(Near(std::fabs(Bow), 35.0 * Rad, 0.8), 0.7 * Near(std::fabs(Bow), 145.0 * Rad, 0.8));
			}
			break;
		case Kind::Passing:
		{
			// (she comes on, fills the picture and is by: three seconds to come, three to go, whatever the battle's pace)
			const double Run = Ship.Speed * Pace;
			Out.For = 7.0;
			Out.Most = 8.0;
			const double Beside = 0.5 * Ship.Beam + 34.0 + 0.08 * Long, Before = 0.30 * Long + 3.2 * Run;
			Out.StillX = Ship.At.X + std::sin(H) * Before + std::cos(H) * Beside * Lean;
			Out.StillY = Ship.At.Y + std::cos(H) * Before - std::sin(H) * Beside * Lean;
			Out.Up0 = Out.Up1 = 6.5;
			Out.Ahead = 0.10 * Long;
			Out.LookUp0 = Out.LookUp1 = 0.42 * High;
			Out.Lens0 = 56.0;
			Out.Lens1 = 62.0;
			Good += (Run > 60.0 ? -1.0 : 0.6);
			break;
		}
		case Kind::Bow:
		{
			// (a boat lying close to her way, down on the water: her bow comes on, stands over it, and she goes by like a wall)
			const double Run = Ship.Speed * Pace;
			Out.For = 7.5;
			Out.Most = 8.5;
			const double Beside = 0.5 * Ship.Beam + 14.0 + 0.045 * Long, Before = 0.5 * Long + 20.0 + 3.0 * Run;
			Out.StillX = Ship.At.X + std::sin(H) * Before + std::cos(H) * Beside * Lean;
			Out.StillY = Ship.At.Y + std::cos(H) * Before - std::sin(H) * Beside * Lean;
			Out.Up0 = Out.Up1 = 3.0;
			Out.Ahead = 0.20 * Long;
			Out.LookUp0 = Out.LookUp1 = 0.5 * High;
			Out.Lens0 = 56.0;
			Out.Lens1 = 60.0;
			Good += (Run > 60.0 ? -1.0 : 0.6);
			break;
		}
		case Kind::Plunge:
		{
			// (ahead of her and a little off her bow, a boat's length or two from her stem, down on the water and going as fast as she
			// does: her stem comes down out of the sky into the sea before him and throws it aside. Every way asked for is such a
			// place, more ahead of her or more abeam)
			const double From0 = 22.0 + 0.2 * Long, Off = (26.0 + 18.0 * std::fabs(Bow) / Pi) * Rad;
			const auto Stands = [Long, Off, Lean](double FromStem, double& OutBear, double& OutOff)
			{
				const double Fore = 0.5 * Long + FromStem * std::cos(Off), Beside = Lean * FromStem * std::sin(Off);
				OutBear = std::atan2(Beside, Fore);
				OutOff = std::hypot(Fore, Beside);
			};
			double Bear1 = 0.0;
			Out.For = 6.0;
			Out.Least = 4.0;
			Out.Most = 9.0;
			Out.After = 3.4;
			Stands(From0, Out.Bear, Out.Off0);
			Stands(0.84 * From0, Bear1, Out.Off1);
			Out.Swing = Bear1 - Out.Bear + Lean * 1.5 * Rad;
			Out.Bear += H;
			Out.Up0 = Out.Up1 = 3.4;
			Out.Ahead = 0.42 * Long;
			Out.LookUp0 = Out.LookUp1 = 0.32 * High;
			Out.Lens0 = 46.0;
			Out.Lens1 = 43.0;
			// (the side the sea comes from, for the wind takes the spray away over her; and the side the light is on)
			Good += 0.5 * Lit(Out.Bear) + 0.8 * Bright(Out.Bear) + 0.4 * std::max(0.0, std::sin(In.Show->WindFrom() - H) * Lean) + 0.3 * Near(Off, 35.0 * Rad, 0.2);
			break;
		}
		case Kind::Bridge:
		case Kind::Watch:
		{
			// (beside her bridge on the side her guns do not fire over, clear of her steel: forecastle, turrets, the men on
			// deck and the fire beyond them. Weighed the same whichever way round it is asked for: there is one such place)
			// (before the first gun, with the enemy ahead, on the side the sun is on)
			const bool bWatch = From.What == Kind::Watch;
			const double Aim = Turned(Enemy - H), Off = std::fabs(Aim), Side = (bWatch && Off < 40.0 * Rad ? Bright(H - 0.6 * Pi) > Bright(H + 0.6 * Pi) : Aim > 0.0) ? 1.0 : -1.0;
			if ((Off < 16.0 * Rad && !bWatch) || Off > 126.0 * Rad) return 0.0;
			// (the steel beside him is a third of the picture: a black wall where the sun is on her other side, or ahead of her)
			if (bSun && SunUp > 6.0 && Bright(H - Side * 0.6 * Pi) < -0.5) return 0.0;
			const bool bBig = Ship.Class == "bb", bSmall = Ship.Class != "bb" && Ship.Class != "ca";
			Out.For = bWatch ? 6.0 : 6.5;
			Out.After = 3.6;
			Out.Ahead = (bSmall ? 0.17 : 0.11) * Long;
			// (behind both her forward turrets, a tenth of her length: on some, Yamato, Iowa and Arizona among them, they stand so far aft
			// that he would be level with the second, and see the ends of its guns. Farther back he needs to be closer in and higher)
			double Back = 0.0;
			if (std::vector<double> Ahead; bGrand && In.Great.Of && In.Great.Of(In.Great.Context, Ship.Key, Ahead) && Ahead.size() > 1)
			{
				std::sort(Ahead.begin(), Ahead.end(), std::greater<>());
				const double Behind = Ahead[1] > Ahead[0] - 0.13 * Long ? Ahead[1] - 0.10 * Long : Out.Ahead;
				Back = std::clamp(((Out.Ahead - Behind) / Long - 0.03) / 0.04, 0.0, 1.0);
				Out.Ahead = std::clamp(Behind, 0.0, Out.Ahead);
			}
			Out.Abeam = -Side * (0.5 * Ship.Beam + Mix(bSmall ? 5.0 : bBig ? 8.0 : 6.0, 4.0, Back));
			Out.Up0 = Out.Up1 = (bBig ? 0.116 + 0.009 * Back : bSmall ? 0.112 : 0.09) * Long;
			Out.Bear = Side * std::clamp((0.42 + 0.08 * Back) * Off, 14.0 * Rad, 46.0 * Rad);
			Out.Swing = Side * 4.0 * Rad;
			Out.Down = 9.0;
			Out.Lens0 = 64.0;
			Out.Lens1 = 62.0;
			// (nor where a fire on her forecastle blows back over him)
			return Smothered(In, Out, Ship) > 0.4 ? 0.0 : 1.0;
		}
		case Kind::LowSide:
			// (from down on the water on the side the enemy is not on: she is dark against her own fire)
			// (and only where she is lit there, or lies black on a low sun's own light: on grey clouds she is a hole in the picture,
			// and the shot from her other side is the better one)
			if (bSun && SunUp > 6.0 && Sunny(Bear) < -0.4 && (SunUp > 24.0 || Near(Bear + Pi, SunFrom * Rad, 0.9) < 0.6)) return 0.0;
			Out.For = 6.5;
			Out.After = 3.8;
			Out.Off0 = Away(1.0);
			Out.Off1 = Away(0.9);
			Out.Swing = Lean * 5.0 * Rad;
			Out.Up0 = Out.Up1 = 3.2;
			Out.LookUp0 = Out.LookUp1 = 0.45 * High;
			Out.Lens0 = 50.0;
			Out.Lens1 = 47.0;
			Good += 1.2 * std::max(Near(Bear, Enemy + Pi + 38.0 * Rad, 0.8), Near(Bear, Enemy + Pi - 38.0 * Rad, 0.8)) + 0.4 * Near(std::fabs(Bow), 60.0 * Rad, 0.9);
			break;
		case Kind::NearMiss:
		{
			// (close off her bow, down on the water and off the line the shells come along, which fall long and short of her:
			// she comes on between the columns)
			const double Across = std::fabs(std::sin(Bear - Enemy));
			Out.For = 5.5;
			Out.After = 4.2;
			Out.Off0 = 0.5 * Long * std::fabs(std::cos(Bow)) + 62.0 + 0.16 * Long;
			Out.Off1 = Out.Off0 - 8.0;
			Out.Swing = Lean * 3.0 * Rad;
			Out.Up0 = Out.Up1 = 3.2;
			Out.LookUp0 = Out.LookUp1 = 0.55 * High;
			Out.Lens0 = 56.0;
			Out.Lens1 = 53.0;
			Good += 1.3 * Near(std::fabs(Bow), 32.0 * Rad, 0.7) + 1.2 * Across - (Across < 0.5 ? 1.5 : 0.0);
			break;
		}
		case Kind::Rise:
			Out.For = 7.5;
			Out.Off0 = 1.3 * Long;
			Out.Off1 = 2.2 * Long + 260.0;
			Out.Up0 = 0.8 * High;
			Out.Up1 = std::min(260.0, 0.6 * In.Ceiling);
			Out.LookUp0 = 0.5 * High;
			Out.LookUp1 = 0.0;
			Out.Toward = std::clamp(2200.0 / std::max(EnemyFar, 1.0), 0.0, 0.6);
			Out.Lens0 = 48.0;
			Out.Lens1 = 52.0;
			Good += 1.5 * Near(Bear, Enemy + Pi, 0.9) + (bGrand ? 1.0 * Bright(Bear) : 0.0);
			if (bGrand)
			{
				// (up from the water beside her, slowly, to where both fleets lie in one picture: as many of them as one can have)
				// (faster late in the quiet: the battle is what everyone waits for)
				Out.For = !bFought && Film > QuietLate ? 6.5 : 10.0;
				Out.Most = Out.For + 2.0;
				Out.Off0 = Away(1.0);
				Out.Up0 = 6.0;
				Out.Lens0 = 52.0;
				Out.Lens1 = 56.0;
				// (it turns toward the enemy as it rises, no farther than she stays in the picture)
				for (int More = 0; More < 12; ++More, Out.Toward = More < 12 ? 0.75 * Out.Toward : 0.0)
				{
					bool bStays = true;
					for (const double U : { 0.6, 1.0 })
					{
						Vec Eye, At;
						const Vec Here{ Ship.At.X, Ship.At.Y, 0.0 };
						Lay(Out, U, Here, H, Other ? Vec{ Other->At.X, Other->At.Y, 0.0 } : Here, Eye, At);
						const double Half = 0.5 * Mix(Out.Lens0, Out.Lens1, U) * Rad, Tall = std::atan(std::tan(Half) / std::max(In.Aspect, 1.0));
						const double Aside = std::fabs(Turned(std::atan2(Here.X - Eye.X, Here.Y - Eye.Y) - std::atan2(At.X - Eye.X, At.Y - Eye.Y)));
						const double Under = std::atan2(Eye.Z, std::hypot(Here.X - Eye.X, Here.Y - Eye.Y)) - std::atan2(Eye.Z - At.Z, std::hypot(At.X - Eye.X, At.Y - Eye.Y));
						// (nor over its upper edge, where the enemy lies on the camera's own side of her: empty sea for four seconds, until
						// 26 December 2026)
						bStays = bStays && Aside < 0.66 * Half && Under < 0.7 * Tall && Under > -0.5 * Tall;
					}
					if (bStays) break;
				}
				Good += Fleets(In, Out, Ship);
			}
			break;
		case Kind::UnderFire:
			// (from the far side of her: the columns rise round her, and behind them the flashes that sent them)
			Out.For = 5.5;
			Out.After = 3.8;
			Out.Off0 = Away(1.7);
			Out.Off1 = Away(1.5);
			Out.Swing = Lean * 5.0 * Rad;
			Out.Up0 = 0.5 * High + 6.0;
			Out.Up1 = Out.Up0 + 3.0;
			Out.LookUp0 = Out.LookUp1 = 0.5 * High;
			Out.Lens0 = 44.0;
			Out.Lens1 = 41.0;
			Good += 1.2 * Near(Bear, Enemy + Pi, 1.3) + 0.4 * std::fabs(std::sin(Bow));
			break;
		case Kind::Bracket:
		{
			// (from a mile off through a long glass, down near the water: the columns before her and behind her stand in one picture
			// with her and are as tall as she is, and she fills half of it)
			const double Shows = Long * (0.35 + 0.65 * std::fabs(std::sin(Bow)));
			Out.For = 6.5;
			Out.After = 4.6;
			Out.Off0 = std::clamp(7.0 * Long, 750.0, 1700.0);
			Out.Off1 = 0.97 * Out.Off0;
			Out.Up0 = Out.Up1 = 9.0;
			Out.Lens0 = 2.0 * std::atan(Shows / (2.0 * 0.5 * Out.Off0)) / Rad;
			Out.Lens1 = 0.94 * Out.Lens0;
			// (the sea is the lower third of it)
			Out.LookUp0 = Out.LookUp1 = Out.Up0 + 0.36 * std::tan(0.5 * Out.Lens0 * Rad) / std::max(In.Aspect, 1.0) * Out.Off0;
			Good += 0.9 * std::fabs(std::sin(Bow)) + 0.6 * std::max(Near(Bear, Enemy + Pi, 1.0), 0.7 * Near(Bear, Enemy, 0.7)) + 1.6 * Lit(Bear) + 1.2 * (bGrand ? Bright(Bear) : Sunny(Bear)) - Beside(In, Out, Ship);
			break;
		}
		case Kind::Shoulder:
		{
			// (far behind her on the line of fire and a little to one side of it, so that the two stand side by side: she large and
			// near, with her guns going off, the other small on the horizon with the salvo falling round him)
			if (!Other) return 0.0;
			const double Shows = Long * std::fabs(std::sin(Enemy - H)) + Ship.Beam * std::fabs(std::cos(Enemy - H)) + 0.08 * Long;
			const double Theirs = LongOf(In, *Other) * std::max(std::fabs(std::sin(Enemy - Other->Heading * Rad)), 0.45);
			// (half the picture's width at one metre off: he takes a twelfth of it, she a little more than half)
			const double Half = std::clamp((Theirs / (2.0 * 0.085) - Shows / (2.0 * 0.56)) / EnemyFar, 0.065, 0.42), Back = Shows / (2.0 * 0.56 * Half);
			if (Shows < 0.3 * Long || Back < 0.62 * Long + 40.0) return 0.0;
			const double Hand = Turned(Bear - Enemy - Pi) > 0.0 ? 1.0 : -1.0;
			double Off = Half;
			for (int K = 0; K < 4; ++K) Off = 0.96 * std::atan(Half) + std::atan2(Back * std::sin(Off), Back * std::cos(Off) + EnemyFar);
			Out.For = 6.5;
			Out.After = 3.8;
			Out.Bear = Turned(Enemy + Pi + Hand * Off);
			Out.Swing = Hand * 14.0 / Back;
			Out.Off0 = Out.Off1 = Back;
			Out.Up0 = Out.Up1 = 0.3 * High + 5.0;
			Out.Lens0 = 2.0 * std::atan(Half) / Rad;
			Out.Lens1 = 0.96 * Out.Lens0;
			// (between the two, she a little nearer the middle)
			const double Want = 0.37 * Half, Along = Want * Back / (EnemyFar * std::max(std::sin(Off) - Want * std::cos(Off), 0.01));
			Out.Toward0 = Out.Toward = std::clamp(Along, 0.0, 0.9);
			Out.LookUp0 = Out.LookUp1 = Out.Up0 + 0.25 * Half / std::max(In.Aspect, 1.0) * (Back + Out.Toward * EnemyFar);
			// (against the light she and he are two black shapes on grey: another picture of that salvo, then. A low sun's sky is worth it)
			if (bSun && SunUp > 6.0 && (Lit(Out.Bear) < 0.12 || Sunny(Out.Bear) < -0.5)) return 0.0;
			Good += 1.0 + 0.8 * Lit(Out.Bear) + 0.4 * (bGrand ? Bright(Out.Bear) : Sunny(Out.Bear)) - 0.6 * Beside(In, Out, Ship);
			break;
		}
		case Kind::Blast:
		{
			// (all of it: the column of fire goes up over her masts, and the cloud stands one and a half times her length over the
			// sea within seconds. A ship of either side between is a measure for it)
			const bool bGreat = Weight(Ship) > 0.7;
			Out.For = bGreat ? 10.0 : 7.0;
			Out.Least = 0.7 * Out.For;
			Out.Most = Out.For + 1.5;
			const double Off = std::clamp(5.4 * Long, 560.0, 1500.0);
			Out.StillX = Ship.At.X + std::sin(H) * Ship.Speed * Pace * 2.0 + std::sin(Bear) * Off;
			Out.StillY = Ship.At.Y + std::cos(H) * Ship.Speed * Pace * 2.0 + std::cos(Bear) * Off;
			Out.Off0 = Out.Off1 = Off;
			Out.Up0 = 3.6;
			Out.Up1 = 4.6;
			Out.Lens0 = 40.0;
			Out.Lens1 = 37.0;
			Out.LookUp0 = Out.LookUp1 = Out.Up0 + 0.62 * std::tan(20.0 * Rad) / std::max(In.Aspect, 1.0) * Off;
			Good += 0.7 * std::fabs(std::sin(Bow));
			for (const ShipOut& One : In.Show->Ships())
			{
				if (!Above(One) || One.Key == Ship.Key) continue;
				const double Dx = One.At.X - Out.StillX, Dy = One.At.Y - Out.StillY, Fx = -std::sin(Bear), Fy = -std::cos(Bear), Far = Dx * Fx + Dy * Fy, Aside = std::fabs(Dx * Fy - Dy * Fx);
				if (Far > 120.0 && Far < 3.0 * Off && Aside < 0.33 * Far && Aside > 0.05 * Far + 0.5 * LongOf(In, One) * Off / std::max(Far, 1.0) * 0.2) Good += Far < Off ? 0.35 : 0.12;
				// (but never one that lies across her, or comes to before the shot is over: then it is that one which seems to
				// have been hit, and the ship that blew up is nowhere to be seen)
				double Covers = 0.0;
				for (const double Secs : { 0.3, 0.5 * Out.For, Out.For })
				{
					const auto Sees = [&](const ShipOut& Of, double End, double& Deep)
					{
						const double Head = Of.Heading * Rad, Along = Of.Speed * Pace * Secs * (Of.Key == Ship.Key ? 0.5 : 1.0) + End * 0.5 * LongOf(In, Of);
						const double X = Of.At.X + std::sin(Head) * Along - Out.StillX, Y = Of.At.Y + std::cos(Head) * Along - Out.StillY;
						Deep = X * Fx + Y * Fy;
						return (X * Fy - Y * Fx) / std::max(Deep, 1.0);
					};
					double Near0 = 0.0, Near1 = 0.0, Deep0 = 0.0, Deep1 = 0.0;
					const double Its0 = Sees(One, -1.0, Near0), Its1 = Sees(One, 1.0, Near1), Her0 = Sees(Ship, -1.0, Deep0), Her1 = Sees(Ship, 1.0, Deep1);
					if (Near0 < 1.0 || Near1 < 1.0 || std::max(Near0, Near1) > std::min(Deep0, Deep1)) continue;
					const double Least = std::min(Her0, Her1) - 0.01, Most = std::max(Her0, Her1) + 0.01;
					Covers += std::max(0.0, std::min(Most, std::max(Its0, Its1)) - std::max(Least, std::min(Its0, Its1))) / (Most - Least) / 3.0;
				}
				Good -= 2.4 * Covers;
			}
			break;
		}
		case Kind::LastOf:
		{
			// (from a boat down among her people: they are near, and she stands whole in the picture over them, the sea its lower
			// third; closer as less of her is left)
			Out.For = From.Takes;
			Out.Least = 0.75 * Out.For;
			Out.Most = Out.For + 0.6;
			// (she loses her way as she goes)
			const double Slows = 0.2;
			auto Goes = [&](double Of)
			{
				const double Secs = Of * Out.For * Pace, Stops = Ship.Speed / Slows;
				return Secs < Stops ? Ship.Speed * Secs - 0.5 * Slows * Secs * Secs : 0.5 * Ship.Speed * Stops;
			};
			// (it looks at the middle of what still stands over the sea, and in the end at where her last air comes up)
			double Aft = -0.5 * Long, Fore = 0.5 * Long;
			auto Stands = [&](double Of) { return ShipEnd::Shows(From.Ends, From.Since + Of * Out.For * Pace / From.Slow, Long, Aft, Fore); };
			const bool bGoes = !Stands(1.0);
			Out.Ahead = Stands(0.0) ? 0.5 * (Aft + Fore) : 0.0;
			const double Half = std::max(0.5 * (Fore - Aft), 0.12 * Long);
			Out.Ahead1 = bGoes ? ShipEnd::LastAir(From.Ends, Long).Where * Long : Stands(1.0) ? 0.5 * (Aft + Fore) : 0.0;
			Out.Up0 = 4.6;
			Out.Up1 = 4.0;
			Out.Lens0 = 42.0;
			// (closer as less of her is left, but the great boil over her at the end is as wide as a third of her)
			Out.Lens1 = From.Rises != 0.0 ? 30.0 : bGoes ? 36.0 : 40.0;
			// (as near as shows all of that all the time: across, with some sea at each side; from the water that meets her, which
			// lies under a third of the picture's height, to the top of the end that stands up)
			const double X0 = Ship.At.X + std::sin(H) * (Goes(0.5) + Out.Ahead), Y0 = Ship.At.Y + std::cos(H) * (Goes(0.5) + Out.Ahead);
			double Off = std::max(Half * (std::fabs(std::cos(Bow)) + 1.4 * std::fabs(std::sin(Bow))), 34.0) + 34.0, Past = 0.0;
			for (int More = 0; More < 16; ++More, Off *= 1.07)
			{
				Out.StillX = X0 + std::sin(Bear) * Off;
				Out.StillY = Y0 + std::cos(Bear) * Off;
				Past = 0.0;
				for (double K = 0.0; K < 0.95 && Stands(K); K += 0.15)
				{
					const ShipEnd::Pose Lies = ShipEnd::Lies(From.Ends, From.Since + K * Out.For * Pace / From.Slow);
					const double On = Goes(K), Dx = Ship.At.X + std::sin(H) * On - Out.StillX, Dy = Ship.At.Y + std::cos(H) * On - Out.StillY, Ahead = Mix(Out.Ahead, Out.Ahead1, Soft(K));
					const double Looks = std::atan2(Dx + std::sin(H) * Ahead, Dy + std::cos(H) * Ahead), Wide = 0.5 * Mix(Out.Lens0, Out.Lens1, K) * Rad, Tall = std::tan(Wide) / std::max(In.Aspect, 1.0);
					for (const double X : { Aft, Fore })
					{
						const double Tx = Dx + std::sin(H) * X, Ty = Dy + std::cos(H) * X, Far = std::max(std::hypot(Tx, Ty), 1.0);
						const double Top = ShipEnd::Boards(From.Ends, Long, X) - Lies.Depth + (Lies.Break > 0.0 ? std::fabs(X) * std::sin(Lies.Break * Rad) : -X * std::sin(Lies.Pitch * Rad));
						Past = std::max({ Past, std::fabs(Turned(std::atan2(Tx, Ty) - Looks)) / Wide, 0.34 + Out.Up0 / (Far * Tall), (Top + 3.0 - Out.Up0) / (Far * Tall) - 0.34 });
					}
				}
				if (Past < 0.80) break;
			}
			Good -= 3.0 * std::max(Past - 0.85, 0.0);
			// (nor over that of her which is under already: when little of her is left he would lie on her deck)
			for (const double K : { 0.0, 1.0 })
			{
				const double Dx = Out.StillX - Ship.At.X - std::sin(H) * Goes(K), Dy = Out.StillY - Ship.At.Y - std::cos(H) * Goes(K);
				if (std::hypot(std::max(std::fabs(Dx * std::sin(H) + Dy * std::cos(H)) - 0.5 * Long, 0.0), std::max(std::fabs(Dx * std::cos(H) - Dy * std::sin(H)) - 0.5 * Ship.Beam, 0.0)) < 12.0) return 0.0;
			}
			Out.Off0 = Out.Off1 = Off;
			auto Over = [&](double Up, double Lens) { return Up + 0.34 * std::tan(0.5 * Lens * Rad) / std::max(In.Aspect, 1.0) * Off; };
			Out.LookUp0 = Over(Out.Up0, Out.Lens0);
			Out.LookUp1 = Over(Out.Up1, Out.Lens1);
			Good += 1.0 * People(In, Vec{ Out.StillX, Out.StillY, 0.0 }, Vec{ Ship.At.X, Ship.At.Y, 0.0 }, Out.Lens0) + 1.2 * Lit(Bear) + (From.bRolls ? 0.0 : 1.1 * Bright(Bear));
			// (off the end that rises, where her screws or her stem stand over the sea; a ship that rolls over, from the side her
			// masts come down on, or from the other, where her bottom comes up; one in two, from abeam)
			if (From.Rises != 0.0) Good += 1.1 * Near(std::fabs(Bow), From.Rises > 0.0 ? 52.0 * Rad : 128.0 * Rad, 0.8);
			else if (From.bRolls) Good += 1.1 * std::max(Near(Bear, From.Falls, 1.1), 0.7 * Near(Bear, From.Falls + Pi, 1.1));
			else Good += 0.9 * std::fabs(std::sin(Bow));
			break;
		}
		case Kind::Sweep:
		{
			const double Hand = Turned(Enemy - H) > 0.0 ? 1.0 : -1.0;
			Out.For = 12.5;
			Out.Least = 10.0;
			Out.Most = 14.0;
			Out.High = High;
			Out.Way = From.Act;
			Out.Off0 = Out.Off1 = 1.5 * Long;
			if (Out.Way != 0)
			{
				// (on the side the sun is on, or ahead of her with the sun on her bow; with neither there is nothing to see from so near)
				const double Side = Bright(H + 0.5 * Pi) >= Bright(H - 0.5 * Pi) ? 1.0 : -1.0;
				if (Out.Way == 2)
				{
					// (the whole of his fleet on the sea first, and in the end the whole of her; from astern or from ahead, so that it ends
					// where the sun is on her)
					const double On = Bright(H + Side * 60.0 * Rad) >= Bright(H + Side * 120.0 * Rad) ? 1.0 : -1.0;
					Out.Fore0 = -On * 2.4 * Long;
					Out.Fore1 = On * 0.40 * Long;
					Out.Beside0 = Side * 1.2 * Long;
					Out.Beside1 = Side * (0.5 * Ship.Beam + 0.86 * Long);
					Out.Up0 = std::min(210.0, 0.6 * In.Ceiling);
					Out.Up1 = 9.0;
					Out.Ahead = 0.0;
					Out.Ahead1 = On * 0.07 * Long;
					Out.LookUp0 = 0.0;
					Out.LookUp1 = 0.45 * High;
					Out.Lens0 = 56.0;
					Out.Lens1 = 52.0;
					return 1.0;
				}
				const bool bOn = Out.Way == 1;
				if (bSun && SunUp > 6.0 && Bright(H + Side * 0.5 * Pi) < 0.3 && !(bOn && Bright(H + Side * 25.0 * Rad) > 0.0)) return 0.0;
				Out.Fore0 = (bOn ? 1.75 : -0.95) * Long;
				Out.Fore1 = (bOn ? 0.56 : 0.78) * Long;
				Out.Beside0 = Side * (0.5 * Ship.Beam + (bOn ? 0.20 : 0.14) * Long);
				Out.Beside1 = Side * (0.5 * Ship.Beam + (bOn ? 0.09 * Long + 8.0 : 0.20 * Long));
				Out.Up0 = bOn ? 5.0 : 8.0;
				Out.Up1 = bOn ? 0.75 * High + 6.0 : 5.0;
				Out.Ahead = (bOn ? 0.25 : -0.12) * Long;
				Out.Ahead1 = (bOn ? -0.20 : 0.18) * Long;
				Out.LookUp0 = (bOn ? 0.45 : 0.30) * High;
				Out.LookUp1 = (bOn ? 0.35 : 0.40) * High;
				Out.Lens0 = bOn ? 48.0 : 58.0;
				Out.Lens1 = bOn ? 54.0 : 52.0;
				return 1.0;
			}
			// (up the side the enemy is not on, and it comes to rest there abreast of her bridge: over her forecastle and her turrets
			// toward him)
			const double Aim = std::clamp(std::fabs(Turned(Enemy - H)), 24.0 * Rad, 72.0 * Rad), Past = 0.42 * Long;
			Out.Fore0 = -1.9 * Long;
			Out.Fore1 = 0.30 * Long - Past * std::cos(Aim);
			Out.Beside0 = -Hand * (0.5 * Ship.Beam + 34.0);
			Out.Beside1 = -Hand * std::max(Past * std::sin(Aim), 0.5 * Ship.Beam + 18.0);
			Out.Up0 = 13.0;
			Out.Up1 = 0.6 * High + 6.0;
			Out.Ahead = 0.14 * Long;
			Out.Ends = Hand * Aim;
			Out.Lens0 = 58.0;
			Out.Lens1 = 50.0;
			return 1.0;
		}
		case Kind::Struck:
		{
			const bool bSide = From.SideX != 0.0 || From.SideY != 0.0;
			const double Struck = bSide ? std::atan2(From.SideX, From.SideY) : H + Lean * 0.5 * Pi;
			Out.For = 5.0;
			Out.Least = 3.4;
			Out.Off0 = Away(1.45);
			Out.Off1 = Away(1.05);
			Out.Swing = Lean * 7.0 * Rad;
			Out.Up0 = 0.5 * High + 5.0;
			Out.Up1 = 0.7 * High + 5.0;
			Out.LookUp0 = Out.LookUp1 = 0.45 * High;
			Out.Lens0 = 46.0;
			Out.Lens1 = 42.0;
			Good += 1.1 * Near(Bear, Struck, 1.1) + 0.3 * Near(std::fabs(Bow), 60.0 * Rad, 0.8);
			break;
		}
		case Kind::Sinking:
			// (a destroyer's end is a short one, a battleship's is the picture of the day)
			Out.For = Capital(Ship) ? 12.0 : Ship.Class == "ca" ? 9.5 : 7.0;
			Out.Least = 0.7 * Out.For;
			Out.Most = Out.For + 1.0;
			Out.Off0 = Away(1.35);
			Out.Off1 = Away(1.9);
			Out.Swing = Lean * 16.0 * Rad;
			Out.Up0 = 0.5 * High + 5.0;
			Out.Up1 = 1.4 * High + 16.0;
			Out.LookUp0 = 0.35 * High;
			Out.LookUp1 = 0.2 * High;
			Out.Lens0 = 46.0;
			Out.Lens1 = 46.0;
			Good += 0.9 * std::fabs(std::sin(Bow));
			if (bGrand)
			{
				// (first as the men in the water see her)
				Out.Up0 = 4.5;
				Out.LookUp0 = 0.45 * High;
			}
			break;
		default: break;
		}

		// (his to the right, theirs to the left: the eye keeps the sides apart without being told)
		if (Other && Other->Side != Ship.Side && From.What != Kind::Column)
		{
			const double Right = std::sin(Turned(Enemy - ((From.What == Kind::Shoulder ? Out.Bear : Bear) + Pi)));
			Good += 0.55 * std::clamp(2.0 * Right * (Ship.Side == In.MySide ? 1.0 : -1.0), -1.0, 1.0);
		}
		// (upwind of her: her smoke and the fire's go away from the picture)
		if (From.What != Kind::Column && From.What != Kind::Rise) Good += 0.35 * std::cos(Bear - In.Show->WindFrom());
		// (and not over the oil that burns on the water beside a ship that goes down: AAirStage::OilBeside)
		if (bEpic && (From.What == Kind::LastOf || From.What == Kind::Sinking) && Ship.Class != "ss")
		{
			// (it is lit once her way is off her: while she still runs on, that side is as good as the other)
			Good -= 2.4 * (bGrand && !Ship.bLies ? std::clamp((From.What == Kind::LastOf ? 11.0 : 9.0) - Ship.Speed, 0.0, 4.0) / 4.0 : 1.0) * std::clamp(2.5 * std::sin(Bear - H) * ShipEnd::OilSide(H, In.Show->WindFrom()) + 0.2, 0.0, 1.0);
		}
		if (bSun) Good += 0.3 * std::fabs(std::sin(Bear - SunFrom * Rad));
		// (from where he sees her: past a boat close to her way she goes by, and what he has of her is the one bow and that side)
		const double Seen_ = From.What == Kind::Plunge || From.What == Kind::Shoulder ? Out.Bear : bGrand && (From.What == Kind::Bow || From.What == Kind::Passing) ? H + Lean * 0.3 * Pi : Bear;
		// (with the light on her side, the pictures that are of her and not of her shape)
		if (bEpic && (From.What == Kind::Alongside || From.What == Kind::Broadside || From.What == Kind::UnderFire || From.What == Kind::NearMiss || From.What == Kind::Struck || From.What == Kind::Sinking || From.What == Kind::Passing || From.What == Kind::Bow))
			Good += 0.8 * Lit(Seen_) + 1.1 * Bright(Seen_);
		// (her side in the shade is a black wall, whatever the picture is of, but before a low sun's own light, where it is an outline)
		if (bGrand && bSun && SunUp > 6.0 && From.What != Kind::Column && From.What != Kind::LastOf)
		{
			// (close under her bow there is more of her than of the light behind her)
			const double Glows = SunUp < 24.0 && From.What != Kind::Bow ? std::min(1.0, 1.7 * Near(Seen_ + Pi, SunFrom * Rad, 0.9)) : 0.0;
			Good -= 1.3 * std::max(-Bright(Seen_), 0.0) * (1.0 - Glows);
			// (a picture that nothing asks for just then can be of a ship the sun is on)
			if ((From.What == Kind::Bow || From.What == Kind::Rise) && Bright(Seen_) < -0.5 && Glows < 0.4) return 0.0;
		}
		// (toward a low sun: the line, and her broadside, black on the light)
		if (bGrand && bSun && SunUp < 24.0 && (From.What == Kind::Column || From.What == Kind::LowSide))
			Good += 0.9 * Near(Bear + Pi, SunFrom * Rad, 1.0) * (1.0 - SunUp / 30.0);
		// (and not of a ship that smoke hides, nor from under a falling column. Her end is another matter: smoke is what it looks like)
		if (bGrand && From.What != Kind::Blast)
		{
			const double Hidden = Smothered(In, Out, Ship);
			if (Hidden > (GoingDown(From.What) ? 0.8 : From.What == Kind::Struck ? 0.65 : 0.5)) return 0.0;
			Good -= (GoingDown(From.What) ? 1.0 : 2.0) * Hidden;
			// (but smoke is not a wall of flames on the water before her, from the oil she lost on her way)
			if (bEpic && (From.What == Kind::LastOf || From.What == Kind::Sinking))
				for (const double U : { 0.0, 0.5, 1.0 })
				{
					const double On = Ship.Speed * U * Out.For * Pace * (From.What == Kind::LastOf ? 0.6 : 1.0);
					const Vec Here{ Ship.At.X + std::sin(H) * On, Ship.At.Y + std::cos(H) * On, 0.0 };
					Vec Eye, At;
					Lay(Out, U, Here, H, Here, Eye, At);
					Good -= Smoke.Flames(Clock, Eye, Here) ? 0.8 : 0.0;
				}
		}
		return Good;
	}

	double Director::BrightFrom(double Heading, double From) const
	{
		if (!bSun) return 0.0;
		const double View = From - Heading, Sun = SunFrom * Rad - Heading, Side = std::fabs(std::sin(View)), End = 0.3 * std::fabs(std::cos(View));
		const double OnSide = std::max(std::sin(View) > 0.0 ? std::sin(Sun) : -std::sin(Sun), 0.0), OnEnd = std::max(std::cos(View) > 0.0 ? std::cos(Sun) : -std::cos(Sun), 0.0);
		return std::clamp(2.9 * (Side * OnSide + End * OnEnd) / (Side + End) - 1.0, -1.0, 1.0);
	}

	namespace
	{
		/** How much of a ship smoke hides from the eye, from end to end of her, 0 to 1. */
		double Veiled(const std::vector<SeaVeils::Puff>& Haze, const Vec& Eye, const Vec& Here, double H, double Long)
		{
			double Sum = 0.0;
			for (const double Ahead : { -0.4, -0.2, 0.0, 0.2, 0.4 }) Sum += SeaVeils::Air::Hides(Haze, Eye, Here + Vec{ std::sin(H) * Ahead * Long, std::cos(H) * Ahead * Long, 0.05 * Long });
			return Sum / 5.0;
		}
	}

	double Director::Smothered(const Seen& In, const Take& Of, const ShipOut& Ship) const
	{
		const double Pace = PaceOf(Of.What, In.Pace), H = Ship.Heading * Rad, Long = LongOf(In, Ship);
		const ShipOut* Other = Afloat(In, Of.With);
		const Vec Theirs = Other ? Vec{ Other->At.X, Other->At.Y, 0.0 } : Vec{ Ship.At.X, Ship.At.Y, 0.0 };
		const auto Place = [&](double Secs, Vec& Eye, Vec& At)
		{
			const double On = Ship.Speed * Secs * Pace;
			const Vec Here{ Ship.At.X + std::sin(H) * On, Ship.At.Y + std::cos(H) * On, 0.0 };
			Lay(Of, Secs / std::max(Of.For, 1.0), Here, H, Theirs, Eye, At);
			return Here;
		};
		Vec Eye, At;
		// (the first seconds: a column that comes down later has been seen to rise)
		for (const double Secs : { 0.0, 0.8, 1.6 })
		{
			Place(Secs, Eye, At);
			if (Smoke.Drowns(Clock, Secs * Pace, Eye)) return 1.0;
		}
		double Most = 0.0;
		for (size_t I = 0; I < HazeAt.size(); ++I)
		{
			const Vec Here = Place(HazeAt[I], Eye, At);
			double Sum = 0.0;
			if (Carried(Of.What))
			{
				// (what he looks out over: her forward guns, her stem, and the sea to either side of them)
				const Vec Out_{ At.X - Eye.X, At.Y - Eye.Y, 0.0 };
				for (const double Ahead : { 0.3, 0.46 }) Sum += SeaVeils::Air::Hides(Hazes[I], Eye, Here + Vec{ std::sin(H) * Ahead * Long, std::cos(H) * Ahead * Long, 0.05 * Long });
				for (const double Aside : { -0.4, 0.0, 0.4 }) Sum += SeaVeils::Air::Hides(Hazes[I], Eye, Vec{ Eye.X + Out_.X + Aside * Out_.Y, Eye.Y + Out_.Y - Aside * Out_.X, 6.0 });
			}
			else
				Sum = 5.0 * Veiled(Hazes[I], Eye, Here, H, Long);
			Most = std::max(Most, Sum / 5.0);
		}
		return Most;
	}

	double Director::Fleets(const Seen& In, const Take& Of, const ShipOut& Ship) const
	{
		const ShipOut* Other = Afloat(In, Of.With);
		const Vec Here{ Ship.At.X, Ship.At.Y, 0.0 };
		Vec Eye, At;
		Lay(Of, 1.0, Here, Ship.Heading * Rad, Other ? Vec{ Other->At.X, Other->At.Y, 0.0 } : Here, Eye, At);
		const Vec F = (At - Eye).Unit(), R = Vec{ F.Y, -F.X, 0.0 }.Unit();
		const Vec U{ R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X };
		const double Wide = std::tan(0.5 * Of.Lens1 * Rad), Tall = Wide / std::max(In.Aspect, 1.0);
		int Mine = 0, Theirs = 0;
		for (const ShipOut& One : In.Show->Ships())
		{
			if (!Above(One)) continue;
			const Vec D = Vec{ One.At.X, One.At.Y, 0.0 } - Eye;
			const double Far = D.X * F.X + D.Y * F.Y + D.Z * F.Z;
			if (Far < 50.0 || std::fabs(D.X * R.X + D.Y * R.Y) > 0.94 * Wide * Far || std::fabs(D.X * U.X + D.Y * U.Y + D.Z * U.Z) > 0.94 * Tall * Far) continue;
			++(One.Side == In.MySide ? Mine : Theirs);
		}
		return 0.32 * std::min(Mine, 6) + 0.2 * std::min(Theirs, 6);
	}

	double Director::Beside(const Seen& In, const Take& Of, const ShipOut& Ship) const
	{
		const Vec Here{ Ship.At.X, Ship.At.Y, 0.0 };
		const Vec Eye{ Here.X + std::sin(Of.Bear) * Of.Off0, Here.Y + std::cos(Of.Bear) * Of.Off0, 0.0 }, F = (Here - Eye).Unit();
		auto Broad = [&](const ShipOut& One)
		{
			const double Half = 0.5 * LongOf(In, One), Along = std::fabs(std::sin(One.Heading * Rad) * F.Y - std::cos(One.Heading * Rad) * F.X);
			return Half * Along + 0.5 * One.Beam;
		};
		const double Hers = Broad(Ship) / std::max(Of.Off0, 1.0);
		double Sum = 0.0;
		for (const ShipOut& One : In.Show->Ships())
		{
			if (!Above(One) || One.Key == Ship.Key) continue;
			const double Dx = One.At.X - Eye.X, Dy = One.At.Y - Eye.Y, Far = Dx * F.X + Dy * F.Y;
			// (a small shape far behind her does no harm)
			if (Far < 0.3 * Of.Off0 || Far > 3.0 * Of.Off0) continue;
			const double Half = Broad(One) / Far, Gap = std::fabs(Dx * F.Y - Dy * F.X) / Far - Half - Hers;
			if (Gap < 0.0) Sum += 0.9 * std::min(1.0, Half / std::max(Hers, 1.0e-6)) * std::min(1.0, -Gap / std::max(std::min(Half, Hers), 1.0e-6));
		}
		return std::min(Sum, 1.6);
	}

	double Director::Line(const Seen& In, const Take& Of, const ShipOut& Ship) const
	{
		const Vec Here{ Ship.At.X, Ship.At.Y, 0.0 };
		Vec Eye, At;
		Lay(Of, 1.0, Here, Ship.Heading * Rad, Here, Eye, At);
		const Vec F = Vec{ At.X - Eye.X, At.Y - Eye.Y, 0.0 }.Unit(), R{ F.Y, -F.X, 0.0 };
		const double Wide = std::tan(0.5 * Of.Lens1 * Rad);
		struct Stand
		{
			double Far = 0.0, From = 0.0, To = 0.0, Worth = 0.0;
			bool bHers = false;
		};
		std::vector<Stand> Ones;
		for (const ShipOut& One : In.Show->Ships())
		{
			if (!Above(One)) continue;
			const double Half = 0.5 * LongOf(In, One), Hx = Half * std::sin(One.Heading * Rad), Hy = Half * std::cos(One.Heading * Rad);
			const double Dx = One.At.X - Eye.X, Dy = One.At.Y - Eye.Y, Far = Dx * F.X + Dy * F.Y;
			const double FarA = Far + Hx * F.X + Hy * F.Y, FarB = Far - Hx * F.X - Hy * F.Y;
			if (std::min(FarA, FarB) < 60.0 || Far > 14000.0) continue;
			const double A = ((Dx + Hx) * R.X + (Dy + Hy) * R.Y) / (FarA * Wide), B = ((Dx - Hx) * R.X + (Dy - Hy) * R.Y) / (FarB * Wide);
			const bool bBig = One.Class == "bb" || One.Class == "cv" || One.Class == "ca" || One.Class == "cl";
			Ones.push_back({ Far, std::min(A, B), std::max(A, B), One.Side == Ship.Side ? bBig ? 0.6 : 0.24 : 0.12, One.Side == Ship.Side });
		}
		std::sort(Ones.begin(), Ones.end(), [](const Stand& L, const Stand& M) { return L.Far < M.Far; });
		// (it is her line: the other fleet, small along the horizon behind it, counts for no more than a small ship or two of hers)
		double Good = 0.0, Others = 0.0;
		for (size_t K = 0; K < Ones.size(); ++K)
		{
			const Stand& One = Ones[K];
			const double Broad = One.To - One.From;
			if (One.To < -1.0 || One.From > 1.0) continue;
			if (One.From < -0.97 || One.To > 0.97)
			{
				// (cut by the picture's edge: the larger, the uglier)
				Good -= std::min(1.2, 3.0 * Broad);
				continue;
			}
			// (what the nearer ones leave of her)
			double Hid = 0.0;
			for (size_t J = 0; J < K; ++J) Hid = std::max(Hid, std::min(One.To, Ones[J].To) - std::max(One.From, Ones[J].From));
			(One.bHers ? Good : Others) += One.Worth * std::clamp(1.0 - 1.2 * Hid / std::max(Broad, 1.0e-6), 0.0, 1.0) * std::min(1.0, Broad / 0.04);
		}
		return std::min(Good + std::min(Others, 0.36), 4.5);
	}

	int Director::Clears(const Seen& In, const Take& Of, const ShipOut& Ship) const
	{
		const double Long = LongOf(In, Ship), H = Ship.Heading * Rad, Pace = PaceOf(Of.What, In.Pace);
		// (the others' way is laid out by the pace without Holds)
		const double Slower = Pace / std::max(In.Pace, 0.25);
		const ShipOut* Other = Afloat(In, Of.With);
		int Says = 2;
		const Vec Start{ Ship.At.X, Ship.At.Y, 0.0 };
		const double Vx = Ship.Speed * std::sin(H) * Pace, Vy = Ship.Speed * std::cos(H) * Pace;
		for (int I = 0; I < 4; ++I)
		{
			const double U = I / 3.0, T = U * Of.For;
			const Vec At{ Start.X + Vx * T, Start.Y + Vy * T, 0.0 };
			Vec Eye, To;
			Lay(Of, U, At, H, Other ? Vec{ Other->At.X, Other->At.Y, 0.0 } : At, Eye, To);
			for (const Mark& M : Marks)
			{
				const double Mx = M.X + M.Vx * T * Slower, My = M.Y + M.Vy * T * Slower;
				auto Clear = [&](double X, double Y)
				{
					const double Dx = X - Mx, Dy = Y - My;
					return std::hypot(std::max(std::fabs(Dx * M.S + Dy * M.C) - M.Half, 0.0), std::max(std::fabs(Dx * M.C - Dy * M.S) - M.Side, 0.0));
				};
				if (Clear(Eye.X, Eye.Y) < (M.Key != Ship.Key ? 60.0 : Carried(Of.What) ? 3.0 : 14.0) && Eye.Z < M.High + 12.0) return 0;
				if (M.Key == Ship.Key || Carried(Of.What)) continue;
				const double Far = std::hypot(At.X - Eye.X, At.Y - Eye.Y), Hers = std::min(0.5 * Long, 0.45 * Far);
				if (LongGlass(Of.What))
				{
					// (seen from so far, a hull anywhere between hides her: the whole way is looked at, in that hull's own frame)
					const double Share = (Far - Hers) / std::max(Far, 1.0);
					double In0 = 0.0, In1 = Share;
					auto Slab = [&](double P, double Q, double Half)
					{
						const double D = Q - P;
						if (std::fabs(D) < 1.0e-9) { if (std::fabs(P) > Half) In1 = -1.0; return; }
						In0 = std::max(In0, std::min((-Half - P) / D, (Half - P) / D));
						In1 = std::min(In1, std::max((-Half - P) / D, (Half - P) / D));
					};
					const double Ax = Eye.X - Mx, Ay = Eye.Y - My, Bx = At.X - Mx, By = At.Y - My;
					Slab(Ax * M.S + Ay * M.C, Bx * M.S + By * M.C, M.Half + 25.0);
					Slab(Ax * M.C - Ay * M.S, Bx * M.C - By * M.S, M.Side + 25.0);
					if (In0 < In1) { if (I < 3) return 0; Says = 1; }
					continue;
				}
				for (int K = 1; K < 9; ++K)
				{
					const double S = (Far - Hers) / std::max(Far, 1.0) * K / 9.0;
					if (Mix(Eye.Z, To.Z, S) < M.High && Clear(Mix(Eye.X, At.X, S), Mix(Eye.Y, At.Y, S)) < 6.0)
					{
						if (I < 2) return 0;
						Says = 1;
						break;
					}
				}
			}
		}
		return Says;
	}

	namespace
	{
		bool Runs(const Seen& In, Kind What, int Key, Vec& At, Vec& Ahead)
		{
			// Where the torpedo or the aircraft is that the camera goes behind, and which way it goes.
			if (What == Kind::Torpedo)
			{
				for (const SeaShow::TorpOut& Torp : In.Show->Torpedoes())
					if (Torp.Key == Key)
					{
						At = Vec{ Torp.At.X, Torp.At.Y, 0.0 };
						Ahead = Vec{ std::sin(Torp.Heading), std::cos(Torp.Heading), 0.0 };
						return true;
					}
				return false;
			}
			for (const SeaShow::PlaneOut& Plane : In.Show->Planes())
				if (Plane.Key == Key && Plane.bShown)
				{
					const double H = Plane.Heading * Rad, P = Plane.Pitch * Rad;
					At = Vec{ Plane.At.X, Plane.At.Y, Plane.At.Z };
					Ahead = Vec{ std::sin(H) * std::cos(P), std::cos(H) * std::cos(P), std::sin(P) };
					return true;
				}
			return false;
		}

		/** Behind it: the camera's place. */
		Vec Behind(Kind What, const Vec& At, const Vec& Way)
		{
			const Vec Level = Vec{ Way.X, Way.Y, 0.0 }.Unit(), Across{ Level.Y, -Level.X, 0.0 };
			Vec Eye = What == Kind::Torpedo ? At - Level * 62.0 + Across * 9.0 : At - Way * 34.0 + Across * 7.0;
			Eye.Z += What == Kind::Torpedo ? 9.0 : 7.0;
			return Eye;
		}
	}

	double Director::OffBow(const Take& Of, const ShipOut& Ship)
	{
		return Turned((Lying(Of.What) ? std::atan2(Of.StillX - Ship.At.X, Of.StillY - Ship.At.Y) : Of.Bear) - Ship.Heading * Rad);
	}

	double Director::Again(const Take& Of, const ShipOut& Ship, double Long) const
	{
		const double Off = OffBow(Of, Ship);
		double Most = 0.0;
		for (const Portrait& P : Portraits)
			if (P.Is(Of.What, Ship.Side, Ship.Class, Long)) Most = std::max(Most, Portrayed(Of.What) ? 0.8 * Near(Off, P.Bear, 0.9) : 1.2 * Near(Off, P.Bear, 0.6));
		return Most;
	}

	double Director::Told(Kind What, const ShipOut& Ship, double Long) const
	{
		int Before = 0, Rest = 8;
		for (auto P = Portraits.rbegin(); P != Portraits.rend() && Rest > 0; ++P)
		{
			Before += P->Is(What, Ship.Side, Ship.Class, Long) ? 1 : 0;
			if (Portrayed(What)) Rest -= Portrayed(P->What) ? 1 : 0;
		}
		if (Portrayed(What)) return Before > 0 ? 9.0 : 0.0;
		// (what happens to a ship is shown whenever it happens)
		return What == Kind::Struck || GoingDown(What) || OnDeck(What) ? 0.0 : 5.0 * std::min(Before, 3);
	}

	bool Director::Begin(const Seen& In, const Beat& From)
	{
		const ShipOut* Ship = Afloat(In, From.On);
		if (!Ship) return false;
		Take Best;
		double Good = 0.0;
		if (OnDeck(From.What))
		{
			++Turn;
			if (!Among(In, From, Best)) return false;
			Good = 1.0;
			if (From.What == Kind::GunCrew) CrewAt = Film;
			else if (From.What == Kind::Drench)
			{
				DrenchAt = Film;
				DrenchOn = From.On;
				DrenchedFrom.push_back(Best.Stand.Eye0);
				if (DrenchedFrom.size() > 6) DrenchedFrom.erase(DrenchedFrom.begin());
			}
			else if (From.What == Kind::Blow || From.What == Kind::Hoses)
			{
				const bool bBlow = From.What == Kind::Blow;
				std::vector<Vec>& Before = bBlow ? BlownFrom : HosedFrom;
				(bBlow ? BlowAt : HoseAt) = Film;
				(bBlow ? BlowOn : HoseOn) = From.On;
				Before.push_back(Best.Stand.Eye0);
				if (Before.size() > 6) Before.erase(Before.begin());
			}
			else Left.push_back(From.On);
		}
		else if (From.What == Kind::Torpedo || From.What == Kind::Strike)
		{
			Best.What = From.What;
			Best.On = From.On;
			Best.With = From.With;
			Best.Rides = From.Rides;
			Best.Due = From.Due;
			Best.Worth = From.Worth;
			Best.For = 8.0;
			Best.After = 3.6;
			Best.Most = 13.0;
			Best.Lens0 = 50.0;
			Best.Lens1 = 40.0;
			// (not while a ship lies in the camera's way, as the one that fired it does for the first seconds of its run: the
			// picture would go through her side, or be given up in the moment it opens)
			Vec At, Ahead;
			if (!Runs(In, From.What, From.Rides, At, Ahead)) return false;
			// (nor when it is all but there: the camera leaves it before the end, so there is nothing left to go with)
			if (std::hypot(Ship->At.X - At.X, Ship->At.Y - At.Y) < 0.75 * Ship->Long + 60.0) return false;
			for (double On = 0.0; On <= 75.0; On += 12.5)
			{
				const Vec Eye = Behind(From.What, At + Ahead * On, Ahead);
				int Key = -1;
				const double Off = SeaLiveEye::NearestHull(In, Eye.X, Eye.Y, &Key);
				if (const ShipOut* Close = Afloat(In, Key); Close && Key != From.On && Off < 14.0 && Eye.Z < Mast(LongOf(In, *Close)) + 6.0) return false;
			}
			// (nor into the smoke of a ship that burns: it goes at her down through it, and the picture is black; nor down at great
			// guns that are about to fire, whose cloud lies over all of her for the rest of it)
			if (bGrand)
			{
				if (From.What == Kind::Strike && Weight(*Ship) > 0.6 && Ship->NextSalvo >= Clock - 0.5 && Ship->NextSalvo < Clock + 2.5 * PaceOf(From.What, In.Pace)) return false;
				const double H = Ship->Heading * Rad, Left_ = std::max(From.Due - Clock, 0.5), Way_ = std::hypot(Ship->At.X - At.X, Ship->At.Y - At.Y);
				for (size_t I = 0; I < HazeAt.size(); ++I)
				{
					const double Secs = HazeAt[I] * PaceOf(From.What, In.Pace), On = Ship->Speed * Secs;
					Smoke.Stands(*In.Show, Clock, Secs, Hazes[I]);
					const Vec Eye = Behind(From.What, At + Ahead * (Way_ * std::min(Secs / Left_, 0.8)), Ahead);
					if (Veiled(Hazes[I], Eye, Vec{ Ship->At.X + std::sin(H) * On, Ship->At.Y + std::cos(H) * On, 0.0 }, H, LongOf(In, *Ship)) > 0.4) return false;
				}
			}
			Good = 1.0;
		}
		else
		{
			// (the ways round her, begun from another each time: two shots of one kind are not one shot)
			const double First = std::fmod(0.61803398875 * ++Turn, 1.0) * 2.0 * Pi;
			if (bGrand)
				for (size_t I = 0; I < HazeAt.size(); ++I)
				{
					Smoke.Stands(*In.Show, Clock, HazeAt[I] * PaceOf(From.What, In.Pace), Hazes[I]);
					// (what stands far from her is in the way only of the long glass)
					if (From.What != Kind::Shoulder && From.What != Kind::Bracket && From.What != Kind::Column)
						std::erase_if(Hazes[I], [Ship](const SeaVeils::Puff& P) { return std::hypot(P.At.X - Ship->At.X, P.At.Y - Ship->At.Y) > 900.0 + P.Reach; });
				}
			const int Ways = From.What == Kind::Column ? 48 : Carried(From.What) || From.What == Kind::Sweep ? 1 : 20;
			std::vector<std::pair<double, Take>> Tries(static_cast<size_t>(Ways));
			for (int I = 0; I < Ways; ++I)
			{
				auto& [How, One] = Tries[static_cast<size_t>(I)];
				How = Try(In, From, *Ship, Turned(First + 2.0 * Pi * I / Ways), One);
				// (she or a sister of hers was seen so already: from another side then, if that is as good a place)
				if (bGrand && How > 0.0) How = std::max(How - Again(One, *Ship, LongOf(In, *Ship)), 0.01);
			}
			std::stable_sort(Tries.begin(), Tries.end(), [](const auto& A, const auto& B) { return A.first > B.first; });
			// (the best that is clear all the way; one that another ship crosses late only for want of any)
			for (const auto& [How, One] : Tries)
			{
				if (How <= Good) break;
				const int Says = Clears(In, One, *Ship);
				if (Says == 0) continue;
				Good = Says == 2 ? How : How - 0.5;
				Best = One;
				if (Says == 2) break;
			}
		}
		if (Good <= 0.0) return false;
		// (late in the quiet before the first gun: nobody is to wait longer for that)
		if (bGrand && !bFought && Film > QuietLate && !Timed(Best.What) && Best.What != Kind::Rise)
		{
			Best.For = std::min(Best.For, 5.0);
			Best.Least = std::min(Best.Least, 0.8 * Best.For);
			Best.Most = std::min(Best.Most, Best.For + 1.0);
		}
		Now = Best;
		bRolling = bCut = true;
		if (Fires(Now.What) && Ship->Class == "bb") bGreatGuns = true;
		bRiding = Now.Rides >= 0;
		Going = Vec{};
		HiddenFor = SmokedFor = 0.0;
		Shown.emplace_back(Now.What, Now.On);
		if (Shown.size() > 6) Shown.erase(Shown.begin());
		Portraits.push_back({ Now.What, Ship->Side, Ship->Class, LongOf(In, *Ship), OffBow(Now, *Ship) });
		if (Portraits.size() > 40) Portraits.erase(Portraits.begin());
		if (Now.What == Kind::Rise || Now.What == Kind::Sweep) RoseAt = Film;
		if (Now.What == Kind::LastOf) Acted.push_back(Now.On * 2 + From.Act);
		if (Now.What == Kind::Plunge) PlungeAt = Film;
		if (GoingDown(Now.What)) Ended.push_back(Now.On);
		if (GoingDown(Now.What) && Weight(*Ship) < 0.7) ++SmallEnds;
		return true;
	}

	// ---- The picture -----------------------------------------------------------------------------------------------------------

	void Director::Ride(const ShipOut& Ship, Shot& Out) const
	{
		// The camera is made fast to her: she stands still in the picture, and it is the horizon that leans and swings.
		const double Bear = std::atan2(Out.Look.X - Out.Eye.X, Out.Look.Y - Out.Eye.Y) - Ship.Heading * Rad;
		const double Ahead = std::cos(Bear), Right = std::sin(Bear), Far = std::hypot(Out.Look.X - Out.Eye.X, Out.Look.Y - Out.Eye.Y);
		const double Heel = Ship.Heel * Rad, Pitch = Ship.Pitch * Rad;
		const double Up = Ship.Heave + Now.Ahead * std::sin(Pitch) - Now.Abeam * std::sin(Heel);
		Out.Eye.Z += Up;
		Out.Look.Z += Up + Far * (Ahead * std::sin(Pitch) - Right * std::sin(Heel));
		Out.Roll = Upright(Ship.Heel * Ahead + Ship.Pitch * Right);
	}

	void Director::Boat(const Seen& In, Shot& Out) const
	{
		// A small boat on the open sea: she lifts, falls and rolls, and a wave never comes over the glass. It looks up enough
		// that the water close under it stays out of the picture.
		Out.Eye.Z += 0.30 * std::sin(Film * 0.83) + 0.14 * std::sin(Film * 1.71 + 1.0);
		const double Least = Floor.FloorBut(Out.Eye.X, Out.Eye.Y, Now.On) + 1.8;
		Out.Eye.Z = Least + 0.4 * std::log1p(std::exp(std::min((Out.Eye.Z - Least) / 0.4, 60.0)));
		Out.Roll = 0.8 * std::sin(Film * 0.61 + 0.4) + 0.35 * std::sin(Film * 1.37);
		const double Far = std::max(std::hypot(Out.Look.X - Out.Eye.X, Out.Look.Y - Out.Eye.Y), 1.0), Is = std::atan2(Out.Look.Z - Out.Eye.Z, Far);
		const double Wants = LeastTilt(Out.Eye.Z, Out.Lens, In.Aspect), Soft1 = 0.6 * Rad;
		const double Tilt = Wants + Soft1 * std::log1p(std::exp(std::min((Is - Wants) / Soft1, 60.0)));
		Out.Look.Z = Out.Eye.Z + Far * std::tan(std::min(Tilt, 1.2));
	}

	Shot Director::AmongThem(double U, double Dt)
	{
		// (where she lies no more, or not whole: as she lay last)
		if (Men) Men->Lies(Now.On, Deck);
		Shot Out;
		if (Now.What == Kind::GunCrew)
		{
			// In the hands of a man on her deck: he stands as she does, and it is the horizon that leans.
			const double K = std::min(U, 1.3);
			Out.Eye = Deck.Point(Now.Stand.Eye0 + (Now.Stand.Eye1 - Now.Stand.Eye0) * K);
			Vec Hers = Now.Stand.Look0 + (Now.Stand.Look1 - Now.Stand.Look0) * K;
			if (bCut)
			{
				Follows = Vec{};
				Widens = Into = 0.0;
			}
			Aboard::Held Is;
			if (Men && !bCut && Men->Holds(Now.On, Now.Stand.Gun, Now.Stand.Eye0 + (Now.Stand.Eye1 - Now.Stand.Eye0) * K, Is))
			{
				// (the gun swings after its plane and its men go round with it: he turns with them, a little late)
				Follows += (Is.Look - Hers - Follows) * (1.0 - std::exp(-Dt / 0.35));
				Widens += (std::max(Is.Lens - Mix(Now.Lens0, Now.Lens1, std::min(U, 1.0)), 0.0) - Widens) * (1.0 - std::exp(-Dt / 0.6));
				Into = Is.Clear < 20.0 ? Into + Dt : 0.0;
			}
			Hers += Follows;
			Out.Look = Deck.Point(Hers);
			Out.Roll = Upright(Leans(Deck, Out.Eye, Out.Look));
			return Out;
		}
		if (Now.What == Kind::Drench)
		{
			// In the hands of a man on her deck too: he looks up at the column, after it as she leaves it astern, and ducks as its
			// water comes down.
			const double K = SeaSoak::Turned(Now.T), After = Now.T - Now.Wets, Ducks = Soft(After / 0.22) * (1.0 - Soft((After - 0.5) / 1.3));
			Out.Eye = Deck.Point(Now.Stand.Eye0) - Deck.Up * (0.13 * Ducks);
			Out.Look = Deck.Point(Now.Stand.Look0 + (Now.Stand.Look1 - Now.Stand.Look0) * K) - Deck.Up * (0.25 * Ducks);
			Out.Roll = Upright(Leans(Deck, Out.Eye, Out.Look)) + 0.9 * Ducks * std::sin(9.0 * After);
			return Out;
		}
		if (Now.What == Kind::Blow)
		{
			// He is thrown to his knees with the rest of them, comes up again and turns after those who run.
			const double K = SeaDamage::Turned(SeaDamage::Part::Blow, Now.T), Down = Soft(Now.T / 0.18) * (1.0 - Soft((Now.T - 0.9) / 1.9)), Jolt = std::exp(-Now.T / 0.42);
			Out.Eye = Deck.Point(Now.Stand.Eye0) - Deck.Up * (0.34 * Down);
			Out.Look = Deck.Point(Now.Stand.Look0 + (Now.Stand.Look1 - Now.Stand.Look0) * K) - Deck.Up * (0.20 * Down) + Deck.Up * (0.34 * Jolt * std::sin(17.0 * Now.T));
			Out.Roll = Upright(Leans(Deck, Out.Eye, Out.Look)) + 2.2 * Jolt * std::sin(13.0 * Now.T + 0.6);
			return Out;
		}
		if (Now.What == Kind::Hoses)
		{
			// A step nearer to them, and the eye goes along their water into the fire.
			const double K = SeaDamage::Turned(SeaDamage::Part::Hoses, Now.T), On = std::min(U, 1.3), Sways = 0.018 * std::sin(1.9 * Now.T);
			Out.Eye = Deck.Point(Now.Stand.Eye0 + (Now.Stand.Eye1 - Now.Stand.Eye0) * On) + Deck.Up * Sways;
			Out.Look = Deck.Point(Now.Stand.Look0 + (Now.Stand.Look1 - Now.Stand.Look0) * K) + Deck.Up * (0.09 * std::sin(1.3 * Now.T + 0.7)) + Deck.Starboard * (0.10 * std::sin(0.9 * Now.T));
			Out.Roll = Upright(Leans(Deck, Out.Eye, Out.Look)) + 0.35 * std::sin(1.1 * Now.T);
			return Out;
		}
		// Off her rail, in the air as from a boat's davit: level while she leans, and slow to follow as she settles.
		const Vec Rest = Deck.Point(Now.Rail.At);
		Anchor = bCut ? Rest : Anchor + (Rest - Anchor) * (1.0 - std::exp(-Dt / 0.35));
		// (to her side as she is headed: her own starboard points up, and then the other way, when she rolls over)
		const Vec Fore = Vec{ Deck.Ahead.X, Deck.Ahead.Y, 0.0 }.Unit(), Side = Vec{ Fore.Y, -Fore.X, 0.0 } * static_cast<double>(Now.Rail.Side);
		const double K = std::min(U, 1.2);
		Out.Eye = Anchor + Fore * Mix(Now.Rail.Fore0, Now.Rail.Fore1, K) + Side * Mix(Now.Rail.Out0, Now.Rail.Out1, K);
		Out.Eye.Z += Mix(Now.Rail.Up0, Now.Rail.Up1, K) + 0.12 * std::sin(Film * 0.83);
		const double Least = Floor.FloorBut(Out.Eye.X, Out.Eye.Y, Now.On) + 2.6;
		Out.Eye.Z = Least + 0.4 * std::log1p(std::exp(std::min((Out.Eye.Z - Least) / 0.4, 60.0)));
		Out.Look = Anchor + Fore * Now.Rail.Along + Vec{ 0.0, 0.0, 0.6 };
		Out.Roll = 0.5 * std::sin(Film * 0.61 + 0.4);
		return Out;
	}

	Shot Director::Picture(const Seen& In, double Dt)
	{
		const ShipOut* Ship = Afloat(In, Now.On);
		const ShipOut* Other = Afloat(In, Now.With);
		const double U = std::min(Now.T / Now.For, 1.7);
		Shot Out;
		Out.Lens = Mix(Now.Lens0, Now.Lens1, std::min(U, 1.0));
		if (OnDeck(Now.What))
		{
			const double Lens = Out.Lens;
			Out = AmongThem(U, Dt);
			Out.Lens = Now.What == Kind::GunCrew ? Lens + Widens : Lens;
			Out.bCut = bCut;
			bCut = false;
			return Out;
		}
		if (Now.Rides >= 0)
		{
			// Behind something that runs at a ship; when it is gone the picture goes on a little the way it went.
			Vec At, Ahead;
			const bool bThere = Runs(In, Now.What, Now.Rides, At, Ahead);
			const bool bWithIt = bThere && bRiding && (!Ship || std::hypot(Ship->At.X - At.X, Ship->At.Y - At.Y) > 0.75 * Ship->Long);
			if (bWithIt)
			{
				if (bCut) Way = Ahead;
				else
				{
					const double Ease = 1.0 - std::exp(-Dt / 0.45);
					Way = (Way + (Ahead - Way) * Ease).Unit();
					if (Dt > 0.0) Going = (At - Anchor) * (1.0 / Dt);
				}
				Anchor = At;
			}
			else
			{
				bRiding = false;
				Going = Going * std::exp(-Dt / 0.7);
				if (Ship && std::hypot(Ship->At.X - Anchor.X, Ship->At.Y - Anchor.Y) < 0.9 * Ship->Long) Going = Going * std::exp(-Dt / 0.15);
				Anchor += Going * Dt;
			}
			const bool bTorp = Now.What == Kind::Torpedo;
			const Vec Level = Vec{ Way.X, Way.Y, 0.0 }.Unit();
			Out.Eye = Behind(Now.What, Anchor, Way);
			const Vec Target = Ship ? Vec{ Ship->At.X, Ship->At.Y, 0.35 * Mast(LongOf(In, *Ship)) } : Anchor + Way * 400.0;
			// (it looks along the run first and at the ship as she grows)
			const double Far = std::hypot(Target.X - Anchor.X, Target.Y - Anchor.Y);
			const Vec Run = Anchor + (bTorp ? Level * std::max(Far, 200.0) : Way * std::max(Far, 200.0));
			OtherAt = Run + (Target - Run) * Soft(1.25 - Far / 1600.0);
			Out.Look = OtherAt;
		}
		else
		{
			if (Ship)
			{
				Anchor = Vec{ Ship->At.X, Ship->At.Y, 0.0 };
				// (her turns come into the picture slowly: it is she who swings, not the camera)
				const double H = Ship->Heading * Rad;
				Course = bCut ? H : Course + Turned(H - Course) * (1.0 - std::exp(-Dt / 1.5));
			}
			if (Other) OtherAt = Vec{ Other->At.X, Other->At.Y, 0.0 };
			else if (bCut) OtherAt = Anchor;
			// (aboard her it is hers at once: a man on her bridge turns as she does)
			if (Carried(Now.What) && Ship) Course = Ship->Heading * Rad;
			Lay(Now, U, Anchor, Course, OtherAt, Out.Eye, Out.Look);
		}
		if (Carried(Now.What))
		{
			if (Ship) Ride(*Ship, Out);
		}
		else if (Low(Now.What))
		{
			Boat(In, Out);
		}
		else
		{
			// (from a boat: she lifts and falls a little)
			if (Out.Eye.Z < 30.0 && Now.Rides < 0) Out.Eye.Z += 0.35 * std::sin(Film * 0.83) + 0.18 * std::sin(Film * 1.71 + 1.0);
			const double Least = Floor.Floor(Out.Eye.X, Out.Eye.Y) + 4.0;
			if (Out.Eye.Z < Least + 6.0) Out.Eye.Z = Least + 3.0 * std::log1p(std::exp((Out.Eye.Z - Least) / 3.0));
		}
		Out.Eye.Z = std::min(Out.Eye.Z, In.Ceiling);
		Out.bCut = bCut;
		bCut = false;
		return Out;
	}

	bool Director::Lost(const Seen& In, double Dt)
	{
		const ShipOut* Ship = Afloat(In, Now.On);
		if (!Ship && !GoingDown(Now.What)) return true;
		int Key = -1;
		if (OnDeck(Now.What))
		{
			// (she is in two, she is gone from under them, or the sea has come to the rail)
			Aboard::Frame Lies;
			if (!Ship || !Men || !Men->Lies(Now.On, Lies)) return true;
			if (Now.What == Kind::Drench) return Ship->Doing == Fate::Sinking;
			// (the hit that kills her: a breath on her deck still, and then the camera is off her)
			if (Now.What == Kind::Blow || Now.What == Kind::Hoses) return Ship->Doing == Fate::Sinking && (Now.T >= Killed || Lies.Up.Z < Stood);
			// (or the barrel has come round to the camera)
			return Now.What == Kind::GunCrew ? Ship->Doing != Fate::Line || Into > 0.1 : Lies.Point(Now.Rail.At).Z < 0.8 || Lies.Up.Z < Stood;
		}
		const double Off = SeaLiveEye::NearestHull(In, Last.Eye.X, Last.Eye.Y, &Key);
		if (const ShipOut* Close = Afloat(In, Key); Close && Off < 9.0 && Last.Eye.Z < Mast(LongOf(In, *Close)) + 6.0 && !(Carried(Now.What) && Key == Now.On)) return true;
		// (in a battle that runs fast another ship is upon the camera in a moment, and would throw it up over her deck: it leaves
		// first. One that comes up slowly lifts it gently)
		const double Closes = Now.T > 1.5 * Dt ? (NearWas - Off) / std::max(Dt, 1e-3) : 0.0;
		NearWas = Off;
		if (Low(Now.What) && Key != Now.On && Off < 42.0 && Closes > 40.0 && Afloat(In, Key)) return true;
		if (Carried(Now.What)) return !Ship || Ship->Doing == Fate::Sinking;
		// (a ship that stops throws no sea aside)
		if (Now.What == Kind::Plunge && Now.Past <= 0.0 && Ship && Ship->Doing != Fate::Line) return true;
		if (!Ship || Now.Rides >= 0) return false;
		// (she has swung across the wind as she lost her way, and now her oil burns on the camera's side of her)
		if (bEpic && GoingDown(Now.What) && Now.What != Kind::Blast && Ship->bLies && Ship->Class != "ss" && Now.T >= 3.0
			&& std::sin(std::atan2(Last.Eye.X - Ship->At.X, Last.Eye.Y - Ship->At.Y) - Ship->Heading * Rad) * ShipEnd::OilSide(Ship->Heading * Rad, In.Show->WindFrom()) > 0.3)
			return true;
		// (another ship has steamed between: not for long)
		bool bHidden = false;
		const double Far = std::hypot(Ship->At.X - Last.Eye.X, Ship->At.Y - Last.Eye.Y), Hers = std::min(0.5 * LongOf(In, *Ship), 0.45 * Far);
		for (int K = 1; K < 7 && !bHidden; ++K)
		{
			const double S = (Far - Hers) / std::max(Far, 1.0) * K / 7.0;
			const double Gap = SeaLiveEye::NearestHull(In, Mix(Last.Eye.X, Ship->At.X, S), Mix(Last.Eye.Y, Ship->At.Y, S), &Key);
			const ShipOut* Between = Afloat(In, Key);
			bHidden = Between && Key != Now.On && Gap < 2.0 && Mix(Last.Eye.Z, 8.0, S) < Mast(LongOf(In, *Between));
		}
		HiddenFor = bHidden ? HiddenFor + Dt : 0.0;
		// (nor smoke, once the picture has stood its least: a ship's end is the exception)
		if (bGrand && !GoingDown(Now.What) && Now.T >= Now.Least)
		{
			Smoke.Stands(*In.Show, Clock, 0.0, Hazes[0]);
			const double Hidden = Veiled(Hazes[0], Last.Eye, Vec{ Ship->At.X, Ship->At.Y, 0.0 }, Ship->Heading * Rad, LongOf(In, *Ship));
			SmokedFor = Hidden > 0.78 ? SmokedFor + Dt : 0.0;
			if (SmokedFor > 1.0) return true;
		}
		// (but the fire of a ship that blew up stands high over any other)
		return HiddenFor > 0.8 && Now.What != Kind::Blast;
	}

	Shot Director::Frame(const Seen& In, double BattleT)
	{
		const double Dt = std::isfinite(In.RealDt) ? std::clamp(In.RealDt, 0.0, 0.25) : 0.0;
		if (!In.Show || In.Show->Ships().empty()) return Last;
		// (the quiet minutes are asked for at eight times the pace; from the first picture on the film runs them at the ships' own)
		if (bEpic && !bRolling && In.Pace >= 8.0)
		{
			Seen Slow = In;
			Slow.Pace = 1.0;
			return Frame(Slow, BattleT);
		}
		Floor.Take(In);
		Clock = BattleT;
		if (bGrand && In.Alight.Of) Smoke.Settle(*In.Show, Clock, [&In](int Key) { return In.Alight.Of(In.Alight.Context, Key); });
		else if (bGrand) Smoke.Settle(*In.Show, Clock);
		// (held: the picture still creeps on, and nothing is cut to)
		const bool bHeld = In.Pace <= 0.0;
		const double Pace = std::max(In.Pace, 0.25), Run = bHeld ? 0.25 * Dt : Dt;
		Film += Run;
		if (bRolling)
		{
			Now.T += Run;
			if (Now.Due >= 0.0 && BattleT >= Now.Due) Now.Past += Run;
		}
		if (bRolling && bHeld) return Last = Picture(In, 0.0);
		const bool bCame = std::exchange(bSeaComes, false);
		if (bPlunge)
		{
			Bows.Take(*In.Show, BattleT, [&In](const ShipOut& Ship) { return LongOf(In, Ship); });
			// (the sea he waited for went by under her: he holds on for the next, a breath or two, and goes if that does no more)
			if (bRolling && Now.What == Kind::Plunge && !Now.bOff && BattleT > Now.Due + 0.4 * Pace && Bows.Struck(Now.On) < Now.Due - 1.5 * Pace)
			{
				Now.bOff = Now.T >= (bFought ? HoldsOn : 4.4);
				Now.Due = Now.bOff ? Now.Due : BattleT + 0.3 * Pace;
				Now.Past = 0.0;
			}
			if (bRolling && In.Pace <= 1.5 && PlungeAt < -1.0e8 && Film < QuietPlunge)
				for (const ShipOut& Ship : In.Show->Ships())
					if (SeaPlunge::Sheet Next; !bSeaComes && Ship.bShown && Ship.Doing == Fate::Line && Ship.Speed >= 6.0 && Bows.Next(Ship.Key, Next)) bSeaComes = Next.Top >= Sheer && Next.Said >= Sure && Next.At > BattleT + 1.5 * Pace && Next.At < BattleT + 3.4 * Pace;
		}
		// (the sea that was waited for will not come after all: a frame more, for the quiet to be leapt over at this cut, Ends)
		if (bCame && !bSeaComes && !bFought && Now.What != Kind::Plunge && Now.T >= Now.For && Now.T < Now.Most) return Last = Picture(In, Dt);
		if (bGrand && Men)
		{
			Men->Firing(BattleT, Guns);
			const bool bFires = std::find(Guns.begin(), Guns.end(), std::make_pair(Now.On, Now.Stand.Gun)) != Guns.end();
			// (or the men with the hose have gone, or their fire is out)
			Silent = bRolling && ((Now.What == Kind::GunCrew && !bFires) || (Now.What == Kind::Hoses && Men->Hoses(Now.On) < 1)) ? Silent + Run : 0.0;
		}

		Comes = -1.0;
		if (bEpic && std::any_of(In.Show->Ships().begin(), In.Show->Ships().end(), [](const ShipOut& Ship) { return Ship.Doing == Fate::Sinking; }))
		{
			std::vector<Beat> Ends;
			Dies(In, BattleT, Ends);
			// (one destroyer's last is waited for, not every one's)
			for (const Beat& B : Ends)
				if (const ShipOut* Ship = Afloat(In, B.On); Ship && (SmallEnds < 1 || Weight(*Ship) > 0.7) && B.Due > BattleT && (Comes < 0.0 || B.Due < Comes)) Comes = B.Due;
		}

		const bool bLost = bRolling && Lost(In, Dt);
		// (her salvo is called off: she lost him in the smoke, or turns away. Nobody waits for it)
		if (const ShipOut* Hers = bGrand && bRolling && Fires(Now.What) && BattleT < Now.Due - 0.05 ? Afloat(In, Now.On) : nullptr; Hers && (Hers->NextSalvo < 0.0 || Hers->NextSalvo > Now.Due + 1.5 * Pace)) Now.bOff = true;
		const bool bMomentToCome = bRolling && Timed(Now.What) && Now.Past <= 0.0 && !Now.bOff && (Now.Due - BattleT) / Pace < 3.0;
		const bool bInIt = bRolling && Timed(Now.What) && Now.Past > 0.0 && Now.Past < Now.After && !Now.bOff;
		// (a ship that will not fire after all is shown no longer than the eye needs)
		const double Least = Now.bOff ? std::min(Now.Least, 2.9) : Now.Least;
		const bool bDone = !bRolling || bLost || Now.T >= Now.Most || (Now.T >= Least && (Timed(Now.What) ? Now.Past >= Now.After || (!bMomentToCome && !bInIt) : Now.T >= Now.For || Silent > Pause));
		// (a ship blows up: from whatever it shows it cuts to that, but not from a picture that has only just opened, and where she
		// is the one it shows the flash itself is seen first)
		const bool bGoesUp = bEpic && bRolling && Now.What != Kind::Blast && Now.T > 1.2
			&& std::any_of(Beats.begin(), Beats.end(), [this, BattleT, Pace](const Beat& B) { return B.What == Kind::Blast && BattleT >= B.Due && BattleT <= B.Due + StandsFor(Pace) && (B.On != Now.On || BattleT - B.Due > 0.9 * Pace); });
		// (a shell goes in close beside a ship: the cut is to her deck now, or its column stands before it is seen)
		// (or bursts on one: the cut is in that very moment)
		const bool bWet = bDrench && !Wets.empty() && Film - DrenchAt > BetweenDrenches, bHit = bDamage && !Blows.empty() && Film - BlowAt > BetweenBlows;
		const bool bSoaks = !bDone && !bGoesUp && Men && (bWet || bHit) && In.Pace <= 1.5 && Gives() && (bWet || Now.T > 2.9) && (!bDamage || Film - std::max(DrenchAt, BlowAt) > BetweenCuts);
		if (!bDone && !bGoesUp && !bSoaks && Now.T < Least) return Last = Picture(In, Dt);

		Marks.clear();
		for (const ShipOut& Ship : In.Show->Ships())
		{
			if (!Above(Ship) && !(Ship.Key == Now.On && Ship.bShown && Ship.Doing != Fate::Gone)) continue;
			const double Long = LongOf(In, Ship), S = std::sin(Ship.Heading * Rad), C = std::cos(Ship.Heading * Rad), V = Ship.Speed * Pace;
			Marks.push_back({ Ship.Key, Ship.At.X, Ship.At.Y, V * S, V * C, S, C, 0.5 * Long, 0.5 * Ship.Beam, Mast(Long) });
		}
		std::vector<Beat> All;
		if (bEpic && Opens < 0 && Portraits.empty() && !bFought) Open(In);
		if (bDamage && Men && Film - HoseAt > BetweenHoses && Film - LookedHoses > 0.5)
		{
			LookedHoses = Film;
			Hosing.clear();
			for (const ShipOut& Ship : In.Show->Ships())
				if (Ship.bShown && Ship.Doing == Fate::Line && Men->Hoses(Ship.Key) > 0) Hosing.push_back(Ship.Key);
		}
		Look(In, BattleT, All);
		double Soon = 1e9, SoonBig = 1e9;
		std::vector<std::pair<double, size_t>> Ripe;
		const auto Seen_ = [this](int Key) { return std::find(Ended.begin(), Ended.end(), Key) != Ended.end(); };
		const int Missed = !bEpic ? 0 : static_cast<int>(std::count_if(EndsAt.begin(), EndsAt.end(), [&Seen_](const auto& Of) { return !Seen_(Of.first); }));
		for (size_t I = 0; I < All.size(); ++I)
		{
			Beat& B = All[I];
			if (B.Due >= 0.0)
			{
				const double Wait = (B.Due - BattleT) / Pace - B.Lead;
				if (BattleT > B.Due + B.Late) continue;
				if (Wait > 0.0 && Wait < 2.6 && bDone && Now.bOff && B.What == Kind::LastOf)
				{
					// (rather a ship's last from a little before it than the end of a wait for guns that will not fire)
					B.Due = BattleT;
					B.Takes += Wait;
					B.Since = std::max(B.Since - Wait * Pace / B.Slow, 0.0);
				}
				else if (Wait > 0.0)
				{
					if (B.Worth >= 24.0) Soon = std::min(Soon, Wait);
					if (B.Worth >= 55.0) SoonBig = std::min(SoonBig, Wait);
					continue;
				}
				// (a shot begun too late to see it coming)
				if (Timed(B.What) && B.Late <= 0.5 && Wait < -B.Lead + 0.6) continue;
			}
			const ShipOut* Ship = Afloat(In, B.On);
			if (!Ship) continue;
			double Score = B.Worth * (Ship->Side == In.MySide ? 1.08 : 1.0);
			// (a destroyer's going is seen once, and her last: rather another ship's then than hers from one more side)
			if (bGrand && GoingDown(B.What) && B.What != Kind::Blast && Weight(*Ship) < 0.7 && Seen_(B.On)) Score -= B.What == Kind::Sinking ? 34.0 : 12.0;
			// (and the more of them have gone down unseen, the more the next is worth)
			if (bEpic && GoingDown(B.What) && !Seen_(B.On)) Score += 9.0 * std::clamp(Missed - 1, 0, 3);
			for (size_t K = 0; K < Shown.size(); ++K)
			{
				const double Fresh = static_cast<double>(K + 1) / static_cast<double>(Shown.size());
				if (Shown[K].first == B.What) Score -= 9.0 * Fresh;
				if (Shown[K].second == B.On) Score -= 6.0 * Fresh;
			}
			// (nor her sister the same way: she looks the same)
			if (bGrand) Score -= Told(B.What, *Ship, LongOf(In, *Ship));
			if (bRolling)
			{
				// (what follows from the last picture: her shells fall, the ship they fell on is hit, the ship hit goes down)
				if (Falls(B.What) && Fires(Now.What) && B.With == Now.On) Score += 22.0;
				if (B.What == Kind::Struck && B.On == Now.On) Score += Now.What == Kind::Struck ? -40.0 : Timed(Now.What) ? -12.0 : 8.0;
				if (B.What == Kind::Sinking && GoingDown(Now.What) && B.On == Now.On) continue;
				// (never one destroyer's end straight after another's)
				if (bEpic && GoingDown(B.What) && B.What != Kind::Blast && GoingDown(Now.What) && Weight(*Ship) < 0.7) continue;
				if (B.What == Kind::Blast && std::find(Shown.begin(), Shown.end(), std::make_pair(Kind::Blast, B.On)) != Shown.end()) continue;
				if (B.What == Now.What && B.On == Now.On) Score -= 25.0;
			}
			Ripe.emplace_back(Score, I);
		}
		std::sort(Ripe.begin(), Ripe.end(), [](const auto& A, const auto& B) { return A.first != B.first ? A.first > B.first : A.second < B.second; });
		if (bSoaks)
		{
			for (const auto& [Score, I] : Ripe)
				if ((All[I].What == Kind::Drench || All[I].What == Kind::Blow) && Begin(In, All[I])) return Last = Picture(In, Dt);
			if (Now.T < Now.Least) return Last = Picture(In, Dt);
		}
		// (she goes down, and has been seen long enough from a way off: now to the men who leave her, while enough of them are still
		// to go for a picture of it)
		if (Men && !bDone && !bGoesUp && Now.What == Kind::Sinking && Film - SoughtRail > 0.5)
			for (const auto& [Score, I] : Ripe)
				if (All[I].What == Kind::OverSide && All[I].On == Now.On)
				{
					SoughtRail = Film;
					In.Show->Leavers(Leaving);
					const auto Hers = std::find_if(Leaving.begin(), Leaving.end(), [this](const SeaShow::Show::Leaver& L) { return L.Ship == Now.On; });
					const double Secs = Hers == Leaving.end() ? 0.0 : (Hers->End - BattleT) / Pace;
					if (Secs > 4.0 && Hers->Men - Hers->Out > 1.5 * std::min(Secs, 6.5) && Begin(In, All[I])) return Last = Picture(In, Dt);
				}
		// (nothing better to be had now than a ship on her way; men who go over a rail are there now, and soon are not)
		const bool bIdle = Ripe.empty() || (All[Ripe.front().second].Due < 0.0 && All[Ripe.front().second].What != Kind::OverSide);
		if (!bDone)
		{
			// (cut away from a shot that has stood its time only for something clearly bigger, and never from its own moment)
			const bool bBusy = (bMomentToCome || bInIt) && !bGoesUp;
			// (a great ship going down, and now she rears up or the sea reaches her decks: the picture of that is hers too, and comes in time)
			const bool bHerLast = bEpic && !Ripe.empty() && Now.What == Kind::Sinking && Now.T >= Now.Least && All[Ripe.front().second].What == Kind::LastOf && All[Ripe.front().second].On == Now.On;
			if (Ripe.empty() || All[Ripe.front().second].Due < 0.0 || (!bHerLast && Ripe.front().first < (bBusy ? 1.6 : 1.2) * Now.Worth + 8.0)) return Last = Picture(In, Dt);
		}
		// (a ship that will not fire is kept for what comes before she has stood four seconds, counted from her opening: with one
		// thing after another just about to happen she stood for five)
		else if (const double Patience = Now.bOff && Fires(Now.What) ? 4.1 - Now.T : 2.2; bRolling && !bLost && Now.T < Now.Most && (SoonBig < Patience + 0.4 || (Soon < Patience && Silent <= Pause && bIdle)))
		{
			return Last = Picture(In, Dt); // (something is about to happen: it waits for it)
		}
		// (many ships' light guns fire at once, and none of them may be a picture just now: they are not to keep all else waiting)
		int Tried = 0, Crewless = 0;
		for (const auto& [Score, I] : Ripe)
		{
			const bool bCrew = All[I].What == Kind::GunCrew;
			if (bCrew && Crewless > 5) continue;
			if (Begin(In, All[I]) || ++(bCrew ? Crewless : Tried) > 7) break;
		}
		if (!bRolling)
		{
			// (nothing to be had: whatever ship is there)
			for (const Beat& B : All)
				if (B.Due < 0.0 && Begin(In, B)) break;
			if (!bRolling) return Last;
		}
		return Last = Picture(In, Dt);
	}
}
