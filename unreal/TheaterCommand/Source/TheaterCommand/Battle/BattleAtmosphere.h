#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/**
 * The air of a battle (release 2, the row battleair): what is heard of a battle apart from each shot and burst. Men
 * shouting up and down the line, a barrage beyond the hills, tanks grinding along, a hard wind; at sea a heavy sea and
 * the ship's own engines under the feet; in the air the slipstream, the bomber stream's throb, the flak and the
 * fighters wheeling. Eleven loops, every one made of real recordings (credits: Content/Data/Score/CREDITS.md),
 * under the sounds the battles already play and never in their place.
 *
 * Plain C++ with no engine in it, as the battle's music is (BattleScore.h): the levels are worked out here from what
 * the scene tells, and mixed here, in the game and off the Mac alike.
 */
namespace BattleAtmosphere
{
	enum Bed { Men, Guns, Armour, Wind, Sea, Ship, NavalGuns, Slipstream, Formation, Flak, Fighters, Beds };
	/** The loops' file names, in their order. */
	extern const char* const BedName[Beds];

	enum class Scene : uint8_t { Land, Air, Sea };

	/** What the scene tells. Shares run from 0 to 1. */
	struct Around
	{
		Scene Where = Scene::Land;
		bool bMet = false, bOver = false;
		/** How thick the fight is (the land mixer's meter, the air battle's intensity). */
		double Meter = 0.0;
		/** Land: how many men are fighting near the ear, and how many vehicles are moving near it, as shares of a crowd
		 * and of a column. Sea: how badly the ships near the camera are burning, for the men aboard them. */
		double Crowd = 0.0, Column = 0.0;
		/** Air: how many of the bombers are still flying in formation; how heavy the flak is; sea: nothing. */
		double Stream = 0.0, Bursts = 0.0;
		/** How far the camera is from the nearest ship or aircraft, metres (sea and air), or from the ground (land). */
		double Far = 0.0;
	};

	/** The loops' levels, dB (score.json, "air"; these where it says nothing). */
	struct Rules
	{
		/** Each loop at its fullest. */
		double FullDb[Beds] = { -5.0, -5.0, -6.0, -5.0, -7.0, -5.0, -6.0, -6.0, -5.0, -7.0, -8.0 };
		/** How far the wind and the far guns stand back in the thick of a fight, when nobody could hear them. */
		double WindInFight = -12.0, GunsInFight = -6.0;
		/** The crowd is heard from this meter on, whole at that one. */
		double MenFrom = 0.25, MenWhole = 0.7;
		/** The camera hears the crowd and the column whole up to Low metres over the ground, and not at all from High. */
		double Low = 60.0, High = 600.0;
		/** It hears a ship's own engines whole within ShipNear metres of her, not at all past ShipFar; the slipstream the same. */
		double ShipNear = 60.0, ShipFar = 900.0, PlaneNear = 60.0, PlaneFar = 700.0;

		bool Read(const std::string& JsonText, std::string& OutError);
	};

	constexpr double Off = -200.0;
	/** Each loop's level for what is around, dB (Off: silent). */
	void Levels(const Around& A, const Rules& R, double (&OutDb)[Beds]);

	/** Mixes the loops: Tell from the game, Render on its sound thread. A loop with no file is left out. */
	class Mixer
	{
	public:
		Mixer();
		~Mixer();
		Mixer(const Mixer&) = delete;
		Mixer& operator=(const Mixer&) = delete;

		Rules R;
		/** Before the first Render. */
		bool SetBed(Bed Which, std::vector<uint8_t> Ogg, std::string& OutError);
		void Tell(const Around& A);
		/** The whole level, 0 to 1 and over (the player's effects setting, a dip under a blast), reached in Seconds. */
		void SetLevel(float Gain, float Seconds = 0.05f);
		void Render(float* Out, int Frames);
		/** A loop's level now, 0 to 1 and over, for the log. */
		float LevelOf(Bed Which) const { return Shown[Which].load(std::memory_order_relaxed); }

	private:
		struct State;
		std::unique_ptr<State> S;
		void Step(float* To);
		std::atomic<float> Want[Beds], Shown[Beds];
		std::atomic<float> WantLevel{ 1.0f }, LevelSeconds{ 0.05f };
	};
}
