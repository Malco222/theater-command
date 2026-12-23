#pragma once

#include "Battle/LandField.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

/**
 * What a vehicle drives through, knocked down (release 2; Brian, 22 December: "when a tank or vechicle goes through a
 * hedge row or tree knock it down"), in plain C++ so the cloud test drives the same battles through the same hedges as
 * the game. In a battle he plays himself nothing is known of the vehicles' ways when the field is laid, so every hedge
 * stands whole and they drove through them as through air. From here on each moving vehicle's hull is swept from where it
 * stood to where it stands, and what it meets goes over and stays over for the rest of the battle:
 *
 * a tree is pushed over by her bow, slowly at first, then goes down by its own weight, the taller the slower, forward and
 * to the side she struck it on, its foot shoved out of her way with its plate of roots and earth, and comes to rest on
 * its crown; a hedge's shrubs, brambles and any bush go down ahead of her and are flattened under her, those her sides
 * brush are left leaning out of the gap; a gate, a fence and a pole go flat; and the hedgerow's bank is torn through as
 * a hedge cutter tears it (LandCrater's breach), her own width, so the next one drives through a gap.
 *
 * The big trees (release 2, the look "bigtrees"; Brian, 22 December: "can tansk really navigate through trees"): a real
 * tank pushed over single trees up to some 30 cm thick and went round the rest. With a limit on her (Hull::Push) a
 * thicker one stands as she comes by it, and in a battle fought live the drill steers her round it (src/battle/land/
 * trunks.ts, handed the trunks by TrunksOf). One she is well into all the same, or whose earth she tore away, goes over as
 * ever, so none is ever driven through like fog.
 *
 * Looks only: nothing in any fight reads it. The field's own frame throughout: metres, x east, y north, z up.
 */
namespace LandTopple
{
	/** How a thing goes over. Stays: a rock, a house, a stack, a well, a cart: left as it stands. */
	enum class How : uint8_t { Stays, Tree, Pole, Bush, Fence };

	/** A base's own numbers, as built (before an instance's scale), metres. */
	struct Make
	{
		How Goes = How::Stays;
		/** A tree's or a pole's trunk (its radius at the foot), its height, how far its leaves reach round it. */
		double Trunk = 0.0, High = 1.0, Round = 1.0;
		/** A tree's trunk on its way up: its radius at every half metre from the first. */
		std::array<float, 10> Up{};
		/** Its radius at a man's chest, 1.3 m over the ground, for a copy of these sizes. */
		double ChestOf(double Scale, double ScaleZ) const;
		/** A tree's crown: its middle's height and its radius (what it comes to rest on). */
		double CrownAt = 0.0, CrownRound = 0.0;
		/** A fence's or a gate's length along its own x, from its origin. */
		double Along0 = 0.0, Along1 = 0.0;
		/** A pole that carries wires to the next one, or a long arm: how far they reach, and which way from its own x (radians). It
		 * goes over square to them, or their far end would swing forty metres up. */
		double Wires = 0.0, WiresAt = 0.0;
	};
	Make MakeOf(LandField::Base B, const LandField::BaseMesh& M);

	/** A vehicle now: her root on the field, her heading (radians, 0 north, clockwise, as LandKit's), and her hull from
	 * her root: to her bow, to her tail and to either side, metres. */
	struct Hull
	{
		int Id = 0;
		double X = 0.0, Y = 0.0, Heading = 0.0;
		double Fore = 3.0, Aft = 3.0, Half = 1.4;
		/** Her speed, metres a battle second (0: read from her last two places). */
		double Speed = 0.0;
		/** Moved by hand or by horses (a gun its crew runs forward): what she meets of bushes and fences goes down, trees,
		 * poles and banks stand. */
		bool bLight = false;
		/** The thickest tree she pushes over, its radius at chest height, metres (PushesOver); none: every one. */
		double Push = 1e9;
	};

	/** The radius at chest height of the thickest tree a vehicle pushes over, by her hull's length and width, metres: on
	 * tracks 0.15 m (a tree 30 cm thick) for a Sherman, by the square root of her size against a Sherman's; on wheels 0.05.
	 * US Army FM 5-102, chapter 2: a medium tank has pushed over single trees up to 12 inches thick. The drill's own
	 * numbers (data/battle/drill.json "trunks"; tests/land-big-trees.test.ts holds the two together). */
	double PushesOver(bool bTracks, double Long, double Wide);

	/** A tree of the field's: its foot, and its trunk's radius there and at chest height, metres. */
	struct Trunk
	{
		double X = 0.0, Y = 0.0, Foot = 0.0, Chest = 0.0;
	};
	/** Every tree of the field's that stands within Beyond metres of it, for the drill to steer by (no poles: they go over
	 * before any of them). */
	void TrunksOf(const LandField::Ground& G, double Width, double Depth, double Beyond, std::vector<Trunk>& Out);

	/** A gap a vehicle opens in a bank: LandCrater::Breach's own terms. */
	struct Gap
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0, Half = 2.0, Foot = 1.4;
		int Through = 1;
		/** The vehicle, and the way she drives (unit, level). */
		int Id = -1;
		double WayX = 1.0, WayY = 0.0;
		/** Battle time she tore it. */
		double T = 0.0;
	};

	/** Where a thing that has been struck is now, for its copy: its foot, its turn about itself (as Placed's), then the
	 * whole tilted Tilt radians from upright toward (DirX, DirY); its sizes along its own axes. */
	struct Pose
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
		double Yaw = 0.0, DirX = 1.0, DirY = 0.0, Tilt = 0.0;
		double ScaleX = 1.0, ScaleY = 1.0, ScaleZ = 1.0;
		/** A point of the base's mesh, on the field. */
		void Point(const float* Local, double Out[3]) const;
		/** A way of the base's mesh (a normal), on the field (unit). */
		void Way(const float* Local, double Out[3]) const;
	};

	/** A thing of the field's that has been struck. */
	struct Fall
	{
		LandField::Base Kind = LandField::Base::ShrubA;
		/** Its index in Ground::Instances(Kind). */
		uint32_t Index = 0;
		How Goes = How::Bush;
		/** A bush her side brushed: left leaning, not flattened. */
		bool bLeans = false;
		/** The vehicle that struck it. */
		int By = -1;
		/** Battle time it starts to go (Field::Shown moves it on, never back), and the vehicle's speed then, metres a
		 * second of life. */
		double T0 = 0.0, Pace = 2.0;
		/** Life seconds: pushed until Push, down at Down, still at Still. */
		double Push = 0.3, Down = 1.0, Still = 1.5;
		/** The way it goes over (unit), how far its foot is shoved and which way, how far over it comes to rest (radians
		 * from upright). */
		double DirX = 1.0, DirY = 0.0, SlideX = 0.0, SlideY = 0.0, Rest = 1.4;
		/** Its foot as it stood and as it lies. */
		double X = 0.0, Y = 0.0, Z = 0.0, ZDown = 0.0;
		double Yaw = 0.0, Spin = 0.0, Scale = 1.0, ScaleZ = 1.0;
		/** Its sizes as it lies, as shares of what they were (a flattened bush is thin the way that is up as it lies). */
		double DownX = 1.0, DownY = 1.0, DownZ = 1.0;
		/** A tree's: its trunk's radius, its height, its crown's middle up the trunk and its radius (this one's, scaled);
		 * its torn root plate's radius (0: none). */
		double Trunk = 0.0, High = 0.0, CrownAt = 0.0, CrownRound = 0.0, Plate = 0.0;
		/** Told down already (Field::TakeThuds). */
		bool bThudded = false;
	};

	/** The pose of a fall at battle time T (Life: LandKit's, life seconds a battle second). */
	Pose PoseAt(const Fall& F, double T, double Life);
	/** Whether it has come to rest by then. */
	bool StillAt(const Fall& F, double T, double Life);
	/** Its root plate's place then: the plate's mesh (PlateMesh) stands on the trunk's foot, its face the way the trunk
	 * went, scaled by Fall::Plate. */
	Pose PlateAt(const Fall& F, double T, double Life);

	/** A thing hitting the ground: where (its crown's middle for a tree), how heavy (0 a bush to 1 a big oak), which. */
	struct Thud
	{
		double X = 0.0, Y = 0.0, Z = 0.0, Heavy = 0.0;
		int Fall = -1;
	};

	/** A torn root plate, one across its radius: a ragged disc of earth and broken roots, its face up (local z), a hand's
	 * breadth thick; Soil its earth's colour. */
	void PlateMesh(LandField::Mesh& Out, LandField::Rgb8 Soil);

	/** What the sweep asks of the scene. */
	struct Scene
	{
		/** The ground there now, torn earth included. */
		std::function<double(double X, double Y)> Under;
		/** Whether the bank there is gone already (a breach's floor). None: never. */
		std::function<bool(double X, double Y)> Torn;
		/** Tears a gap; whether it could. None: banks stand. */
		std::function<bool(const Gap&)> Tear;
		/** Whether a bank there is another's to tear (a hedge cutter is on her way through it). None: never. */
		std::function<bool(double X, double Y)> Kept;
	};

	/** The field's things that can be knocked down, and those that have been. */
	class Field
	{
	public:
		/** Lays the field's things in a grid of 4 m squares (once a battle). Life: life seconds a battle second. G must
		 * outlive this. */
		void Begin(const LandField::Ground& G, double Life);
		/** A thing that is never to be knocked down here (one a hedge cutter's gap holds). */
		void Leave(LandField::Base Kind, uint32_t Index);
		void Clear();
		bool Begun() const { return Laid != nullptr; }
		size_t Things() const { return Kept.size(); }

		/**
		 * The vehicles that move now, at battle time T: each one's hull swept from where it was at the last call that knew
		 * her (a jump of more than 8 m, or a step back in time, is a new start and sweeps nothing). The banks they
		 * come to torn first, then what they meet struck: each a new Fall, in the order struck.
		 */
		void Step(double T, const std::vector<Hull>& Hulls, const Scene& S);
		/** Forgets where the vehicles were (they have been placed again). */
		void Forget() { Lasts.clear(); }

		const std::vector<Fall>& Falls() const { return FallList; }
		const std::vector<Gap>& Gaps() const { return GapList; }
		/** The scene has only now taken a fall's standing copy away: it starts from T if that is later than its own time. */
		void Shown(size_t Fall, double T);
		/** What came down since the last call. */
		void TakeThuds(double T, std::vector<Thud>& Out);
		double Life() const { return LifeRate; }

	private:
		struct Thing
		{
			float X = 0.0f, Y = 0.0f;
			/** How far from its origin a hull can meet it. */
			float Reach = 0.0f;
			LandField::Base Kind = LandField::Base::ShrubA;
			uint8_t bDown = 0;
			uint32_t Index = 0;
		};
		struct Last
		{
			/** Where she was swept to, and when she was last seen at that place. */
			double T = 0.0, X = 0.0, Y = 0.0, Heading = 0.0;
		};
		/** Her hull's frame at one place on her way: Along (unit) the way she drives along her hull, Fore to the end of
		 * her that leads. */
		struct Sweep
		{
			double X = 0.0, Y = 0.0, AlongX = 0.0, AlongY = 1.0, Fore = 3.0, Aft = 3.0, Half = 1.4, Pace = 2.0;
			int Id = 0;
			bool bLight = false;
			double Push = 1e9;
		};
		const LandField::Ground* Laid = nullptr;
		double LifeRate = 2.0;
		std::vector<Make> Makes;
		std::vector<Thing> Kept;
		std::vector<uint32_t> First, Order;
		double X0 = 0.0, Y0 = 0.0, Cell = 4.0, MostReach = 0.0;
		int Cols = 0, Rows = 0;
		std::unordered_map<int, Last> Lasts;
		std::vector<Fall> FallList;
		std::vector<Gap> GapList;
		/** The falls not yet told down, and the gaps that could not be torn (not tried again). */
		std::vector<size_t> Falling;
		std::vector<Gap> Refused;

		const Make& MadeOf(LandField::Base B) const { return Makes[static_cast<size_t>(B)]; }
		template <typename FnT> void Near(double X, double Y, double R, FnT&& Each);
		/** Whether a tree is too thick for her to push over. */
		bool Holds(const Thing& W, const Sweep& H) const;
		void Bank(double T, const Sweep& H, const Scene& S);
		void Meet(double T, const Sweep& H, const Scene& S);
		/** Knocks one down (bLeans: her side only brushed it). */
		void Strike(double T, Thing& W, const Sweep& H, bool bLeans, const Scene& S);
	};
}
