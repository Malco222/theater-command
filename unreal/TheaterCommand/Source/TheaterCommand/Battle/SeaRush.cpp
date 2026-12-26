#include "Battle/SeaRush.h"

#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace SeaRush
{
	namespace
	{
		constexpr double Rad = 3.14159265358979 / 180.0;
		/** A picture is 1.7 times as wide as it is tall, or a little less. */
		constexpr double Aspect = 1.7;
		constexpr double Nearest = 0.35, Farthest = 50.0;
		/** The printed characters of the codes: from '#' on, without the one that a string would have to escape. */
		constexpr int First = 35, Escape = 92;

		/** One of the men at one moment, as that camera has him: round from its middle, up, and what he is worth in the picture. */
		struct Seen
		{
			double Round = 0.0, Up = 0.0, Worth = 0.0, Hides = 0.0;
			bool bWhole = false;
		};

		double FarAt(const Stand& From, double Round, double Up)
		{
			const int C = static_cast<int>(std::floor(Round / Cell + 0.5 * Wide)), R = static_cast<int>(std::floor((Up - Low) / Cell));
			if (C < 0 || C >= Wide || R < 0 || R >= Tall) return -1.0;
			return Metres(From.Far[static_cast<size_t>(R) * static_cast<size_t>(Wide) + static_cast<size_t>(C)]);
		}
		/** 1 well inside Half, 0 past its edge. */
		double Inside(double Off, double Half) { return std::clamp((1.02 * Half - std::fabs(Off)) / (0.28 * Half), 0.0, 1.0); }
	}

	uint8_t CodeOf(double M)
	{
		if (!(M < Farthest)) return 63;
		return static_cast<uint8_t>(std::clamp(static_cast<int>(62.0 * std::log(std::max(M, Nearest) / Nearest) / std::log(Farthest / Nearest)), 0, 62));
	}
	double Metres(uint8_t Code)
	{
		return Code >= 63 ? 1.0e6 : Nearest * std::exp((Code + 0.5) / 62.0 * std::log(Farthest / Nearest));
	}

	std::string Written(const std::array<uint8_t, Cells>& Far)
	{
		std::string Out;
		Out.reserve(Cells);
		for (const uint8_t One : Far) Out.push_back(static_cast<char>(First + One + (First + One >= Escape ? 1 : 0)));
		return Out;
	}

	bool Read(const std::string& Json, std::map<std::string, Hers>& Out, std::string& OutError)
	{
		Out.clear();
		LandJson::Json Told;
		if (!LandJson::Parse(Json, Told, OutError)) return false;
		const LandJson::Json& Ships = Told["ships"];
		if (Told["wide"].Int() != Wide || Told["tall"].Int() != Tall || !Ships.IsObject())
		{
			OutError = "it was made for other cells";
			return false;
		}
		for (size_t K = 0; K < Ships.Keys.size(); ++K)
		{
			Hers& Ship = Out[Ships.Keys[K]];
			Ship.NearPoints = static_cast<uint32_t>(std::max(Ships.Values[K]["near_points"].Int(), 0));
			for (const LandJson::Json& One : Ships.Values[K]["stands"].Items)
			{
				Stand S;
				const LandJson::Json &Eye = One["eye"], &Good = One["good"];
				const std::string& Far = One["far"].Text;
				if (Eye.Items.size() != 3 || Good.Items.size() != static_cast<size_t>(Parts) || Far.size() != Cells) continue;
				S.Eye = Vec{ Eye.Items[0].Num(), Eye.Items[1].Num(), Eye.Items[2].Num() };
				S.Yaw = One["yaw"].Num();
				for (size_t P = 0; P < static_cast<size_t>(Parts); ++P) S.Good[P] = 0.01 * Good.Items[P].Num();
				for (size_t C = 0; C < Cells; ++C)
				{
					const int Code = static_cast<int>(static_cast<unsigned char>(Far[C])) - First;
					S.Far[C] = static_cast<uint8_t>(std::clamp(Code - (Code + First > Escape ? 1 : 0), 0, 63));
				}
				Ship.Stands.push_back(S);
			}
		}
		return true;
	}

	Vec WayOf(double Yaw, double Up)
	{
		return { std::cos(Yaw * Rad) * std::cos(Up * Rad), std::sin(Yaw * Rad) * std::cos(Up * Rad), std::sin(Up * Rad) };
	}

	double Passes(const Vec& Eye, const Crew& Then)
	{
		double Near = 1.0e9;
		std::map<int, Vec> Was, Here;
		for (const std::vector<ShipCrew::Foreseen>& Men : Then)
		{
			Here.clear();
			for (const ShipCrew::Foreseen& Man : Men)
			{
				const Vec Off = Vec{ Man.Feet.X, Man.Feet.Y, Man.Feet.Z } - Eye;
				double Gap = std::hypot(Off.X, Off.Y);
				if (Gap > 6.0) continue;
				Here[Man.Whose] = Off;
				if (Off.Z > 0.5 || Off.Z + Man.High < -0.5) continue;
				// (on his way from where he was the moment before, too)
				if (const auto Old = Was.find(Man.Whose); Old != Was.end())
				{
					const double X = Off.X - Old->second.X, Y = Off.Y - Old->second.Y, L = X * X + Y * Y;
					const double S = L > 1.0e-9 ? std::clamp(-(Old->second.X * X + Old->second.Y * Y) / L, 0.0, 1.0) : 1.0;
					if (L < 9.0) Gap = std::hypot(Old->second.X + X * S, Old->second.Y + Y * S);
				}
				Near = std::min(Near, Gap);
			}
			Was.swap(Here);
		}
		return Near;
	}

	Shot Judge(const Stand& From, const Crew& Then, double Every, Part What, const Vec& Sun)
	{
		Shot Best;
		Best.Eye = From.Eye;
		if (Then.size() < 2 || !(Every > 0.0)) return Best;
		const size_t Many = Then.size();
		const double Half = 0.5 * Lens, HalfUp = std::atan(std::tan(Half * Rad) / Aspect) / Rad;

		// Whom it could see at each moment, were it turned to him.
		const double Near = Best.Nearest = Passes(From.Eye, Then);
		if (Near < Clear) return Best;
		// (as the gong rings the picture is of those who start for their stations; the watch stays as it is)
		std::set<int> Goes;
		for (const std::vector<ShipCrew::Foreseen>& Men : Then)
			for (const ShipCrew::Foreseen& Man : Men)
				if (Man.bRuns || Man.bLadder) Goes.insert(Man.Whose);
		// (one who waits at a ladder's foot for the men before him is on his way as well, and yet he only stands there)
		const auto Moves = [&Then, Many, Every](size_t K, size_t At)
		{
			const int Whose = Then[K][At].Whose;
			const auto Where = [&Then, At, Whose](size_t When) -> const ShipCrew::Foreseen*
			{
				const std::vector<ShipCrew::Foreseen>& Men = Then[When];
				if (At < Men.size() && Men[At].Whose == Whose) return &Men[At];
				const auto Found = std::find_if(Men.begin(), Men.end(), [Whose](const ShipCrew::Foreseen& O) { return O.Whose == Whose; });
				return Found == Men.end() ? nullptr : &*Found;
			};
			const size_t Before = K > 0 ? K - 1 : 0, After = std::min(K + 1, Many - 1);
			const ShipCrew::Foreseen *Was = Where(Before), *Will = Where(After);
			if (!Was || !Will) return true;
			return Vec{ Will->Feet.X - Was->Feet.X, Will->Feet.Y - Was->Feet.Y, Will->Feet.Z - Was->Feet.Z }.Length() > 0.5 * Every * static_cast<double>(After - Before);
		};
		std::vector<std::vector<Seen>> All(Many);
		for (size_t K = 0; K < Many; ++K)
			for (size_t Which = 0; Which < Then[K].size(); ++Which)
			{
				const ShipCrew::Foreseen& Man = Then[K][Which];
				const Vec Feet{ Man.Feet.X, Man.Feet.Y, Man.Feet.Z }, Off = Feet - From.Eye;
				const double Flat = std::hypot(Off.X, Off.Y);
				if (Flat > 26.0) continue;
				const Vec Head = Off + Vec{ 0.0, 0.0, static_cast<double>(Man.High) }, Chest = Off + Vec{ 0.0, 0.0, 0.68 * static_cast<double>(Man.High) };
				const double Long = Chest.Length();
				if (Long < 1.2 || Long > 24.0) continue;
				Seen One;
				One.Round = std::remainder(std::atan2(Chest.Y, Chest.X) / Rad - From.Yaw, 360.0);
				One.Up = std::asin(std::clamp(Chest.Z / Long, -1.0, 1.0)) / Rad;
				const double HeadUp = std::asin(std::clamp(Head.Z / Head.Length(), -1.0, 1.0)) / Rad;
				const bool bHead = FarAt(From, One.Round, HeadUp) > Long - 0.45, bChest = FarAt(From, One.Round, One.Up) > Long - 0.45;
				if (!bHead) continue;
				One.bWhole = bChest;
				// (as large as he stands in the picture; one who runs, and toward it, before one who stands with his back to it)
				const double Size = std::pow(std::min(1.0, 4.2 / Long), 1.25) * (Long < 2.2 ? 0.5 : 1.0);
				const double Faces = -(std::cos(Man.Facing) * Chest.X + std::sin(Man.Facing) * Chest.Y) / std::max(std::hypot(Chest.X, Chest.Y), 0.1);
				const bool bGoes = Man.bLadder || Man.bRuns, bStands = What == Part::Rush && !(bGoes && Moves(K, Which));
				const double Does = bStands ? (bGoes ? 0.5 : 0.12) : Man.bLadder ? 2.0 : Man.bRuns ? 1.7 : Goes.count(Man.Whose) > 0 ? 1.2 : 0.22;
				One.Worth = Size * Does * (1.0 + 0.4 * Faces) * (bChest ? 1.0 : 0.45);
				// (and how much of the picture a broad back close by takes from those who run)
				if (bStands && Long < 6.0) One.Hides = 2.0 * std::atan(0.27 / Long) / Rad / Lens * (0.65 - 0.35 * Faces);
				All[K].push_back(One);
			}

		// What her steel and the open sea make of a picture looking that way.
		const auto Frame = [&From, Half, HalfUp](double Yaw, double Up)
		{
			double Close = 0.0, Open = 0.0;
			int Asked = 0;
			for (double R = -Half + 0.5 * Cell; R < Half; R += Cell)
				for (double U = -HalfUp + 0.5 * Cell; U < HalfUp; U += Cell)
				{
					const double Far = FarAt(From, Yaw + R, Up + U);
					++Asked;
					Close += Far < 0.0 ? 0.0 : Far < 1.9 ? 1.0 : Far < 3.4 ? 0.4 : 0.0;
					Open += Far > 60.0 ? 1.0 : 0.0;
				}
			Close /= Asked;
			Open /= Asked;
			return 0.16 * std::min(1.0, Open / 0.25) - 0.9 * std::max(0.0, Close - 0.06);
		};

		// (on the side away from the sun her men stand in her shade)
		const double Shaded = Sun.Length() > 0.5 && std::fabs(From.Eye.Y) > 2.0 ? 0.08 * std::clamp(-Sun.Y * (From.Eye.Y > 0.0 ? 1.0 : -1.0) / 0.4, 0.0, 1.0) : 0.0;

		constexpr double Step = 7.0;
		const double Edge = 0.5 * Wide * Cell - 0.75 * Half;
		const double Long = Every * static_cast<double>(Many - 1);
		// (a hand turns a camera after a running man at some twelve degrees a second and nobody minds)
		const double Swing = std::min(12.0 * Long, 58.0);
		for (double A = -Edge; A <= Edge + 0.01; A += Step)
			for (double B = std::max(-Edge, A - Swing); B <= std::min(Edge, A + Swing) + 0.01; B += Step)
			{
				// (up or down to where most of them are, in its first half and in its second)
				double Up[2] = {}, Weight[2] = {};
				for (size_t K = 0; K < Many; ++K)
				{
					const double U = static_cast<double>(K) / static_cast<double>(Many - 1), Yaw = A + (B - A) * U;
					for (const Seen& One : All[K])
					{
						const double W = One.Worth * Inside(One.Round - Yaw, Half);
						Up[U < 0.5 ? 0 : 1] += W * One.Up;
						Weight[U < 0.5 ? 0 : 1] += W;
					}
				}
				if (Weight[0] + Weight[1] < 1.0e-6) continue;
				const double Both = (Up[0] + Up[1]) / (Weight[0] + Weight[1]);
				for (const int K : { 0, 1 }) Up[K] = std::clamp(Weight[K] > 0.2 ? 0.6 * Up[K] / Weight[K] + 0.4 * Both : Both, Low + 0.9 * HalfUp, Low + Tall * Cell - 0.9 * HalfUp);
				// (the first half's middle and the second's are a quarter and three quarters of the way)
				const double Up0 = Up[0] - 0.5 * (Up[1] - Up[0]), Up1 = Up[1] + 0.5 * (Up[1] - Up[0]);

				double Sum = 0.0, Thirds[3] = {}, Count = 0.0, Hidden = 0.0;
				int Of[3] = {};
				for (size_t K = 0; K < Many; ++K)
				{
					const double U = static_cast<double>(K) / static_cast<double>(Many - 1), Yaw = A + (B - A) * U, Tilt = Up0 + (Up1 - Up0) * U;
					double Here = 0.0;
					for (const Seen& One : All[K])
					{
						const double In = Inside(One.Round - Yaw, Half) * Inside(One.Up - Tilt, HalfUp);
						Here += One.Worth * In;
						Hidden += One.Hides * In;
						Count += In > 0.4 && One.bWhole ? 1.0 : 0.0;
					}
					const double Full = Here / (Here + 1.4);
					const size_t Third = std::min<size_t>(2, K * 3 / Many);
					Sum += Full;
					Thirds[Third] += Full;
					++Of[Third];
				}
				double Worth = 0.65 * Sum / static_cast<double>(Many) + 0.35 * std::min({ Thirds[0] / Of[0], Thirds[1] / Of[1], Thirds[2] / Of[2] });
				Worth = 0.84 * Worth + (Frame(A, Up0) + Frame(0.5 * (A + B), 0.5 * (Up0 + Up1)) + Frame(B, Up1)) / 3.0;
				// (a level camera before one that looks at her deck or at the sky)
				Worth -= 0.004 * std::max(0.0, std::fabs(0.5 * (Up0 + Up1) + 3.0) - 9.0);
				// (no picture of the rush is made of the backs of men who stand)
				Worth -= 0.6 * std::max(0.0, Hidden / static_cast<double>(Many) - 0.12);
				// (a man in the glass: his shoulder fills the picture)
				Worth -= 0.25 * std::clamp((1.7 - Near) / 0.75, 0.0, 1.0);
				if (Sun.Length() > 0.5)
				{
					const Vec F = WayOf(From.Yaw + 0.5 * (A + B), 0.0);
					Worth -= 0.10 * std::max(0.0, (F.X * Sun.X + F.Y * Sun.Y) / std::max(std::hypot(Sun.X, Sun.Y), 0.05) - 0.3);
					Worth -= Shaded;
				}
				if (Worth <= Best.Worth) continue;
				Best.Worth = Worth;
				Best.Yaw0 = From.Yaw + A;
				Best.Yaw1 = From.Yaw + B;
				Best.Up0 = Up0;
				Best.Up1 = Up1;
				Best.Men = Count / static_cast<double>(Many);
			}
		return Best;
	}
}
