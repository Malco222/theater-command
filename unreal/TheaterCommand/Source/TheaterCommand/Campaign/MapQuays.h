#pragma once

#include <algorithm>
#include <cmath>
#include <type_traits>
#include <vector>

/**
 * ---- (release 2, tc.Map.TrueQuays; the fault M4 of the MacBook Air's pictures of 25 December 2026, its second half)
 *
 * WHERE A PORT'S QUAY LIES, AND WHICH WAY IT FACES. The quay was put where the shortest way from the town's middle meets the
 * water, and faced along that way. A shore seldom runs square to it: on a slanting beach, in a narrow bay or on a point, the
 * two ships alongside lay across the sand, and beyond Europe, where a town is built on the coarse sheet of heights, the
 * whole harbour stood off the shore the eye sees. Now the quay is laid along its shore, facing the open water, at the
 * nearest place to the town where both ships float and the sheds stand on land. Where the old place was right nothing
 * moves, and a ship that has water nowhere is not built.
 *
 * In the map's own units (x east, y south; a bearing is in degrees, 0 north, 90 east), in plain C++ with no engine, so that
 * it is built and checked alone (Tools/true_quays/run.sh). Whoever asks says where there is water.
 */
namespace TheaterMapQuays
{
	constexpr double Pi = 3.14159265358979323846;
	/**
	 * The harbour as FMiniatureMesh::Township builds it, by the unit its town's houses are built to (Size: about two of the
	 * map's): its two ships, how far along the quay from its middle and how far out, their length and half their beam.
	 */
	constexpr double ShipAlong[2] = { -1.05, 1.15 }, ShipOut = 0.72, ShipLong = 1.9, ShipHalfBeam = 0.19;
	/** What a hull keeps clear of the sand on every side. */
	constexpr double ShipRoom = 0.05;

	struct FQuay
	{
		double X = 0.0, Y = 0.0, Bearing = 0.0;
		bool bFloats[2] = { true, true };
		int Afloat() const { return (bFloats[0] ? 1 : 0) + (bFloats[1] ? 1 : 0); }
	};

	/** A place of the harbour: so far along the quay, and so far out from it, by Size. */
	struct FFrame
	{
		double X, Y, OutX, OutY, AlongX, AlongY;
		FFrame(double AtX, double AtY, double Bearing, double Size)
			: X(AtX), Y(AtY), OutX(Size * std::sin(Bearing * Pi / 180.0)), OutY(-Size * std::cos(Bearing * Pi / 180.0)), AlongX(-OutY), AlongY(OutX)
		{
		}
		template <typename FWet>
		bool Wet(double Along, double Out, FWet&& IsWet) const
		{
			return IsWet(X + AlongX * Along + OutX * Out, Y + AlongY * Along + OutY * Out);
		}
	};

	/** Whether a ship of the quay floats: water under every part of her and a little round her. */
	template <typename FWet>
	bool Floats(const FFrame& Frame, int Ship, FWet&& IsWet)
	{
		// (her ends first: they are what lies on a beach)
		for (const double Part : { -1.0, 1.0, -0.5, 0.5, 0.0 })
		{
			for (const double Side : { -1.0, 1.0 })
			{
				if (!Frame.Wet(ShipAlong[Ship] + Part * (0.5 * ShipLong + ShipRoom), ShipOut + Side * (ShipHalfBeam + ShipRoom), IsWet))
				{
					return false;
				}
			}
		}
		return true;
	}

	/** How much of what stands behind the quay's edge stands on land, 0 to 1: the quay's back, its two sheds and the lighthouse. */
	template <typename FWet>
	double Ashore(const FFrame& Frame, FWet&& IsWet)
	{
		int Dry = 0, Asked = 0;
		for (const double Along : { -1.4, -0.4, 0.5, 1.0 })
		{
			for (const double Out : { -0.55, -1.15 })
			{
				++Asked;
				Dry += Frame.Wet(Along, Out, IsWet) ? 0 : 1;
			}
		}
		++Asked;
		Dry += Frame.Wet(2.05, -0.25, IsWet) ? 0 : 1;
		return static_cast<double>(Dry) / Asked;
	}

	/** Whether the water before the quay goes on: no pond, and no river's mouth. */
	template <typename FWet>
	bool Open(const FFrame& Frame, FWet&& IsWet)
	{
		return Frame.Wet(0.0, 1.5, IsWet) && Frame.Wet(0.0, 2.2, IsWet) && Frame.Wet(0.0, 3.0, IsWet);
	}

	/** Which way the open water lies from a place on a shore: away from the land round it. */
	template <typename FWet>
	double Seaward(double X, double Y, double Else, double Size, FWet&& IsWet)
	{
		double East = 0.0, South = 0.0;
		for (const double Reach : { 0.6 * Size, 1.2 * Size, 2.0 * Size })
		{
			for (int Step = 0; Step < 24; ++Step)
			{
				const double Turn = Step * Pi / 12.0, Dx = std::cos(Turn), Dy = std::sin(Turn);
				if (IsWet(X + Dx * Reach, Y + Dy * Reach))
				{
					East += Dx;
					South += Dy;
				}
			}
		}
		return East * East + South * South < 4.0 ? Else : std::atan2(East, -South) * 180.0 / Pi;
	}

	/**
	 * The land's edge round one town. A continent's outline has some ten thousand sides, and whether a spot lies inside is
	 * told by those level with it and east of it: the few round the town and beyond are taken out once, for all its spots.
	 */
	class FNearCoast
	{
	public:
		FNearCoast(double AtX, double AtY, double Reach) : West(AtX - Reach), North(AtY - Reach), South(AtY + Reach) {}
		/** One land's outline, Count points, each with its X and Y. */
		template <typename FPoints>
		void Add(const FPoints& Ring, int Count)
		{
			const size_t First = Sides.size();
			for (int At = 0, Last = Count - 1; At < Count; Last = At++)
			{
				const auto& A = Ring[At];
				const auto& B = Ring[Last];
				if ((A.Y > B.Y ? A.Y : B.Y) >= North && (A.Y < B.Y ? A.Y : B.Y) <= South && (A.X > B.X ? A.X : B.X) >= West)
				{
					Sides.push_back(FSide{ A.X, A.Y, B.X, B.Y });
				}
			}
			if (Sides.size() > First)
			{
				Ends.push_back(Sides.size());
			}
		}
		bool Holds(double X, double Y) const
		{
			size_t At = 0;
			for (const size_t End : Ends)
			{
				bool bIn = false;
				for (; At < End; ++At)
				{
					const FSide& Side = Sides[At];
					if ((Side.AY > Y) != (Side.BY > Y) && X < (Side.BX - Side.AX) * (Y - Side.AY) / (Side.BY - Side.AY) + Side.AX)
					{
						bIn = !bIn;
					}
				}
				if (bIn)
				{
					return true;
				}
			}
			return false;
		}

	private:
		struct FSide
		{
			double AX, AY, BX, BY;
		};
		double West, North, South;
		std::vector<FSide> Sides;
		std::vector<size_t> Ends; // (where each land's sides end)
	};

	/**
	 * The water round one town, each spot asked for once: finding a berth looks at the same beach again and again, and on the
	 * whole world a spot costs a walk round a province. A spot is good for the quarter of a unit round it.
	 */
	template <typename FWet>
	class TShoreMemory
	{
	public:
		TShoreMemory(double AtX, double AtY, double Reach, FWet& Asked)
			: LowX(AtX - Reach), LowY(AtY - Reach), Side(static_cast<int>(2.0 * Reach / Pitch) + 2), Known(static_cast<size_t>(Side) * static_cast<size_t>(Side), 0), IsWet(Asked)
		{
		}
		bool operator()(double X, double Y)
		{
			const int I = static_cast<int>((X - LowX) / Pitch + 0.5), J = static_cast<int>((Y - LowY) / Pitch + 0.5);
			if (I < 0 || J < 0 || I >= Side || J >= Side)
			{
				return IsWet(X, Y);
			}
			unsigned char& Spot = Known[static_cast<size_t>(J) * static_cast<size_t>(Side) + static_cast<size_t>(I)];
			if (Spot == 0)
			{
				Spot = IsWet(LowX + I * Pitch, LowY + J * Pitch) ? 2 : 1;
			}
			return Spot == 2;
		}

	private:
		static constexpr double Pitch = 0.25;
		double LowX, LowY;
		int Side;
		std::vector<unsigned char> Known; // (0 not asked yet, 1 land, 2 water)
		FWet& IsWet;
	};

	/**
	 * The quay of a port whose town's middle is MiddleX, MiddleY. Was: where it stands and faces by the old rule, if it had
	 * one (bWas). Reach: how far from the middle a shore is looked for; Size: what the town's houses are built to. True with Now filled where the port has a quay.
	 */
	template <typename FWet>
	bool Seat(double MiddleX, double MiddleY, double Reach, double Size, bool bWas, const FQuay& Was, FWet&& IsWet, FQuay& Now)
	{
		constexpr double Enough = 0.75; // (so much of the quay's back on land will do: a pier's sheds may stand on piles)
		if (bWas)
		{
			const FFrame Old(Was.X, Was.Y, Was.Bearing, Size);
			if (Floats(Old, 0, IsWet) && Floats(Old, 1, IsWet) && Ashore(Old, IsWet) >= Enough)
			{
				Now = Was;
				Now.bFloats[0] = Now.bFloats[1] = true;
				return true;
			}
		}
		TShoreMemory<std::remove_reference_t<FWet>> Near(MiddleX, MiddleY, Reach + 5.0, IsWet);
		// The shore all round the town, the nearest first.
		struct FShore
		{
			double Off, X, Y, Bearing;
		};
		std::vector<FShore> Shores;
		double Nearest = Reach;
		for (int Step = 0; Step < 36; ++Step)
		{
			const double Bearing = Step * 10.0;
			const FFrame Ray(MiddleX, MiddleY, Bearing, 1.0);
			for (double Off = 1.5; Off < std::min(Nearest + 4.0, Reach); Off += 0.5)
			{
				if (!Ray.Wet(0.0, Off, Near))
				{
					continue;
				}
				if (Off <= 2.5 || !Ray.Wet(0.0, Off + 3.0, Near))
				{
					continue; // (a river's mouth or a pond: the sea may lie behind it)
				}
				double Dry = Off - 0.5, Wet = Off;
				for (int Halved = 0; Halved < 2; ++Halved)
				{
					const double Half = 0.5 * (Dry + Wet);
					(Ray.Wet(0.0, Half, IsWet) ? Wet : Dry) = Half;
				}
				Nearest = std::min(Nearest, Off);
				Shores.push_back(FShore{ Off, MiddleX + Ray.OutX * Dry, MiddleY + Ray.OutY * Dry, Bearing });
				break;
			}
		}
		std::sort(Shores.begin(), Shores.end(), [](const FShore& A, const FShore& B) { return A.Off < B.Off || (A.Off == B.Off && A.Bearing < B.Bearing); });
		// Each shore is tried facing straight out to sea first. Where that gives no berth for both ships, turned as well.
		constexpr double Whole = 6.0 + 6.0 * Enough + Enough;
		double Best = -1.0;
		for (int Round = 0; Round < 2 && Best < Whole; ++Round)
		{
			for (const FShore& Shore : Shores)
			{
				if (Whole + 1.25 - 0.4 * (Shore.Off - Nearest) <= Best)
				{
					break; // (those left are farther from the town than what is found is worth)
				}
				const double Faces = Seaward(Shore.X, Shore.Y, Shore.Bearing, Size, Near);
				for (const double Turned : { 0.0, 12.0, -12.0, 26.0, -26.0, 42.0, -42.0 })
				{
					if ((Round == 0) != (Turned == 0.0))
					{
						continue;
					}
					for (const double Pushed : { 0.0, 0.2, 0.4 })
					{
						const FFrame Ray(Shore.X, Shore.Y, Faces + Turned, Size);
						FQuay Try;
						Try.X = Shore.X + Ray.OutX * Pushed;
						Try.Y = Shore.Y + Ray.OutY * Pushed;
						Try.Bearing = Faces + Turned;
						const FFrame Frame(Try.X, Try.Y, Try.Bearing, Size);
						// (a ship more is worth a longer way round the bay; ground under the sheds is worth more still; and of
						// two shores as good the old one stays the port's)
						const double Gone = bWas ? std::hypot(Try.X - Was.X, Try.Y - Was.Y) : 0.0;
						auto Worth = [&](int Ships, double Land)
						{
							return 3.0 * Ships + 6.0 * std::min(Land, Enough) + Land - 0.4 * (Shore.Off - Nearest) - 0.08 * Gone - 0.01 * std::fabs(Turned) - 0.2 * Pushed;
						};
						if (Worth(2, 1.0) + 1.0 <= Best)
						{
							continue; // (it could not be better than what is found)
						}
						for (int Ship = 0; Ship < 2; ++Ship)
						{
							Try.bFloats[Ship] = Floats(Frame, Ship, Near) && Floats(Frame, Ship, IsWet);
						}
						const double Has = Worth(Try.Afloat(), Ashore(Frame, Near)) + (Open(Frame, Near) ? 1.0 : 0.0);
						if (Has > Best)
						{
							Best = Has;
							Now = Try;
						}
					}
				}
			}
		}
		if (Best < 0.0)
		{
			return false;
		}
		// (a hull that clears the sand by less than the memory's own measure was passed over above)
		const FFrame Laid(Now.X, Now.Y, Now.Bearing, Size);
		for (int Ship = 0; Ship < 2; ++Ship)
		{
			Now.bFloats[Ship] = Now.bFloats[Ship] || Floats(Laid, Ship, IsWet);
		}
		return true;
	}
}
