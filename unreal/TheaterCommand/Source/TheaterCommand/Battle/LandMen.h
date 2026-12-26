#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/**
 * The men of a ground battle, in plain C++: every soldier the squad brain sends (TC.battleMen, or a recorded battle's
 * `men` tracks) played as a man of the soldier files, so the close camera sees men who move, kneel, take cover, fire
 * and fall as men do (Brian, 21 November 2026: "as if I'm watching Saving Private Ryan", a feeling to aim for and
 * nothing more; "when a soldier gets hit have their body be on the ground dead", "i want it to be realistic").
 *
 * The battle decides everything that counts: where each man is, what he is doing, when he fires and when he falls
 * (the rules' bridge, "The men"; the land handoff, section 9). Nothing here changes that. What is decided here is only
 * what the rules leave open: which clip shows a pose, how one pose turns into the next (a man kneels down, goes prone,
 * gets up), which fall a dead man takes, his face and his helmet's finish.
 *
 * The soldier files are the soldiers thread's (battle-models/land/soldier/README.md; Content/Models/Soldiers): one
 * skeleton of 32 bones, three levels of detail, 19 clips sampled 15 times a second, sockets, faces and helmet finishes.
 * Their axes are the man's own: x forward, y to his RIGHT, z up, metres, feet on z = 0. Everything this file hands out
 * is in the field's frame: x east, y north, z up, metres (the recording's and the bridge's), headings in radians
 * clockwise from north. In that frame the triangles wind counter-clockwise seen from outside (the right-hand rule
 * gives the outward facing), as the files' own normals say.
 *
 * Costs, for the lead's frame: Update poses every living man (a few microseconds each); Skin is the real cost and is
 * called only for the men drawn, at the level of detail LodOf gives. A dead man is skinned once when he comes to rest
 * and never again (his Stamp stops changing): bodies stay to the end of the battle and cost nothing a frame.
 *
 * No Unreal types: the scene (the lead's) copies what Skin writes into its own buffers. Tools/land_show/run.sh plays
 * the Normandy recording through this file in the cloud and checks it.
 */
namespace LandMen
{
	struct Vec3
	{
		float X = 0.f, Y = 0.f, Z = 0.f;
	};

	/** A turn, [w, x, y, z] as the files and Unreal's FQuat write it. */
	struct Quat
	{
		float W = 1.f, X = 0.f, Y = 0.f, Z = 0.f;
	};

	/** A place and a turn: p goes to R * p + T (R row by row). */
	struct Xform
	{
		float R[9] = { 1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f };
		float T[3] = { 0.f, 0.f, 0.f };

		Vec3 Point(const Vec3& P) const;
		Vec3 Turn(const Vec3& V) const;
	};

	/** a then b: (a * b)(p) = a(b(p)). */
	Xform Compose(const Xform& A, const Xform& B);

	constexpr int MaxBones = 48;
	constexpr int LodCount = 3;
	enum Lod : int { Near = 0, Mid = 1, Far = 2 };

	/**
	 * The paints, by number, as every soldier file numbers them (build_tank.py's FIGURE_PAINTS: "Paint numbers and the
	 * unit table are unchanged"). armies.json names its colours by these words.
	 */
	const std::vector<std::string>& PaintNames();

	/** One level of detail of a mesh, as the file has it: one entry per point (paints, part, part2, w2 have as many
	 * entries as the points have xyz triples). */
	struct Mesh
	{
		int Points = 0;
		std::vector<float> At;          // xyz, the rest pose
		std::vector<float> Facing;      // xyz, unit normals
		std::vector<uint8_t> Paint;
		std::vector<uint8_t> Part, Part2;
		std::vector<float> W2;          // part2's weight, 0 to 0.5; part takes the rest
		std::vector<float> Shade;       // 0 to 1, wear and seams; empty: every point 1
		std::vector<float> Tint;        // rgb a point, about 1 (the soldier files' "tint": mud browner, dust paler; shade only darkens); empty: every point 1
		/**
		 * Release 2's wear and weather on the men (tc.Look.Worn; the soldier files' about_wear, and their README's "Wear
		 * and weather on the men"), a byte a point each, the value times 255: ShadeClean the shadow with no dirt in it
		 * (0.4 to 1; Shade is the same with a man's grime some weeks in the line baked in), Dirt where dust and mud
		 * collect in dry weather, DirtWet the same in rain (mud splashed higher), Wet how much the surface darkens when
		 * soaked, Snow how much snow settles there on a man standing. Read only where asked (Soldier::Load's bWear), so a
		 * game with the switch off keeps none of it; empty too where the file has none (each kept only whole). A byte is
		 * finer than the look's own bytes need: shade_clean moves a colour at most half a step of 255.
		 */
		std::vector<uint8_t> ShadeClean, Dirt, DirtWet, Wet, Snow;
		std::vector<int16_t> Ink;       // a helmet finish's: -1 the paint, else an index into the file's inks; empty: all -1
		std::vector<uint32_t> Triangles;
	};

	struct Bone
	{
		std::string Name;
		int Parent = -1;
		Vec3 Head;
	};

	struct Socket
	{
		std::string Name;
		int Bone = -1;
		Vec3 At, Facing;
	};

	/** A clip's event: the effect, the sound director's cue (empty: none), where (a socket or a bone, or the man). */
	struct ClipEvent
	{
		float T = 0.f, Until = -1.f;
		std::string Fx, Cue, SocketName, BoneName;
		int Socket = -1, Bone = -1;
		bool bFirstLoopOnly = false;
	};

	/** One bone's keys in a clip: times, and turns or moves. */
	struct Keys
	{
		std::vector<float> T;
		std::vector<Quat> Rot;
		std::vector<Vec3> Move;
	};

	struct Clip
	{
		std::string Name, Weapon;
		float Long = 0.f, Stride = 0.f;
		bool bLoop = false;
		bool bEndOffset = false;
		Vec3 EndOffset;                 // where the pelvis ends (go_prone and the falls): x forward, y right
		std::vector<int> RotOf, MoveOf; // per bone: its keys in Rots / Moves, or -1 (the bone keeps its rest turn)
		std::vector<Keys> Rots, Moves;
		std::vector<ClipEvent> Events;
		float FlashT = -1.f;            // the first muzzle_flash's time (the shot), -1 none
		float ReleaseT = -1.f;          // grenade_release's, -1 none
		float LeftFoot = -1.f;          // the left foot's (or elbow's) step as a share of the loop, for keeping step
		/** Release 2's run styles (the soldiers thread's run_styles.py): the clip this one is another runner's take of
		 * ("run" for run_b, run_c, run_d; "advance" for advance_b...), empty for any other clip. */
		std::string StyleOf;
		/** A tank clip's places (its "places"): the vehicle model (Piece, its file's name: "Sherman") and its socket his
		 * root goes to, moved by Offset (forward, right, up of the socket's facing). Empty for a man on his feet. */
		struct Seat
		{
			std::string Piece, Socket;
			Vec3 Offset;
		};
		std::vector<Seat> Seats;
		/** The seat on that model, or none. */
		const Seat* SeatOn(const std::string& Piece) const;
		/**
		 * A prop's keys the clip gives (release 2's field clips, the soldiers thread's: "reel", the cable reel's root and
		 * his two fists on its handles; "hands", the spliced wire's two ends in his fists; "grips", the stretcher's): its
		 * fields after the time ("t" left out), in his root's frame (his own axes: x forward, y to his right, z up,
		 * metres), at each key's time T, Fields.size() values a key.
		 */
		struct PropKeys
		{
			std::string Name;
			std::vector<std::string> Fields;
			std::vector<float> T, Values;
			/** Its fields at clip time At (a loop's wrapped round its Length, else held at the ends), into Out. */
			void Sample(float At, bool bLooped, float Length, float* Out) const;
		};
		std::vector<PropKeys> Props;
		/** The clip's prop keys by name, or none. */
		const PropKeys* PropOf(const std::string& Track) const;
		float Speed() const { return Long > 0.f && Stride > 0.f ? Stride / Long : 0.f; }
		/** The speeds a gait looks right at, life metres a second (a dressed file's "pace", Soldier::Dress); 0 and 0: none
		 * given. */
		float PaceLo = 0.f, PaceHi = 0.f;
	};

	/** A face (about_variety): moved points and new facings at each level, the skin's tone, the hair's tint. */
	struct Face
	{
		std::string Name;
		Vec3 Tone { 1.f, 1.f, 1.f };
		struct Level
		{
			std::vector<int> At;
			std::vector<float> Move, Facing;
			std::vector<int> TintAt;
			std::vector<float> Tint;
		} Lods[LodCount];
	};

	/** A helmet finish: its own rigid mesh at each level, and when, where and how often it was worn. */
	struct Finish
	{
		std::string Name;
		int From = 0, To = 0;           // months as year * 12 + month - 1
		std::string Season, Front;
		double Share = 0.0;
		Mesh Lods[LodCount];
	};

	/**
	 * A soldier dressed in real cloth (release 2, the Options row "clothmen"; Brian, 22 December 2026: "the soldier
	 * graphics dont look good", "i want each person to feel like their own person and not unified group running with the
	 * same look and feel"). Content/Models/Soldiers/Cloth/soldier_<ARMY>.json, made by Tools/battle_units/cloth_men from
	 * the soldier file of the same name: the same skeleton and faces, cloth draped on the body, sewn boots and kit, at
	 * four sizes, with pictures of relief and wear for the three nearer ones; every piece of kit a man may carry or
	 * leave behind; and more ways to run. The chip bends him (Battle/LandCloth): nothing here is skinned.
	 */
	struct ClothLevel
	{
		int Points = 0;
		std::vector<float> At, Facing;              // 3 a point, metres, his own axes (as Mesh)
		std::vector<float> Uv;                      // 2 a point, on the level's picture; none at the far level
		std::vector<uint8_t> Part, Part2;           // the two bones a point rides on
		std::vector<float> W2;                      // the second bone's share
		std::vector<uint8_t> Paint;                 // the army's paint, or the file's own (Cloth::Paints)
		std::vector<uint8_t> Kit;                   // the piece of kit it belongs to (Cloth::Kits), 255: always worn
		std::vector<uint8_t> Kind;                  // 0 as painted, 1 cloth (his cloth's tone and fading), 2 skin (his face's tone)
		std::vector<float> Tint;                    // 3 a point on its colour, or none
		std::vector<float> Mul;                     // 4 a point, the far level's: tone, fading, dirt and roughness (no picture)
		std::vector<uint32_t> Triangles;            // wound as Mesh's
	};
	struct Cloth
	{
		static constexpr int Levels = 4;            // near, close, middle, far: by his height on the screen
		static constexpr int EveryKit = 255;
		std::string Name;
		std::string Picture[Levels];                // T_Cloth_<ARMY>_<level> without its _N or _M; none at the far level
		ClothLevel Body[Levels];
		std::vector<ClothLevel> Heads[Levels];      // one a face where the level keeps the faces apart (the two nearer)
		std::vector<std::string> Kits;              // kit k is bit k of a man's Kit
		std::map<int, uint32_t> Paints;             // the file's own paints, 0xRRGGBB
		Vec3 Muzzle;                                // his gun's muzzle at rest, his own axes
		bool bMuzzle = false;
		// Who carries what: the bit of his own helmet, of what a bare head wears, of a cap in its place (Cap's share of
		// men), one of the first list, each of the second by its share; his gun's.
		uint32_t OwnHelmet = 0, Bare = 0, Gun = 0;
		double CapShare = 0.0;
		struct Choice { double Share = 0.0; uint32_t Bits = 0; };
		std::vector<Choice> OneOf, Each;
		uint32_t Load = 0;                          // the packs that weigh on his back (of OneOf's bits)
		/** Helmet finishes (Soldier::Finishes) this file's own helmet stands for, and the dirt each adds. */
		std::map<std::string, float> OwnFinishes;
		/** The bones under his spine, his neck and his head, and his gun's, a bit each, for his bearing. */
		uint64_t UnderSpine = 0, UnderNeck = 0, UnderHead = 0;
		int Spine = -1, Neck = -1, Head = -1;
		/** His legs' bones (0 left, 1 right) and what hangs on each, for how he lies (Impl::Sprawl); -1 where his file has none. */
		uint64_t UnderThigh[2] = { 0, 0 }, UnderCalf[2] = { 0, 0 }, UnderHips = 0; // (UnderHips: his hips and legs, not his back)
		int Thigh[2] = { -1, -1 }, Calf[2] = { -1, -1 };
		/** The gaits a man may show for each of the file's (run, advance, flee, walk): clip, and who for (0 any man, 1 one
		 * out of breath, 2 one with a pack, 3 one hit in the left leg, 4 the right). */
		struct Gait { int Clip = -1; int Who = 0; };
		std::vector<std::vector<Gait>> Gaits;       // per clip of the file; empty: only itself
		/** A gore twin's (Soldier::DressTorn): for each arm and leg, the pieces (Kits' bits) drawn while it is whole, and
		 * those once a bone of it is off, the bone nearest his body first. Empty in a man's own file. */
		struct Limb
		{
			uint32_t Whole = 0;
			std::vector<std::pair<int, uint32_t>> Off;
		};
		std::vector<Limb> Limbs;
	};

	/**
	 * A sailor's dressed file (Cloth/soldier_<NAVY>_sailor.json, Tools/battle_units/cloth_men/sailors.py; the ships' crews of
	 * Battle/ShipCrewCloth): the three nearer levels of a man of so many bones, each with as many heads as it has. His far
	 * sizes are the plain sailor's (Battle/ShipCrewMen), so the file has no far level, which a soldier's must have
	 * (Soldier::Dress). Reads the levels, their pictures, the kits and the paints, and nothing else of Out. */
	bool ReadSailorCloth(const std::string& Text, size_t Bones, Cloth& Out, std::string& OutError);

	/** One soldier file (soldier_<ARMY>.json), read once. */
	class Soldier
	{
	public:
		/** bWear (release 2, tc.Look.Worn): also keep each mesh's wear and weather (Mesh::ShadeClean, Dirt, DirtWet, Wet,
		 * Snow; its body's and its helmet finishes'), the names of its own paints (OwnPaintNames) and its face's detail
		 * (Detail), which the men's worn look reads (Crowd::SetWearMix). Off, as before: none of it is kept. */
		bool Load(const std::string& Text, std::string& OutError, bool bWear = false);

		std::string Name;
		/** The gun his mesh carries: "rifle" unless the file says (a gunner's file would say "lmg"). */
		std::string Weapon = "rifle";
		std::vector<Bone> Bones;
		std::vector<Socket> Sockets;
		std::vector<Clip> Clips;
		Mesh Meshes[LodCount];
		std::vector<Face> Faces;
		std::vector<Finish> Finishes;
		std::vector<uint32_t> Inks;     // 0xRRGGBB
		/** Paints past the army's fifteen that the file names (its new_paints), each with the file's own colour. */
		std::map<int, uint32_t> OwnPaints;
		/** The same paints' names (its new_paints: "eye_white", "rocket", a gore twin's "wound", "bone" and "blood"),
		 * whether or not the file gives a colour, kept only with the wear (Load's bWear): the worn look reads a paint's
		 * roughness by its name, and leaves the gore paints without dirt, wet or snow. The numbers are the file's own
		 * (39 is one file's "lens" and another's "phones"): read them only against the file they came with. */
		std::map<int, std::string> OwnPaintNames;
		/**
		 * The face's detail in the mesh's own tint (release 2's worn look): the soldiers thread's face_detail.py ran after
		 * shade.py and multiplied each level's tint, near and mid (and far in a file with no faces), by the face's lines
		 * and shadows: the lash lines, the iris's rim and pupil, the whites' corners, the sockets, the lips and the folds
		 * from the nose, the nostrils, the shadow under the jaw and the brim's over the brow and eyes; in a file with no
		 * faces (the sailors, the tankers) his hair, stubble and brows too. The file records what it did (its
		 * face_detail.lods.<level>: "at", the points, and "mul", 3 a point, what their tint was multiplied by), and it is
		 * kept here as read, Detail[L] for Meshes[L], only with the wear (Load's bWear): the worn look leaves the mesh's
		 * tint out (the rest of it is the baked earthy cast, which the recipe makes afresh from the field's soil) and lays
		 * this back on. A gore twin, whose file has no record but holds its file's points one for one before the gore's,
		 * takes its file's (Crowd::AddGore).
		 *
		 * The same tool set each near eyeball's shade to the skin's about it but left its clean shadow (shade_clean) as
		 * it was, darker: its record ("shade", each point's shade before) is kept as EyeAt and EyeWas, and the clean
		 * shadow moved by as much as the shade was (MendEyes), so a clean eye is drawn as bright as the baked one.
		 */
		struct FaceDetail
		{
			std::vector<int> At;            // the level's points (Meshes[L]'s), as the file lists them
			std::vector<float> Mul;         // rgb a point: what face_detail multiplied each one's tint by
			std::vector<int> EyeAt;         // the eyeballs' points whose shade it set
			std::vector<float> EyeWas;      // and their shade before
		};
		FaceDetail Detail[LodCount];
		/** Move the clean shadow (Mesh::ShadeClean) of each eyeball point a face's detail lists (FaceDetail::EyeAt) by as
		 * much as face_detail moved its shade: of Into, a mesh of this file's points one for one (its own, or its gore
		 * twin's). Nothing where the mesh has no wear. */
		static void MendEyes(Mesh& Into, const FaceDetail& Fd);
		/** A gore twin (Crowd::AddGore) takes its file's face's detail (Detail, and its eyes' clean shadow mended as the
		 * file's), level by level, where it has none of its own and holds the file's points one for one before the gore's
		 * (the same places and paints). False where no level was taken. */
		bool TakeFaceDetail(const Soldier& File);
		int HelmetFirst[LodCount] = { 0, 0, 0 }, HelmetCount[LodCount] = { 0, 0, 0 };
		/** Effects (R2): his pack and webbing at each level (pack_tris, the soldiers thread's pack_range.py, in
		 * helmet_tris's shape: one run of triangles [first, count], ending where his helmet's begins), left out of a man
		 * with no pack (AddRider's bNoPack) with nothing drawn in its place (the cloth under it is whole). 0 where the
		 * file has none, or where its run is not whole numbers lying within the level's triangles, or reaches into his
		 * helmet's run (then ignored: drawn with his pack, and a crewman with his helmet on keeps all of it). */
		int PackFirst[LodCount] = { 0, 0, 0 }, PackCount[LodCount] = { 0, 0, 0 };
		/** deaths[stance][kind] = clip names, when the file has the map (the physics-baked falls). Empty: the README's
		 * three falls by the table. */
		std::map<std::string, std::map<std::string, std::vector<std::string>>> Deaths;
		/** deaths_gore[stance][kind] = clip names: a gore twin's falls (soldier_<ARMY>_gore.json: the same bones, its skin
		 * split at the eight cuts, shoulder, elbow, hip and knee), in which a limb is taken off at its joint and flies on
		 * its own bone's move track; the kinds a file's deaths' (back, forward, side, thrown) and "under" (the burst
		 * within a metre, under his feet or his knee: a lower leg off). Empty but in a twin (Crowd::AddGore). */
		std::map<std::string, std::map<std::string, std::vector<std::string>>> DeathsGore;
		/** gore_from[clip] = where a gore fall's burst was against him: "front", "behind", "left", "right" or "under"
		 * (within a metre: under his feet or his knee, or a man lying on it). The twin's file-level map, each gore fall's
		 * own blast_from where the map does not name it; only clips the file has. Empty but in a twin: the crowd weighs a
		 * gored man's falls by it (Crowd::SetGore). */
		std::map<std::string, std::string> GoreFrom;
		/** A gore twin's cuts (its gore.cuts, in order: bit k of a joined point's mask), each by its bone, and its
		 * caps' points per level ([first, count], the stump's and the limb's). Empty but in a twin. A cut is off where
		 * its bone has left the joint its parent holds (more than a centimetre). */
		struct Cut
		{
			std::string Bone;
			int BoneIx = -1;
			int Stump[LodCount][2] = { { 0, 0 }, { 0, 0 }, { 0, 0 } }, Limb[LodCount][2] = { { 0, 0 }, { 0, 0 }, { 0, 0 } };
		};
		std::vector<Cut> Cuts;
		/** A gore twin's joined skin (its gore.joined, per level): the points its hard weights at the cuts would crack
		 * open at a bent joint, with the man's own weights, skinned so while none of the cuts in its mask is off
		 * (the art director, 18:34Z: the caps hidden in him till his limb goes). */
		struct Joined
		{
			std::vector<uint32_t> Point;
			std::vector<uint8_t> Part, Part2;
			std::vector<float> W2;
			std::vector<uint16_t> Mask;
		};
		Joined Joins[LodCount];
		/** Per clip, the clip and its styles (its own first, then each clip whose StyleOf names it, in the file's order):
		 * run, run_b, run_c, run_d. Empty for a clip with no styles. */
		std::vector<std::vector<int>> Styles;
		/** His dressed file, where one was read (Dress). */
		std::shared_ptr<const Cloth> Dressed;
		/**
		 * Read his dressed file (Cloth): after Load, before the crowd is given him (AddSoldier) or his gore twin (AddGore).
		 * Its clips are added after the file's own, whose numbers stay; its pace tells which speeds each gait suits. False,
		 * with nothing changed, where the text is not a dressed file of this skeleton.
		 */
		bool Dress(const std::string& Text, std::string& OutError);
		/**
		 * A gore twin dressed as its file File is (Cloth/soldier_<ARMY>_gore.json, made by Tools/battle_units/cloth_men/
		 * limbs.py; before AddGore): File's own cloth, its sleeves and trouser legs torn where a limb comes off, so a man a
		 * shell hits keeps the uniform he wore. No heads: his own file's are drawn (Crowd::ClothHeadSet). False, with
		 * nothing changed, where the text does not fit File's cloth.
		 */
		bool DressTorn(const Soldier& File, const std::string& Text, std::string& OutError);

		int ClipIndex(const std::string& Name) const;
		int BoneIndex(const std::string& Name) const;
		int SocketIndex(const std::string& Name) const;
		/** Bones whose parent is the root (the pelvis and the weapon): moving them moves the whole man. */
		const std::vector<int>& RootChildren() const { return OnRoot; }
		/** The weapon bone and the bones on it (the bolt, the bipod): the rifle, rigid. */
		bool OnWeapon(int Bone) const { return Bone >= 0 && Bone < static_cast<int>(GunBones.size()) && GunBones[Bone]; }
		int WeaponBone() const { return Gun; }
		/** His rifle on his back, as splice_kneel's sling holds it: the weapon bone's frame in his chest's (bSlung: his file
		 * has that clip and both bones), for a man whose hands are at other work (Work::Sling). */
		Xform Slung;
		/** Where it lies on his shoulder blade and on his loins, as he stands at rest: it keeps to both as his back bends. */
		Vec3 SlungHigh, SlungLow;
		bool bSlung = false;
		/** The bones he reaches with (Battle/LandHands), found once as his file is read: his back from the loins up, his
		 * head and his arms (0 the left, 1 the right), and for each of the back's and the head's the bones it carries, itself
		 * included (bit b for bone b). bAll: he has them all, each on the one before it. */
		struct ReachBones
		{
			struct Arm
			{
				int Upper = -1, Fore = -1, Hand = -1, Fingers = -1, Thumb = -1;
			};
			int Low = -1, Mid = -1, Chest = -1, Neck = -1, Head = -1;
			uint64_t OnLow = 0, OnMid = 0, OnChest = 0, OnNeck = 0, OnHead = 0;
			Arm Arms[2];
			bool bAll = false;
		};
		ReachBones Reach;
	private:
		std::vector<int> OnRoot;
		std::vector<bool> GunBones;
		int Gun = -1;
	};

	/** A pose: each bone's turn and move from its rest, as a clip keys them. */
	struct Pose
	{
		Quat Rot[MaxBones];
		Vec3 Move[MaxBones];
	};

	/**
	 * What a man does with his hands beyond what his clip shows (release 2, the trial word "crewhands"; Battle/LandHands
	 * plans it for a gun's crew and a team's, and bends him to it): each fist at a point of the thing he works, his eyes
	 * on something, his rifle on his back, and his drawn place a step from where the rules have him, so that a layer
	 * kneels at his handwheels. Everything here is looks: his track, his shots and his fall are the rules'.
	 */
	struct Work
	{
		enum Where : uint8_t
		{
			Field = 0,  // a field point (metres east, north and up) and way
			Body = 1,   // his own axes, from his root on the ground
			Helmet = 2  // his own axes turned with his head, from the head's joint
		};
		struct Hand
		{
			Vec3 At;            // where his fist closes
			Vec3 Palm;          // the way his palm faces there (nought: as his arm brings it)
			float W = 0.f;      // 0 his clip's own hand, 1 there
			Where On = Field;
		};
		Hand Left, Right;
		Vec3 Look;              // the field point he looks at
		float LookW = 0.f;
		float Bow = 0.f;        // bent forward beyond his clip's back, radians
		float Sling = 0.f;      // his rifle on his back (Soldier::Slung), 0 as his clip has it to 1
		double OffX = 0.0, OffY = 0.0; // his drawn place from the rules', field metres
		float Turn = 0.f;       // and his facing from theirs, radians (clockwise from above)
	};

	void RestPose(Pose& Out);
	/** The clip at a time: a loop wraps, a one-shot holds its ends. Keys between are lerped, turns slerped. */
	void Sample(const Clip& C, float Time, Pose& Out);
	/** A to B by W (0 all A, 1 all B): turns slerped the short way. Blends of a fifth of a second use this. */
	void Blend(const Pose& A, const Pose& B, float W, Pose& Out);
	/** Each bone's frame in the man's own axes: a rest-pose point p on bone b goes to Out[b].Point(p) (the files' rule:
	 * G = G_parent * q, X = X_parent + G_parent * (head - head_parent + move), p -> X + G (p - head)). */
	void BoneFrames(const Soldier& S, const Pose& P, Xform* Out);

	/** The ground under a point: its height and its unit normal (the lead's terrain, or the test's). */
	struct Ground
	{
		float Height = 0.f;
		Vec3 Normal { 0.f, 0.f, 1.f };
	};
	using GroundFn = std::function<Ground(double X, double Y)>;
	/** The ground's height alone under a point: a GroundFn's Height to the bit, without working out its normal (which on
	 * the drawn field is four more heights). Asked from several threads at once, as GroundFn is. */
	using HeightFn = std::function<float(double X, double Y)>;

	/**
	 * A seat in a vehicle's bed: a lorried man aboard (the rules' pose "mounted") was drawn kneeling on the ground where
	 * the rules seat him, so under his lorry (Brian, 23 November 14:10Z: "troops are stuck under the truck"). The scene
	 * says where his bench is: its top (field metres, its height the field's), the bed's floor beside it, and the way he
	 * faces on it (radians clockwise from north, as a man's heading). Inboard: the bench faces the bed's middle; a man
	 * past the benches kneels in the bed's middle at its front, facing aft.
	 */
	struct SeatPlace
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
		double Floor = 0.0;
		float Facing = 0.f;
		bool bBench = true;   // false: no bench left for him (the bed's middle)
	};
	/** The seat for a man aboard: his place (the rules', on his vehicle's bed), his block, and the rules' vehicle (her k in
	 * that block) and seat in her bed (two abreast, the odd ones on her right, front to back), each -1 where the rules
	 * did not say; false where no vehicle carries him. Asked from several threads at once, as GroundFn is. */
	using SeatFn = std::function<bool(double X, double Y, int Block, int SeatOn, int Seat, SeatPlace& Out)>;

	/**
	 * Where a man stands: his root on the field (x, y), his heading, and how far his body lies along the ground's slope
	 * (0 upright, as a man stands on a hillside; 1 lying, his body laid on the slope). The pivot (his own axes, on z = 0)
	 * is where the turn onto the slope is made: his root, or where a dead man's pelvis came to rest.
	 */
	struct Placing
	{
		double X = 0.0, Y = 0.0;
		float Facing = 0.f;
		float Lie = 0.f;
		Vec3 Pivot;
		/** Metres over the ground (release 2: a wounded man carried on a stretcher, its canvas's height). */
		float Lift = 0.f;
	};
	/** A wounded man carried on a stretcher lies this high over the ground (metres): the soldiers thread's stretcher
	 * clips' four fists at 0.83 m on the mean, the Stretcher prop's root 0.14 m under them and its `lie` 0.11 m over it. */
	constexpr float CarriedLift = 0.80f;
	/** The field from the man's own axes for that placing (it reads the ground at the pivot; OutGround, when given,
	 * takes the ground's height read there). */
	Xform WorldOf(const Placing& P, const GroundFn& GroundAt, float* OutGround = nullptr);

	/**
	 * Skins one mesh by bone frames that already include the man's world (Compose(World, Frame) per bone): positions
	 * and unit facings, three floats a point, into the caller's buffers (M.Points * 3 floats each; Facings may be null).
	 * Rest points may be swapped for a face's (RestAt / RestFacing, null for the mesh's own).
	 */
	void SkinMesh(const Mesh& M, const Xform* Frames, float* OutAt, float* OutFacing, const float* RestAt = nullptr,
		const float* RestFacing = nullptr);

	/** What a round was fired with, as the rules name it (rifle, mg, at, grenade, mortar). */
	enum class Weapon : uint8_t { Rifle, Mg, At, Grenade, Mortar, Other };
	Weapon WeaponOf(const std::string& W);
	const char* WeaponName(Weapon W);

	/**
	 * Something the lead's sound and effects play: a clip's event (footstep, elbow_down, knee_down, body_fall,
	 * kit_rattle, rifle_drop, bolt, grenade_throw), a shot (muzzle_flash, one a round and one a bullet of an mg burst,
	 * the cue on the first; grenade_release; mortar for a mortar crew's round, cue mortar_fire), or slump (a man killed
	 * lying goes limp where he lies: no fall clip, so no body_fall; no cue, the lead may give it a soft one).
	 * At is the world point (the socket's, the bone's, or the man's), Dir the socket's facing (the muzzle's for a shot).
	 * Army is the man's own (USA, GER), for the nation's rifle and bolt. A shot's T is its round's own time (it may
	 * fall a little before the frame that sends it); the others are the frame's.
	 */
	struct Event
	{
		double T = 0.0;
		int Man = -1;
		std::string Fx, Cue;
		std::string Army;
		Weapon Gun = Weapon::Other;
		int Round = 0;                  // a burst's bullet, 0 the first (the one with the cue)
		Vec3 At, Dir;
	};

	/** A man of the crowd, as the recording or the bridge gives him, and what was settled for his looks. */
	struct ManInfo
	{
		int Block = 0, K = 0;
		int J = 0;                      // a follower of key man K in his section (the drill's sections), 0 the key man
		std::string Role, Army, FileArmy;
		bool bFo = false;
		double Dead = -1.0;             // battle time he fell (-1 never): of a man who got up again, his next fall
		double Out = -1.0;              // battle time he left with his block (-1 never)
		int Face = 0;
		int Finish = -1;                // -1: his own helmet
		double Delay = 0.0;             // his own small lag behind the recording, seconds
		float Jitter = 1.f;             // his own play rate on still loops and turns of pose
		std::string FallClip;           // the fall he took ("settle": a prone man going limp)
		std::string FallStance, FallKind, FallFrom; // stand|run|kneel|prone|cover; the kind; front|back|side
		std::string GoreFrom;           // the side a gored man's falls are read from: front|behind|left|right (the burst's, or his gun's where it burst on him and his stance has no fall from under he may take), under (empty: not gored)
		double FallStarted = -1.0;      // when his fall began, as played
		double Rested = -1.0;           // when he came to rest and froze
		/** He lies wounded, alive, since that fall (the rules' pose wounded: Release 2's stretcher bearers, or Wounded you
		 * can see): never frozen; carried off, or up again (his fall and Dead then are his next, or none). */
		bool bHurt = false;
		/** Release 2 (tc.Look.Worn, Crowd::SetWearMix): his uniform's wear W, in twentieths, from 0.1 (a fresh replacement)
		 * to 1 (six weeks or more in the line): his side's months in the line where uniforms age (Crowd::SetWorn) and
		 * the recording gives them, else 0.8 (the art director's ruling of 25 November: her band, boots 30 in 100 of the
		 * way to the field's ground by W 0.75, is for every man in the line, not only the old hands); the mix's W where it
		 * forces one. Read only with the mix on, and part of what keys his sets (BankKey, BodyKey): men drawn alike share
		 * one W. */
		float Wear = 0.8f;
	};

	/** His drawn look at one level of detail: the triangles, each point's paint and its colour (sRGB, 0 to 255). */
	struct Look
	{
		int Points = 0;
		std::vector<uint32_t> Triangles;
		std::vector<uint8_t> Paint;
		std::vector<uint8_t> Rgb;
		/**
		 * Release 2 (tc.Look.Worn, and only where the men's worn inks are built: Crowd::WearMix::bRough, the scene's
		 * WholeLook::MenRough): each point's roughness by its part, the byte over 255 (1 to 253), for his vertex colour's
		 * alpha, which M_LandManWorn and M_LandCrowdWorn read as it stands. Empty otherwise, and then every point's
		 * alpha is 255 as before, which those inks read as "keep the ink's own" (and the plain men's ink needs: it reads
		 * any alpha short of whole as painted metal). Alpha gives the byte a mesh builder writes for point P.
		 */
		std::vector<uint8_t> Rough;
		uint8_t Alpha(size_t P) const { return P < Rough.size() ? Rough[P] : static_cast<uint8_t>(255); }
	};

	/** A clip and how it plays: what a man shows now (for tests, pictures and the lead's debug lines). */
	struct Playing
	{
		std::string Clip;
		float Time = 0.f, Rate = 0.f;
		bool bGait = false, bCapped = false, bBlending = false, bShooting = false;
		float Speed = 0.f;              // metres a battle second over the ground
		float Lie = 0.f;
		bool bRifleDown = false;        // his rifle laid down by him (a spotter, a radio man, a served weapon's gunner)
	};

	/**
	 * Effects (R2): how the round that killed a gored man struck him, for his gore fall (Crowd::SetGore). Stance: his
	 * fall's (stand, run, kneel, cover, prone). Side: where its burst was against his facing, in the gore falls' own
	 * words (front, behind, left, right; under, a burst within 1 m of him, whatever his stance). bAway: he is thrown
	 * away from a point at X, Y in his own axes as struck (x forward, y right, metres): the burst, or where it burst
	 * under him the gun that fired it (Gun: that gun's side, front, behind, left or right; empty where it is not known,
	 * and bAway false). bBig: a field gun's, a howitzer's or a heavy gun's shell, which may throw him.
	 */
	struct GoreStrike
	{
		std::string Stance, Side;
		bool bAway = false;
		double X = 0.0, Y = 0.0;
		bool bBig = false;
		std::string Gun;
	};
	/**
	 * Effects (R2): the gore falls a man of that twin so struck may be given (the crowd weighs these by kind and the
	 * Fates rule, and no other), each as kind and clip, in his stance's gore falls' order. Those he may take: any that
	 * is not a throw (kind thrown, or any die_blast_*), a throw only where bBig and from his side. Of them the
	 * ones from his side (gore_from), where any; where he is thrown away from a point, of those the falls whose every
	 * limb moves half a metre or more away from it (along the line from it to the limb's joint as he was struck, read
	 * from the fall's first frame and its last), and where none from his side does, the same of all he may take but
	 * those from the side opposite his (front and behind, left and right; under opposite none), which would throw him
	 * toward it (the art director, 23 Nov: the limb flies away from the blast); failing any, the one whose limbs move
	 * farthest so. Where his stance's gore falls hold none from his side he may take, all he may take. A burst under
	 * him (Side under; the deaths thread, 24 Nov: on his feet or a knee, a lower leg off): the falls from under he may
	 * take (a throw from under, the prone one, only where bBig); where his gun is known (Gun, and bAway: X, Y the gun's
	 * place) of them only those whose limb does not move toward the gun (along the line from it to the limb's joint as
	 * he was struck, read as above), or where every one does those that move it least so (never none: a stance with one
	 * from under is given it whatever his gun's side), and where it is not known all of them (a burst under him is no
	 * point to be thrown away from); and where bBig the throw his gun's side would give him (the falls from Gun as
	 * above, of them the throws: from that side alone, his limbs away from the gun); where his stance's gore falls hold
	 * none from under he may take, the falls from Gun as above, or where it is not known all he may take (no throw: none
	 * is from under but the prone one).
	 */
	std::vector<std::pair<std::string, std::string>> GoreFalls(const Soldier& Twin, const GoreStrike& Strike);
	/** Effects (R2): the side a man of that twin so struck is given his gore falls by (GoreFalls): Side, but for a burst
	 * under him whose stance's gore falls hold none from under he may take, Gun where it is known. Empty where his
	 * stance's gore falls hold none he may take at all (no gore fall for him: Crowd::SetGore gores him not). */
	std::string GoreSide(const Soldier& Twin, const GoreStrike& Strike);

	/** The front a place on the earth is dressed for when the battle's file does not say ("desert", "china", "pacific",
	 * "south", "east" or "west"): the armies' colours and finishes are picked by it. Longitude is east positive, and may
	 * be given past the date line either way. */
	const char* FrontAt(double Lat, double Lon);

	class Crowd
	{
	public:
		Crowd();
		~Crowd();
		Crowd(const Crowd&) = delete;
		Crowd& operator=(const Crowd&) = delete;

		/** The soldier file drawn for an army's men (by the file's army: "GER", "POL" for the Americans until theirs). */
		void AddSoldier(const std::string& FileArmy, std::shared_ptr<const Soldier> S);
		/**
		 * Effects (R2): the gore twin (soldier_<ARMY>_gore.json) of the file added under that name, after it (AddSoldier).
		 * The crowd keeps the twin's mesh, faces, helmets and gore falls with the file's own clips and sockets, so a man
		 * swapped to it mid-battle keeps every clip he had. False, and why: no such file, its bones not the file's, or no
		 * gore falls in it (deaths_gore).
		 */
		bool AddGore(const std::string& FileArmy, const Soldier& Twin, std::string& OutWhy);
		/**
		 * Shell and tank hits throw men and take limbs off (release 2, behind -TheaterLandGore; Brian, 22 November: "make
		 * more graphic animations if a guy gets shot or blown up", "with limbs coming off"). On: a man killed by a shell,
		 * a tank's gun or a grenade near its burst may fall as his file's gore twin (AddGore), in one of its gore falls:
		 * blown off his feet with a limb gone, an arm or a leg taken off. The odds are by the burst (within 2 m a field
		 * gun's 0.55, a tank's or a mortar's 0.35, a grenade's 0.25) and fall away to none at its reach (8, 6, 6 and 2 m);
		 * a man lying or in cover half that; none whose stance's gore falls hold none he may take (GoreSide). His fall
		 * is one whose gore_from is where the burst was against him (front or behind within 45 degrees of his nose or
		 * his back, left or right between; under within 1 m, whatever his stance), of those the ones whose limbs move
		 * half a metre or more away from it along the line from it, so he and his limb are thrown away from it; the big
		 * throw (die_blast_*) only from a field gun's, a howitzer's or a heavy gun's shell (the round's w "gun", its
		 * block's cal not "light"), and only from his side; where his stance's gore falls hold none from that side he
		 * may take, all he may take, the limbs away again; where none of those from it moves its limbs half a metre
		 * away, all he may take but those from the side opposite, which would throw him toward it. A burst under him:
		 * his stance's falls from under (a lower leg off; lying, the throw from under, a gun's alone), where the gun that
		 * fired it is known only those whose limb does not fly toward it (or where all do, the least so), or from such a
		 * shell the throw from the side of the gun that fired it (its track as it fired), his limbs away from the gun;
		 * where his stance's gore falls hold none from under he may take, by the gun's side as for a burst there, or
		 * where the gun is not known all he may take but a throw (GoreFalls). The kinds weighed as for any man, the kind
		 * from under three times where the burst was under him, as the kind matching the burst is: where such a shell
		 * bursting on him is offered a throw, the throw 8 to the fall from under's 3 whatever his stance and his gun's
		 * side (as when he was read by his gun's side for a man standing with it ahead or behind, or running with it
		 * ahead; somewhat more often than then otherwise, where the matching kind weighed 3.9 to 6). His falls from under
		 * read against his gun as a limb is against a burst: with one each stance it moved his lower leg toward the gun
		 * about half the time; with the deaths thread's mirrors (a fall from under for each leg) only those that do not
		 * (with his gun ahead mostly both, at his side the leg flung the other way), or where both do (his gun behind
		 * him, or a few metres off on his right just short of his back: both legs may fly back) the one that moves it
		 * least so. The same
		 * battle gores the same men every time (his own dice). Who dies and when are the battle's; only how he falls
		 * changes. Off unless set: every man falls as before.
		 */
		void SetGore(bool bOn);
		/**
		 * Men who leave with their block walk or run off (release 2, the scene's trial word "leave"; Brian, 25 November
		 * 17:11Z: "some soldiers freeze and then disapear"). A living man on foot whose block leaves the battle was read
		 * as standing still from his last kept point, so he stopped dead, mid-stride if he was moving, and was cut half
		 * a second later. On: he goes on from his last kept point along his last stretch at its speed, or, if he was
		 * still, gets up, turns and walks for his own side's edge; in a gait all the way; whole for 3 s after he is out
		 * and gone half a second later. The scene hides him sooner, the first frame he is out of the picture (Leaving,
		 * LeftUnseen). Dead men, men aboard, riders and vehicles as before. Off unless set: every man as before.
		 */
		void SetLeaveWalk(bool bOn);
		/** Release 2 "launchers": a man whom the rules have crawl or creep up to the very round he fires on a knee or his feet
		 * comes up in time and is on aim as it goes off (his stance changes run a little late, so that round found him still
		 * on his belly, his weapon across his back). False: as before. Before Begin. */
		void SetUpForShots(bool bOn);
		/** A living man on his way off with his block (SetLeaveWalk), still drawn. */
		bool Leaving(int Man) const;
		/** A leaving man gone out of the picture: not drawn again, unless his block comes back on the list. */
		void LeftUnseen(int Man);
		/** Men who fell as their file's gore twin so far in this play. */
		int Gored() const;
		/** Changes when his mesh becomes another (a gore fall, or back at a replay from the start): his triangles and
		 * colours are made again (LookOf), so a drawn man's must be too. */
		uint32_t MeshNo(int Man) const;
		/** Content/Data/LandBattles/armies.json: each army's colours and its helmet rule. */
		bool ReadArmies(const std::string& Text, std::string& OutError);
		/**
		 * How much of its colour the armies' skin keeps, 0 to 1, as light as it is (after ReadArmies, before Build). It was
		 * mixed for Normandy's picture, which keeps about half the middle tones' colour; under an evening sun or over a land
		 * whose picture keeps more, faces and necks read as sunburnt meat. 1, or not told: as the file has it.
		 */
		void SetSkinColour(double Share);

		struct Options
		{
			/** The front for the helmet finishes (east, west, south, desert, pacific, china); empty: from the
			 * recording's place (sky.latLon). */
			std::string Front;
			/** Book the recording's rounds as the men's shots (Fire), and read its kills for the falls. */
			bool bReadRounds = true;
		};
		/** A recorded battle (Content/Data/LandBattles/<key>.json): its men's tracks, its blocks' armies, its date. */
		bool Build(const std::string& RecordingText, GroundFn GroundAt, std::string& OutError);
		bool Build(const std::string& RecordingText, GroundFn GroundAt, const Options& With, std::string& OutError);
		/**
		 * A live battle's next delta (src/battle/land/live.ts LiveDelta), after Build from its header (no men yet): new
		 * tracks become new men as Build makes them (appended: a man's number never changes, and Find finds him), new
		 * kept points and changes go on their tracks (a provisional last point, `tails`, gives way to them), new rounds
		 * are booked as the men's shots and read for the kills, d and out set his fall and his leaving; `reset` drops
		 * every man and begins again. A battle grown so plays as the same battle read whole while Update stays 2 battle
		 * seconds behind the latest delta, as the scene runs. At 1 second behind the places, shots and falls are still
		 * the same, but a turn of pose is fitted into 0.6 of the time to his next change, which must then be known: going
		 * prone (1.9 s of life, 1 battle second at Life 2) wants it 1.7 s ahead, else he takes the turn at its own pace
		 * where the battle read whole hurries it. A bazooka's reload after his rocket (9 s of life) is squeezed before
		 * his next round in the same way and wants that round up to 4.5 s ahead. Tools/land_live/men.sh checks it.
		 * Costs, on the game thread: some 2 ms for a delta of 1.7 battle seconds of Normandy's two thousand men (5 at
		 * most), well under 1 for one of half a second; the first, where every man is new (some 9 KB of state each),
		 * about 13 ms: a loading moment.
		 */
		bool Extend(const std::string& DeltaText, std::string& OutError);

		/**
		 * Riders: a tank's commander up in his hatch (the soldiers thread's soldier_USA_tanker and soldier_GER_panzer and
		 * their tank clips). He is no track of the recording's: the scene says each frame, before Update, whether he is
		 * shown, where his root goes (the floor at his feet: the vehicle's commander socket moved by the clip's
		 * root_offset) and which clip he plays how far in (SetRide); he is drawn, skinned and given his level of detail
		 * as every man is, never banked, never fades, fires no shot and sends no event. While a clip whose weapon is
		 * "none" plays (every tank clip: his gun is put away 2 m under his feet), his gun's bones are not drawn. FileArmy: his soldier file's
		 * ("USA_tanker"); Army: his army's colours ("USA"); Seed: his own (his face). Row: armies.json's row he is painted
		 * by where not his army's own ("UK@desert", "ITA_desert": RiderFileOf's). Appended after the men there are (call
		 * after Build); -1 where the file was not added. bBareHead (Effects, R2): his file's own helmet left off and no
		 * finish drawn over him, for a downed pilot in his army's infantry file (the art director, 02:26Z 24 November:
		 * a flier wears no steel helmet); false, as before. bNoPack (Effects, R2): his file's pack and webbing left off
		 * (Soldier::PackFirst, pack_tris) and nothing drawn in their place, for a downed pilot or a tank's crewman
		 * bailing out in an infantry file (the art director: "no pack"); a file without pack_tris draws him as before.
		 * False, as before. Left off, only the points nothing else of him uses go (as his helmet's do).
		 */
		int AddRider(const std::string& FileArmy, const std::string& Army, uint64_t Seed, const std::string& Row = std::string(), bool bBareHead = false,
			bool bNoPack = false);
		/**
		 * Effects (R2): how a man out of his machine is drawn as a rider (AddRider's FileArmy, Row, bBareHead, bNoPack).
		 * bTankers: in his army's tankers' file where it is here (soldier_USA_tanker, soldier_GER_panzer: his own head and
		 * kit, as before); else in an infantry file, his pack and webbing left off (pack_tris). File empty: no file here
		 * draws him.
		 */
		struct Dress
		{
			std::string File, Row;
			bool bTankers = false, bBareHead = false, bNoPack = false;
		};
		/** A downed pilot (-TheaterLandChutes; the art director, 02:26Z 24 November: "On the ground: no steel helmet, no
		 * rifle, no pack. Use the tanker files where they exist (USA, GER) ... Other armies get infantry with the helmet
		 * hidden"): the tankers' file, else his army's infantry file as RiderFileOf dresses him, bareheaded, no pack. */
		Dress PilotDress(const std::string& Nation) const;
		/** A tank's crewman bailing out (-TheaterLandBailOut; the art director, 23 November: "other armies own men, no
		 * rifle/pack, pistol at most"): the tankers' file, else his army's own infantry file (no stand-in, no other dress;
		 * none here: File empty), his own helmet on, no pack. His rifle is the ride's to hide (Ride::bUnarmed). */
		Dress CrewDress(const std::string& Nation) const;
		/**
		 * The soldier file a rider of that army wears and the colours row he is painted by (OutRow), as a rifleman of
		 * the army is dressed (MakeMan): the army's own file, else armies.json's stand-in, else the Pole's; in its desert
		 * or winter dress where made; the front's row ("UK@desert") or the dress's own ("ITA_desert"). Empty where no file
		 * draws him. Release 2's light cars and motorcycles: their drivers and riders, from the army's infantry file.
		 */
		std::string RiderFileOf(const std::string& Army, std::string& OutRow) const;
		struct Ride
		{
			bool bShown = false;
			/** His own axes on the field (x forward, y right, z up, as WorldOf makes a man's), at his root. */
			Xform Seat;
			int Clip = -1;          // his soldier file's clip (Soldier::ClipIndex)
			float Time = 0.f;       // into it: a loop wraps, a one-shot holds its ends
			/** The clip he is leaving, blended out as he takes up Clip: W 0 all FromClip, 1 all Clip (no blend). */
			int FromClip = -1;
			float FromTime = 0.f;
			float W = 1.f;
			/** Effects (R2): his gun never drawn, whatever his clip holds (a tank's crew bailing out in the tankers'
			 * infantry clips, which carry a rifle; the art director, 23 November). False: as before. */
			bool bUnarmed = false;
			/** Effects (R2): his root (bone 0) Clip's alone while FromClip blends out: the soldiers' bail clips move
			 * it, and his seat moves on with them where each ends (a crewman bailing out). False: as before. */
			bool bOwnRoot = false;
		};
		void SetRide(int Man, const Ride& R);
		bool IsRider(int Man) const;
		/**
		 * Men in lorries (the Battle rules card's row, off unless set): whether man Man (one of the recording's) rides
		 * aboard a lorry now by his shown stance (alive, the rules' pose mounted, with their word for her and his seat):
		 * OutBlock his block, OutSeatOn her track's k in it, OutSeat his seat in her bed (0 her front left, 1 her front
		 * right, 2 the next left ...), and OutDown the battle seconds since his turn to get down over her tailboard came
		 * (the rules' word: each man his own time, her rear seats first), or -1 while he sits. Such a man is not drawn himself (under her canvas, Visible): the scene shows a rider dressed as
		 * he is (AddRiderLike) on her bench and getting down, until his stance leaves mounted and he is drawn again.
		 */
		bool AboardOf(int Man, int& OutBlock, int& OutSeatOn, int& OutSeat, double& OutDown) const;
		/** A rider (AddRider, appended after the men there are) dressed as man Man is: his soldier file, colours, face,
		 * helmet and patches. -1 where Man is not one of the recording's men. */
		int AddRiderLike(int Man);
		/** The soldier file added under that name (AddSoldier), or none. */
		const Soldier* SoldierFile(const std::string& FileArmy) const;
		/** Whether man Man is drawn from an army's launcher file (soldier_<ARMY>_bazooka): a tube on his shoulder, no rifle in
		 * his hands. */
		bool HoldsTube(int Man) const;

		/**
		 * A round a man fires (the rounds' t, w, and by/k mapped to the man by Find). His shot is played so the flash
		 * (or a grenade's release) falls exactly on T: while he holds a firing pose he keeps its aim between shots and
		 * plays the clip's shot (recoil, bolt) around each round; an mg round is one burst of 6 to 10. Book a round at
		 * least a second ahead where you can (a grenade's throw starts 0.95 s before its release); a late one plays
		 * from where it would be. Build books the recording's own.
		 */
		void Fire(int Man, double T, Weapon W);
		/** The clip's own muzzle flashes back on (every firing pose loops its clip and shows its shots), for a test. */
		bool bClipShots = false;

		/** Where the eye is this frame (field metres), for the levels of detail. Zoom: how much bigger the lens draws a
		 * man than the usual one does (tan of half the usual 50 deg over tan of half this lens's, both vertical): the
		 * levels go by his distance over Zoom, so a long lens's men 120 m off are drawn at the middle level. */
		void SetEye(double X, double Y, double Z, double Zoom = 1.0);
		/** Where the men aboard vehicles sit (SeatFn): set once; without it a man aboard kneels where the rules have him. A
		 * file with a seated clip (car_ride_back, release 2's riders) sits him on the bench; one without kneels him on the
		 * bed's floor beside it. */
		void SetSeats(SeatFn Fn);
		/** Whether a man is aboard a vehicle now (the stance he shows), and the rules' word for it: his block, her k in it
		 * and his seat in her bed (each -1 where the rules did not say). */
		bool AboardOf(int Man, int& OutBlock, int& OutSeatOn, int& OutSeat) const;
		/** Plays every man to the battle's time. Forward only: going back starts over from the beginning, silently. */
		void Update(double BattleTime);
		/**
		 * Thrifty Updates, for a crowd of hundreds (the drill's sections): a man away from the eye is posed (his bones,
		 * and so his Stamp and his skin) only every few frames, PoseEvery: every frame near the eye (the near level) and
		 * while he falls, every 2nd frame to 50 m, every 3rd to 120 m, every 4th beyond. All else he does every frame:
		 * his place, his turns of pose, his shots on their rounds' times and his clips' events. Off by default (every
		 * man posed every frame, as before); the scene turns it on.
		 */
		void SetThrift(bool bOn);
		/** Runs Count jobs at once where it can, Job(K) for each K from 0 to Count - 1, and returns when all are done
		 * (the scene's ParallelFor). */
		using RunFn = std::function<void(int Count, const std::function<void(int)>& Job)>;
		/**
		 * Update steps the men over the cores through Run, a run of men each, where there are some hundreds: a man's step
		 * reads only his own state and what the crowd holds still meanwhile (the tracks, the soldiers, the bank and the
		 * GroundFn, which must bear being asked from several threads at once), so every man ends as he would one after
		 * another, to the bit, and the events come in the same order. Unset (the default): one after another, as before.
		 */
		void SetRun(RunFn Run);
		/**
		 * Work nobody sees left out, every man, his skin and his events the same to the bit (the speed thread, 23 December):
		 * a man's bones are laid on the field only when something asks for them (most men are far off and drawn from their
		 * bank, or bent by the graphics chip from their own axes, and nothing does); a man who stays in one pose of the bank
		 * does not have it copied to him again; the ground is not asked again for a man who has not moved; and HeightAt (the
		 * GroundFn's height alone, to the bit; may be unset) is asked in the GroundFn's place where its normal is not wanted
		 * (a man who stands upright, a man's place, a dead man's skin). Off by default, as before. On, the scene says when
		 * the ground itself has changed (SetGroundNo), and one man's bones are read (FramesOf, Skin, a socket) from one
		 * thread at a time.
		 */
		void SetSpare(bool bOn, HeightFn HeightAt = HeightFn());
		/** The ground's number (SetSpare): any other than the last says that the GroundFn may now answer otherwise than it did. */
		void SetGroundNo(uint64_t No);
		/**
		 * Life seconds a battle second: the rules' clock runs faster than life (about twice: a man rushing at 6 m/s, a
		 * tank across a field at 10), so the scene plays the fight at half the battle's clock. The clips are life's: a
		 * man goes prone, reloads, loops his idle and falls in his clip's own seconds, 1 / Life of them on the battle's
		 * clock, and a burst's bullets come ten a second of life. His gait stays on the ground (the clip at his speed);
		 * 1, the default, is as before. Set before Build (the shots are planned there).
		 */
		void SetLife(double LifePerBattleSecond);
		/**
		 * Uniforms that age (release 2, Brian's 23 Nov "Do all of these"; before Build): on, each side's cloth faded by its
		 * months in the line (the recording's sides.att.worn and sides.def.worn, the campaign's count; a year and a half
		 * the most), and some of its near men in a newer tunic or trousers or with a patch at an elbow or a knee.
		 * ForcedMonths at 0 or more stands in for both sides' (the Mac's off/on line). Off unless set.
		 */
		void SetWorn(bool bOn, double ForcedMonths = -1.0);
		/**
		 * The men's worn look (release 2, behind tc.Look.Worn; the art director's 25 Nov numbers, section 2: "a man's
		 * boots and knees take 30 to 50% of the field's own ground colour", and roughness by part; Brian's 22 Nov "Uniforms
		 * get dirtier the longer a unit stays at the front, while fresh replacements look clean", "Rain darkens cloth and
		 * splashes mud higher, and snow leaves white on shoulders and helmets"). With bOn, each look is made by the
		 * soldier files' own recipe (their about_wear) wherever the file was read with its wear (Soldier::Load's bWear),
		 * in sRGB 0 to 1: base = paint x shade_clean x (1 - 0.35 x wet x Rain), times the face's tone and tint and the
		 * face's detail the file laid in its mesh's tint (Soldier::Detail; the rest of that tint, the baked earthy cast,
		 * left out: the soil below makes it afresh);
		 * d = (dirt + (dirt_wet - dirt) x Rain) x W, his wear (ManInfo::Wear); soil = (Soil + (mud - Soil) x Rain) x
		 * shade_clean, mud the field's soil darkened as the files' own mud is their dust's, x (0.45, 0.39, 0.35); the
		 * colour base + (soil - base) x 0.85 x d, then toward snow (0.92, 0.94, 0.97) x (0.6 + 0.4 x shade_clean) by
		 * 0.9 x snow x Snow. The gore paints (own paints named wound, bone, blood) take no dirt, wet or snow. A mesh without
		 * the wear keeps the look it had (shade x tint), and his patches (SetWorn) still scale on top. With bRough too
		 * (only where the scene's men's inks read it: WholeLook::MenRough), each point's roughness into Look::Rough: by
		 * the army's paint (tunic and trousers 0.90, boots 0.45, lower 0.88, straps 0.80, helmet 0.65, pack 0.90, skin
		 * 0.55, wood 0.55, steel 0.42, coat 0.92, blanket 0.95, leather 0.45, hoof 0.60) or a file's own paint by its
		 * name (skin 0.55; eye and iris 0.35; blood and wound 0.35; bone 0.55; leather, boot and belt 0.45; helmet 0.65;
		 * steel, metal, brass, badge, buckle, rocket and tin 0.42; glass and lens 0.30; any other cloth 0.90), then
		 * duller with dry dust (toward 0.95 by 0.6 x d x (1 - Rain)), a sheen soaked (toward 0.55 by 0.5 x wet x Rain)
		 * and toward 0.7 under snow (by snow x Snow).
		 *
		 * Before Build, as SetWorn: off unless set, and with it off every look is as before, to the byte. Set after looks
		 * are made (a different mix), every look is made again: each man's MeshNo moves (his triangles and colours made
		 * again, LookOf), and the sets of men alike (BankKey, BodyKey) are made anew and numbered afresh, so a scene that
		 * made meshes of them (BankLook, BankBodyLook, HelmetLook) must make those again.
		 */
		struct WearMix
		{
			bool bOn = false;
			bool bRough = false;                        // also each point's roughness (Look::Rough); only with bOn
			float Soil[3] = { 0.60f, 0.54f, 0.43f };    // the field's own soil, sRGB 0 to 1 (the files' dry dust unless told)
			float Rain = 0.f;                           // 0 dry to 1 soaked: the campaign's weather word
			float Snow = 0.f;                           // 0 to 1: snow lying, where it snows
			float W = -1.f;                             // 0 to 1: every man's wear (pictures, tests); under 0 each his own
		};
		/** A man's wear where his side's months in the line are not known (the worn trial off): 0.8, the art director's
		 * ruling of 25 November (her band is for every man in the line). A fresh replacement is 0.1, six weeks or more 1. */
		static constexpr float DefaultWear = 0.8f;
		void SetWearMix(const WearMix& Mix);
		/**
		 * Run styles (release 2, Brian's 23 Nov: "not all players are running exactly the same at the same time"): on,
		 * each man runs and advances as his own one of the file's runners (its run and the run's styles, run_b, run_c,
		 * run_d: other men's motion capture, each with his own stride, so at one speed each steps at his own beat),
		 * chosen by his seed, the same runner whether he runs or advances. His feet stay on the ground as before (the
		 * clip at his speed over its own). Far men banked in poses show the base clip's. Any time: a man takes his runner
		 * at his next change of gait. Off unless set (each man the file's own run, as before).
		 */
		void SetRunStyles(bool bOn);
		/**
		 * Men dressed in real cloth, each his own person (release 2, the row "clothmen"): on, every man whose soldier file
		 * was given a dressed one (Soldier::Dress) is one: his own height and build (a few parts in a hundred), his own
		 * kit, cloth and bearing, which gait he falls into at the speed the battle gives him (a sprint, a tired run, a run
		 * under a pack, his own runner's), and where he looks as he goes. He is never banked (BankPose -1) and his looks
		 * are Dressed's, not LookOf's: the scene bends him on the chip (Battle/LandCloth) from ModelOf, and on a thrifty
		 * frame he is still placed (WorldFrame, FramesOf), only his pose held (PoseNo, HeldFor). A man who falls as his
		 * file's gore twin is drawn as before from then. Where the battle has him, when he fires and falls is as before.
		 * Any time; off unless set: every man as before.
		 */
		void SetCloth(bool bOn);
		bool ClothOn() const;
		/** Drawn from his dressed file now. */
		bool Dressed(int Man) const;
		/** What makes him himself. */
		struct ClothMan
		{
			uint32_t Kit = 0;                       // the pieces he has on (Cloth::Kits' bits), his gun's while he has it in hand
			float Bleach = 0.5f, Dirt = 0.7f;       // his cloth faded and soiled, 0 to 1
			float Tone[3] = { 1.f, 1.f, 1.f };      // his cloth's own shade
			float Skin[3] = { 1.f, 1.f, 1.f };      // his face's
			int Face = 0;
			int Finish = -1;                        // a helmet finish drawn at his head in place of his own helmet (HatMesh)
			float Size[3] = { 1.f, 1.f, 1.f };      // his build, on his own axes: already in ModelOf's
		};
		const ClothMan& ClothOf(int Man) const;
		/** Men of one dressed file and one army's colours: their set, how many sets, a set's file and its paints. */
		int ClothSet(int Man) const;
		int ClothSets() const;
		const Soldier* ClothSetFile(int Set) const;
		/** The set whose heads and helmet finishes a set's men wear: itself, or for a gore twin's its file's. */
		int ClothHeadSet(int Set) const;
		uint32_t ClothPaint(int Set, int Paint) const;
		/** A helmet finish of the set's file at a level: its points in his axes at rest and its colours (Mesh, Look). */
		bool HatMesh(int Set, int Finish, Lod L, std::vector<float>& OutPoints, std::vector<float>& OutFacings, Look& OutLook) const;
		/** His bones in his own axes as last posed (his soldier's bones in order), his build in them. */
		const Xform* ModelOf(int Man) const;
		/** Moves on each time he is posed; and how many frames he keeps the pose he has (1: every frame another). */
		uint32_t PoseNo(int Man) const;
		int HeldFor(int Man) const;
		/** The detail levels' bounds, in metres as the picture sees him (SeenDistance, a 50 degree lens's): Near under
		 * NearTo, Mid under MidTo, Far beyond, each crossed back with a twentieth's give. 25 and 120 unless set; the scene
		 * sets them by his height on the screen (the battle-scale plan's GS3). */
		void SetLevels(double NearTo, double MidTo);
		/** Every how many frames he is posed now (1 when not thrifty). */
		int PoseEvery(int Man) const;
		/** This Update's events, in time order. */
		const std::vector<Event>& Events() const { return Outbox; }

		int Count() const;
		/** The man of block b with model k (a spotter's k is 200 or 201), follower j of his section (0 the key man; the
		 * drill's sections), or -1. */
		int Find(int Block, int K, int J = 0) const;
		const ManInfo& Info(int Man) const;
		/** Drawn at all (false once a man who left with his block has faded out, and while he rides in a lorry's bed,
		 * under her canvas). */
		bool Visible(int Man) const;
		/** 1 drawn whole; less while he fades out after leaving with his block. Never less for a dead man. */
		float Fade(int Man) const;
		/** At rest for good (a body): his mesh never changes again. */
		bool Frozen(int Man) const;
		/** Falling now (his fall's clip, or a man killed lying going limp): every frame of it is drawn. */
		bool IsFalling(int Man) const;
		/** He serves a support team's weapon that the scene draws at his place (Battle/LandTeamGun; release 2, on trial
		 * "teamguns"): 1 lying behind his machine gun, 2 kneeling or sitting at it or at his mortar. Either way his rifle
		 * is laid down and his hands are on her while his pose is `fire` or `deployed` (the soldiers' own clips where his
		 * file has them: hmg_fire_prone, hmg_fire_sit, mortar_sight). 0, as he is made: his role's stance as before.
		 * Said when his weapon is first drawn; his stances are taken again from then. Said of her crew too: her number two
		 * at his work (`fire`, `deployed`) then has no rifle in his hands, and lies beside a low gun.
		 * With his hands' work planned (SetWork; the trial word "crewhands"), 3 lying and 4 kneeling, for a team's gunner
		 * and number two and for a field gun's crew: his rifle on his back and his hands free, while his pose is `fire`,
		 * `deployed` or `wait`. */
		void Serve(int Man, int How);
		/** Bends a man's posed bones to his work (Battle/LandHands: Put): Model his bones in his own axes, World his own axes
		 * on the field. Asked from several threads at once. */
		using HandsFn = std::function<void(const Soldier& S, Xform* Model, const Xform& World, const Work& Do)>;
		/** Who bends them. Unset (the default): SetWork moves his place and nothing else. */
		void SetHands(HandsFn Put);
		/**
		 * What his hands do from the next Update on, until it is said anew (between Updates). His place moves with it at
		 * once: so do WorldFrame, PlaceOf and where he falls. He keeps what he was doing as he is hit and lets go of it in
		 * the first moment of his fall; a man falling, lying wounded or dead takes no work, and one who gets up has none.
		 * A rider (AddRider) takes it too, his hands, back and eyes alone: his place is his seat's (Ride::Seat).
		 */
		void SetWork(int Man, const Work& Do);
		/** None: his clip's hands, and the rules' place, again. */
		void EndWork(int Man);
		/** On his feet, kneeling or lying as his stance has him: alive, not falling and not lying wounded. */
		bool Able(int Man) const;
		/** Down at his gun or weapon with his hands free (Serve 3 or 4) as he was last stepped: lying or kneeling there, not on
		 * his way down to it nor getting up from it. */
		bool HandsFree(int Man) const;
		/** Where the rules have him as he was last stepped, without SetWork's step aside (PlaceOf's with it). */
		bool RulesPlaceOf(int Man, double& OutX, double& OutY, float& OutFacing) const;
		/** Changes whenever his mesh would: skin him again only when it moved. */
		uint32_t Stamp(int Man) const;
		Lod LodOf(int Man) const;
		/** His distance from the eye at the last Update as the picture sees it (over SetEye's Zoom), metres. */
		float SeenDistance(int Man) const;
		/** Points a skin of him writes at that level (the body, then his helmet's finish). */
		int PointsOf(int Man, Lod L) const;
		/** His triangles and colours at that level (the same all battle, read once, unless his MeshNo changes). */
		const Look& LookOf(int Man, Lod L);
		/**
		 * Skins him at that level: PointsOf * 3 floats each into OutAt and OutFacing (Facing may be null). Different men
		 * may be skinned at once from different threads (between Updates, nothing else of the crowd's called meanwhile):
		 * a skin reads only tables made in Build and writes only the man's own. The one exception is a body's first skin
		 * at a level, which lays him on the ground through the GroundFn: skin those (SkinReadsGround) on one thread
		 * unless the GroundFn is safe to call at once.
		 */
		int Skin(int Man, Lod L, float* OutAt, float* OutFacing);
		/** His next Skin at that level reads the ground (a body laid on it, once a level). */
		bool SkinReadsGround(int Man, Lod L) const;
		/**
		 * The ground changed round X, Y out to Reach metres (a shell hole torn there): the bodies lying on it are laid
		 * again on the ground as the GroundFn now gives it, their frames and each level's skin once more (their next
		 * Skin reads the ground), so a hole torn under a man who already lay there leaves him on its rim, not in it.
		 * Returns how many; their Stamp moves on. Call it between Updates, as Skin.
		 */
		int Unsettle(double X, double Y, double Reach);
		/** His muzzle (socket_muzzle) on the field now, and where it points. */
		bool Muzzle(int Man, Vec3& OutAt, Vec3& OutDir) const;
		/** Any socket of his on the field now. */
		bool SocketAt(int Man, const std::string& Socket, Vec3& OutAt, Vec3& OutDir) const;
		/** Where he stands now (his root on the ground) and his heading. */
		bool PlaceOf(int Man, double& OutX, double& OutY, double& OutZ, float& OutFacing) const;
		/** As PlaceOf, but his height the ground's under him as he was last posed (a thrifty far man's some frames ago,
		 * a falling one's under his pivot), so no ground is asked: for a frame's loops over every man. A few centimetres
		 * from PlaceOf's at most on a slope; the same as it where he was posed this frame standing. */
		bool PlaceAsPosed(int Man, double& OutX, double& OutY, double& OutZ, float& OutFacing) const;
		/** The clip he shows now, for tests and debug lines. */
		Playing PlayingOf(int Man) const;
		/** How far he lies now (PlayingOf's Lie, without the clip's name). */
		float LieOf(int Man) const;
		/** Prop keys Track of the clip he shows now (Clip::Props: "reel", "hands", "grips") at its time now: each field
		 * after the time into Out, in his own axes (WorldFrame takes them to the field). False: he is not on his feet in
		 * a clip that has them. */
		bool PropAt(int Man, const std::string& Track, std::vector<float>& Out) const;
		/** A prop he holds, on the field now: prop keys Track of the clip he shows (a rider's the clip his seat gives
		 * him, SetRide) with a place (x, y, z) and a turn (qw, qx, qy, qz) in his own axes, taken to the field as his
		 * WorldFrame is (place its mesh as a banked man's, x forward). False: his clip has no such keys, or its `shown`
		 * is 0 now (put away), or he is not shown. The tank commander's field glasses: "binoculars". */
		bool PropFrame(int Man, const std::string& Track, Xform& Out) const;
		/** His bone frames on the field now (the soldier's bones in order), for tests and pictures. */
		const Xform* FramesOf(int Man) const;
		/** One bone of them (FramesOf(Man)[Bone], to the bit): where the others are not wanted, they are not made (SetSpare). */
		Xform BoneFrame(int Man, int Bone) const;
		const Soldier* SoldierOf(int Man) const;

		/**
		 * The pose bank for far men (the true-scale plan's SO1; Content/Models/Soldiers/pose_bank.json, from the soldiers
		 * thread's battle-models/land/soldier/pose_bank.json): 112 poses (70, then the gaits' in-betweens), each a clip
		 * at a phase of its length (0 to 1), the same names for every army, with each clip's cycle of them and the clip to
		 * borrow from where a file lacks one (`instead`). Read it before Build or after: each soldier file's far mesh (with or without his own
		 * helmet, as his men need) is baked once, at Build, and the bank is on.
		 *
		 * While it is on, a living man at the far level (Far: seen 120 m off, SeenDistance) shows the bank's pose nearest
		 * to where his clip has got to (a loop's phase the circle round; a one-shot's held at its end once past it; of two
		 * clips blending, the one more than half in; the firing clip's while a shot is more than half shown): his bones
		 * are that pose's as baked (its rifle-down copy where he holds his rifle laid down), nothing is sampled, and he
		 * is placed every frame (thrifty frames too). Nothing of his play changes: his place, his turns of pose, his
		 * shots and his clips' events run on the same clocks; only what he looks like between the bank's poses, and no
		 * blend out there. A clip with no
		 * cycle (its `instead` neither) and going prone (it slides him) are posed and skinned as before. Falls are not
		 * banked: a far man's fall plays as before, and he freezes at its end.
		 *
		 * To draw far men as instances: men with the same BankKey look alike out there (the same far variant, helmet
		 * finish and army colours; the file's own face): one mesh for each (key, pose) shown, BankMesh's points with
		 * BankLook's triangles and colours, placed by WorldFrame. While he is banked his Stamp moves only when his pose
		 * changes (his place is WorldFrame's, every frame), so skin him (Skin, as before) only when BankPose is -1.
		 * Returns false (and the bank stays as it was) if the text is not a bank.
		 */
		bool ReadPoseBank(const std::string& Text, std::string& OutError);
		/** On (as soon as a bank is read) or off: off, every man is posed and skinned as before. */
		void SetPoseBank(bool bOn);
		bool PoseBankOn() const;
		/** The bake's cost, milliseconds, all files; and each file's (by the file's name). */
		double PoseBankMs() const;
		const std::map<std::string, double>& PoseBankMsByFile() const;
		/** The bank's poses: how many, and pose k's clip and phase. The second half are the first half's poses with his
		 * rifle laid down (as a gun's crew and the spotter hold their aim): pose k + BankPoses() / 2 is pose k so. */
		int BankPoses() const;
		const std::string& BankClip(int K) const;
		float BankPhase(int K) const;
		bool BankRifleDown(int K) const;
		/** The bank's pose he shows this frame, or -1 while he is skinned (near, mid unless SetPoseBankMid, falling, at
		 * rest, no bank, or a clip the bank lacks). */
		int BankPose(int Man) const;
		/** His baked set (men alike out there), or -1 with no bank; and how many sets the crowd has. */
		int BankKey(int Man) const;
		int BankKeys() const;
		/**
		 * Set Key baked in pose Pose: the far points and facings in his own axes (metres; as Skin writes them at Far
		 * before his place: x forward, y to his RIGHT, z up), the body then his helmet's finish, BankLook(Key).Points
		 * each. False where the set's file lacks that pose's clip. His own axes are left-handed and the field's right-
		 * handed, so WorldFrame holds a mirror (its determinant is -1); BankLook's triangles face outward once it is
		 * applied, as Skin's do. To instance without a mirror, flip y in the mesh (and the triangles' winding) and turn
		 * him by WorldFrame's matrix times that flip, a plain turn.
		 */
		bool BankMesh(int Key, int Pose, std::vector<float>& OutPoints, std::vector<float>& OutFacings) const;
		/** Set Key's triangles and colours at the far level (his look with the file's own face). */
		const Look& BankLook(int Key) const;
		/** His own axes to the field's as last placed (field = R * own + T, R row-major): his heading and, lying, the
		 * ground's slope under him. */
		const Xform& WorldFrame(int Man) const;

		/**
		 * The bank in vertex-animation form (SO1 as the Mac study wants it): one instanced component for each body set and
		 * level, its mesh the set's body at rest (any pose of BankBody will do, the material moves every point), and each
		 * instance's pose read by its material from one buffer of every bank pose (BankBody) by the instance's own
		 * numbers (BankShow: two poses and a share, so he goes smoothly between them; BankShowBefore for TSR). Helmets are
		 * instances of their own, one finish each (HelmetLook, HelmetMesh), placed by HelmetFrame. Bodies at rest stay
		 * skinned (Frozen: one skin, then never again).
		 *
		 * Mid men too, when asked (SetPoseBankMid; off by default, so a mid man is skinned as before until the draw side
		 * takes them): a man at the mid level then shows the bank's poses as a far one does, his mid mesh baked as the far.
		 */
		void SetPoseBankMid(bool bOn);
		bool PoseBankMid() const;
		/** The level he shows the bank's poses at (his LodOf: Mid or Far), or -1 when BankPose is -1. */
		int BankLevel(int Man) const;
		/** His body set: men drawn alike out to 25 m but for helmet and face (one soldier file, with his own helmet or with
		 * none where a finish is drawn, one army's colours); -1 with no bank. And how many sets the crowd has. */
		int BodyKey(int Man) const;
		int BodyKeys() const;
		/** Points of set Key's body at level L (Mid or Far); 0 where that level is not baked. */
		int BankBodyPoints(int Key, Lod L) const;
		/**
		 * Every pose of the bank, set Key's body at level L, in one buffer, pose-major: pose k's point p at
		 * (k * BankBodyPoints + p) * 3, metres in his own axes as BankMesh gives them (left-handed: see BankMesh), for
		 * BankPoses() poses; a pose the file lacks (BankHas false) is all zero. False where the level is not baked.
		 */
		bool BankBody(int Key, Lod L, std::vector<float>& OutPoints, std::vector<float>& OutFacings) const;
		bool BankHas(int Key, int Pose) const;
		/** Set Key's body at level L: triangles, paints and colours (the army's colours times shade and tint), the file's
		 * own face, so the skin (paint 7) is at tone 1: FaceTone gives each man's. */
		const Look& BankBodyLook(int Key, Lod L) const;
		/** The mesh he shows now: bake A to bake B by W (B's share; A == B and W 0 for a single pose); A -1 when he is
		 * not banked (BankPose -1). BankPose is the nearer of the two. */
		struct Show
		{
			int A = -1, B = -1;
			float W = 0.f;
		};
		Show BankShow(int Man) const;
		/** The last Update's (for TSR's previous position): A -1 if he was not banked then. */
		Show BankShowBefore(int Man) const;
		/** His face's skin tone: multiplies the skin's colour (paint 7), the faces being folded out of the body sets. */
		Vec3 FaceTone(int Man) const;
		/** The bone every helmet finish of set Key's file rides (the head), and its frame in pose k in his own axes (a
		 * finish's points p go to R p + T). */
		int BankHeadBone(int Key) const;
		bool BankHead(int Key, int Pose, Xform& Out) const;
		/** His helmet's frame on the field now: field = Out * a finish's points (HelmetMesh). Banked, between BankShow's two
		 * poses as the body is; a mirror as WorldFrame is (instance it as WorldFrame: flip y in the mesh). */
		bool HelmetFrame(int Man, Xform& Out) const;
		/** His helmet's finish (an index into his file's finishes; -1: none, or his own helmet, part of the body). */
		int HelmetOf(int Man) const;
		/** A finish alone at level L in set Key's colours: its look (empty where that level is not baked), and its points
		 * and facings (its rest, metres). */
		const Look& HelmetLook(int Key, int Finish, Lod L) const;
		bool HelmetMesh(int Key, int Finish, Lod L, std::vector<float>& OutPoints, std::vector<float>& OutFacings) const;

		/**
		 * The fall a man will take, named by the lead (a Fates look's kind: forward, back, side, knees, spin, thrown,
		 * crawl) before he falls; empty lets the crowd choose. Only where the soldier file has the deaths map.
		 */
		void SetFallKind(int Man, const std::string& Kind);

		/** The colours of an army's paint (0xRRGGBB), for pictures. */
		uint32_t PaintColour(const std::string& Army, int Paint) const;
		/** The battle's month (year * 12 + month - 1), season and front, as the finishes were picked. */
		int Month() const;
		const std::string& Season() const;
		/** One line for each army drawn with another's soldier file for want of its own (a stand-in, never a blank side). */
		const std::vector<std::string>& StandIns() const;
		/** armies.json's stand-in soldier file for an army ("POL"), empty where it names none. */
		std::string StandInOf(const std::string& Army) const;
		const std::string& FrontName() const;
	private:
		struct Impl;
		std::unique_ptr<Impl> Inner;
		std::vector<Event> Outbox;
	};
}
