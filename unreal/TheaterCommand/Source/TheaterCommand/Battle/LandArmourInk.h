#pragma once

#include "CoreMinimal.h"
#include "Battle/LandArmourSkin.h"
#include "Battle/LandGear.h"
#include "Battle/LandKit.h"
#include "UObject/ObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UObject;
class UTexture2D;

/**
 * The ground battle's vehicles as the war leaves them (release 2, the Options row "armourskin"; Brian, 23 December 2026:
 * "can we make the tanks and vechicles upleveled in graphics now too?"): M_LandArmour, one instance a vehicle, which lays
 * worn paint, chips, rust, streaks, soot, dust and mud over her clean coat by her model's own sheet, each vehicle her own
 * share of it (Battle/LandArmourSkin); and what her crew has strapped on (Battle/LandGear). ALandBattle asks: whether a
 * model has a sheet, before it is loaded; her ink; and her load.
 *
 * Her near mesh alone wears it: past the hand-over the far pieces carry their mean, painted into their points once
 * (LandArmour::DirtFar), on M_LandSteel as before. A vehicle has as many draws as she had: one ink in place of another.
 */
class FLandArmourInk
{
public:
	/** Outer: the scene, whose array Keep holds what is made here from the collector. */
	FLandArmourInk(UObject* InOuter, TArray<TObjectPtr<UObject>>& InKeep);

	/** Whether M_LandArmour is in the game (Tools/build_content.py makes it, and brings the sheets in). */
	bool Ready() const { return Parent.IsValid(); }
	/** The bytes of a model file's .skin, where its sheet is in the game too. False: she is drawn as before. */
	bool SkinOf(const std::string& ModelFile, std::string& OutBytes) const;

	/** The field on them: its soil (linear), the rain (0 to 1), the snow, and whether it is sand. Before any ink is made. */
	void SetField(const LandArmour::Field& In) { On = In; }
	const LandArmour::Field& Field() const { return On; }

	/** Vehicle Vehicle's ink (Seed: hers for the battle), with the steel's TopLight; null where it cannot be made. */
	UMaterialInterface* InkFor(int32 Vehicle, const LandKit::Model& Model, uint32 Seed, UMaterialInstanceDynamic* Steel);

	/** What she has strapped on, one entry a body that has something. bOn false: nothing ("-TheaterLandNoGear"). */
	const std::vector<LandGear::Load>& LoadOf(int32 Vehicle, const LandKit::Model& Model, uint32 Seed);

	/** A model her skin was given to and did not take (her file changed since it was made): said once, by her file's name. */
	void SayUnfit(const LandKit::Model& Model);

	/** The battle's vehicles are numbered afresh: every ink and load is forgotten (the inks stay held till the scene goes). */
	void Afresh();

	/** For the log: the inks, the sheets and the things strapped on so far, and what the search for room cost (ms). */
	FString Told() const;

private:
	static UTexture2D* SheetOf(const std::string& ModelFile);

	TWeakObjectPtr<UObject> Outer;
	TArray<TObjectPtr<UObject>>* Keep = nullptr;
	TWeakObjectPtr<UMaterialInterface> Parent;
	FString Folder;
	LandArmour::Field On;
	TMap<int32, TWeakObjectPtr<UMaterialInstanceDynamic>> Inks;
	std::map<const LandKit::Model*, std::unique_ptr<LandGear::Rack>> Racks;
	std::map<int32, std::vector<LandGear::Load>> Loads;
	mutable TSet<FString> Given; // the models whose .skin was handed over
	bool bGear = true;
	int32 Things = 0, Points = 0;
	double GearMs = 0.0;
};
