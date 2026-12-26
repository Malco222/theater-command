#pragma once

#include "Battle/SeaDamage.h"
#include "Battle/SeaDirector.h"
#include "Battle/SeaRush.h"
#include "Battle/SeaSoak.h"
#include "Battle/ShipCrewCore.h"
#include "Battle/ShipDecks.h"
#include "Battle/ShipGunPlaces.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

/**
 * Places for the film camera among a ship's men (release 2, the row "seaaboard" over "seagrand" and "deckcrew";
 * Battle/SEA-GRAND.md; the owner, 25 December 2026: "lets make the sailors look more detailed when up close", "how about the
 * machine gun fire from the ships", "make it realistic and cinimatic feeling"): beside a light gun's crew while it fires, and
 * off the rail of a ship going down as her men go over it. SeaDirector chooses the moment; here is where the camera can stand.
 *
 * It is worked out on her own model: her decks' heights (ShipDecks), her men's posts and her rails (ShipCrew::Plan) and her light
 * guns' muzzles (ShipGunPlaces). A place counts for as many of the men as are seen from it: nothing of her stands in the camera
 * or between it and them. Where she has no such place there is no shot.
 *
 * A gun's own shield, half a metre from the faces behind it, is too fine a thing for her decks' heights (half of the faces chosen
 * by those alone were behind steel on the ships with shields, 25 December 2026). So Tools/sea_aboard/bake.sh tries every place at
 * every gun against her finest model, triangle by triangle, and writes the best of them into Content/Data/SeaAboard.json, with how
 * many faces each shows and how good a picture it is: whether the muzzle is in it, and how much of it is her steel close by.
 * Her rails likewise: her men come together at them in two or three crowds with long empty stretches between, so the crew's own
 * rules send them there (ShipCrew::Crew) and the places are those that see the crowds. The game only reads the file. It names the
 * model it was made from by its points: for another there are no such shots until it is baked again.
 *
 * Where the guns turn after the planes (the row "seagunsturn", Battle/ShipGunMounts) a gun seldom points the way it was built:
 * of 6,900 bursts in six battles two in three were more than 30 degrees round from it, and a camera chosen for the gun as built
 * looked down the barrel or at the men's backs. So the same file has the places for each such gun turned every 30 degrees, tried
 * with the gun, its shield and its men turned so. The camera stands at one of those, looks where the gun and the men are at the
 * moment (Holds), and never where the barrel is about to point (Clear).
 *
 * Her own frame, as the crews have it: x ahead of amidships, y to starboard, z up from her waterline, metres.
 * Plain C++, no engine: Tools/sea_aboard tries every light gun and every rail of every ship.
 */
namespace SeaAboard
{
	using FreeEye::Vec;

	/** The places tried at a gun: both sides, eight ways round from its barrel, three distances, four heights. */
	inline constexpr int Places = 2 * 8 * 3 * 4;
	/** One of them as the baked file has it: how many of the men show their faces, and what the picture is worth, 0 to 1. */
	struct Shown
	{
		int Which = 0, Faces = 0;
		double Worth = 0.0;
	};
	/** What the baked file knows of one ship, the best places first: by a gun's number, and at her rails (port, starboard). */
	struct Faces
	{
		uint32_t NearPoints = 0;
		std::map<int, std::vector<Shown>> Guns;
		std::map<std::pair<int, int>, std::vector<Shown>> Turned; // (by a gun's number and its turn, in Steps of 30 degrees)
		std::vector<Shown> Rails[2];
	};
	/** Content/Data/SeaAboard.json: by the finer model's name. False, with the reason, where it does not read. */
	bool ReadFaces(const std::string& Json, std::map<std::string, Faces>& Out, std::string& OutError);

	/** A gun that turns: tried every so many degrees round from the way it was built, lifted so high (or as high as it has to be to
	 * clear what is under its barrel), and swung so far either way of that, for it goes on after its plane while it is filmed. */
	inline constexpr int StepDeg = 30, Steps = 12;
	inline constexpr double TriedLift = 25.0, TriedSwing = 12.0;

	/** How such a gun lies, off the way it was built: degrees round to her starboard, and up. */
	struct Laid
	{
		double Turn = 0.0, Raise = 0.0;
	};
	/** The turn it was tried at that is nearest to that one, -5 to 6 Steps. */
	int StepOf(double Turn);
	/** How it was tried there. False where it cannot be laid that way. */
	bool TriedAt(const ShipGunMounts::Mount& Of, int Step, Laid& Out);

	/** A ship as the scene draws her now. Whoever gives it keeps what it points to. */
	struct Her
	{
		const ShipDecks::Grid* Decks = nullptr;
		const ShipCrew::Plan* Men = nullptr;
		const std::vector<ShipGunPlaces::Place>* Guns = nullptr;
		const Faces* Seen = nullptr;
		std::vector<double> Burns; // where she was struck hard, metres ahead of amidships: nobody stands at the rail there
		std::vector<SeaSoak::Fire> Fires; // what burns aboard her now (AAirStage::FiresAboard), and the wind over her deck as she goes, both her own frame
		Vec Air;
		std::function<int(int Gun)> Serve; // how many men stand at a gun of hers now (AAirStage::CrewAtGun); empty: all of them
		// Where her men stand at her rail on a side now, metres ahead of amidships (AAirStage::CrewAtRail); empty or false: not known.
		std::function<bool(int Side, std::vector<double>& Along)> Rail;
		const ShipGunMounts::File* Mounts = nullptr; // her light guns that turn (AAirStage::GunMountsOf); null: all stand as built
		std::function<bool(int Gun, Laid& Out)> Lay; // how one of them lies now (AAirStage::LightGunPose); empty or false: as built
		// Where the men at a gun have their heads now, her own frame; empty or false: not known, they are where her crew's rule takes them.
		std::function<bool(int Gun, std::vector<Vec>& Out)> Heads;
		const SeaRush::Hers* Rush = nullptr; // the places to film her men from as they run to their guns (Battle/SeaOpening)
		std::function<void(std::vector<SeaSoak::Barrel>& Out)> Barrels; // those of her turrets as they lie now; empty: not known
		// Where her men will be from now on, as ShipCrew::Fleet::Foresee; empty or false: not known.
		std::function<bool(double Every, int Many, double GongIn, SeaRush::Crew& Out)> Foresee;
		// The same, with what the last blow did to her and where her fire parties will stand (Every 0: as it is now, nothing foreseen).
		// Empty: she is not filmed from her deck as she is hit.
		std::function<bool(double Every, int Many, SeaRush::Crew& Out, ShipCrew::Hurt& OutHurt)> Suffers;
		SeaDirector::Aboard::Frame Lies;
	};

	/** Her deck or the roof over it at a place of hers, as her men count it: ahead of amidships, and to starboard. (Her decks themselves,
	 * ShipDecks::Grid, are kept as her model is built, with her bow toward -X and her right hand at -Y.) False: she has none there. */
	bool DeckUnder(const ShipDecks::Grid& Decks, double X, double Y, double& OutZ);

	/** The mount of hers that turns gun N. Null: it stands as it was built. */
	const ShipGunMounts::Mount* MountOf(const Her& Ship, int Gun);

	/** A light gun and the men who serve it. */
	struct Crew
	{
		std::vector<Vec> Heads;
		Vec Middle, Breech, Muzzle, Way; // (Way: level, where the barrel points)
		Vec Bore;                        // the way of the barrel itself, for a gun that turns; else as Way
		double Feet = 0.0;
	};
	/** The gun as it was built, or lying so, its men gone round with it by her crew's own rule (ShipCrew::StoodBy). False where nobody
	 * stands by it, or where the man who aims it has no room to follow. */
	bool CrewOf(const Her& Ship, int Gun, Crew& Out, const Laid& As = Laid());
	/** Place number Which of Places: where the camera would stand and look, nothing asked of her yet. The picture holds the men
	 * from the chest up and the gun out to her muzzle, or as much of the barrel as a lens that keeps the men large can. */
	SeaDirector::Aboard::Stand PlaceOf(const Crew& Of, int Which);
	/** The same picture of them from where that camera stands: where it looks and its lens made anew. */
	void Frames(const Crew& Of, SeaDirector::Aboard::Stand& InOut);
	/** Degrees between the barrel and the way from its muzzle to a camera at Eye. */
	double ClearOf(const Crew& Of, const Vec& Eye);
	/** Whether a camera has room there by her decks' heights, and nobody stands in the glass. */
	bool HasRoom(const Her& Ship, const SeaDirector::Aboard::Stand& At);

	/** Beside gun number Gun ("aa.N") of hers and the men who serve it. Sun: the way to the sun in her own frame (0, 0, 0: not
	 * known). Turn: another each time, so that two shots at one gun are not one. For a gun that turns: As it will lie on its plane,
	 * and Then, a few seconds on. */
	bool ByGun(const Her& Ship, int Gun, const Vec& Sun, unsigned Turn, SeaDirector::Aboard::Stand& Out, const Laid& As = Laid(), const Laid& Then = Laid());
	/** Off a place at her rail, looking along it at the men by it: Which is four times the number of the place among her
	 * Plan::Rails on that side, and from which end and how she is looked at besides. Its Men and Good are not told yet. */
	SeaDirector::Aboard::Rail RailOf(const ShipCrew::Plan& Men, int Side, int Which);
	/** That picture's worth to a film of men going over, from its Worth as it was baked: most of them go from her waist (SeaShow), so
	 * the nearer it looks at that the better. */
	double RailWorth(const ShipCrew::Plan& Men, const SeaDirector::Aboard::Rail& Of, double Worth);
	/** The camera of a shot off the rail, from 0 its beginning to 1 its end, in her own frame while she lies so. */
	Vec RailEye(const SeaDirector::Aboard::Frame& Lies, const SeaDirector::Aboard::Rail& Of, double Share);
	/** Off her rail on Side (+1 starboard) where the most men come together at it, looking along it: never where fewer than three
	 * stand now (where that is known). */
	bool ByRail(const Her& Ship, int Side, const Vec& Sun, unsigned Turn, SeaDirector::Aboard::Rail& Out);

	/** On her deck as the water of a shell that went in beside her comes down: of the places her men's run was filmed from, the one
	 * that shows the column, the water and her men best. */
	bool ByWater(const Her& Ship, const SeaDirector::Aboard::Water& Is, const Vec& Sun, unsigned Turn, SeaDirector::Aboard::Stand& Out);

	/** On her deck in the moment a shell bursts on her, from one of those places too. False where she was not struck just now. */
	bool ByBlow(const Her& Ship, const SeaDirector::Aboard::Hit& Is, const Vec& Sun, unsigned Turn, SeaDirector::Aboard::Stand& Out);
	/** Flames stand so near to what a fire party plays its water on: farther off it is out, or never was one. Metres. */
	inline constexpr double Fought = 9.0;
	/** How many of her fire parties play water on flames now. */
	int HosesOf(const Her& Ship);
	/** Beside one of them or behind it. */
	bool ByHoses(const Her& Ship, const SeaDirector::Aboard::Hit& Is, const Vec& Sun, unsigned Turn, SeaDirector::Aboard::Stand& Out);

	/** What the scene hands the director (Director::Men). */
	class Men : public SeaDirector::Aboard
	{
	public:
		/** The ship of that key as she is drawn now. False where her men cannot be filmed from near: she has no living crew, is not
		 * drawn at her finest yet, or lies in two. */
		std::function<bool(int Key, Her& Out)> Of;
		/** Her gun fired a round (AAirStage::LightGunAt's number) at a plane there on the board. */
		void Fires(int Key, int Gun, double BattleT, const Vec& Aim);
		/** What her guns that fire now are on: a gun's number and the place on the board, Gun first where it is one of them. For the
		 * stage, which turns only the guns near the eye: at a cut to one of them they have to be on their planes already. */
		void Aims(int Key, int Gun, double BattleT, std::vector<std::pair<int, Vec>>& Out) const;

		bool Lies(int Key, Frame& Out) const override;
		void Firing(double BattleT, std::vector<std::pair<int, int>>& Out) const override;
		bool ByGun(int Key, int Gun, const Vec& Sun, unsigned Turn, Stand& Out) const override;
		bool ByRail(int Key, int Side, const Vec& Sun, unsigned Turn, Rail& Out) const override;
		bool Holds(int Key, int Gun, const Vec& Eye, Held& Out) const override;
		bool ByWater(int Key, const Water& Is, const Vec& Sun, unsigned Turn, Stand& Out) const override;
		bool ByBlow(int Key, const Hit& Is, const Vec& Sun, unsigned Turn, Stand& Out) const override;
		int Hoses(int Key) const override;
		bool ByHoses(int Key, const Hit& Is, const Vec& Sun, unsigned Turn, Stand& Out) const override;

	private:
		struct Burst
		{
			int Key = -1, Gun = 0;
			double From = 0.0, Last = 0.0;
			Vec Aim, Goes;  // what it is on, and how fast that moves (metres a second)
			Vec Was;        // where it was at WasAt
			double WasAt = 0.0;
			double Began = 0.0; // the burst it is in, from its first round: between two of them it rests half a second or more
		};
		/** How a gun of hers lies once it is on a place on the board. False where it cannot be laid near enough to fire. */
		static bool LaidOn(const Her& Ship, const ShipGunMounts::Mount& Of, const Vec& Aim, Laid& Out);
		std::vector<Burst> Guns;
	};
}
