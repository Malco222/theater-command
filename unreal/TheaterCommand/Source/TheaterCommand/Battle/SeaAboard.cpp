#include "Battle/SeaAboard.h"

#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace SeaAboard
{
	using SeaDirector::Aboard;
	using ShipCrew::Plan;
	using ShipCrew::Post;

	namespace
	{
		constexpr double Pi = 3.14159265358979323846, Rad = Pi / 180.0;

		double Dot(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		Vec Of(const ShipCrew::Place& P) { return { P.X, P.Y, P.Z }; }

		/** The deck or roof there, or the sea's level where she has none. (Her decks are kept with her bow toward -X and her
		 * right hand at -Y.) */
		double Stands(const ShipDecks::Grid& Decks, double X, double Y)
		{
			double Z = 0.0;
			return ShipDecks::DeckAt(Decks, -X, -Y, Z) ? Z : 0.0;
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
		/** How far a man stands from where a light gun's crew stands, metres: behind her muzzle and under it, looking more or less
		 * where it does. Far more than there are where he is not of her crew (on the bridge over it, or walking by). */
		double FromGun(const ShipGunPlaces::Place& Gun, const Post& Man)
		{
			const Vec Way = LevelOf(Gun);
			const double X = Man.At.X - Gun.Fore, Y = Man.At.Y - Gun.Right, Under = Gun.Up - Man.At.Z;
			const double Behind = -(X * Way.X + Y * Way.Y), Beside = X * Way.Y - Y * Way.X;
			if (Behind < 0.4 || Behind > 5.2 || std::fabs(Beside) > 2.2 || Under < 0.4 || Under > 4.0 || std::cos(Man.Facing) * Way.X + std::sin(Man.Facing) * Way.Y < 0.26) return 1.0e9;
			return std::hypot(Behind - 3.0, Beside);
		}
	}

	bool CrewOf(const Her& Ship, int Gun, Crew& Out)
	{
		Out = Crew();
		if (!Ship.Men || !Ship.Guns) return false;
		const auto Found = std::find_if(Ship.Guns->begin(), Ship.Guns->end(), [Gun](const ShipGunPlaces::Place& P) { return P.N == Gun; });
		if (Found == Ship.Guns->end()) return false;
		Out.Way = LevelOf(*Found);
		Out.Muzzle = Vec{ Found->Fore, Found->Right, Found->Up };
		Out.Breech = Out.Muzzle - Out.Way * 2.0;
		for (const Post& Man : Ship.Men->Posts)
		{
			const double Off = FromGun(*Found, Man);
			if (Man.Group != 0 || Man.For != ShipCrew::Job::Gunner || Off > 9.0) continue;
			// (another gun's man, where two stand side by side)
			if (std::any_of(Ship.Guns->begin(), Ship.Guns->end(), [&](const ShipGunPlaces::Place& P) { return P.N != Gun && FromGun(P, Man) < Off; })) continue;
			Out.Heads.push_back(Of(Man.At) + Vec{ 0.0, 0.0, Head(Man) });
			Out.Middle += Out.Heads.back();
		}
		if (Out.Heads.empty()) return false;
		Out.Middle = Out.Middle * (1.0 / static_cast<double>(Out.Heads.size()));
		Out.Feet = Out.Middle.Z - 1.62;
		return true;
	}

	namespace
	{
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
		std::vector<Vec> All;
		for (const Vec& Top : Of.Heads)
		{
			All.push_back(Top + Vec{ 0.0, 0.0, 0.2 });
			All.push_back(Top - Vec{ 0.0, 0.0, 0.65 });
		}
		All.push_back(Of.Muzzle);
		for (int Shorter = 0; Shorter <= 4; ++Shorter)
		{
			All.back() = Of.Muzzle + Of.Way * 0.15 - Of.Way * (0.6 * Shorter);
			const double Half = std::max(Hold(One.Eye0, All, One.Look0), Hold(One.Eye1, All, One.Look1));
			One.Lens = 2.0 * std::atan(1.17 * Half) / Rad;
			if (One.Lens <= 52.0) break;
		}
		One.Lens = std::clamp(One.Lens, 34.0, 54.0);
		return One;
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

	bool ByGun(const Her& Ship, int Gun, const Vec& Sun, unsigned Turn, Aboard::Stand& Out)
	{
		Out = Aboard::Stand();
		Crew Men;
		if (!Ship.Decks || !Ship.Decks->Good() || !Ship.Men || !Ship.Seen || Ship.Seen->NearPoints != Ship.Men->NearPoints || !CrewOf(Ship, Gun, Men)) return false;
		const auto Found = Ship.Seen->Guns.find(Gun);
		if (Found == Ship.Seen->Guns.end()) return false;
		double Best = 0.0;
		for (const Shown& Place : Found->second)
		{
			const Spot P = SpotOf(Place.Which);
			const Aboard::Stand One = PlaceOf(Men, Place.Which);
			const Vec F = (One.Look0 - One.Eye0).Unit();
			// (their faces rather than their backs, though a look over their shoulders after the tracer is a good one too)
			double Good = 4.0 * Place.Worth + (P.Round < 90.0 ? 0.6 : P.Round < 100.0 ? 0.3 : 0.0);
			// (lit from the side, or from behind the camera: against the light their faces are gone)
			if (Sun.Length() > 0.5) Good -= 0.6 * std::max(0.0, Dot(Vec{ F.X, F.Y, 0.0 }.Unit(), Vec{ Sun.X, Sun.Y, 0.0 }.Unit()) - 0.2);
			Good += 0.7 * Chance(Turn, P.Way + (P.Side > 0 ? 8 : 0));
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

	Vec RailEye(const Aboard::Frame& Lies, const Aboard::Rail& Of, double Share)
	{
		const Vec Fore = Vec{ Lies.Ahead.X, Lies.Ahead.Y, 0.0 }.Unit(), Right = Vec{ Lies.Starboard.X, Lies.Starboard.Y, 0.0 }.Unit();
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
		for (const Shown& Place : Ship.Seen->Rails[Side > 0 ? 1 : 0])
		{
			const Aboard::Rail One = RailOf(*Ship.Men, Side, Place.Which);
			// (not where the sea is at the rail, or where she burns: her men keep away from there)
			if (Lies.Point(One.At).Z < 1.6 || std::any_of(Ship.Burns.begin(), Ship.Burns.end(), [&One](double X) { return std::fabs(X - One.At.X - 0.5 * One.Along) < 10.0; })) continue;
			if (!HasRoom(*Ship.Decks, RailEye(Lies, One, 0.0)) || !HasRoom(*Ship.Decks, RailEye(Lies, One, 1.0))) continue;
			double Good = 3.0 * Place.Worth + 0.5 * Chance(Turn, Place.Which);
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

	// ---- What the scene hands the director -----------------------------------------------------------------------------------

	void Men::Fires(int Key, int Gun, double BattleT)
	{
		if (Gun <= 0) return;
		for (Burst& One : Guns)
			if (One.Key == Key && One.Gun == Gun)
			{
				// (a new burst after a second and a half still)
				if (BattleT < One.Last || BattleT > One.Last + 1.5) One.From = BattleT;
				One.Last = BattleT;
				return;
			}
		if (Guns.size() > 400) Guns.erase(std::remove_if(Guns.begin(), Guns.end(), [BattleT](const Burst& B) { return BattleT < B.Last || BattleT > B.Last + 3.0; }), Guns.end());
		Guns.push_back({ Key, Gun, BattleT, BattleT });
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
		return Of && Of(Key, Ship) && SeaAboard::ByGun(Ship, Gun, Sun, Turn, Out);
	}

	bool Men::ByRail(int Key, int Side, const Vec& Sun, unsigned Turn, Rail& Out) const
	{
		Her Ship;
		return Of && Of(Key, Ship) && SeaAboard::ByRail(Ship, Side, Sun, Turn, Out);
	}
}
