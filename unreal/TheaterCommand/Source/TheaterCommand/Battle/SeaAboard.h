#pragma once

#include "Battle/SeaDirector.h"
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
		std::vector<Shown> Rails[2];
	};
	/** Content/Data/SeaAboard.json: by the finer model's name. False, with the reason, where it does not read. */
	bool ReadFaces(const std::string& Json, std::map<std::string, Faces>& Out, std::string& OutError);

	/** A ship as the scene draws her now. Whoever gives it keeps what it points to. */
	struct Her
	{
		const ShipDecks::Grid* Decks = nullptr;
		const ShipCrew::Plan* Men = nullptr;
		const std::vector<ShipGunPlaces::Place>* Guns = nullptr;
		const Faces* Seen = nullptr;
		std::vector<double> Burns; // where she was struck hard, metres ahead of amidships: nobody stands at the rail there
		std::function<int(int Gun)> Serve; // how many men stand at a gun of hers now (AAirStage::CrewAtGun); empty: all of them
		// Where her men stand at her rail on a side now, metres ahead of amidships (AAirStage::CrewAtRail); empty or false: not known.
		std::function<bool(int Side, std::vector<double>& Along)> Rail;
		SeaDirector::Aboard::Frame Lies;
	};

	/** A light gun and the men who serve it. */
	struct Crew
	{
		std::vector<Vec> Heads;
		Vec Middle, Breech, Muzzle, Way; // (Way: level, where the barrel points)
		double Feet = 0.0;
	};
	/** False where nobody stands by it. */
	bool CrewOf(const Her& Ship, int Gun, Crew& Out);
	/** Place number Which of Places: where the camera would stand and look, nothing asked of her yet. The picture holds the men
	 * from the chest up and the gun out to her muzzle, or as much of the barrel as a lens that keeps the men large can. */
	SeaDirector::Aboard::Stand PlaceOf(const Crew& Of, int Which);
	/** Whether a camera has room there by her decks' heights, and nobody stands in the glass. */
	bool HasRoom(const Her& Ship, const SeaDirector::Aboard::Stand& At);

	/** Beside gun number Gun ("aa.N") of hers and the men who serve it. Sun: the way to the sun in her own frame (0, 0, 0: not
	 * known). Turn: another each time, so that two shots at one gun are not one. */
	bool ByGun(const Her& Ship, int Gun, const Vec& Sun, unsigned Turn, SeaDirector::Aboard::Stand& Out);
	/** Off a place at her rail, looking along it at the men by it: Which is four times the number of the place among her
	 * Plan::Rails on that side, and from which end and how she is looked at besides. Its Men and Good are not told yet. */
	SeaDirector::Aboard::Rail RailOf(const ShipCrew::Plan& Men, int Side, int Which);
	/** The camera of a shot off the rail, from 0 its beginning to 1 its end, in her own frame while she lies so. */
	Vec RailEye(const SeaDirector::Aboard::Frame& Lies, const SeaDirector::Aboard::Rail& Of, double Share);
	/** Off her rail on Side (+1 starboard) where the most men come together at it, looking along it: never where fewer than three
	 * stand now (where that is known). */
	bool ByRail(const Her& Ship, int Side, const Vec& Sun, unsigned Turn, SeaDirector::Aboard::Rail& Out);

	/** What the scene hands the director (Director::Men). */
	class Men : public SeaDirector::Aboard
	{
	public:
		/** The ship of that key as she is drawn now. False where her men cannot be filmed from near: she has no living crew, is not
		 * drawn at her finest yet, or lies in two. */
		std::function<bool(int Key, Her& Out)> Of;
		/** Her gun fired a round (AAirStage::LightGunAt's number). */
		void Fires(int Key, int Gun, double BattleT);

		bool Lies(int Key, Frame& Out) const override;
		void Firing(double BattleT, std::vector<std::pair<int, int>>& Out) const override;
		bool ByGun(int Key, int Gun, const Vec& Sun, unsigned Turn, Stand& Out) const override;
		bool ByRail(int Key, int Side, const Vec& Sun, unsigned Turn, Rail& Out) const override;

	private:
		struct Burst
		{
			int Key = -1, Gun = 0;
			double From = 0.0, Last = 0.0;
		};
		std::vector<Burst> Guns;
	};
}
