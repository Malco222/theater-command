#pragma once

#include "Battle/LandFeed.h"
#include "Battle/LandKit.h"
#include "Battle/LandMen.h"
#include "Battle/LandTeamGun.h"

#include <cstdint>
#include <functional>
#include <vector>

/**
 * Crews whose hands do the work (release 2, the trial word "crewhands"; Brian's Mac pictures of December: a field gun's
 * crew knelt a metre from her with their rifles at the ready, and a machine gun's and a mortar's held thin air).
 *
 * The soldier files have no clips of their own for laying a gun, passing a shell, feeding a belt or dropping a bomb, so
 * those are made here from what a man touches:
 *
 *   Put        bends a posed man (Crowd::SetHands) to his Work: each fist brought to its point by the shoulder and the
 *              elbow, his palm the way it should face, his back turned and bent as far as his arms fall short, his eyes
 *              on his work and his rifle on his back.
 *   GunCrew    a field gun's crew: her layer's hands on her handwheels, her loader who takes a round, holds it across his
 *              knees and thrusts it into the breech as it opens, the ammunition man who hands him the next from the pile,
 *              her commander whose arm comes down as she fires; the others kneel by, their hands at the ammunition.
 *   TeamCrew   a support team's weapon (Battle/LandTeamGun): the machine gunner's hands on her grips and her number two's
 *              at the belt, drawing it in as she fires; the mortar's gunner at her sight and traverse, her number two who
 *              holds a bomb over her muzzle, lets it go and ducks with his hands over his ears.
 *   ServedGun, ServedTeam   one gun and one team's weapon as the scene steps them each frame, before the crowd is
 *              stepped: who her crew are as they come into it, what the rules have each do, and the crowd told of his work.
 *
 * All of it is looks: who is hit, when a gun fires and who falls is the rules'. A man drawn at his work stands up to a
 * step from where the rules have him (Work::OffX), and is hit and falls where he is drawn.
 *
 * No Unreal types. Tools/land_hands/run.sh checks it in the cloud on every army's men and every field gun.
 */
namespace LandHands
{
	using LandMen::Vec3;
	using LandMen::Work;
	using LandMen::Xform;

	/** Bends his bones (Model, his own axes) to his work; World: his own axes on the field. A file without the bones for it
	 * is left as it was. */
	void Put(const LandMen::Soldier& S, Xform* Model, const Xform& World, const Work& Do);

	/** The middle of his closed fist (Side 0 his left, 1 his right) in his own axes, as his bones (Model) stand: what Put
	 * brings to a hand's point. */
	Vec3 FistOf(const LandMen::Soldier& S, const Xform* Model, int Side);

	/** The ground's height under a field point. */
	using HeightFn = std::function<double(double X, double Y)>;

	/** Where a gun's crew work about her, by her model at rest, in her own axes (x forward, y right). */
	struct GunPlan
	{
		struct Post
		{
			float X = 0.f, Y = 0.f, Turn = 0.f; // where he kneels, and his facing from hers (radians, clockwise)
		};
		Post Layer, Loader, Chief, Bearer;
		Vec3 Wheels;            // between her handwheels at rest: the layer goes with them as she is trained
		Vec3 Hand;              // where a round goes from the ammunition man to the loader (z above the ground)
		Vec3 Pile;              // the rounds laid ready
		float Long = 0.7f;      // her round, end to end
		float Thick = 0.09f;    // and across

		/** By her handwheels' grips and her breech as her file has them, and her calibre; false where it has none. */
		bool Read(const LandKit::Model& M);
	};

	/** A field gun this frame. */
	struct GunNow
	{
		double X = 0.0, Y = 0.0, Facing = 0.0;  // her place and heading (radians, clockwise from north)
		Vec3 WheelL, WheelR;                    // her handwheels' grips, field
		Vec3 Breech, Bore;                      // her breech's face and the way a round goes in (unit), field
		bool bWorked = false;                   // in action: neither limbered nor knocked out
		double Since = 1e9;                     // life's seconds since she fired last
		double Till = -1.0;                     // life's seconds until her next shot, where it is known; under 0 it is not
	};

	/** As the kit poses her now, at battle time T with so much life in a battle second (bWorked is the rules', left alone);
	 * false where she has no wheels, breech or muzzle. */
	bool ReadGun(const LandKit::Vehicle& V, double T, double Life, GunNow& Out);

	/** One of her crew this frame, in the crew's order (the drill's j). */
	struct CrewNow
	{
		int Man = -1;                           // his number in the crowd
		double X = 0.0, Y = 0.0, Facing = 0.0;  // where the rules have him
		bool bAble = false;                     // alive, whole and drawn
		bool bWorks = false;                    // at the gun and serving her (the rules' fire or wait)
		bool bDucks = false;                    // at the gun with his head down (cower)
		bool bFree = false;                     // down at it as his clip has him (Crowd::HandsFree)
	};

	/** What a man at a gun or a weapon does this frame: bHas false where he has no work (his clip's hands, the rules'
	 * place). */
	struct Doing
	{
		bool bHas = false;
		Work Do;
	};

	/** One man's hands, place and eyes from frame to frame: each goes over to what is asked of it as a man moves. */
	struct Worker
	{
		struct Arm
		{
			Vec3 At, Palm;
			float W = 0.f;
			Work::Where On = Work::Field;
		};
		/** What is asked of him this frame (a hand with no W: let go of what it held). */
		struct Ask
		{
			Work::Hand Left, Right;
			Vec3 Look;
			float LookW = 0.f, Bow = 0.f, Sling = 0.f;
			bool bPosted = false;   // he has a post at the gun; else back to the rules' place
		};
		int Man = -1;
		double RulesX = 0.0, RulesY = 0.0;  // where the rules had him last
		Arm Left, Right;
		double OffX = 0.0, OffY = 0.0;
		float Turn = 0.f, Bow = 0.f, LookW = 0.f, Sling = 0.f;
		Vec3 Look;
		double KeptX = 0.0, KeptY = 0.0;    // where he kneels at his work, field, and his facing there
		float KeptF = 0.f;
		bool bKept = false, bShifts = false;
		float Settled = 0.f;    // life seconds his hands have been free for it
		bool bNew = true;

		/** The one of Old who is C's man, as he was; a new one where there is none, or the rules put him elsewhere at a stroke. */
		static Worker Of(const CrewNow& C, const std::vector<Worker>& Old, bool bJump);
		/** Toward his post (field, his facing there), as far as Near (0 the rules' place, 1 his post). Once at it he keeps
		 * where he is while it strays less than Loose. True once he is there, turned to it and his hands are free. */
		bool Stand(const CrewNow& C, double PostX, double PostY, float PostF, float Near, double Loose, float Dt);
		/** His hands, eyes and rifle on toward what is asked, and all of it as the crowd takes it. */
		void Follow(const CrewNow& C, const Ask& To, float Dt, const HeightFn& Height, Doing& Out);
	};

	/** A round lying ready or in a man's hands: its middle and the way its nose points (unit), field. */
	struct RoundNow
	{
		Vec3 At, Way;
		bool bHeld = false;     // in a man's hands
	};

	/** A round, its nose along x, its middle at its root: a brass case and a dark shell, points, facings, sRGB colours and
	 * triangles. */
	void ShellMesh(float Long, float Thick, std::vector<float>& OutPoints, std::vector<float>& OutFacings, std::vector<uint8_t>& OutRgb, std::vector<uint32_t>& OutTriangles);
	/** Where a round is, as a frame on the field for its mesh. */
	Xform RoundFrame(const RoundNow& R);

	class GunCrew
	{
	public:
		/** Works out this frame's work. LifeDt: life's seconds since the last; the first call, one after a jump in time or
		 * one after the gun was moved puts every man straight at his work. */
		void Step(const GunPlan& Plan, const GunNow& Gun, const std::vector<CrewNow>& Crew, double LifeDt, const HeightFn& Height);

		/** What each of Crew does, in its order. */
		const std::vector<Doing>& Works() const { return Outs; }
		/** The rounds to draw. */
		const std::vector<RoundNow>& Rounds() const { return Shown; }
		/** The rounds her loader has put into her so far. */
		int Loaded() const { return Fed; }

	private:
		struct Round
		{
			RoundNow Now;
			bool bHere = false;     // to be seen: in his hands, or lying where he will take it up
			bool bHeld = false;     // his hands are on it
		};
		std::vector<Worker> Mates;
		std::vector<Doing> Outs;
		std::vector<RoundNow> Shown;
		Vec3 PileAt, PileWay, PileSide;     // the rounds laid ready: the first, the way they lie and the next from it
		Round Loaders, Bearers;     // the loader's round and the ammunition man's
		bool bLoads = false;        // the loader's round goes in after this shot
		bool bBegun = false;
		int Fed = 0;
		double Was = 1e9;           // Since at the last Step
		double LastX = 0.0, LastY = 0.0;
	};

	/** Where a support team's two work about their weapon, by her model at rest, in her own axes. */
	struct TeamPlan
	{
		bool bMortar = false, bKneels = false;
		bool bStrip = false;            // fed by strips from a tray, no belt
		float Side = -1.f;              // the side she is fed from: -1 her left, 1 her right (a mortar's bombs: 1)
		Vec3 GripL, GripR;              // her gunner's hands
		Vec3 Feed, Box;                 // the mouth her belt goes into, and the box it comes from
		Vec3 Muzzle, Bore, Pin;         // Pin: what she swings about
		GunPlan::Post Gunner, Two;
		Vec3 Pile;                      // the bombs laid ready
		float Long = 0.33f, Thick = 0.08f; // a bomb

		/** False where her file lacks what they hold. */
		bool Read(const LandTeamGun::Kind& K, const LandKit::Model& M);
	};

	/** Her this frame. */
	struct TeamNow
	{
		double X = 0.0, Y = 0.0, Facing = 0.0;  // her mount's place and heading
		float Swing = 0.f;                      // swung to the right on it, radians
		Xform Turned, Swung;                    // her gun's or tube's frame and her box's, on the field
		bool bSet = false, bCarried = false;    // stands set up; on her gunner's shoulder
		bool bFires = false;                    // rounds are leaving her
		double Since = 1e9, Till = -1.0;        // life's seconds since her last bomb, and until the next where it is known
		double Clock = 0.0;                     // life's seconds
	};

	/** As she stands now (Since, Till and Clock are the caller's). */
	void ReadTeam(const LandTeamGun::Kind& K, const LandTeamGun::Gun& G, TeamNow& Out);

	/** A mortar's bomb, its nose along x, its middle at its root. */
	void BombMesh(float Long, float Thick, std::vector<float>& OutPoints, std::vector<float>& OutFacings, std::vector<uint8_t>& OutRgb, std::vector<uint32_t>& OutTriangles);

	class TeamCrew
	{
	public:
		/** Crew: her gunner, then the rest of her crew in the rules' order (the first of them able is her number two). */
		void Step(const TeamPlan& Plan, const TeamNow& Gun, const std::vector<CrewNow>& Crew, double LifeDt, const HeightFn& Height);
		const std::vector<Doing>& Works() const { return Outs; }
		/** The bombs to draw (none for a machine gun). */
		const std::vector<RoundNow>& Rounds() const { return Shown; }
		/** Her number two in Crew, -1 none. */
		int Two() const { return Second; }
		/** The bombs he has let go into her so far. */
		int Loaded() const { return Fed; }

	private:
		std::vector<Worker> Mates;
		std::vector<Doing> Outs;
		std::vector<RoundNow> Shown;
		RoundNow Bomb;
		bool bBomb = false, bFalls = false;
		Vec3 PileAt, PileWay, PileSide;
		int Second = -1, Fed = 0;
		bool bBegun = false;
		double Was = 1e9, LastX = 0.0, LastY = 0.0;
	};

	/** This frame: battle time, life's seconds in one of its seconds, and life's seconds since the last. */
	struct Moment
	{
		double T = 0.0, Life = 2.0, LifeDt = 0.0;
	};

	/** Those who serve a gun or a team's weapon, in the rules' order (their J), met one by one as they come into the crowd (a
	 * live battle's come with its pieces). Once the crowd is made again it is of no use: a new one is wanted. */
	struct Roll
	{
		std::vector<int> Men, Tracks;           // in the crowd, and in the recording
		int Next = 0;                           // the J looked for next
		/** Any new ones, from First on (a gun is her own 0): only those of that Role, or all where it is empty. */
		void Meet(const LandFeed::Recording& Rec, const LandMen::Crowd& Crowd, int Block, int K, int First, const char* Role);
		/** Where the rules have each and what they have him do. */
		void Muster(const LandFeed::Recording& Rec, const LandMen::Crowd& Crowd, double T, std::vector<CrewNow>& Out) const;
		/** The crowd told what each does. */
		void Tell(LandMen::Crowd& Crowd, const std::vector<Doing>& Works) const;
	};

	/** A field gun and her crew. */
	struct ServedGun
	{
		GunPlan Plan;
		GunNow Now;
		GunCrew Crew;
		Roll Hers;
		std::vector<CrewNow> Seen;              // her crew this frame
		/** Track: hers in the recording. False where her file has no wheels or breech for them, or nobody has come yet. */
		bool Step(const LandKit::Vehicle& V, int Track, const LandFeed::Recording& Rec, LandMen::Crowd& Crowd, const Moment& M, const HeightFn& Height);

	private:
		int Read = -1;                          // her Plan: -1 not read yet, 0 she has none
		size_t Told = 0;
	};

	/** A support team's weapon and her crew. */
	struct ServedTeam
	{
		TeamNow Now;
		TeamCrew Crew;
		Roll Hers;
		std::vector<CrewNow> Seen;
		/** Track: her gunner's in the recording. She is taken as she stands (G: as last stepped). False where nobody has come
		 * yet. */
		bool Step(const TeamPlan& Plan, const LandTeamGun::Kind& Kind, const LandTeamGun::Gun& G, int Track, const LandFeed::Recording& Rec, LandMen::Crowd& Crowd, const Moment& M, const HeightFn& Height);

	private:
		size_t Told = 0;
		int Second = -1;
	};
}
