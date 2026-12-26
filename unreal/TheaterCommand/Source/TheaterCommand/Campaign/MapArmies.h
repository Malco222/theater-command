#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <unordered_map>
#include <vector>

/**
 * (Release 2, tc.Map.TrueArmies; Brian, 24 December 2026, of all the game's graphics: "Make it look great", "Make this the
 * new go forward standard on all graphics"; and of the map: "i love the realistic view and i want this to look like a 3d
 * movie production".) THE CAMPAIGN MAP'S ARMIES, STANDING IN THE FIELD. On the Mac's pictures of 25 December the woods, the
 * farms and the towns were real and the armies on them were still a wargamer's: five bronze men the size of a church on a
 * thick painted disc. With the row on there is no disc. An army's troops stand on the ground itself, about half the size
 * they were, each at the height of the ground under it: the line tank with another on either hand, the lorries, the
 * horsemen, the riflemen in their loose files, a group for each corps, all facing the way the enemy is. The ground they
 * stand on is trodden and rutted, and the flag flies from a pole in the middle of them.
 *
 * When an army is sent somewhere its troops go there: they fall in on the road, tanks and lorries first and the men behind,
 * drive and march along it, and spread out again round the flag where it is planted.
 *
 * This file says where each stands and marches and how the ground looks, and makes a model of fewer faces for so many of
 * them to be drawn. Plain numbers without Unreal, so that Tools/true_armies can lay an army out, march it and test it.
 *
 * Every place here is in metres of the models: X the way the army faces, Y to its right hand, from the foot of its flag.
 */
namespace TheaterMapArmies
{
	/** What a corps is, as the rules name its kind. */
	enum class ECorps : uint8_t { Heavy, Armour, Motor, Horse, Fort, Foot, Mountain, Sappers, Guns };
	/** What stands on the ground. */
	enum class EWhat : uint8_t { Tank, HeavyTank, Carrier, Gun, Pontoon, Decking, Bunker, Crag, Rifleman, Rider, Pioneer };

	struct FThing
	{
		EWhat What = EWhat::Rifleman;
		double X = 0.0, Y = 0.0;
		double Turn = 0.0; // degrees to its right of the way the army faces
		double Size = 1.0; // times life size beside the vehicles
	};

	/** A pair of ruts a vehicle has cut on its way here, one line of points from its tail back. */
	struct FRut
	{
		std::vector<std::array<double, 2>> Line;
		double Gauge = 2.2; // from the middle of one track to the middle of the other
	};

	struct FArmy
	{
		std::vector<FThing> Things;
		std::vector<FRut> Ruts;
		double Reach = 0.0; // how far from the flag the farthest part of anything stands
	};

	inline double Throw(uint32_t A, uint32_t B)
	{
		uint32_t H = A * 2654435761u ^ (B + 0x9E3779B9u) * 2246822519u;
		H ^= H >> 15;
		H *= 2246822519u;
		H ^= H >> 13;
		H *= 3266489917u;
		H ^= H >> 16;
		return (H & 0xFFFFFFu) / 16777216.0;
	}
	inline double Ease(double From, double To, double At)
	{
		const double T = std::min(std::max((At - From) / (To - From), 0.0), 1.0);
		return T * T * (3.0 - 2.0 * T);
	}
	/** Smooth chance over the ground, 0 to 1, that rolls about once in Wide. */
	inline double Rolling(double X, double Y, double Wide, uint32_t Which)
	{
		const double U = X / Wide + 512.0, V = Y / Wide + 512.0;
		const double I = std::floor(U), J = std::floor(V);
		const double A = Ease(0.0, 1.0, U - I), B = Ease(0.0, 1.0, V - J);
		auto At = [&](int DI, int DJ) { return Throw(static_cast<uint32_t>(I + DI) * 4099u + static_cast<uint32_t>(J + DJ), Which); };
		return (At(0, 0) * (1.0 - A) + At(1, 0) * A) * (1.0 - B) + (At(0, 1) * (1.0 - A) + At(1, 1) * A) * B;
	}

	/** How far from its own middle a thing reaches, and whether it leaves ruts. */
	inline double ReachOf(EWhat What)
	{
		switch (What)
		{
		case EWhat::Tank: return 3.4;
		case EWhat::HeavyTank: return 3.7;
		case EWhat::Carrier: return 3.4;
		case EWhat::Gun: return 2.4;
		case EWhat::Pontoon: return 2.9;
		case EWhat::Decking: return 1.5;
		case EWhat::Bunker: return 2.4;
		case EWhat::Crag: return 1.8;
		case EWhat::Rider: return 1.5;
		default: return 0.4;
		}
	}
	inline bool Rolls(EWhat What)
	{
		return What == EWhat::Tank || What == EWhat::HeavyTank || What == EWhat::Carrier;
	}

	/** The most groups an army is drawn with, however many its corps. */
	constexpr int MostGroups = 7;

	/**
	 * An army of these corps set out on the ground. Seed is the army's own (its nation and its province), so that it
	 * stands the same way each time and no two armies stand alike. Guns are drawn here only for an army that is nothing
	 * but guns: another's stand in a line behind it (ACampaignMapActor::BuildGunLines).
	 */
	inline FArmy Muster(std::vector<ECorps> Corps, uint32_t Seed)
	{
		const bool bGunsAlone = !Corps.empty() && std::all_of(Corps.begin(), Corps.end(), [](ECorps Each) { return Each == ECorps::Guns; });
		if (!bGunsAlone)
		{
			Corps.erase(std::remove(Corps.begin(), Corps.end(), ECorps::Guns), Corps.end());
		}
		if (Corps.empty())
		{
			Corps.push_back(ECorps::Foot);
		}
		// (the armour in front, then what rolls and what rides, then the men on foot: the order the kinds are written in)
		std::stable_sort(Corps.begin(), Corps.end(), [](ECorps A, ECorps B) { return A < B; });
		const int Groups = std::min(static_cast<int>(Corps.size()), MostGroups);
		// (so that no vehicle stands in another, nobody in a vehicle and nothing on the flag's pole, whatever each group is)
		static const double Slots[8][MostGroups][2] = {
			{},
			{ { 0.0, 0.0 } },
			{ { -0.1, -4.5 }, { -4.5, 0.9 } },
			{ { 4.6, 0.3 }, { -1.9, -4.3 }, { -2.3, 4.3 } },
			{ { 4.7, -2.2 }, { 4.0, 3.4 }, { -4.3, -2.5 }, { -4.7, 2.7 } },
			{ { 5.0, -0.7 }, { 0.8, -5.8 }, { 3.1, 4.6 }, { -4.3, -0.9 }, { -5.5, 3.8 } },
			{ { 5.5, -0.9 }, { 4.9, 4.6 }, { 3.7, -6.2 }, { -3.8, 4.4 }, { -5.1, -5.7 }, { -5.7, -0.5 } },
			{ { 6.5, 0.3 }, { 5.6, -5.2 }, { -4.2, 3.5 }, { -3.1, -6.3 }, { 4.5, 6.0 }, { -6.8, -1.4 }, { -4.4, 8.3 } } };
		FArmy Army;
		uint32_t Drawn = 0;
		auto Luck = [&](double Most) { return (Throw(Seed, ++Drawn) * 2.0 - 1.0) * Most; };
		auto Put = [&](EWhat What, double X, double Y, double Turn, double Size, bool bRuts)
		{
			FThing One;
			One.What = What;
			One.X = X;
			One.Y = Y;
			One.Turn = Turn;
			One.Size = Size;
			Army.Things.push_back(One);
			Army.Reach = std::max(Army.Reach, std::sqrt(X * X + Y * Y) + ReachOf(What) * Size * 0.8);
			if (bRuts)
			{
				// Back from its tail along the way it came, bending a little.
				FRut Rut;
				Rut.Gauge = (What == EWhat::HeavyTank ? 2.7 : What == EWhat::Carrier ? 1.8 : 2.3) * Size;
				double Way = (Turn + 180.0) * 3.14159265358979 / 180.0, RX = X, RY = Y;
				const double Bend = Luck(0.07);
				const int Steps = 7 + static_cast<int>(Throw(Seed, ++Drawn) * 4.0);
				for (int K = 0; K <= Steps; ++K)
				{
					Rut.Line.push_back({ RX, RY });
					RX += std::cos(Way) * 1.4;
					RY += std::sin(Way) * 1.4;
					Way += Bend;
				}
				Army.Ruts.push_back(Rut);
			}
		};
		/** Men in two loose files either side of a line, staggered, none in step with his neighbour. */
		constexpr double ManSize = 1.55, Stout = 1.22; // (men and machines are larger than their ground: a man of life size is a speck on a map)
		auto Files = [&](EWhat Who, int Many, double CX, double CY, double Apart, double Deep, double Size)
		{
			const int Front = (Many + 1) / 2;
			for (int K = 0; K < Many; ++K)
			{
				const int Rank = K < Front ? 0 : 1, File = Rank == 0 ? K : K - Front, InRank = Rank == 0 ? Front : Many - Front;
				const double Across = (File - (InRank - 1) * 0.5) * Apart;
				Put(Who, CX + (Rank == 0 ? 0.5 : -0.5) * Deep - 0.10 * std::fabs(Across) + Luck(0.35), CY + Across + Luck(0.28), Luck(16.0), Size * (1.0 + Luck(0.04)), false);
			}
		};
		// (one corps fills the whole ground, two a half each, more a group each)
		const int Share = Groups == 1 ? 3 : Groups == 2 ? 2 : 1;
		static const double Wedge[4][3][2] = { {}, { { 0.0, 0.0 } }, { { 0.2, -0.3 }, { 4.9, 5.6 } }, { { 4.9, 0.2 }, { -0.7, -4.6 }, { -1.3, 4.5 } } };
		for (int G = 0; G < Groups; ++G)
		{
			const double CX = Slots[Groups][G][0], CY = Slots[Groups][G][1];
			const double Hand = CY > 0.0 ? 1.0 : -1.0; // the side away from the flag
			switch (Corps[G])
			{
			case ECorps::Heavy:
			case ECorps::Armour:
			case ECorps::Motor:
			{
				const EWhat What = Corps[G] == ECorps::Heavy ? EWhat::HeavyTank : Corps[G] == ECorps::Armour ? EWhat::Tank : EWhat::Carrier;
				for (int K = 0; K < Share; ++K)
				{
					Put(What, CX + Wedge[Share][K][0] + Luck(0.3), CY + Wedge[Share][K][1] + Luck(0.25), Luck(7.0), Stout, true);
				}
				// Men with them: a few behind armour, a section beside its lorries.
				const int Men = Corps[G] == ECorps::Motor ? (Share == 3 ? 8 : Share == 2 ? 4 : 3) : (Share == 3 ? 5 : Share == 2 ? 3 : 2);
				if (Share == 3)
				{
					Files(EWhat::Rifleman, Men, CX - 4.7, CY + 0.2, 1.55, 1.9, ManSize);
				}
				else if (Share == 2)
				{
					Files(EWhat::Rifleman, Men, CX - 4.9, CY - 1.9 * Hand + 0.2, 1.6, 1.7, ManSize);
				}
				else
				{
					for (int K = 0; K < Men; ++K)
					{
						Put(EWhat::Rifleman, CX - 0.6 - 1.6 * K + Luck(0.3), CY + Hand * (2.1 + 0.3 * (K % 2)) + Luck(0.15), Luck(16.0), ManSize, false);
					}
				}
				break;
			}
			case ECorps::Horse:
			{
				const int Riders = Share == 3 ? 7 : Share == 2 ? 4 : 3;
				if (Share == 3)
				{
					static const double Ride[7][2] = { { 4.4, 0.0 }, { 2.9, -2.6 }, { 2.8, 2.6 }, { -0.6, -3.9 }, { -0.8, 3.9 }, { -3.2, -1.6 }, { -3.4, 1.7 } };
					for (int K = 0; K < Riders; ++K)
					{
						Put(EWhat::Rider, Ride[K][0] + Luck(0.35), Ride[K][1] + Luck(0.3), Luck(9.0), 1.4, false);
					}
				}
				else
				{
					for (int K = 0; K < Riders; ++K)
					{
						Put(EWhat::Rider, CX + (K % 2 == 0 ? 1.4 : -1.7) - (K / 2) * 0.4 + Luck(0.3), CY + (K - (Riders - 1) * 0.5) * 1.45 + Luck(0.2), Luck(9.0), 1.4, false);
					}
				}
				break;
			}
			case ECorps::Fort:
				for (int K = 0; K < std::max(Share - 1, 1); ++K)
				{
					Put(EWhat::Bunker, CX + (Share == 3 ? 2.6 - 0.8 * K : 0.6), CY + (Share == 3 ? (K == 0 ? -2.9 : 3.2) : 0.0), Luck(5.0), 1.0, false);
				}
				Files(EWhat::Rifleman, Share == 3 ? 6 : 3, CX - (Share == 3 ? 3.4 : 2.7), CY + 0.2, 1.7, 1.8, ManSize);
				break;
			case ECorps::Sappers:
				Put(EWhat::Pontoon, CX + (Share == 3 ? 2.6 : 0.9), CY + (Share == 3 ? -1.7 : 0.2), 90.0 + Luck(9.0), 1.0, false);
				if (Share >= 2)
				{
					Put(EWhat::Decking, CX + (Share == 3 ? 2.2 : -1.1), CY + (Share == 3 ? 3.2 : 2.1), Luck(20.0), 1.0, false);
				}
				Files(EWhat::Pioneer, Share == 3 ? 7 : Share == 2 ? 4 : 3, CX - (Share == 3 ? 2.8 : 1.6), CY, 1.8, 1.8, ManSize);
				break;
			case ECorps::Guns:
			{
				static const double Battery[3][2] = { { 1.6, -4.7 }, { 2.4, 0.3 }, { 1.4, 5.3 } };
				for (int K = 0; K < Share; ++K)
				{
					const double GX = CX + (Share == 3 ? Battery[K][0] : Wedge[Share][K][0]), GY = CY + (Share == 3 ? Battery[K][1] : Wedge[Share][K][1]);
					Put(EWhat::Gun, GX, GY, Luck(4.0), 1.15, false);
					Put(EWhat::Rifleman, GX - 1.0, GY - 1.45 + Luck(0.2), 28.0 + Luck(10.0), ManSize, false);
					Put(EWhat::Rifleman, GX - 2.7, GY + 1.2 + Luck(0.2), -14.0 + Luck(10.0), ManSize, false);
				}
				break;
			}
			default:
			{
				const bool bHills = Corps[G] == ECorps::Mountain;
				if (bHills)
				{
					Put(EWhat::Crag, CX - 2.3, CY + (Share == 3 ? 3.6 : 1.4 * Hand), Luck(60.0), 1.0, false);
				}
				if (Share == 3)
				{
					// A company in the field: two sections forward, a third behind the flag.
					// (with no vehicle among them they are larger still: they are all there is to see of it)
					Files(EWhat::Rifleman, 6, CX + 3.1, CY - 3.1, 2.0, 2.4, 1.25 * ManSize);
					Files(EWhat::Rifleman, 6, CX + 2.7, CY + 3.6, 2.0, 2.4, 1.25 * ManSize);
					Files(EWhat::Rifleman, bHills ? 3 : 4, CX - 3.2, CY - (bHills ? 1.6 : 0.2), 2.1, 2.3, 1.25 * ManSize);
				}
				else if (Share == 2)
				{
					Files(EWhat::Rifleman, 5, CX + 2.0, CY, 1.6, 1.9, ManSize);
					Files(EWhat::Rifleman, bHills ? 3 : 4, CX - 2.2, CY + (bHills ? -1.2 * Hand : 0.2), 1.7, 1.9, ManSize);
				}
				else
				{
					Files(EWhat::Rifleman, bHills ? 4 : Groups <= 4 ? 7 : 5, CX + (bHills ? 0.8 : 0.0), CY, 1.45, 2.0, ManSize);
				}
				break;
			}
			}
		}
		return Army;
	}

	/** The size the troops are drawn at: so much of the map to a metre, so that all of them stand within Room of the flag. */
	inline double MetreFor(const FArmy& Army, double Most, double Room)
	{
		return std::min(Most, Room / std::max(Army.Reach, 1.0));
	}

	/**
	 * How much larger than up close the troops are drawn from an eye this far off (the world's measure): their true size
	 * near, up to Most from the height the map is played at, where a man of true size is a speck. The flag above them grows
	 * the same way. Everything grows about the foot of the flag.
	 */
	inline double Grown(double Distance, double Most)
	{
		return 1.0 + (Most - 1.0) * Ease(1700.0, 4200.0, Distance);
	}
	/** The most an army is ever grown, tried from the largest: the first at which it has the ground it stands on to itself. */
	constexpr double Growths[5] = { 1.55, 1.4, 1.25, 1.1, 1.0 };
	/** Under this eye the armies round the focus are drawn from their finer models. */
	constexpr double FineUnder = 2900.0;
	/** How fine a part of a model still shows, in metres: a vehicle's and a man's, near and from the usual height. */
	inline double CellOf(EWhat What, bool bFine)
	{
		const bool bMan = What == EWhat::Rifleman || What == EWhat::Pioneer || What == EWhat::Rider;
		return bFine ? (bMan ? 0.10 : 0.17) : (bMan ? 0.17 : 0.30);
	}

	// ---- On the march.

	/** A road over the ground, as many points as it takes to lie on it: the world's measure, and how far along each point is. */
	struct FRoad
	{
		std::vector<std::array<double, 3>> At;
		std::vector<double> Marks;
		std::vector<uint8_t> Wet; // whether that point lies on water: nothing is drawn there
		void Add(double X, double Y, double Z, bool bWet)
		{
			const double Step = At.empty() ? 0.0 : std::hypot(X - At.back()[0], Y - At.back()[1]);
			Marks.push_back(Marks.empty() ? 0.0 : Marks.back() + Step);
			At.push_back({ X, Y, Z });
			Wet.push_back(bWet ? 1 : 0);
		}
		double Long() const { return Marks.empty() ? 0.0 : Marks.back(); }
		/** The place that far along it, and whether it is water. */
		std::array<double, 3> Spot(double Along, bool* bOutWet = nullptr) const
		{
			if (At.size() < 2)
			{
				return At.empty() ? std::array<double, 3>{ 0.0, 0.0, 0.0 } : At[0];
			}
			const size_t Next = std::min(std::max<size_t>(std::upper_bound(Marks.begin(), Marks.end(), Along) - Marks.begin(), 1), At.size() - 1);
			const double Share = std::min(std::max((Along - Marks[Next - 1]) / std::max(Marks[Next] - Marks[Next - 1], 1e-6), 0.0), 1.0);
			if (bOutWet)
			{
				*bOutWet = Wet[Share < 0.5 ? Next - 1 : Next] != 0;
			}
			std::array<double, 3> Out;
			for (int D = 0; D < 3; ++D)
			{
				Out[D] = At[Next - 1][D] + (At[Next][D] - At[Next - 1][D]) * Share;
			}
			return Out;
		}
		/** The way it runs there, flat: a unit. It is taken over a little length, so that a bend is a bend and not a corner. */
		std::array<double, 2> Way(double Along, double Over) const
		{
			const std::array<double, 3> A = Spot(std::max(Along - Over, 0.0)), B = Spot(std::min(Along + Over, Long()));
			const double X = B[0] - A[0], Y = B[1] - A[1], Far = std::hypot(X, Y);
			return Far > 1e-6 ? std::array<double, 2>{ X / Far, Y / Far } : std::array<double, 2>{ 1.0, 0.0 };
		}
	};

	/** A town that a road goes round and not over: its middle, and how near to it the road may come. */
	struct FTownRing
	{
		double X = 0.0, Y = 0.0, Near = 0.0;
	};
	/**
	 * The way from A to B past these towns: straight, and round each town that lies in it by the shorter side, or by the
	 * other where the shorter goes into the water; straight over it where both do. An end that lies nearer to a town than
	 * its road may come (an army stands close to its walls) is left and reached in a bow. B and all between go into Out,
	 * and A does not. Wet says whether a place is water.
	 */
	template <class TWet>
	void PastTowns(const std::array<double, 2>& A, const std::array<double, 2>& B, std::vector<FTownRing> Towns, TWet&& Wet, std::vector<std::array<double, 2>>& Out, int Most = 5)
	{
		const double DX = B[0] - A[0], DY = B[1] - A[1], Long = std::hypot(DX, DY);
		size_t Worst = Towns.size();
		double Deepest = 0.03;
		for (size_t K = 0; K < Towns.size() && Most > 0 && Long > 1e-6; ++K)
		{
			const FTownRing& Town = Towns[K];
			const double Along = std::min(std::max(((Town.X - A[0]) * DX + (Town.Y - A[1]) * DY) / (Long * Long), 0.0), 1.0);
			const double Closest = std::hypot(A[0] + DX * Along - Town.X, A[1] + DY * Along - Town.Y);
			const double Ends = std::min(std::hypot(A[0] - Town.X, A[1] - Town.Y), std::hypot(B[0] - Town.X, B[1] - Town.Y));
			const double Deep = (std::min(Town.Near, Ends) - Closest) / std::max(Town.Near, 1e-6);
			if (Deep > Deepest)
			{
				Deepest = Deep;
				Worst = K;
			}
		}
		if (Worst == Towns.size())
		{
			Out.push_back(B);
			return;
		}
		const FTownRing Town = Towns[Worst];
		Towns.erase(Towns.begin() + static_cast<std::ptrdiff_t>(Worst));
		// What a way costs: its length, and much more of it where it is water or the town itself.
		auto Price = [&](const std::vector<std::array<double, 2>>& Way)
		{
			double Sum = 0.0;
			for (size_t K = 1; K < Way.size(); ++K)
			{
				const double Leg = std::hypot(Way[K][0] - Way[K - 1][0], Way[K][1] - Way[K - 1][1]);
				const int Steps = std::max(1, static_cast<int>(std::ceil(8.0 * Leg / Town.Near)));
				for (int S = 0; S < Steps; ++S)
				{
					const double T = (S + 0.5) / Steps, X = Way[K - 1][0] + (Way[K][0] - Way[K - 1][0]) * T, Y = Way[K - 1][1] + (Way[K][1] - Way[K - 1][1]) * T;
					Sum += Leg / Steps * (Wet(X, Y) ? 5.0 : std::hypot(X - Town.X, Y - Town.Y) < 0.8 * Town.Near ? 3.0 : 1.0);
				}
			}
			return Sum;
		};
		std::vector<std::array<double, 2>> Best = { A, B };
		double Least = Price(Best);
		const double FarA = std::hypot(A[0] - Town.X, A[1] - Town.Y), FarB = std::hypot(B[0] - Town.X, B[1] - Town.Y);
		const double AtA = std::atan2(A[1] - Town.Y, A[0] - Town.X), AtB = std::atan2(B[1] - Town.Y, B[0] - Town.X);
		const double OffA = FarA > Town.Near ? std::acos(Town.Near / FarA) : 0.0, OffB = FarB > Town.Near ? std::acos(Town.Near / FarB) : 0.0;
		constexpr double Whole = 6.283185307179586;
		for (const double Hand : { 1.0, -1.0 })
		{
			// (from where the road touches the ring to where it leaves it, that way about)
			const double First = AtA + Hand * OffA;
			double Sweep = std::fmod(Hand * (AtB - Hand * OffB - First), Whole);
			Sweep += Sweep < 0.0 ? Whole : 0.0;
			std::vector<std::array<double, 2>> Way = { A };
			const int Steps = std::max(1, static_cast<int>(std::ceil(Sweep / 0.21)));
			for (int S = 0; S <= Steps; ++S)
			{
				const double T = static_cast<double>(S) / Steps, Turn = First + Hand * Sweep * T;
				const double Off = Town.Near + std::min(FarA - Town.Near, 0.0) * (1.0 - Ease(0.0, 0.4, T)) + std::min(FarB - Town.Near, 0.0) * Ease(0.6, 1.0, T);
				Way.push_back({ Town.X + std::cos(Turn) * Off, Town.Y + std::sin(Turn) * Off });
			}
			Way.push_back(B);
			const double Now = Price(Way);
			if (Now < Least)
			{
				Least = Now;
				Best = Way;
			}
		}
		if (Best.size() < 4)
		{
			PastTowns(A, B, Towns, Wet, Out, Most - 1); // (over it; and past the others)
			return;
		}
		PastTowns(A, Best[1], Towns, Wet, Out, Most - 1);
		Out.insert(Out.end(), Best.begin() + 2, Best.end() - 1);
		PastTowns(Best[Best.size() - 2], B, Towns, Wet, Out, Most - 1);
	}

	/** Where a thing goes in the column: how far back from its head and how far to the right of the road's middle, in metres. */
	struct FFile
	{
		double Back = 0.0, Aside = 0.0;
		bool bGoes = true; // (a bunker, a rock and a stack of planks stay where they are)
	};
	/**
	 * The column an army falls into: what rolls in front, then the guns, the horsemen two abreast, the men three abreast.
	 * Ahead and Right are the way its road sets out, in the army's own measure (1 and 0: the way it faces).
	 */
	inline std::vector<FFile> Column(const FArmy& Army, double* OutLong = nullptr, double Ahead = 1.0, double Right = 0.0)
	{
		std::vector<FFile> Files(Army.Things.size());
		double Back = 0.0;
		auto Rank = [](EWhat What) { return Rolls(What) ? 0 : What == EWhat::Gun || What == EWhat::Pontoon ? 1 : What == EWhat::Rider ? 2 : What == EWhat::Rifleman || What == EWhat::Pioneer ? 3 : 4; };
		for (int Which = 0; Which < 4; ++Which)
		{
			// (those who stand nearest to where they go set out first, so that nobody drives through the man in front of him)
			std::vector<size_t> Mine;
			for (size_t K = 0; K < Army.Things.size(); ++K)
			{
				if (Rank(Army.Things[K].What) == Which)
				{
					Mine.push_back(K);
				}
			}
			auto Nearness = [&Army, Ahead, Right](size_t K) { return Army.Things[K].X * Ahead + Army.Things[K].Y * Right; };
			std::stable_sort(Mine.begin(), Mine.end(), [&Nearness](size_t A, size_t B) { return Nearness(A) > Nearness(B); });
			const int Abreast = Which == 3 ? 3 : Which == 2 ? 2 : 1;
			const double Step = Which == 0 ? 8.4 : Which == 1 ? 6.0 : Which == 2 ? 3.4 : 1.9, Wide = Which == 3 ? 1.15 : 1.7;
			for (size_t K = 0; K < Mine.size(); ++K)
			{
				const int Row = static_cast<int>(K) / Abreast, InRow = std::min(Abreast, static_cast<int>(Mine.size()) - Row * Abreast);
				Files[Mine[K]].Back = Back + Row * Step + 0.25 * Throw(static_cast<uint32_t>(K), 31u);
				Files[Mine[K]].Aside = (static_cast<int>(K) % Abreast - (InRow - 1) * 0.5) * Wide;
			}
			Back += Mine.empty() ? 0.0 : ((static_cast<int>(Mine.size()) + Abreast - 1) / Abreast) * Step;
		}
		for (size_t K = 0; K < Army.Things.size(); ++K)
		{
			Files[K].bGoes = Rank(Army.Things[K].What) < 4;
		}
		if (OutLong)
		{
			*OutLong = Back;
		}
		return Files;
	}

	/** How long a march over this much road takes to watch, in seconds. */
	inline double MarchLasts(double Long)
	{
		return std::min(std::max(1.1 + Long / 1500.0, 1.5), 4.0);
	}
	/**
	 * How far along its road a thing is, 0 to 1, at a share of the march's time, if it sets out Late (a share of the time that
	 * the column takes to pass, 0 for its head and 1 for its tail). All of them gather way, go and draw up alike, one after
	 * another; the first has halted before the last is in.
	 */
	constexpr double FallsInOver = 1.9; // see FallsIn
	constexpr double Straggle = 0.34; // of the march's time, from the first to halt to the last
	inline double GoneBy(double Time, double Late)
	{
		const double Own = std::min(std::max((Time - Straggle * std::min(std::max(Late, 0.0), 1.0)) / (1.0 - Straggle), 0.0), 1.0);
		// (off in the first fifth, steady, and drawn up over the last fifth)
		constexpr double Ends = 0.2, Fast = 1.0 / (1.0 - Ends);
		return Own < Ends ? 0.5 * Fast * Own * Own / Ends : Own > 1.0 - Ends ? 1.0 - 0.5 * Fast * (1.0 - Own) * (1.0 - Own) / Ends : Fast * (Own - 0.5 * Ends);
	}
	/**
	 * Whether an army falls into a column on a road: one of this many paces has its vehicles clear of each other only on a
	 * road about twice as long as itself. On a shorter one they go as they stand, all at once and wheeling round their flag,
	 * or each would drive through the next. (Both in the world's measure.)
	 */
	inline bool FallsIn(double Road, double Paces) { return Road > FallsInOver * Paces; }
	/**
	 * Whose place each of them takes beside the new flag, by its number: the first to come in drives on to the farthest place
	 * of its kind, so that those behind it have none to pass. Ahead and Right are the way the road comes in, in the measure
	 * of the army as it will stand.
	 */
	inline std::vector<size_t> Berths(const FArmy& Army, const std::vector<FFile>& Files, double Ahead, double Right)
	{
		std::vector<size_t> Takes(Army.Things.size());
		std::vector<bool> Done(Takes.size(), false);
		for (size_t K = 0; K < Takes.size(); ++K)
		{
			Takes[K] = K;
		}
		for (size_t K = 0; K < Takes.size(); ++K)
		{
			if (Done[K] || !Files[K].bGoes)
			{
				continue;
			}
			std::vector<size_t> Goers;
			for (size_t J = K; J < Takes.size(); ++J)
			{
				if (Army.Things[J].What == Army.Things[K].What)
				{
					Goers.push_back(J);
					Done[J] = true;
				}
			}
			std::vector<size_t> Places = Goers;
			std::stable_sort(Goers.begin(), Goers.end(), [&Files](size_t A, size_t B) { return Files[A].Back < Files[B].Back; });
			auto Depth = [&Army, Ahead, Right](size_t J) { return Army.Things[J].X * Ahead + Army.Things[J].Y * Right; };
			std::stable_sort(Places.begin(), Places.end(), [&Depth](size_t A, size_t B) { return Depth(A) > Depth(B); });
			for (size_t J = 0; J < Goers.size(); ++J)
			{
				Takes[Goers[J]] = Places[J];
			}
		}
		return Takes;
	}
	/** The flag goes with the head of the column, behind the first of it. */
	constexpr double FlagLate = 0.18;

	/** One thing on the march, in the world's measure: where it stood beside the old flag and stands beside the new one, and its file in the column. */
	struct FMarcher
	{
		double From[3] = { 0.0, 0.0, 0.0 }, To[3] = { 0.0, 0.0, 0.0 }; // from the foot of each flag
		double FromTurn = 0.0, ToTurn = 0.0; // the way it faced and will face (radians from the world's X toward its Y)
		double Late = 0.0, Aside = 0.0;
		bool bFile = true; // it goes in the column (FallsIn); else beside its flag all the way
		double Wheel = 0.0; // and then so far the whole army turns between the two flags (radians)
	};
	struct FStride
	{
		double At[3] = { 0.0, 0.0, 0.0 };
		double Turn = 0.0; // radians
		double Climb = 0.0; // how steeply the road rises under it, along its way
		bool bShown = true;
		double Pace = 0.0; // 0 standing to 1 at full speed, for its dust
	};
	inline double TurnTo(double From, double To, double Share)
	{
		const double Off = std::remainder(To - From, 6.283185307179586);
		return From + Off * Share;
	}
	/** Where it is at a share of the march's time. Grown is how much larger than life the troops are drawn just now (the places beside the flags and the files grow with them). */
	inline FStride Stride(const FMarcher& One, const FRoad& Road, double Time, double Grown)
	{
		const double Long = Road.Long();
		// (it falls in over the first of the road and falls out over the last, by as far as it stands from the flag)
		const double FallIn = std::min(0.42 * Long, 1.5 * Grown * std::hypot(One.From[0], One.From[1]) + 40.0);
		const double FallOut = std::min(0.42 * Long, 1.5 * Grown * std::hypot(One.To[0], One.To[1]) + 40.0);
		auto Place = [&](double Share, double* OutZ, bool* bOutWet)
		{
			const double Along = Share * Long;
			const std::array<double, 3> Spot = Road.Spot(Along, bOutWet);
			const std::array<double, 2> Way = Road.Way(Along, 30.0);
			const double In = 1.0 - Ease(0.0, FallIn, Along), Out = Ease(Long - FallOut, Long, Along), File = (1.0 - In) * (1.0 - Out) * One.Aside * Grown;
			if (!One.bFile)
			{
				const double Wheels = Ease(0.0, 1.0, Share), C = std::cos(One.Wheel * Wheels), S = std::sin(One.Wheel * Wheels);
				if (OutZ)
				{
					*OutZ = Spot[2] + Grown * (One.From[2] + (One.To[2] - One.From[2]) * Wheels);
				}
				return std::array<double, 2>{ Spot[0] + Grown * (C * One.From[0] - S * One.From[1]), Spot[1] + Grown * (S * One.From[0] + C * One.From[1]) };
			}
			if (OutZ)
			{
				*OutZ = Spot[2] + Grown * (In * One.From[2] + Out * One.To[2]);
			}
			return std::array<double, 2>{ Spot[0] + Grown * (In * One.From[0] + Out * One.To[0]) - Way[1] * File, Spot[1] + Grown * (In * One.From[1] + Out * One.To[1]) + Way[0] * File };
		};
		const double Late = One.bFile ? One.Late : 0.02 * One.Late;
		const double Share = GoneBy(Time, Late);
		FStride Now;
		bool bWet = false;
		const std::array<double, 2> Here = Place(Share, &Now.At[2], &bWet);
		Now.At[0] = Here[0];
		Now.At[1] = Here[1];
		Now.bShown = !bWet;
		// (it faces the way it goes: from a little behind it to a little ahead)
		const double Look = std::min(std::max(12.0 / std::max(Long, 1.0), 0.004), 0.1);
		double ZBehind = 0.0, ZAhead = 0.0;
		const std::array<double, 2> Behind = Place(std::max(Share - Look, 0.0), &ZBehind, nullptr), Ahead = Place(std::min(Share + Look, 1.0), &ZAhead, nullptr);
		const double GX = Ahead[0] - Behind[0], GY = Ahead[1] - Behind[1], Going = std::hypot(GX, GY);
		const double Heading = Going > 1e-6 ? std::atan2(GY, GX) : One.ToTurn;
		// (by the clock and not by the road: it sets off and draws up slowly, and turns while it does)
		const double Own = std::min(std::max((Time - Straggle * std::min(std::max(Late, 0.0), 1.0)) / (1.0 - Straggle), 0.0), 1.0);
		const double Leave = Ease(0.0, 0.24, Own), Halt = Ease(0.78, 1.0, Own);
		Now.Turn = One.bFile ? TurnTo(TurnTo(One.FromTurn, Heading, Leave), One.ToTurn, Halt) : One.FromTurn + One.Wheel * Ease(0.0, 1.0, Share) + std::remainder(One.ToTurn - One.FromTurn - One.Wheel, 6.283185307179586) * Halt;
		Now.Climb = Going > 1e-6 ? (ZAhead - ZBehind) / Going * Leave * (1.0 - Halt) : 0.0;
		Now.Pace = std::min(std::max((GoneBy(Time + 0.01, Late) - GoneBy(Time - 0.01, Late)) / 0.02 * (1.0 - Straggle) * 0.8, 0.0), 1.0);
		return Now;
	}

	/** How trodden the ground is at a place, 0 to 1: a ragged patch under the troops with tongues running out of it, never a disc. */
	inline double Trodden(const FArmy& Army, double X, double Y, uint32_t Seed)
	{
		const double Out = std::sqrt(X * X + Y * Y) / std::max(Army.Reach, 1.0);
		const double Ragged = 0.55 * Rolling(X + Seed % 97, Y, 3.4, Seed) + 0.45 * Rolling(X, Y + Seed % 89, 1.5, Seed + 5u);
		double Much = 0.62 * (1.0 - Ease(0.30, 1.02, Out + 0.95 * (Ragged - 0.5)));
		// (and more just where something stands)
		for (const FThing& Each : Army.Things)
		{
			const double Far = std::hypot(X - Each.X, Y - Each.Y) / (ReachOf(Each.What) * Each.Size + 0.7);
			if (Far < 1.0)
			{
				Much = std::max(Much, (0.72 - 0.30 * (1.0 - Ragged)) * (1.0 - Ease(0.35, 1.0, Far)));
			}
		}
		return std::min(Much, 0.78);
	}
	/** How wet that earth is, 0 dry to 1 mud. */
	inline double Mud(double X, double Y, uint32_t Seed)
	{
		return Ease(0.35, 0.75, Rolling(X, Y, 2.6, Seed + 11u));
	}

	/**
	 * The campaign's dirt on one thing's paint, at a point of its model (metres, Z up from the ground) that faces the sky by
	 * Up (-1 to 1): caked to the hull's shoulder with the ground's own mud, thinly dusted on what lies flat, and duller all
	 * over by as much as its own Seed says, so that no two of a company are equally dirty. Ink is linear light and is
	 * changed. A man has it on his legs, and his cloth is only duller.
	 */
	inline void Soil(EWhat What, double X, double Y, double Z, double Up, uint32_t Seed, float* Ink)
	{
		const bool bMan = What == EWhat::Rifleman || What == EWhat::Pioneer || What == EWhat::Rider;
		static const float Caked[3] = { 0.066f, 0.045f, 0.024f }, Dusty[3] = { 0.170f, 0.130f, 0.080f };
		const double Own = Throw(Seed, 71u);
		const double Blot = Rolling(X, Y + 0.7 * Z, bMan ? 0.5 : 1.1, Seed + 3u), Fine = Rolling(X + 0.5 * Z, Y, bMan ? 0.25 : 0.45, Seed + 9u);
		const float Dull = static_cast<float>(bMan ? 0.95 + 0.22 * Own : (1.02 + 0.28 * Own) * (0.80 + 0.36 * Fine));
		const float Dust = static_cast<float>(bMan ? 0.0 : (0.10 + 0.34 * Own) * Ease(0.35, 0.9, Up) * Ease(0.25, 0.8, Blot));
		const double High = bMan ? 0.45 : 0.75 + 0.45 * Own;
		const float Mud = static_cast<float>((bMan ? 0.45 : 0.86) * (1.0 - Ease(0.35 * High, 1.45 * High, Z + (Blot - 0.5) * (bMan ? 0.2 : 0.8))));
		for (int K = 0; K < 3; ++K)
		{
			Ink[K] *= Dull;
			Ink[K] += (Dusty[K] - Ink[K]) * Dust;
			Ink[K] += (Caked[K] * (0.75f + 0.5f * static_cast<float>(Fine)) - Ink[K]) * Mud;
		}
	}

	// ---- A model of fewer faces.

	struct FFew
	{
		std::vector<double> Points, Facings; // three to a point
		std::vector<uint8_t> Paints; // four to a point
		std::vector<int32_t> Triangles;
		size_t Num() const { return Points.size() / 3; }
	};

	/**
	 * The same model with every part smaller than Cell drawn together: its points are gathered into cubes of that size, each
	 * cube keeping the one place that lies best on all the faces that met in it, and what falls flat is left out. A tank of
	 * five thousand faces comes out at a few hundred, with its turret, gun, tracks and wheels where they were. Points and
	 * facings are three numbers each, paints four.
	 */
	inline FFew Thin(const std::vector<double>& Points, const std::vector<double>& Facings, const std::vector<uint8_t>& Paints, const std::vector<int32_t>& Triangles, double Cell)
	{
		struct FCube
		{
			double A[6] = { 0, 0, 0, 0, 0, 0 }, B[3] = { 0, 0, 0 }; // the faces that met here: the sum of N N', and of N (N.P)
			double Sum[3] = { 0, 0, 0 }, Heft = 0.0;
			double At[3] = { 0, 0, 0 };
		};
		const size_t Count = Points.size() / 3;
		std::unordered_map<uint64_t, int32_t> Named;
		std::vector<FCube> Cubes;
		std::vector<int32_t> Of(Count, -1);
		for (size_t K = 0; K < Count; ++K)
		{
			uint64_t Key = 0;
			for (int D = 0; D < 3; ++D)
			{
				// (the cubes are laid about the middle line, so that a model that is the same on both sides stays so)
				const double Step = Points[K * 3 + D] / Cell + (D == 2 ? 0.0 : 0.5);
				Key = Key * 2097152ull + static_cast<uint64_t>(static_cast<int64_t>(std::floor(Step)) + 1048576);
			}
			const auto Found = Named.emplace(Key, static_cast<int32_t>(Cubes.size()));
			if (Found.second)
			{
				Cubes.emplace_back();
			}
			Of[K] = Found.first->second;
		}
		auto P = [&Points](int32_t K, int D) { return Points[static_cast<size_t>(K) * 3 + D]; };
		std::vector<double> Area(Triangles.size() / 3, 0.0);
		for (size_t T = 0; T + 2 < Triangles.size(); T += 3)
		{
			const int32_t I = Triangles[T], J = Triangles[T + 1], K = Triangles[T + 2];
			const double U[3] = { P(J, 0) - P(I, 0), P(J, 1) - P(I, 1), P(J, 2) - P(I, 2) }, V[3] = { P(K, 0) - P(I, 0), P(K, 1) - P(I, 1), P(K, 2) - P(I, 2) };
			double N[3] = { U[1] * V[2] - U[2] * V[1], U[2] * V[0] - U[0] * V[2], U[0] * V[1] - U[1] * V[0] };
			const double Long = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
			if (Long < 1e-12)
			{
				continue;
			}
			Area[T / 3] = Long * 0.5;
			for (double& Each : N)
			{
				Each /= Long;
			}
			const double Flat = N[0] * P(I, 0) + N[1] * P(I, 1) + N[2] * P(I, 2);
			for (const int32_t Corner : { I, J, K })
			{
				FCube& C = Cubes[Of[Corner]];
				const double W = Long * 0.5;
				C.A[0] += W * N[0] * N[0];
				C.A[1] += W * N[0] * N[1];
				C.A[2] += W * N[0] * N[2];
				C.A[3] += W * N[1] * N[1];
				C.A[4] += W * N[1] * N[2];
				C.A[5] += W * N[2] * N[2];
				for (int D = 0; D < 3; ++D)
				{
					C.B[D] += W * N[D] * Flat;
					C.Sum[D] += W * P(Corner, D);
				}
				C.Heft += W;
			}
		}
		for (FCube& C : Cubes)
		{
			if (C.Heft <= 0.0)
			{
				continue;
			}
			// (held a little to the middle of its points, so that a flat place does not run off along itself)
			const double Mean[3] = { C.Sum[0] / C.Heft, C.Sum[1] / C.Heft, C.Sum[2] / C.Heft }, Hold = 0.06 * C.Heft;
			const double A = C.A[0] + Hold, B = C.A[1], D = C.A[2], E = C.A[3] + Hold, F = C.A[4], G = C.A[5] + Hold;
			const double R[3] = { C.B[0] + Hold * Mean[0], C.B[1] + Hold * Mean[1], C.B[2] + Hold * Mean[2] };
			const double Whole = A * (E * G - F * F) - B * (B * G - F * D) + D * (B * F - E * D);
			for (int K = 0; K < 3; ++K)
			{
				C.At[K] = Mean[K];
			}
			if (std::fabs(Whole) > 1e-18)
			{
				const double X = (R[0] * (E * G - F * F) - B * (R[1] * G - F * R[2]) + D * (R[1] * F - E * R[2])) / Whole;
				const double Y = (A * (R[1] * G - R[2] * F) - R[0] * (B * G - F * D) + D * (B * R[2] - R[1] * D)) / Whole;
				const double Z = (A * (E * R[2] - F * R[1]) - B * (B * R[2] - R[1] * D) + R[0] * (B * F - E * D)) / Whole;
				const double Solved[3] = { X, Y, Z };
				for (int K = 0; K < 3; ++K)
				{
					C.At[K] = Mean[K] + std::min(std::max(Solved[K] - Mean[K], -0.7 * Cell), 0.7 * Cell);
				}
			}
		}
		// Each cube's point is given once for each way its faces look and each finish of its paint, so that an edge stays an edge.
		FFew Few;
		std::map<std::array<int32_t, 2>, int32_t> Laid;
		std::vector<double> Heft;
		std::vector<std::array<double, 4>> Ink;
		std::map<std::array<int32_t, 3>, bool> Had;
		for (size_t T = 0; T + 2 < Triangles.size(); T += 3)
		{
			const int32_t Corner[3] = { Triangles[T], Triangles[T + 1], Triangles[T + 2] };
			std::array<int32_t, 3> Key = { Of[Corner[0]], Of[Corner[1]], Of[Corner[2]] };
			if (Key[0] == Key[1] || Key[1] == Key[2] || Key[2] == Key[0] || Area[T / 3] <= 0.0)
			{
				continue;
			}
			// (the same three cubes the same way round are one face)
			while (Key[0] > Key[1] || Key[0] > Key[2])
			{
				Key = { Key[1], Key[2], Key[0] };
			}
			const bool bFirst = Had.emplace(Key, true).second;
			// the way the new face looks, by the points it now has
			const FCube &C0 = Cubes[Of[Corner[0]]], &C1 = Cubes[Of[Corner[1]]], &C2 = Cubes[Of[Corner[2]]];
			const double U[3] = { C1.At[0] - C0.At[0], C1.At[1] - C0.At[1], C1.At[2] - C0.At[2] }, V[3] = { C2.At[0] - C0.At[0], C2.At[1] - C0.At[1], C2.At[2] - C0.At[2] };
			double N[3] = { U[1] * V[2] - U[2] * V[1], U[2] * V[0] - U[0] * V[2], U[0] * V[1] - U[1] * V[0] };
			const double Long = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
			if (Long < 1e-9)
			{
				continue;
			}
			// (which side of it is its outside is told by the model's own facings, whichever way round its corners are written)
			double Told = 0.0;
			for (int K = 0; K < 3; ++K)
			{
				for (int D = 0; D < 3; ++D)
				{
					Told += N[D] * Facings[static_cast<size_t>(Corner[K]) * 3 + D];
				}
			}
			if (Told < 0.0)
			{
				N[0] = -N[0];
				N[1] = -N[1];
				N[2] = -N[2];
			}
			int Side = 0;
			for (int D = 1; D < 3; ++D)
			{
				Side = std::fabs(N[D]) > std::fabs(N[Side]) ? D : Side;
			}
			const int Look = Side * 2 + (N[Side] > 0.0 ? 1 : 0);
			int32_t Mine[3];
			for (int K = 0; K < 3; ++K)
			{
				const int32_t Was = Corner[K];
				const auto Found = Laid.emplace(std::array<int32_t, 2>{ Of[Was], Look }, static_cast<int32_t>(Few.Num()));
				Mine[K] = Found.first->second;
				if (Found.second)
				{
					const FCube& C = Cubes[Of[Was]];
					Few.Points.insert(Few.Points.end(), { C.At[0], C.At[1], C.At[2] });
					Few.Facings.insert(Few.Facings.end(), { 0.0, 0.0, 0.0 });
					Heft.push_back(0.0);
					Ink.push_back({ 0.0, 0.0, 0.0, 0.0 });
				}
				// (its facing from the new faces, its paint from all the old ones, by how large each is)
				for (int D = 0; D < 3; ++D)
				{
					Few.Facings[static_cast<size_t>(Mine[K]) * 3 + D] += N[D];
				}
				Heft[Mine[K]] += Area[T / 3];
				for (int D = 0; D < 4; ++D)
				{
					Ink[Mine[K]][D] += Area[T / 3] * Paints[static_cast<size_t>(Was) * 4 + D];
				}
			}
			if (bFirst)
			{
				Few.Triangles.insert(Few.Triangles.end(), { Mine[0], Mine[1], Mine[2] });
			}
		}
		Few.Paints.resize(Few.Num() * 4, 255);
		for (size_t K = 0; K < Few.Num(); ++K)
		{
			const double Long = std::sqrt(Few.Facings[K * 3] * Few.Facings[K * 3] + Few.Facings[K * 3 + 1] * Few.Facings[K * 3 + 1] + Few.Facings[K * 3 + 2] * Few.Facings[K * 3 + 2]) + 1e-12;
			for (int D = 0; D < 3; ++D)
			{
				Few.Facings[K * 3 + D] /= Long;
			}
			for (int D = 0; D < 4; ++D)
			{
				Few.Paints[K * 4 + D] = static_cast<uint8_t>(std::min(255.0, std::max(0.0, Ink[K][D] / std::max(Heft[K], 1e-12) + 0.5)));
			}
		}
		return Few;
	}
}
