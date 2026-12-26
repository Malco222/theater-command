#include "Battle/SeaAboard.h"

#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>

namespace SeaAboard
{
	using SeaDirector::Aboard;
	using ShipCrew::Plan;
	using ShipCrew::Post;

	bool DeckUnder(const ShipDecks::Grid& Decks, double X, double Y, double& OutZ) { return ShipDecks::DeckAt(Decks, -X, -Y, OutZ); }

	namespace
	{
		constexpr double Pi = 3.14159265358979323846, Rad = Pi / 180.0;

		double Dot(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		Vec Of(const ShipCrew::Place& P) { return { P.X, P.Y, P.Z }; }

		/** The deck or roof there, or the sea's level where she has none. */
		double Stands(const ShipDecks::Grid& Decks, double X, double Y)
		{
			double Z = 0.0;
			return DeckUnder(Decks, X, Y, Z) ? Z : 0.0;
		}

		/** Metres from a mast or a staff of hers to a point. */
		double FromPoles(const ShipDecks::Grid& Decks, const Vec& P)
		{
			double Least = 1e9;
			for (const ShipDecks::Pole& Mast : Decks.Poles)
			{
				if (P.Z < Mast.Z[0] - 0.5 || P.Z > Mast.Z[1] + 0.5) continue;
				double X = 0.0, Y = 0.0;
				Mast.At(P.Z, X, Y);
				Least = std::min(Least, std::hypot(-X - P.X, -Y - P.Y));
			}
			return Least;
		}

		/** Room for a camera: open air on every side of it and over it, and no mast before the glass. */
		bool HasRoom(const ShipDecks::Grid& Decks, const Vec& Eye)
		{
			for (int I = -1; I <= 1; ++I)
				for (int J = -1; J <= 1; ++J)
					if (Stands(Decks, Eye.X + 0.55 * I, Eye.Y + 0.55 * J) > Eye.Z - 0.4) return false;
			return FromPoles(Decks, Eye) > 1.3;
		}

		/** How high a man's head is over his soles. */
		double Head(const Post& Man) { return Man.Does == ShipCrew::Move::Sit ? 1.25 : 1.62; }

		/** 0 to 1, the same for the same numbers. */
		double Chance(unsigned Turn, int Which)
		{
			unsigned long long S = 1469598103934665603ull ^ (static_cast<unsigned long long>(Turn) * 1099511628211ull + static_cast<unsigned long long>(Which));
			S ^= S >> 31;
			S *= 0x9E3779B97F4A7C15ull;
			S ^= S >> 29;
			S *= 0xBF58476D1CE4E5B9ull;
			S ^= S >> 32;
			return static_cast<double>(S >> 11) / 9007199254740992.0;
		}
	}

	bool ReadFaces(const std::string& Json, std::map<std::string, Faces>& Out, std::string& OutError)
	{
		Out.clear();
		LandJson::Json Told;
		if (!LandJson::Parse(Json, Told, OutError)) return false;
		const LandJson::Json& Ships = Told["ships"];
		if (Told["places"].Int() != Places || !Ships.IsObject())
		{
			OutError = "it was made for other places at a gun";
			return false;
		}
		const auto Row = [](const LandJson::Json& From, int Most, std::vector<Shown>& To)
		{
			for (const LandJson::Json& Place : From.Items)
			{
				const Shown Read{ Place.At(0).Int(-1), Place.At(1).Int(), 0.01 * Place.At(2).Int() };
				if (Read.Which >= 0 && Read.Which < Most && Read.Faces > 0) To.push_back(Read);
			}
		};
		for (size_t K = 0; K < Ships.Keys.size(); ++K)
		{
			Faces& One = Out[Ships.Keys[K]];
			One.NearPoints = static_cast<uint32_t>(std::max(Ships.Values[K]["near_points"].Int(), 0));
			const LandJson::Json& Guns = Ships.Values[K]["guns"];
			for (size_t G = 0; G < Guns.Keys.size(); ++G) Row(Guns.Values[G], Places, One.Guns[std::atoi(Guns.Keys[G].c_str())]);
			const LandJson::Json& Turned = Ships.Values[K]["turned"];
			for (size_t G = 0; G < Turned.Keys.size(); ++G)
				for (size_t S = 0; S < Turned.Values[G].Keys.size(); ++S)
					Row(Turned.Values[G].Values[S], Places, One.Turned[{ std::atoi(Turned.Keys[G].c_str()), StepOf(std::atof(Turned.Values[G].Keys[S].c_str())) }]);
			for (const int Side : { 0, 1 }) Row(Ships.Values[K]["rails"].At(static_cast<size_t>(Side)), 1 << 16, One.Rails[Side]);
		}
		return true;
	}

	namespace
	{
		/** Where a light gun points, level, a metre long. */
		Vec LevelOf(const ShipGunPlaces::Place& Gun)
		{
			const Vec Way{ Gun.WayFore, Gun.WayRight, 0.0 };
			return Way.Length() < 1.0e-6 ? Vec{ 0.0, Gun.Right >= 0.0 ? 1.0 : -1.0, 0.0 } : Way.Unit();
		}

		/** The middle of the men's heads, and the deck they stand on. */
		void Gather(Crew& Out)
		{
			Out.Middle = Vec{};
			for (const Vec& Top : Out.Heads) Out.Middle += Top;
			Out.Middle = Out.Middle * (1.0 / static_cast<double>(Out.Heads.size()));
			Out.Feet = Out.Middle.Z - 1.62;
		}
	}

	int StepOf(double Turn)
	{
		const int Step = static_cast<int>(std::lround(std::remainder(Turn, 360.0) / StepDeg));
		return Step <= -Steps / 2 ? Step + Steps : Step;
	}

	bool TriedAt(const ShipGunMounts::Mount& Of, int Step, Laid& Out)
	{
		const double Turn = Step * StepDeg;
		if (!Of.bRound && (Turn < -Of.Port || Turn > Of.Starboard)) return false;
		// (barred there: ShipGunMounts gives such a way a sill nothing is lifted over)
		const double Least = ShipGunMounts::LeastLift(Of, Turn);
		if (Least > 60.0) return false;
		Out = { Turn, std::max(TriedLift, Least) - Of.Lift };
		return true;
	}

	const ShipGunMounts::Mount* MountOf(const Her& Ship, int Gun)
	{
		if (Ship.Mounts)
			for (const ShipGunMounts::Mount& One : Ship.Mounts->Mounts)
				if (One.N == Gun) return &One;
		return nullptr;
	}

	bool CrewOf(const Her& Ship, int Gun, Crew& Out, const Laid& As)
	{
		Out = Crew();
		if (!Ship.Men || !Ship.Guns) return false;
		const auto Found = std::find_if(Ship.Guns->begin(), Ship.Guns->end(), [Gun](const ShipGunPlaces::Place& P) { return P.N == Gun; });
		if (Found == Ship.Guns->end()) return false;
		Out.Way = LevelOf(*Found);
		Out.Muzzle = Vec{ Found->Fore, Found->Right, Found->Up };
		Out.Bore = Out.Way;
		Out.Breech = Out.Muzzle - Out.Way * 2.0;
		const ShipGunMounts::Mount* Turns = MountOf(Ship, Gun);
		if (Turns)
		{
			ShipGunMounts::Lay Lies;
			Lies.Turn = As.Turn;
			Lies.Raise = As.Raise;
			ShipGunMounts::Way(Lies, *Turns, Out.Bore.X, Out.Bore.Y, Out.Bore.Z);
			ShipGunMounts::Muzzle(Lies, *Turns, 0.0, Out.Muzzle.X, Out.Muzzle.Y, Out.Muzzle.Z);
			const double Round = (Turns->Bearing + As.Turn) * Rad;
			Out.Way = Vec{ std::cos(Round), std::sin(Round), 0.0 };
			Out.Breech = Out.Muzzle - Out.Bore * std::min(Turns->Long, 2.0);
		}
		for (const Post& Man : Ship.Men->Posts)
		{
			if (Man.Group != 0 || Man.Gun != Gun) continue;
			Vec Top = Of(Man.At) + Vec{ 0.0, 0.0, Head(Man) };
			if (Turns && Man.Turns >= 0)
			{
				// (as her crew goes round with her; where her gunner has no room to follow her she fires at nobody)
				const ShipCrew::Beside By = ShipCrew::StoodBy(*Ship.Men, Man, { Gun, As.Turn, As.Raise });
				const bool bRests = !Man.bOn && Man.Does == ShipCrew::Move::Aim;
				if (bRests && std::fabs(By.Left) > ShipCrew::ServesWithin) return false;
				Top = Of(By.At) + Vec{ 0.0, 0.0, bRests ? 1.57 - 0.27 * By.Low : Head(Man) };
			}
			Out.Heads.push_back(Top);
		}
		if (Out.Heads.empty()) return false;
		Gather(Out);
		return true;
	}

	namespace
	{
		/** No camera nearer than this, degrees, to the way a barrel points or is about to. */
		constexpr double LeastClear = 26.0;

		// (degrees round from where the barrel points: from before them, and over their shoulders after the tracer)
		constexpr double Rounds[8] = { 42.0, 55.0, 68.0, 82.0, 98.0, 118.0, 136.0, 150.0 };
		constexpr double Offs[3] = { 5.0, 6.2, 7.5 };
		constexpr double Ups[4] = { 0.75, 1.5, 2.3, 3.2 };

		struct Spot
		{
			int Side = 1, Way = 0;
			double Round = 0.0, Off = 0.0, Up = 0.0;
		};
		Spot SpotOf(int Which)
		{
			Spot Out;
			Out.Up = Ups[Which % 4];
			Out.Off = Offs[Which / 4 % 3];
			Out.Way = Which / 12 % 8;
			Out.Round = Rounds[Out.Way];
			Out.Side = Which / 96 % 2 == 0 ? -1 : 1;
			return Out;
		}
	}

	namespace
	{
		/** Looks from Eye so that all of them are in the picture, its middle theirs. Returns half the picture's width that takes, as
		 * a tangent (a picture is 1.7 times as wide as it is tall, or a little less). */
		double Hold(const Vec& Eye, const std::vector<Vec>& All, Vec& OutLook)
		{
			Vec Mid;
			for (const Vec& P : All) Mid += P;
			Mid = Mid * (1.0 / static_cast<double>(All.size()));
			const double Off = (Mid - Eye).Length();
			Vec F = (Mid - Eye).Unit();
			double Half = 0.0;
			for (int Turn = 0; Turn < 3; ++Turn)
			{
				const Vec Right = Vec{ -F.Y, F.X, 0.0 }.Unit(), Up{ F.Y * Right.Z - F.Z * Right.Y, F.Z * Right.X - F.X * Right.Z, F.X * Right.Y - F.Y * Right.X };
				double Least[2] = { 1e9, 1e9 }, Most[2] = { -1e9, -1e9 };
				for (const Vec& P : All)
				{
					const Vec To = P - Eye;
					const double Deep = std::max(Dot(To, F), 0.5), At[2] = { Dot(To, Right) / Deep, Dot(To, Up) / Deep };
					for (int K = 0; K < 2; ++K)
					{
						Least[K] = std::min(Least[K], At[K]);
						Most[K] = std::max(Most[K], At[K]);
					}
				}
				Half = std::max(0.5 * (Most[0] - Least[0]), 0.5 * 1.7 * (Most[1] - Least[1]));
				F = (F + Right * (0.5 * (Least[0] + Most[0])) + Up * (0.5 * (Least[1] + Most[1]))).Unit();
			}
			OutLook = Eye + F * Off;
			return Half;
		}
	}

	Aboard::Stand PlaceOf(const Crew& Of, int Which)
	{
		const Spot P = SpotOf(Which);
		const double A = P.Side * P.Round * Rad, S = std::sin(A), C = std::cos(A);
		const Vec To{ Of.Way.X * C - Of.Way.Y * S, Of.Way.X * S + Of.Way.Y * C, 0.0 }, Across{ -To.Y, To.X, 0.0 };
		const Vec Round{ 0.72 * Of.Middle.X + 0.28 * Of.Breech.X, 0.72 * Of.Middle.Y + 0.28 * Of.Breech.Y, 0.0 };
		Aboard::Stand One;
		One.Eye0 = Vec{ Round.X + To.X * (P.Off + 0.35) - Across.X * 0.45, Round.Y + To.Y * (P.Off + 0.35) - Across.Y * 0.45, Of.Feet + P.Up };
		One.Eye1 = Vec{ Round.X + To.X * (P.Off - 0.35) + Across.X * 0.45, Round.Y + To.Y * (P.Off - 0.35) + Across.Y * 0.45, Of.Feet + P.Up + 0.1 };
		Frames(Of, One);
		return One;
	}

	void Frames(const Crew& Of, Aboard::Stand& InOut)
	{
		std::vector<Vec> All;
		for (const Vec& Top : Of.Heads)
		{
			All.push_back(Top + Vec{ 0.0, 0.0, 0.2 });
			All.push_back(Top - Vec{ 0.0, 0.0, 0.65 });
		}
		All.push_back(Of.Muzzle);
		for (int Shorter = 0; Shorter <= 4; ++Shorter)
		{
			All.back() = Of.Muzzle + Of.Bore * 0.15 - Of.Bore * (0.6 * Shorter);
			const double Half = std::max(Hold(InOut.Eye0, All, InOut.Look0), Hold(InOut.Eye1, All, InOut.Look1));
			InOut.Lens = 2.0 * std::atan(1.17 * Half) / Rad;
			if (InOut.Lens <= 52.0) break;
		}
		InOut.Lens = std::clamp(InOut.Lens, 34.0, 54.0);
	}

	double ClearOf(const Crew& Of, const Vec& Eye)
	{
		return std::acos(std::clamp(Dot(Of.Bore, (Eye - Of.Muzzle).Unit()), -1.0, 1.0)) / Rad;
	}

	bool HasRoom(const Her& Ship, const Aboard::Stand& At)
	{
		if (!Ship.Decks || !Ship.Decks->Good() || !Ship.Men || !HasRoom(*Ship.Decks, At.Eye0) || !HasRoom(*Ship.Decks, At.Eye1)) return false;
		for (const Post& Man : Ship.Men->Posts)
		{
			const Vec Top = Of(Man.At) + Vec{ 0.0, 0.0, 1.0 };
			const double Gap = std::min(std::hypot(Top.X - At.Eye0.X, Top.Y - At.Eye0.Y), std::hypot(Top.X - At.Eye1.X, Top.Y - At.Eye1.Y));
			// (nearer than about four metres a sailor's face does not hold up)
			if (Man.Group == 0 && Gap < 3.8 && std::fabs(Top.Z - At.Eye0.Z) < 2.6) return false;
		}
		return true;
	}

	bool ByGun(const Her& Ship, int Gun, const Vec& Sun, unsigned Turn, Aboard::Stand& Out, const Laid& As, const Laid& Then)
	{
		Out = Aboard::Stand();
		Crew Men, Tried;
		if (!Ship.Decks || !Ship.Decks->Good() || !Ship.Men || !Ship.Seen || Ship.Seen->NearPoints != Ship.Men->NearPoints || !CrewOf(Ship, Gun, Men, As)) return false;
		const ShipGunMounts::Mount* Turns = MountOf(Ship, Gun);
		const std::vector<Shown>* All = nullptr;
		Crew Swings[4]; // (it and its men on the way from As to Then)
		if (Turns)
		{
			const int Step = StepOf(As.Turn);
			const auto Found = Ship.Seen->Turned.find({ Gun, Step });
			Laid So;
			if (Found == Ship.Seen->Turned.end() || !TriedAt(*Turns, Step, So) || !CrewOf(Ship, Gun, Tried, So)) return false;
			All = &Found->second;
			const double Swing = Turns->bRound ? std::remainder(Then.Turn - As.Turn, 360.0) : Then.Turn - As.Turn;
			for (int K = 0; K < 4; ++K)
				if (!CrewOf(Ship, Gun, Swings[K], { As.Turn + Swing * K / 3.0, As.Raise + (Then.Raise - As.Raise) * K / 3.0 })) return false;
		}
		else if (const auto Found = Ship.Seen->Guns.find(Gun); Found != Ship.Seen->Guns.end()) All = &Found->second;
		if (!All) return false;
		// (how many of them the sun reaches: in her own shade men and gun are black shapes before a bright sky. Of the crews that fire,
		// one in the light goes first)
		double Dark = 0.0;
		if (Sun.Length() > 0.5 && !Men.Heads.empty())
		{
			for (const Vec& Head : Men.Heads) Dark += 1.0 - SeaSoak::SunAt(Head - Vec{ 0.0, 0.0, 0.25 }, Sun, [&Ship](double X, double Y) { return Stands(*Ship.Decks, X, Y); });
			Dark /= static_cast<double>(Men.Heads.size());
			if (Dark > 0.75) return false; // (the next to fire will do as well)
		}
		double Best = 0.0;
		for (const Shown& Place : *All)
		{
			const Spot P = SpotOf(Place.Which);
			Aboard::Stand One = PlaceOf(Turns ? Tried : Men, Place.Which);
			if (Turns)
			{
				Frames(Men, One); // (the camera where it was tried, and the gun where it is)
				if (std::any_of(std::begin(Swings), std::end(Swings), [&One](const Crew& At) { return ClearOf(At, One.Eye1) < LeastClear; })) continue;
			}
			const Vec F = (One.Look0 - One.Eye0).Unit();
			// (nor in the flames or the smoke of a fire of hers, nor with nothing else before the glass)
			if (const SeaSoak::Blaze Hot = SeaSoak::Burns(One.Eye0, std::atan2(F.Y, F.X) / Rad, std::asin(std::clamp(F.Z, -1.0, 1.0)) / Rad, One.Lens, Ship.Fires, Ship.Air); Hot.bBurnt || Hot.Flames > 0.15 || Hot.Smoke > 0.6) continue;
			// (their faces rather than their backs, though a look over their shoulders after the tracer is a good one too)
			double Good = 4.0 * Place.Worth + (P.Round < 90.0 ? 0.6 : P.Round < 100.0 ? 0.3 : 0.0);
			// (lit from the side, or from behind the camera: against the light their faces are gone)
			if (Sun.Length() > 0.5) Good -= 0.6 * std::max(0.0, Dot(Vec{ F.X, F.Y, 0.0 }.Unit(), Vec{ Sun.X, Sun.Y, 0.0 }.Unit()) - 0.2);
			Good += 0.7 * Chance(Turn, P.Way + (P.Side > 0 ? 8 : 0)) - 1.2 * Dark;
			if (Good <= Best) continue;
			Best = Good;
			Out = One;
			Out.Good = Good;
			Out.Men = Place.Faces;
		}
		return Best > 0.0;
	}

	Aboard::Rail RailOf(const ShipCrew::Plan& Men, int Side, int Which)
	{
		Aboard::Rail Out;
		const std::vector<ShipCrew::RailPlace>& Rail = Men.Rails[Side > 0 ? 1 : 0];
		if (Which < 0 || static_cast<size_t>(Which / 4) >= Rail.size()) return Out;
		// (toward her bow or her stern; from abreast of them, or along her side with the sea beyond)
		const double End = Which % 2 == 0 ? 1.0 : -1.0;
		const bool bAlong = Which / 2 % 2 != 0;
		Out.At = Of(Rail[static_cast<size_t>(Which / 4)].At);
		Out.Side = Side > 0 ? 1 : -1;
		Out.Fore0 = End * (bAlong ? 10.5 : 8.5);
		Out.Fore1 = End * (bAlong ? 9.0 : 6.5);
		Out.Out0 = bAlong ? 6.8 : 8.5;
		Out.Out1 = bAlong ? 6.2 : 7.5;
		Out.Up0 = 2.2;
		Out.Up1 = 2.8;
		Out.Along = -End * (bAlong ? 7.0 : 4.5);
		return Out;
	}

	double RailWorth(const ShipCrew::Plan& Men, const Aboard::Rail& Of, double Worth)
	{
		return 3.0 * Worth - 1.4 * std::min(1.0, std::fabs(Of.At.X + Of.Along + 0.04 * Men.Long) / (0.3 * Men.Long));
	}

	Vec RailEye(const Aboard::Frame& Lies, const Aboard::Rail& Of, double Share)
	{
		const Vec Fore = Vec{ Lies.Ahead.X, Lies.Ahead.Y, 0.0 }.Unit(), Right = Vec{ Fore.Y, -Fore.X, 0.0 };
		const auto Mix = [Share](double A, double B) { return A + (B - A) * Share; };
		const Vec D = Lies.Point(Of.At) + Fore * Mix(Of.Fore0, Of.Fore1) + Right * (Of.Side * Mix(Of.Out0, Of.Out1)) + Vec{ 0.0, 0.0, Mix(Of.Up0, Of.Up1) } - Lies.At;
		return { Dot(D, Lies.Ahead), Dot(D, Lies.Starboard), Dot(D, Lies.Up) };
	}

	bool ByRail(const Her& Ship, int Side, const Vec& Sun, unsigned Turn, Aboard::Rail& Out)
	{
		Out = Aboard::Rail();
		if (!Ship.Decks || !Ship.Decks->Good() || !Ship.Men || !Ship.Seen || Ship.Seen->NearPoints != Ship.Men->NearPoints || Side == 0) return false;
		const Aboard::Frame& Lies = Ship.Lies;
		double Best = 0.0;
		std::vector<double> There;
		const bool bTold = Ship.Rail && Ship.Rail(Side, There);
		for (const Shown& Place : Ship.Seen->Rails[Side > 0 ? 1 : 0])
		{
			const Aboard::Rail One = RailOf(*Ship.Men, Side, Place.Which);
			// (the stretch of her rail in the picture's near half, and how many of them stand along it at this moment)
			const double Middle = One.At.X + 0.5 * One.Along;
			const auto Here = std::count_if(There.begin(), There.end(), [Middle](double X) { return std::fabs(X - Middle) < 6.5; });
			if (bTold && Here < 3) continue;
			// (not where the sea is at the rail, or where she burns: her men keep away from there)
			if (Lies.Point(One.At).Z < 1.6 || std::any_of(Ship.Burns.begin(), Ship.Burns.end(), [&One](double X) { return std::fabs(X - One.At.X - 0.5 * One.Along) < 10.0; })) continue;
			if (!HasRoom(*Ship.Decks, RailEye(Lies, One, 0.0)) || !HasRoom(*Ship.Decks, RailEye(Lies, One, 1.0))) continue;
			double Good = RailWorth(*Ship.Men, One, Place.Worth) + 0.5 * Chance(Turn, Place.Which) + (bTold ? std::min(0.1 * static_cast<double>(Here - 3), 0.8) : 0.0);
			if (Sun.Length() > 0.5)
			{
				const Vec Eye = RailEye(Lies, One, 1.0), F = One.At + Vec{ One.Along, 0.0, 0.0 } - Eye;
				Good -= 0.6 * std::max(0.0, Dot(Vec{ F.X, F.Y, 0.0 }.Unit(), Vec{ Sun.X, Sun.Y, 0.0 }.Unit()) - 0.2);
			}
			if (Good <= Best) continue;
			Best = Good;
			Out = One;
			Out.Good = Good;
			Out.Men = Place.Faces;
		}
		return Best > 0.0;
	}

	bool ByWater(const Her& Ship, const Aboard::Water& Is, const Vec& Sun, unsigned Turn, Aboard::Stand& Out)
	{
		Out = Aboard::Stand();
		SeaRush::Crew Then;
		if (!Ship.Decks || !Ship.Decks->Good() || !Ship.Men || !Ship.Rush || Ship.Rush->NearPoints != Ship.Men->NearPoints || !Ship.Foresee || !Ship.Foresee(SeaSoak::Every, SeaSoak::Many, -1.0, Then)) return false;
		// (what comes down on her comes down on her deck or on the roof over it)
		Aboard::Water On = Is;
		On.Falls.clear();
		for (Aboard::Water::Fall F : Is.Falls)
			if (DeckUnder(*Ship.Decks, F.At.X, F.At.Y, F.At.Z)) On.Falls.push_back(F);
		std::vector<SeaSoak::Barrel> Great;
		if (Ship.Barrels) Ship.Barrels(Great);
		double Best = 0.0;
		for (size_t K = 0; K < Ship.Rush->Stands.size(); ++K)
		{
			const SeaSoak::Shot One = SeaSoak::Judge(Ship.Rush->Stands[K], Then, On, Great, Sun, [&Ship](double X, double Y) { return Stands(*Ship.Decks, X, Y); }, Ship.Fires, Ship.Air);
			if (One.Worth < SeaSoak::Least) continue;
			// (ships of one class have the same places: not the same picture again)
			const std::ptrdiff_t Again = std::count_if(Is.Before.begin(), Is.Before.end(), [&One](const Vec& P) { return (P - One.Eye).Length() < 6.0; });
			if (Again > 1) continue;
			const double Good = One.Worth + 0.15 * Chance(Turn, static_cast<int>(K)) + (Again > 0 ? 0.0 : 0.5);
			if (Good <= Best) continue;
			Best = Good;
			Out.Eye0 = Out.Eye1 = One.Eye;
			Out.Look0 = One.Eye + SeaRush::WayOf(One.Yaw0, One.Up0) * 12.0;
			Out.Look1 = One.Eye + SeaRush::WayOf(One.Yaw1, One.Up1) * 12.0;
			Out.Lens = SeaSoak::Lens;
			Out.Good = Good;
			Out.Men = static_cast<int>(std::lround(One.Men));
		}
		return Best > 0.0;
	}

	namespace
	{
		/** A picture made from her deck as she is hit: of all of them the best, and never the same place aboard sisters again. */
		struct Chosen
		{
			const Aboard::Hit& Is;
			unsigned Turn = 0;
			Aboard::Stand& Out;
			Vec Air;                          // the wind over her deck
			std::vector<SeaSoak::Fire> Other; // what burns aboard her besides the fire the picture is about
			double Best = 0.0;

			/** All her fires but those round Of. */
			void But(const Her& Ship, const Vec& Of)
			{
				Air = Ship.Air;
				Other.clear();
				for (const SeaSoak::Fire& One : Ship.Fires)
					if (std::hypot(One.At.X - Of.X, One.At.Y - Of.Y) >= Fought) Other.push_back(One);
			}
			/** Another fire of hers burns where the camera would stand, fills the picture or smokes it over. */
			bool Burnt(const Vec& Eye, double Yaw, double Up, double Lens) const
			{
				const SeaSoak::Blaze Hot = SeaSoak::Burns(Eye, Yaw, Up, Lens, Other, Air);
				return Hot.bBurnt || Hot.Flames > 0.35 || Hot.Smoke > 0.6;
			}
			void Take(const SeaDamage::Shot& One, double Lens, int Which)
			{
				if (One.Worth < SeaDamage::Least) return;
				const std::ptrdiff_t Again = std::count_if(Is.Before.begin(), Is.Before.end(), [&One](const Vec& P) { return (P - One.Eye0).Length() < 6.0; });
				if (Again > 1) return;
				const double Good = One.Worth + 0.12 * Chance(Turn, Which) + (Again > 0 ? 0.0 : 0.25);
				if (Good <= Best || Burnt(One.Eye0, One.Yaw0, One.Up0, Lens) || Burnt(One.Eye1, One.Yaw1, One.Up1, Lens)) return;
				Best = Good;
				Out.Eye0 = One.Eye0;
				Out.Eye1 = One.Eye1;
				Out.Look0 = One.Eye0 + SeaRush::WayOf(One.Yaw0, One.Up0) * 12.0;
				Out.Look1 = One.Eye1 + SeaRush::WayOf(One.Yaw1, One.Up1) * 12.0;
				Out.Lens = Lens;
				Out.Good = Good;
				Out.Men = static_cast<int>(std::lround(One.Men));
			}
		};
		bool Known(const Her& Ship) { return Ship.Decks && Ship.Decks->Good() && Ship.Men && Ship.Rush && Ship.Rush->NearPoints == Ship.Men->NearPoints && Ship.Suffers; }

		/** The flames her party plays on: those nearest to where it was sent. False: it is out. */
		bool Burns(const Her& Ship, const ShipCrew::Hurt::Party& Of, Vec& OutAt)
		{
			double Near = Fought;
			for (const SeaSoak::Fire& One : Ship.Fires)
				if (const double Far = std::hypot(One.At.X - Of.Fire.X, One.At.Y - Of.Fire.Y); Far < Near)
				{
					Near = Far;
					OutAt = One.At;
				}
			return Near < Fought;
		}
	}

	bool ByBlow(const Her& Ship, const Aboard::Hit& Is, const Vec& Sun, unsigned Turn, Aboard::Stand& Out)
	{
		Out = Aboard::Stand();
		SeaRush::Crew Then;
		ShipCrew::Hurt Hurt;
		if (!Known(Ship) || !Ship.Suffers(SeaDamage::Every, SeaDamage::Many, Then, Hurt) || !Hurt.bStruck || Hurt.Ago > 0.6) return false;
		SeaDamage::Scene Of;
		Of.Fire = { Hurt.Burst.X, Hurt.Burst.Y, Hurt.Burst.Z };
		Of.Hard = Hurt.Hard;
		Of.Lee = Is.Lee;
		std::vector<SeaSoak::Barrel> Great;
		if (Ship.Barrels) Ship.Barrels(Great);
		const SeaDamage::Floor Floor = [&Ship](double X, double Y) { return Stands(*Ship.Decks, X, Y); };
		const SeaDamage::Guns Guns = SeaDamage::GunsOf(Great, Floor);
		Chosen Shots{ Is, Turn, Out, {}, {} };
		Shots.But(Ship, Of.Fire);
		for (size_t K = 0; K < Ship.Rush->Stands.size(); ++K)
			Shots.Take(SeaDamage::Judge(Ship.Rush->Stands[K], Then, Of, Guns, Sun, Floor), SeaDamage::Lens(Of.What), static_cast<int>(K));
		return Shots.Best > 0.0;
	}

	int HosesOf(const Her& Ship)
	{
		SeaRush::Crew None;
		ShipCrew::Hurt Hurt;
		if (!Known(Ship) || !Ship.Suffers(0.0, 0, None, Hurt)) return 0;
		int Many = 0;
		for (const ShipCrew::Hurt::Party& P : Hurt.Parties)
			if (Vec At; P.Plays >= 0.0 && P.Stays > 3.0 && P.Hands > 1 && Burns(Ship, P, At)) ++Many;
		return Many;
	}

	bool ByHoses(const Her& Ship, const Aboard::Hit& Is, const Vec& Sun, unsigned Turn, Aboard::Stand& Out)
	{
		Out = Aboard::Stand();
		SeaRush::Crew Then;
		ShipCrew::Hurt Hurt;
		if (!Known(Ship) || !Ship.Suffers(SeaDamage::Every, SeaDamage::Many, Then, Hurt)) return false;
		std::vector<SeaSoak::Barrel> Great;
		if (Ship.Barrels) Ship.Barrels(Great);
		const SeaDamage::Floor Floor = [&Ship](double X, double Y) { return Stands(*Ship.Decks, X, Y); };
		const SeaDamage::Guns Guns = SeaDamage::GunsOf(Great, Floor);
		const SeaDamage::Floor Bulk = [&Ship](double X, double Y)
		{
			double Z = 0.0;
			return ShipDecks::BulkAt(*Ship.Decks, -X, -Y, Z) ? Z : 0.0;
		};
		// (the places made here know her decks alone: her masts and her light guns beside them)
		SeaDamage::Guns All = Guns;
		for (const ShipDecks::Pole& Mast : Ship.Decks->Poles)
		{
			const Vec Foot{ -Mast.X[0], -Mast.Y[0], Mast.Z[0] }, Top{ -Mast.X[1], -Mast.Y[1], Mast.Z[1] };
			if (const double Long = (Top - Foot).Length(); Long > 1.0) All.Masts.push_back({ Top, (Top - Foot).Unit(), Long, Foot, 0.0 });
		}
		if (Ship.Guns)
			for (const ShipGunPlaces::Place& Light : *Ship.Guns) All.Houses.push_back({ { Light.Fore, Light.Right, Light.Up }, 0.0, 1.1, 1.1, 1.1, Light.Up - 1.3, Light.Up + 0.9 });
		Chosen Shots{ Is, Turn, Out, {}, {} };
		int Which = 0;
		for (const ShipCrew::Hurt::Party& P : Hurt.Parties)
		{
			SeaDamage::Scene Of;
			Of.What = SeaDamage::Part::Hoses;
			// (its water has to play from the beginning, and as long as the picture stands)
			if (P.Plays < 0.0 || P.Plays > 0.6 || P.Stays < 5.0 || P.Hands < 2 || !Burns(Ship, P, Of.Fire)) continue;
			Of.Front = { P.Front.X, P.Front.Y, P.Front.Z };
			Of.Back = { P.Back.X, P.Back.Y, P.Back.Z };
			Of.Hands = P.Hands;
			Of.Lee = Is.Lee;
			Shots.But(Ship, Of.Fire);
			std::vector<SeaRush::Stand> Near;
			SeaDamage::Places(Of, Then, Floor, Bulk, Near);
			for (const SeaRush::Stand& One : Near) Shots.Take(SeaDamage::Judge(One, Then, Of, All, Sun, Floor), SeaDamage::Lens(Of.What), ++Which);
			for (const SeaRush::Stand& One : Ship.Rush->Stands)
				if (std::hypot(One.Eye.X - Of.Front.X, One.Eye.Y - Of.Front.Y) < 13.0) Shots.Take(SeaDamage::Judge(One, Then, Of, Guns, Sun, Floor), SeaDamage::Lens(Of.What), ++Which);
		}
		return Shots.Best > 0.0;
	}

	// ---- What the scene hands the director -----------------------------------------------------------------------------------

	void Men::Fires(int Key, int Gun, double BattleT, const Vec& Aim)
	{
		if (Gun <= 0) return;
		for (Burst& One : Guns)
			if (One.Key == Key && One.Gun == Gun)
			{
				// (a new burst after a second and a half still)
				const bool bNew = BattleT < One.Last || BattleT > One.Last + 1.5;
				if (bNew) One.From = BattleT;
				if (BattleT < One.Last || BattleT > One.Last + 0.35) One.Began = BattleT;
				One.Last = BattleT;
				One.Aim = Aim;
				if (bNew || BattleT > One.WasAt + 0.4)
				{
					// (how its plane goes, looked at again every two fifths of a second; a jump is another plane)
					const Vec Goes = bNew ? Vec{} : (Aim - One.Was) * (1.0 / (BattleT - One.WasAt));
					One.Goes = Goes.Length() < 260.0 ? Goes : Vec{};
					One.Was = Aim;
					One.WasAt = BattleT;
				}
				return;
			}
		if (Guns.size() > 400) Guns.erase(std::remove_if(Guns.begin(), Guns.end(), [BattleT](const Burst& B) { return BattleT < B.Last || BattleT > B.Last + 3.0; }), Guns.end());
		Guns.push_back({ Key, Gun, BattleT, BattleT, Aim, Vec{}, Aim, BattleT, BattleT });
	}

	void Men::Aims(int Key, int Gun, double BattleT, std::vector<std::pair<int, Vec>>& Out) const
	{
		Out.clear();
		for (const Burst& One : Guns)
			if (One.Key == Key && BattleT >= One.Last - 1.0e-6 && BattleT < One.Last + 0.5) Out.insert(One.Gun == Gun ? Out.begin() : Out.end(), { One.Gun, One.Aim });
	}

	bool Men::LaidOn(const Her& Ship, const ShipGunMounts::Mount& Of, const Vec& Aim, Laid& Out)
	{
		const Vec To = Aim - Ship.Lies.At;
		ShipGunMounts::Lay Lies;
		ShipGunMounts::Follow(Lies, Of, Dot(To, Ship.Lies.Ahead) - Of.Fore, Dot(To, Ship.Lies.Starboard) - Of.Right, Dot(To, Ship.Lies.Up) - Of.Up, 0.0);
		ShipGunMounts::Settle(Lies, Of);
		Out = { Lies.Turn, Lies.Raise };
		return ShipGunMounts::Fires(Lies, Of);
	}

	bool Men::Lies(int Key, Frame& Out) const
	{
		Her Ship;
		if (!Of || !Of(Key, Ship)) return false;
		Out = Ship.Lies;
		return true;
	}

	void Men::Firing(double BattleT, std::vector<std::pair<int, int>>& Out) const
	{
		std::vector<const Burst*> Now;
		for (const Burst& One : Guns)
			if (BattleT >= One.Last - 1.0e-6 && BattleT < One.Last + 0.5) Now.push_back(&One);
		std::sort(Now.begin(), Now.end(), [](const Burst* A, const Burst* B) { return A->From != B->From ? A->From > B->From : A->Key != B->Key ? A->Key < B->Key : A->Gun < B->Gun; });
		Out.clear();
		for (const Burst* One : Now) Out.emplace_back(One->Key, One->Gun);
	}

	bool Men::ByGun(int Key, int Gun, const Vec& Sun, unsigned Turn, Stand& Out) const
	{
		Her Ship;
		if (!Of || !Of(Key, Ship)) return false;
		// (its men are down, or at a fire: a gun with one man left is no picture, but where one man is all it ever had)
		if (Ship.Serve && Ship.Serve(Gun) < (Ship.Men && static_cast<size_t>(Gun) < Ship.Men->AtGuns.size() ? std::min(2, Ship.Men->AtGuns[static_cast<size_t>(Gun)]) : 1)) return false;
		const ShipGunMounts::Mount* Turns = MountOf(Ship, Gun);
		const auto Fired = std::find_if(Guns.begin(), Guns.end(), [Key, Gun](const Burst& One) { return One.Key == Key && One.Gun == Gun; });
		if (Fired != Guns.end())
		{
			// (one that rests now is no picture. A burst that has only just begun may be over with its third round, and one that
			// has lasted is soon to end)
			const double Now = std::max_element(Guns.begin(), Guns.end(), [](const Burst& A, const Burst& B) { return A.Last < B.Last; })->Last;
			if (const double Lasts = Fired->Last - Fired->Began; Fired->Last < Now - 0.2 || Lasts < 0.4 || Lasts > 1.1) return false;
			// (a plane that is going away takes the gun's work with it: the picture would open on men at rest)
			if ((Fired->Aim + Fired->Goes * 3.0 - Ship.Lies.At).Length() > (Fired->Aim - Ship.Lies.At).Length() + 60.0) return false;
		}
		if (!Turns || Fired == Guns.end()) return !Turns && SeaAboard::ByGun(Ship, Gun, Sun, Turn, Out);
		// (it will be on its plane when the picture opens, and go on after it)
		constexpr double On = 3.5;
		Laid As, Then;
		if (!LaidOn(Ship, *Turns, Fired->Aim, As)) return false;
		LaidOn(Ship, *Turns, Fired->Aim + Fired->Goes * On, Then);
		return SeaAboard::ByGun(Ship, Gun, Sun, Turn, Out, As, Then);
	}

	bool Men::Holds(int Key, int Gun, const Vec& Eye, Held& Out) const
	{
		Her Ship;
		Laid Lies;
		Crew Now;
		if (!Of || !Of(Key, Ship) || !Ship.Lay || !MountOf(Ship, Gun) || !Ship.Lay(Gun, Lies) || !CrewOf(Ship, Gun, Now, Lies)) return false;
		std::vector<Vec> Told;
		if (Ship.Heads && Ship.Heads(Gun, Told) && !Told.empty())
		{
			Now.Heads = Told;
			Gather(Now);
		}
		Stand One;
		One.Eye0 = One.Eye1 = Eye;
		Frames(Now, One);
		Out.Look = One.Look0;
		Out.Lens = One.Lens;
		Out.Clear = ClearOf(Now, Eye);
		return true;
	}

	bool Men::ByRail(int Key, int Side, const Vec& Sun, unsigned Turn, Rail& Out) const
	{
		Her Ship;
		return Of && Of(Key, Ship) && SeaAboard::ByRail(Ship, Side, Sun, Turn, Out);
	}

	bool Men::ByWater(int Key, const Water& Is, const Vec& Sun, unsigned Turn, Stand& Out) const
	{
		Her Ship;
		return Of && Of(Key, Ship) && SeaAboard::ByWater(Ship, Is, Sun, Turn, Out);
	}

	bool Men::ByBlow(int Key, const Hit& Is, const Vec& Sun, unsigned Turn, Stand& Out) const
	{
		Her Ship;
		return Of && Of(Key, Ship) && SeaAboard::ByBlow(Ship, Is, Sun, Turn, Out);
	}

	int Men::Hoses(int Key) const
	{
		Her Ship;
		return Of && Of(Key, Ship) ? HosesOf(Ship) : 0;
	}

	bool Men::ByHoses(int Key, const Hit& Is, const Vec& Sun, unsigned Turn, Stand& Out) const
	{
		Her Ship;
		return Of && Of(Key, Ship) && SeaAboard::ByHoses(Ship, Is, Sun, Turn, Out);
	}
}
