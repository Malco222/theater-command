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

		/** Whether a point is seen from another past everything of hers but the last Short metres before it. */
		bool Sees(const ShipDecks::Grid& Decks, const Vec& Eye, const Vec& At, double Short)
		{
			const Vec To = At - Eye;
			const double Far = To.Length();
			for (double S = 0.25; S < Far - Short; S += 0.25)
			{
				const Vec P = Eye + To * (S / Far);
				if (Stands(Decks, P.X, P.Y) > P.Z) return false;
			}
			return true;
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
		for (size_t K = 0; K < Ships.Keys.size(); ++K)
		{
			Faces& One = Out[Ships.Keys[K]];
			One.NearPoints = static_cast<uint32_t>(std::max(Ships.Values[K]["near_points"].Int(), 0));
			const LandJson::Json& Guns = Ships.Values[K]["guns"];
			for (size_t G = 0; G < Guns.Keys.size(); ++G)
				if (Guns.Values[G].Text.size() == static_cast<size_t>(Places)) One.Guns[std::atoi(Guns.Keys[G].c_str())] = Guns.Values[G].Text;
		}
		return true;
	}

	bool CrewOf(const Her& Ship, int Gun, Crew& Out)
	{
		Out = Crew();
		if (!Ship.Men || !Ship.Guns) return false;
		const auto Found = std::find_if(Ship.Guns->begin(), Ship.Guns->end(), [Gun](const ShipGunPlaces::Place& P) { return P.N == Gun; });
		if (Found == Ship.Guns->end()) return false;
		Vec Way{ Found->WayFore, Found->WayRight, 0.0 };
		if (Way.Length() < 1.0e-6) Way = Vec{ 0.0, Found->Right >= 0.0 ? 1.0 : -1.0, 0.0 };
		Out.Way = Way.Unit();
		// (the muzzle is up to five metres before the last of its men)
		Out.Breech = Vec{ Found->Fore, Found->Right, Found->Up } - Out.Way * 2.0;
		for (const Post& Man : Ship.Men->Posts)
		{
			if (Man.Group != 0 || Man.For != ShipCrew::Job::Gunner) continue;
			const Vec Top = Of(Man.At) + Vec{ 0.0, 0.0, Head(Man) };
			const Vec Off = Top - Out.Breech;
			if (std::hypot(Off.X, Off.Y) > 3.6 || std::fabs(Off.Z) > 2.2 || Dot(Off, Out.Way) > 1.9) continue;
			Out.Heads.push_back(Top);
			Out.Middle += Top;
		}
		if (Out.Heads.empty()) return false;
		Out.Middle = Out.Middle * (1.0 / static_cast<double>(Out.Heads.size()));
		// (a hand's breadth under their chins)
		Out.Look = Vec{ 0.72 * Out.Middle.X + 0.28 * Out.Breech.X, 0.72 * Out.Middle.Y + 0.28 * Out.Breech.Y, Out.Middle.Z - 0.42 };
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

	Aboard::Stand PlaceOf(const Crew& Of, int Which)
	{
		const Spot P = SpotOf(Which);
		const double A = P.Side * P.Round * Rad, S = std::sin(A), C = std::cos(A);
		const Vec To{ Of.Way.X * C - Of.Way.Y * S, Of.Way.X * S + Of.Way.Y * C, 0.0 }, Across{ -To.Y, To.X, 0.0 };
		Aboard::Stand One;
		One.Eye0 = Vec{ Of.Look.X + To.X * (P.Off + 0.35) - Across.X * 0.45, Of.Look.Y + To.Y * (P.Off + 0.35) - Across.Y * 0.45, Of.Feet + P.Up };
		One.Eye1 = Vec{ Of.Look.X + To.X * (P.Off - 0.35) + Across.X * 0.45, Of.Look.Y + To.Y * (P.Off - 0.35) + Across.Y * 0.45, Of.Feet + P.Up + 0.1 };
		One.Look0 = Of.Look;
		One.Look1 = Of.Look + Of.Way * 0.25;
		const Vec F = (Of.Look - One.Eye0).Unit();
		double Wide = 0.0;
		for (const Vec& Top : Of.Heads) Wide = std::max(Wide, std::acos(std::clamp(Dot((Top - One.Eye0).Unit(), F), -1.0, 1.0)));
		One.Lens = std::clamp(2.0 * Wide / Rad + 16.0, 36.0, 52.0);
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
		if (Found == Ship.Seen->Guns.end() || Found->second.size() != static_cast<size_t>(Places)) return false;
		double Best = 0.0;
		for (int Which = 0; Which < Places; ++Which)
		{
			const double Seen = std::min<double>(Found->second[static_cast<size_t>(Which)] - '0', static_cast<double>(Men.Heads.size()));
			const double Share = Seen / static_cast<double>(Men.Heads.size());
			if (Seen < 0.5 || Share < 0.5) continue;
			const Spot P = SpotOf(Which);
			Aboard::Stand One = PlaceOf(Men, Which);
			const Vec F = (Men.Look - One.Eye0).Unit();
			// (what stands behind them: the sea and the sky are a better ground than a bulkhead)
			const bool bOpen = Sees(*Ship.Decks, Men.Look + F * 2.5 + Vec{ 0.0, 0.0, 0.6 }, Men.Look + F * 14.0 + Vec{ 0.0, 0.0, 0.6 }, 0.0);
			double Good = 0.55 * std::min(Seen, 4.0) + 0.8 * Share + (bOpen ? 0.7 : 0.0);
			Good += P.Round < 90.0 ? 0.55 - 0.012 * std::fabs(P.Round - 60.0) : 0.25 - 0.008 * std::fabs(P.Round - 136.0);
			Good -= 0.12 * std::fabs(P.Off - 6.0) + 0.16 * std::fabs(P.Up - 1.6);
			// (lit from the side, or from behind the camera: against the light their faces are gone)
			if (Sun.Length() > 0.5) Good -= 0.6 * std::max(0.0, Dot(Vec{ F.X, F.Y, 0.0 }.Unit(), Vec{ Sun.X, Sun.Y, 0.0 }.Unit()) - 0.2);
			Good += 0.7 * Chance(Turn, P.Way + (P.Side > 0 ? 8 : 0));
			if (Good <= Best) continue;
			Best = Good;
			Out = One;
			Out.Good = Good;
			Out.Men = static_cast<int>(Seen + 0.5);
		}
		return Best > 0.0;
	}

	bool ByRail(const Her& Ship, int Side, const Vec& Sun, unsigned Turn, Aboard::Rail& Out)
	{
		Out = Aboard::Rail();
		if (!Ship.Decks || !Ship.Decks->Good() || !Ship.Men || Side == 0) return false;
		const std::vector<ShipCrew::RailPlace>& Rail = Ship.Men->Rails[Side > 0 ? 1 : 0];
		std::vector<Vec> First;
		for (const ShipCrew::RailPlace& R : Rail)
			if (R.Row == 0) First.push_back(Of(R.At));
		if (First.size() < 6) return false;
		const Aboard::Frame& Lies = Ship.Lies;
		const auto Board = [&Lies](const Vec& P) { return Lies.At + Lies.Ahead * P.X + Lies.Starboard * P.Y + Lies.Up * P.Z; };
		const auto Hers = [&Lies](const Vec& P) { const Vec D = P - Lies.At; return Vec{ Dot(D, Lies.Ahead), Dot(D, Lies.Starboard), Dot(D, Lies.Up) }; };
		const Vec Fore = Vec{ Lies.Ahead.X, Lies.Ahead.Y, 0.0 }.Unit(), Right = Vec{ Lies.Starboard.X, Lies.Starboard.Y, 0.0 }.Unit(), OutWay = Right * static_cast<double>(Side);
		double Best = 0.0;
		int Which = 0;
		for (size_t K = 0; K < First.size(); K += 2)
		{
			const Vec& At = First[K];
			if (std::fabs(At.X) > 0.36 * Ship.Men->Long || Board(At).Z < 1.6) continue;
			for (const int End : { 1, -1 })
				for (const double Off : { 7.5, 10.0 })
				{
					++Which;
					Aboard::Rail One;
					One.At = At;
					One.Side = Side;
					One.Fore0 = End * 8.5;
					One.Fore1 = End * 6.5;
					One.Out0 = Off + 1.0;
					One.Out1 = Off;
					One.Up0 = 2.2;
					One.Up1 = 2.8;
					One.Along = -End * 4.5;
					const Vec Rest = Board(At);
					bool bFree = true;
					double Seen = 0.0;
					for (const double U : { 0.0, 1.0 })
					{
						const Vec Eye = Hers(Rest + Fore * (U > 0.5 ? One.Fore1 : One.Fore0) + OutWay * (U > 0.5 ? One.Out1 : One.Out0) + Vec{ 0.0, 0.0, U > 0.5 ? One.Up1 : One.Up0 });
						bFree = bFree && HasRoom(*Ship.Decks, Eye);
						if (!bFree) break;
						for (const Vec& Man : First)
						{
							// (from the near end of the picture on to where they are but heads)
							const double Ahead = (Man.X - At.X) * -End;
							if (Ahead < -4.0 || Ahead > 24.0 || std::fabs(Man.Z - At.Z) > 3.0) continue;
							if (Sees(*Ship.Decks, Eye, Man + Vec{ 0.0, 0.0, 1.5 }, 0.8)) Seen += Ahead < 12.0 ? 0.5 : 0.25;
						}
					}
					if (!bFree || Seen < 3.0) continue;
					double Good = std::min(Seen, 9.0) / 3.0 - 0.02 * std::fabs(At.X) - 0.05 * std::fabs(Off - 8.0);
					if (Sun.Length() > 0.5)
					{
						const Vec F = (Fore * (One.Along - One.Fore1) - OutWay * One.Out1).Unit(), Light = Lies.Ahead * Sun.X + Lies.Starboard * Sun.Y + Lies.Up * Sun.Z;
						Good -= 0.6 * std::max(0.0, Dot(F, Vec{ Light.X, Light.Y, 0.0 }.Unit()) - 0.2);
					}
					Good += 0.5 * Chance(Turn, Which);
					if (Good <= Best) continue;
					Best = Good;
					Out = One;
					Out.Good = Good;
					Out.Men = static_cast<int>(Seen);
				}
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
