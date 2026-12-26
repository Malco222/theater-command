#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

/**
 * A finer ship's light guns that turn and lift (release 2, 25 December 2026; the owner: "how about the machine gun fire
 * from the ships"). Until then her Oerlikons, Bofors and their kin stood as the model's maker had set them, and the tracer
 * left them sideways. Plain C++, no engine: AAirStage (Battle/AirStageGuns.cpp) draws what this lays, Tools/ship_gun_mounts
 * holds it to its word on every ship the game has.
 *
 * tools/battle-models/gunmounts.py measures each ship once and writes Content/Models/Ships/Mounts/<Name>.json: which
 * points of her near form turn with each mount (its shield, its seats, the men on it) and which lift besides (the guns),
 * what it turns about, and how low its barrels may point every ten degrees round without touching anything of hers.
 * And the same of the bigger guns along her sides, her second battery ("second"; the owner, 26 December 2026: "make sure all
 * cannons can move around and shoot in a realistic range of motion"): Battle/ShipSideGuns.h says what they fire at.
 *
 * Here: metres and degrees, in her own frame. Fore of her middle, Right (her starboard) of her keel, Up from her waterline;
 * a bearing is off her bow, to starboard.
 */
namespace ShipGunMounts
{
	/** Runs of a form's points: the first of each, and how many. */
	using Runs = std::vector<std::pair<uint32_t, uint32_t>>;

	struct Mount
	{
		int N = 0;                                     // her socket "aa.N"
		std::string Kind;                              // "oerlikon", "bofors", "type96", "flak", "aa"
		double Fore = 0.0, Right = 0.0, Up = 0.0;      // the middle of its trunnions, as built
		double AxisFore = 0.0, AxisRight = 0.0;        // what it turns about
		double Bearing = 0.0, Lift = 0.0, Long = 2.0;  // the way it was built, and how far its muzzles are from the trunnions
		std::array<double, 36> Sill{};                 // the least lift every ten degrees round from Bearing; 90: not that way
		double Port = 0.0, Starboard = 0.0;            // how far it may turn from there before a way it cannot point
		bool bRound = false;                           // and whether it may go all the way round
		Runs Turns, Lifts;                             // its points
		double Most = 82.0;                            // the highest it is laid
		// (a gun of her second battery, N 0)
		std::string Gun;                               // the name in its sockets, "P1" for "muzzle.sec.P1.1"
		double Mm = 0.0, Apart = 0.0;                  // its calibre, and from one of its barrels to the next, metres
	};

	struct File
	{
		uint32_t Near = 0;           // the points of the near form it was measured on
		std::vector<Mount> Mounts;   // her light guns
		std::vector<Mount> Second;   // and those of her second battery
		/** Both, the light guns first. */
		size_t Many() const { return Mounts.size() + Second.size(); }
		const Mount& At(size_t K) const { return K < Mounts.size() ? Mounts[K] : Second[K - Mounts.size()]; }
	};

	/** Reads a file's text. False, and Out left empty, for one that does not read or adds up to nothing. */
	bool Read(const std::string& Text, File& Out);

	/** The least it may be lifted, turned that far from the way it was built. */
	double LeastLift(const Mount& Of, double Turn);
	/** How far a bearing and a lift are from the nearest it can be laid to them, degrees: past the last it can be turned, or under
	 * the least it may be lifted there. 0 for any it can be laid to. */
	double Beyond(const Mount& Of, double Bearing, double Lift);

	/** One mount as it stands now. */
	struct Lay
	{
		double Turn = 0.0, Raise = 0.0;         // from the way it was built
		double Turning = 0.0, Raising = 0.0;    // degrees a second
		double WantBearing = 0.0, WantLift = 0.0;
		double ToldAt = -1.0e9;                 // when it was last given something to follow
		bool bAway = false;                     // it is not as built, or is to go
		int Whose = -1;                         // which of the gunnery's mounts follows with it (Claims), and when that one
		double WhoseAt = -1.0e9, WhoseFiredAt = -1.0e9; //   last did, and last fired
		bool bFires = false;                    // its barrels were near enough when last asked (Fires)
		bool bOut = false;                      // it was hit (PutOut), and comes to rest at these two
		double OutTurn = 0.0, OutRaise = 0.0;
	};

	/** So long with nothing to follow, its crew swings it home. */
	inline constexpr double IdleS = 12.0;
	/** Nearer than this to its aim, degrees, it opens fire, and goes on until it is half as far off again. */
	inline constexpr double FiresWithin = 25.0;
	/** Farther than this from anything it can be laid to, it does not fire at all. */
	inline constexpr double BeyondMost = 15.0;
	/** The same two of a gun of the second battery, which is laid from the director and fires shell by shell. */
	inline constexpr double SecondWithin = 3.0, SecondBeyond = 1.0;
	/** Nearer than the first its rounds go where they are meant to; past the second, where the barrels point (Goes). */
	inline constexpr double OnIt = 4.0, OffIt = 10.0;

	/** Whether the gunnery's mount Whose has this gun (a ship may have more mounts there than guns on her model, and two on one
	 * would pull it to and fro): the one that had it until now, or another once that one is still, or one that fires where it
	 * only follows. */
	bool Claims(Lay& It, int Whose, bool bFires, double Now);
	/** What it is to follow: the way from its trunnions to the plane. */
	void Follow(Lay& It, const Mount& Of, double Fore, double Right, double Up, double Now);
	/** Puts it on its aim at once, as near as it can be laid: for one that has followed its plane while nobody looked. */
	void Settle(Lay& It, const Mount& Of);
	/** Moves it on by Dt seconds, no faster than its crew or its motor swings such a gun, clear of whatever stands about it. */
	void Move(Lay& It, const Mount& Of, double Dt, double Now);
	/** Hit, and out for good (the owner, 26 December 2026): knocked a little way round, its barrels fallen to their stops or, one in
	 * three, stuck in the air. Move then only lets it come to rest there. Chance: 0 to 1, its own. */
	void PutOut(Lay& It, const Mount& Of, double Chance);
	/** How far its barrels are from the nearest it can point to its aim, degrees. */
	double Off(const Lay& It, const Mount& Of);
	/** Whether its barrels are near enough to its aim to fire. */
	bool Fires(Lay& It, const Mount& Of);
	/** A way from its muzzle, to where a round of its is meant to go, made the way it does go: there, or, while its barrels are
	 * still coming onto the plane, along them, so that the stream walks onto it. */
	void Goes(const Lay& It, const Mount& Of, double& InOutFore, double& InOutRight, double& InOutUp);
	/** The way its barrels point (of length 1). */
	void Way(const Lay& It, const Mount& Of, double& OutFore, double& OutRight, double& OutUp);
	/** Its muzzle, Beside metres to the right of its middle one. */
	void Muzzle(const Lay& It, const Mount& Of, double Beside, double& OutFore, double& OutRight, double& OutUp);

	/** A turn about the origin, then a shift, in the frame her mesh is drawn in: X aft, Y to port, Z up, metres. */
	struct Stance
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
		double QX = 0.0, QY = 0.0, QZ = 0.0, QW = 1.0;
	};
	/** Where the pieces of her that turn (bGuns: that lift besides) lie now, from where they were built. */
	Stance Stands(const Lay& It, const Mount& Of, bool bGuns);

	/** What may turn of all the ships in the picture. */
	struct Near
	{
		int Key = 0;            // the caller's own
		double Away = 0.0;      // metres from the eye
		bool bNow = false;      // it was among them until now
	};
	/** Which guns may turn: the Most nearest the eye, no farther than Reach (one of them already keeps its place a fifth
	 * farther). The rest are pushed off the end of the list. */
	void Choose(std::vector<Near>& Guns, int Most, double Reach);
}
