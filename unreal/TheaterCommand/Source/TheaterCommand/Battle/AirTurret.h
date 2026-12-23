#pragma once

#include "Effects/TheaterFxCore.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

/**
 * Guns and turrets that follow their fire (release 2, the Battle rules card's row "flyGunsTurn"; AIR-SCENE.md item 115).
 * Plain C++, so that the cloud test (Tools/air_show/air_turret_test.cpp) reads the same files by the same law as the game.
 *
 * With "flyGunTrue" a gunner's tracers leave his own gun, but the gun drawn never moved: a top turret firing aft was drawn
 * with its barrels ahead. The modeller's files name every turret and hand gun as a part made to move: "turret.N" (its dome,
 * its gunner: turned about its axis), "turret.N.guns" (its child: its guns, lifted about theirs), "flexgun.N" (a gun on a
 * free mounting, with its gunner's arms: about its breech). Each point of the near shape names its part (near.part), and
 * the sockets "turret.N" are the muzzles, each on the part that carries it.
 * Everything here is in the file's own frame: metres, x forward, y to the right, z up; angles in degrees, 0 as modelled.
 * Looks only: nothing the battle counts reads it.
 */
namespace AirTurret
{
	using Vec = TheaterFx::Vec;

	/** One gun position of an aircraft: a turret with its guns, or a gun alone. */
	struct Mount
	{
		std::string Name;             // the part's: "turret.2", "flexgun.4"
		int Base = -1, Guns = -1;     // the parts' numbers: what trains only (none for a gun alone), and what trains and lifts
		Vec Pivot;                    // both turn about it
		Vec TrainAxis, LiftAxis;      // plus trains it to the right (seen from above); plus lifts its guns
		double TrainLo = 0.0, TrainHi = 0.0, LiftLo = 0.0, LiftHi = 0.0; // (from as modelled; the file's lifts are heights over level)
		bool bRound = false;          // it trains all the way round
		bool bShut = false;           // only what is ahead of its mount turns (Clear)
		Vec Rest;                     // the way its guns point as modelled
		std::vector<Vec> Muzzles;     // its sockets as modelled
		Vec Middle;                   // and their middle, by which the show's mount is known (MountAt)
		/** The lifts its guns may have at each ClearStep of train from TrainLo on, so that no muzzle goes into her own fuselage
		 * (Clear); empty: LiftLo to LiftHi everywhere. */
		std::vector<double> Low, High;
		bool Free() const { return Base < 0; }
	};

	struct File
	{
		std::vector<Mount> Mounts;
		std::vector<int> Part;        // each near point's part, in the order its points are brought in
	};

	/** A model file's gun positions; none for a file without parts, or whose turrets are not as described above. */
	File Read(const std::string& FileText);

	/** Whose each triangle is (three corners each; a point past the file's own, a marking, is the aircraft's): -1 the
	 * aircraft's, else its mount's number times two, plus one when it lifts with the guns. A triangle with corners in two
	 * parts stays the aircraft's, so that nothing is torn. */
	std::vector<int> Whose(const File& Of, const std::vector<int>& Triangles);

	/** Degrees of train between two entries of Mount's Low and High. */
	constexpr double ClearStep = 5.0;
	/** Holds every mount's travel to what is clear of her own fuselage, as the cams of a real turret held its guns off its own
	 * aircraft: the files' limits alone let a B-17's chin guns, trained aft and level, or a tail turret's hard over, into the
	 * hull. Points: the near shape's, in the file's frame, in its order; Triangles: the shape's, three corners each. At each
	 * train, the lifts about the modelled one whose muzzles are not boxed in by her skin, and with which a hand gun's breech and
	 * its gunner's forearms, inside her at rest, do not come out through her side; and only the trains that can be reached
	 * from rest that way. A gun that could then hardly turn turns at its mount alone (bShut): the points behind it are no
	 * longer its part. So Clear comes before Whose. */
	void Clear(File& Of, const std::vector<Vec>& Points, const std::vector<int>& Triangles);

	/** The free guns' travel, which the files leave open: as far as a standing man swings a gun on a post and his arms, which
	 * are modelled to the gun, still reach it. Judgment. */
	constexpr double FreeTrain = 75.0, FreeDown = -45.0, FreeUp = 60.0;
	/** One shut in to less than this many degrees in all has this many each way, turning at its mount (a B-17's tail guns had
	 * about 30: from memory). */
	constexpr double ShutTrain = 30.0;
	/** Degrees a second, as the show's gunners lay (AirShow's LayGun): a power turret, a gun by hand. */
	constexpr double TurretSpeed = 40.0, HandSpeed = 50.0;
	/** Seconds a gunner stays as he was after his last sight of a fighter, before he goes back to rest. */
	constexpr double RestAfter = 1.5;
	/** Degrees an angle must have moved for the piece to be drawn again. */
	constexpr double DrawnStep = 0.25;

	struct Angles
	{
		double Train = 0.0, Lift = 0.0;
	};

	/** The lifts a mount may have at Train (between two entries, between theirs). */
	void LiftsAt(const Mount& M, double Train, double& Lo, double& Hi);
	/** The angles that lay a mount's guns along Way, or as near as its travel allows. Now: where it is trained (kept when Way
	 * is straight up or down). */
	Angles Aim(const Mount& M, const Vec& Way, double Now = 0.0);
	/** Where a point of it is with the mount so laid (bGuns: it lifts too), and which way its guns point then. */
	Vec Turned(const Mount& M, const Angles& At, const Vec& Point, bool bGuns);
	Vec WayOf(const Mount& M, const Angles& At);

	/** How a mount stands, and as it was last drawn. */
	struct Laid
	{
		Angles Is, Drawn;
		double Idle = 1e9;            // seconds since he had a line
		bool bSeen = false;           // it has been stepped since it came near
		/** Moved more than DrawnStep since it was drawn, or a last little way home. */
		bool Due() const;
	};
	/** A step of Dt air seconds: toward Way (null: no line this frame) at the speed its gunner lays, held RestAfter, then back
	 * to rest at the same speed. The first step after it comes near, or one of over half a second, stands it there at once. */
	void Step(Laid& L, const Mount& M, const Vec* Way, double Dt);

	/** Which of her mounts has its guns at At (the show's own frame: metres from the middle of her box, X forward, Y right, Z
	 * up), Middle that middle in the file, Fit her size over the file's: the nearest, within 0.4 m; -1 none. */
	int MountAt(const File& Of, const Vec& At, const Vec& Middle, double Fit);

	// The law's own workings, here and not in AirTurret.cpp so that the show (AirShow.cpp), which keeps every gun's stand by the
	// same law the scene draws it by, needs no other file beside it.
	namespace Workings
	{
		constexpr double TurretRad = 3.14159265358979323846 / 180.0;

		inline Vec About(const Vec& Axis, double Degrees, const Vec& V)
		{
			const double C = std::cos(Degrees * TurretRad), S = std::sin(Degrees * TurretRad);
			return V * C + Axis.Cross(V) * S + Axis * (Axis.Dot(V) * (1.0 - C));
		}

		inline double Within(double V, double Lo, double Hi)
		{
			return std::min(std::max(V, Lo), Hi);
		}

		/** The same bearing, more than -180 and at most 180. */
		inline double Wrapped(double Degrees)
		{
			const double Round = std::fmod(Degrees, 360.0);
			return Round > 180.0 ? Round - 360.0 : Round <= -180.0 ? Round + 360.0 : Round;
		}

		inline double RiseOf(const Vec& Way)
		{
			return std::atan2(Way.Z, std::hypot(Way.X, Way.Y)) / TurretRad;
		}

		inline double BearingOf(const Vec& Way)
		{
			return std::atan2(Way.Y, Way.X) / TurretRad;
		}
	}

	using namespace Workings;

	/** A hand gun her file shuts in: the lowest it can be laid stands more than HeldInDeg over level across more than half of
	 * its train. A Kate's, a Val's (the older files' and the finer ones'), a Stuka's and a Pe-2's rear gun, under canopies modelled closed where their gunners flew
	 * with them slid open: laid by its travel such a gun could not be brought down to a fighter coming in level or from
	 * below, and its gunner would sit silent through most passes. The show gives it no law (AirShow.cpp, MountsOf): he
	 * fires as he does with the row "flyGunsTurn" off and his gun is drawn as modelled, until the file opens his canopy.
	 * A gun on her back that her own hull keeps from firing down, an He 111's, is not one (a third of its train at most). */
	constexpr double HeldInDeg = 10.0;
	inline bool HeldIn(const Mount& M)
	{
		if (!M.Free() || M.Low.empty()) return false;
		const double Rest = RiseOf(M.Rest);
		size_t Over = 0;
		for (const double Low : M.Low) Over += Rest + Low > HeldInDeg ? 1 : 0;
		return 2 * Over > M.Low.size();
	}

	inline void LiftsAt(const Mount& M, double Train, double& Lo, double& Hi)
	{
		Lo = M.LiftLo;
		Hi = M.LiftHi;
		if (M.Low.empty() || M.Low.size() != M.High.size()) return;
		const double Place = Within((Train - M.TrainLo) / ClearStep, 0.0, static_cast<double>(M.Low.size() - 1));
		const size_t A = static_cast<size_t>(Place), B = std::min(A + 1, M.Low.size() - 1);
		const double Share = Place - static_cast<double>(A);
		Lo = M.Low[A] + (M.Low[B] - M.Low[A]) * Share;
		Hi = M.High[A] + (M.High[B] - M.High[A]) * Share;
	}

	inline Angles Aim(const Mount& M, const Vec& Way, double Now)
	{
		Angles Out;
		const Vec Along = Way.Unit(M.Rest);
		const double Bearing = std::hypot(Along.X, Along.Y) < 0.02 ? Now : Wrapped(BearingOf(Along) - BearingOf(M.Rest));
		Out.Train = M.bRound ? Bearing : Within(Bearing, M.TrainLo, M.TrainHi);
		double Lo = 0.0, Hi = 0.0;
		LiftsAt(M, Out.Train, Lo, Hi);
		Out.Lift = Within(RiseOf(Along) - RiseOf(M.Rest), Lo, Hi);
		return Out;
	}

	inline Vec Turned(const Mount& M, const Angles& At, const Vec& Point, bool bGuns)
	{
		const Vec From = Point - M.Pivot;
		return M.Pivot + About(M.TrainAxis, At.Train, bGuns ? About(M.LiftAxis, At.Lift, From) : From);
	}

	inline Vec WayOf(const Mount& M, const Angles& At)
	{
		return About(M.TrainAxis, At.Train, About(M.LiftAxis, At.Lift, M.Rest));
	}

	inline bool Laid::Due() const
	{
		const double Off = std::max(std::fabs(Wrapped(Is.Train - Drawn.Train)), std::fabs(Is.Lift - Drawn.Lift));
		const bool bHome = Is.Train == 0.0 && Is.Lift == 0.0;
		return Off > DrawnStep || (bHome && Off > 0.0);
	}

	inline void Step(Laid& L, const Mount& M, const Vec* Way, double Dt)
	{
		L.Idle = Way ? 0.0 : L.Idle + std::max(0.0, Dt);
		const bool bAtOnce = !L.bSeen || Dt > 0.5 || Dt < 0.0;
		L.bSeen = true;
		if (!Way && L.Idle <= RestAfter && !bAtOnce) return;
		const Angles To = Way ? Aim(M, *Way, L.Is.Train) : Angles();
		if (bAtOnce) { L.Is = To; return; }
		const double Most = (M.Free() ? HandSpeed : TurretSpeed) * Dt;
		// (one that turns all the way round goes the short way; one that cannot, back through the way it came. It is the line that
		// is laid no faster: with the guns well up or down a turret trains farther for the same swing of it)
		const double Rise = std::min(std::fabs(RiseOf(M.Rest) + L.Is.Lift), 75.0);
		const double Round = M.bRound ? Wrapped(To.Train - L.Is.Train) : To.Train - L.Is.Train, Up = To.Lift - L.Is.Lift;
		const double Swing = std::hypot(Round * std::cos(Rise * TurretRad), Up);
		if (Swing <= Most) { L.Is = To; return; }
		// (and clear of her own skin on the way there: where the next of its train needs its guns higher, or lower, they go there
		// first and it trains on as they come clear, all at the one speed)
		const Angles Was = L.Is;
		auto Moved = [&](double Share, double& Train, double& Lift)
		{
			double Lo = 0.0, Hi = 0.0;
			Train = Was.Train + Round * (Most / Swing) * Share;
			if (M.bRound) Train = Wrapped(Train);
			LiftsAt(M, Train, Lo, Hi);
			Lift = Within(Was.Lift + Up * (Most / Swing), Lo, Hi);
		};
		double Train = Was.Train, Lift = Was.Lift;
		Moved(1.0, Train, Lift);
		const double Needs = Lift;
		for (double Share = 1.0; std::hypot(Round * (Most / Swing) * Share * std::cos(Rise * TurretRad), Lift - Was.Lift) > Most * 1.0001; )
		{
			Share = Share > 0.03 ? 0.5 * Share : 0.0;
			Moved(Share, Train, Lift);
			if (Share > 0.0) continue;
			double Lo = 0.0, Hi = 0.0;
			LiftsAt(M, Was.Train, Lo, Hi);
			Lift = Within(Was.Lift + Within(Needs - Was.Lift, -Most, Most), Lo, Hi);
			break;
		}
		L.Is.Train = Train;
		L.Is.Lift = Lift;
	}
}
