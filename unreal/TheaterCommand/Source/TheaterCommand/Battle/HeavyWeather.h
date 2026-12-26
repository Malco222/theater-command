#pragma once

#include "CoreMinimal.h"
#include "Battle/FleetSpray.h"
#include "Battle/HullSea.h"
#include "Templates/UniquePtr.h"

#include <vector>

class AAirStage;
class FBattleEffects;
class FHullSeaScene;
namespace SeaDeluge
{
	struct Fall;
}
namespace SeaShow
{
	struct Field;
	struct ShipOut;
	class Show;
}

/**
 * HEAVY WEATHER in the sea battle's scene (the look bible's S6; the release 2 ocean plan, steps 6(b) and 12(b)): what
 * ASeaBattle's marked hooks hand it ("// S6 hook"), drawn. Looks only, and nothing at all unless asked for:
 *  - bow spray (-TheaterSeaSpray=1): the sheets FleetSpray throws over the bows of the 4 ships nearest the eye, sent to the
 *    effects kit as filmed sheets of water (FBattleEffects::BowSpray) where the kit has that film (the row "splashfilm"),
 *    else as its low spurt on the water (Skip, "water"): on the sea beside her stem (the scene's bOnWater held) or on her
 *    forecastle (the kit's ground there is her deck); at most 80 puffs alive;
 *  - ice (-TheaterSeaIce=1): the frost of the battle's place, month and wind (Battle/ShipIce) set on the stage, which
 *    glazes each hull's colours as it lays her (AAirStage::LayShip); said once on the log.
 * The spray's work is plain C++ (Battle/FleetSpray, Tools/sea_waves/spray_test.cpp); here only the kit's calls and the
 * lines it says. Nothing is done in its destructor.
 */
class FHeavyWeather
{
public:
	FHeavyWeather() = default;
	FHeavyWeather(const FHeavyWeather&) = delete;
	FHeavyWeather& operator=(const FHeavyWeather&) = delete;

	/** OpenOn's hook: the spray made under -TheaterSeaSpray=1 (bSpray), for the battle's seed; without it Held is left empty
	 * and nothing is drawn. bGale: Beaufort 7 and over, its green seas and spindrift, which are the sea gale's own (step
	 * 14(c), another thread's, not landed: the scene passes false until it does, and the core holds the wind to SeaShow's
	 * 13.8 m/s there). */
	static void Open(TUniquePtr<FHeavyWeather>& Held, bool bSpray, bool bGale, uint64 Seed);

	/** LayAndSteer's hook, for every ship of every step: on the first ship of a step, the step itself (every ship of the
	 * show, the eye, the wind; the sheets thrown, sent to the kit). Nothing without the spray made, or without a kit. Waves:
	 * the sea that carries the ships (the row "hullsea"), or null: each wave of it that struck a side hard throws a smaller
	 * sheet there (FleetSpray's Sides). This is the one place that takes those hits from it. */
	static void Ship(TUniquePtr<FHeavyWeather>& Held, FBattleEffects* Kit, const SeaShow::Show& Show, const SeaShow::ShipOut& Ship, double UnitsPerMetre, double Now,
	                 bool bSkip, bool& bOnWater, const TMap<int32, double>& DrawnLong, FHullSeaScene* Waves);

	/** The waves that struck the ships' sides in the step of Now, for whoever hears them (the row "seaclose"): each step's
	 * given out once. None without the spray made, or on a step it was not laid. */
	static void HitsOf(TUniquePtr<FHeavyWeather>& Held, double Now, std::vector<HullSea::Hit>& Out);

	/** OpenOn's hook for ice: the frost of the battle's field (its latitude, longitude and month), its wind and where it
	 * blows from (radians), from the battle's opening (BeginT) set on the stage, and said. */
	static void Ice(AAirStage* Stage, const SeaShow::Field& Board, double WindU, double WindFrom, double BeginT);

	/** ApplyEvents' hook right before the column of a shell or a bomb that went into the sea at (X, Y) is laid (Row as
	 * Deluge's): where it stands beside a ship, the kit is told (SeaDeluge::Beside, FBattleEffects::StandsBeside), so that
	 * her side never cuts it at a ruled line. */
	static void Beside(FBattleEffects* Kit, const SeaShow::Show& Show, const char* Row, double X, double Y, double UnitsPerMetre, const TMap<int32, double>& DrawnLong);

	/** ApplyEvents' hook for a shell or a bomb that went into the sea at (X, Y) on the show's ground, its column thrown by Row
	 * (SeaSplashRows): the water of it that comes down on the ships close beside it (Battle/SeaDeluge), each fall on the
	 * deck or roof that stands there. Nothing without the kit's fling (FBattleEffects::HasFilmFling), nor for one far from the
	 * eye, except where bFilmed says that the film camera may cut to that deck while its water is in the air (row "seadrench").
	 * Told: those that strike a deck are added to it, for whoever hears them (the row "seaclose"); null, nobody does. */
	static void Deluge(FBattleEffects* Kit, const AAirStage* Stage, const SeaShow::Show& Show, const char* Row, double X, double Y, double UnitsPerMetre,
	                   const TMap<int32, double>& DrawnLong, bool bFilmed = false, std::vector<SeaDeluge::Fall>* Told = nullptr);

	/** The spray's line once a battle (SayThreadsAndLook): sheets, green seas, spindrift and the most puffs alive. */
	static void Say(const TUniquePtr<FHeavyWeather>& Held);

private:
	FleetSpray::Spray Core;
	std::vector<FleetSpray::Hull> Hulls;
	std::vector<FleetSpray::Call> Calls;
	std::vector<HullSea::Hit> Hits;
	std::vector<FleetSpray::Blow> Struck;
	double SteppedAt = -1.0e9;
	bool bHitsGiven = true; // (this step's Hits have been given out, HitsOf)
	void Step(FBattleEffects* Kit, const SeaShow::Show& Show, double UnitsPerMetre, double Now, bool bSkip, bool& bOnWater, const TMap<int32, double>& DrawnLong, FHullSeaScene* Waves);
};
