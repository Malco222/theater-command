#pragma once

#include "CoreMinimal.h"
#include "Battle/ConvoyLooksCore.h"
#include "Templates/UniquePtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include <string>

class AAirStage;
class FBattleEffects;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
class USceneComponent;
namespace SeaShow
{
	struct ShipOut;
	struct Fx;
	class Show;
}

/**
 * The month's submarine scene, its looks in the sea battle's scene (ruling 241, Part D1, look only; the sea scene
 * thread's d1-hooks.md, section 3): what ASeaBattle's marked hooks hand it ("// D1 hook (convoy looks)"), drawn.
 *
 *  - A boat (a ship of class ss): her own heave for the stage, so that surfaced she rides the swell with her casing
 *    awash (the scene draws her bow wave), goes down by the bow with the water running off her casing and a swirl
 *    where her bridge went under, runs at periscope depth with only the head of her taller periscope and its feather
 *    of spray showing while the show has it up, and all of her under while it is down, and deep is nothing but, where
 *    light falls on the sea over her, a faint swirl now and then; never a pop (her depth eased over the 25 to 30 s of
 *    a dive). All of her is her model on the stage (the kit's code-built submarine, its periscopes fixed rods): the
 *    looks only say how high she rides.
 *  - Depth charges: a pattern rolled off the stern's rails and thrown out on its throwers' arcs, one after another as
 *    the show lays it, each into the sea where the show will burst it; or the ahead thrower's ring of small splashes
 *    about 200 m ahead (ChargeDrop). Each burst as it comes: its white dome, then its column when shallow, or its boil
 *    when deep, by how deep it was set and its charge (ChargeBurst, on the effects kit's water spouts: the dome and the
 *    boil its quiet churn, the column its nearest size row, a low dome its low spurts).
 *  - A starshell: the flare under its small parachute drifting down the wind and sinking until the show's burn-out, its
 *    white-yellow lamp flickering and falling off as it burns down and sinks, its thin smoke trail (the kit's).
 *  - A boat's end: crushed (her air coming up as a hump of white water and boils, no boat) or scuttled (brought up to
 *    the surface, wherever the show still has her, and riding high, her tanks blown, as she does from the moment the
 *    show has her forced up: her deck where the sea scene's men go over it). The sinking itself, the men in the water,
 *    their rafts and boats, the oil and the wreckage are the sea scene's wreck model's (SeaShow's, drawn by the scene),
 *    a boat's as every ship's: nothing here draws them.
 *  - A rescue: the scrambling nets the sea scene's men climb a rescuer's side by, where they climb it and where those
 *    swimming for it will, while she stands by as the scene has it or one of them is on a net; hauled in once she is
 *    under way and no one is on them.
 *  - A boat that strikes (sea:surrender, the show's ShipOut Struck and Lowered): riding high, her tanks blown, her white
 *    flag run up on a staff at her ensign's place and streaming to leeward until she is taken or goes (her crew on her
 *    casing are the sea scene's, Show::Hands); scuttled, her vents opened, the air roaring out along her sides as she
 *    floods and the stage takes her down by the stern.
 *
 * Everything that counts is the show's (the sea scene thread's SeaShow): this only looks. The timing and the shapes
 * are plain C++ (Battle/ConvoyLooksCore, checked by Tools/convoy_looks/run.sh); here only the kit's calls (always on
 * the sea, never on a deck: the scene's bOnWater held while they are made), one small mesh made only once there is
 * something to draw (its solid things on the map's surface paint, the flares' glow and the swirls on M_Glow) and up to
 * three lamps. Its mesh and lamps hang on the scene's root (so the scene keeps them alive, and they go with it); nothing
 * is done in its destructor.
 */
class FConvoyLooks
{
public:
	FConvoyLooks() = default;
	FConvoyLooks(const FConvoyLooks&) = delete;
	FConvoyLooks& operator=(const FConvoyLooks&) = delete;

	/**
	 * LayAndSteer's hook, for every ship of every step: the looks made on first use and bound to the scene (its root,
	 * stage, effects kit, show, scale, the battle's clock, whether a picture run is skipping ahead, and its bOnWater,
	 * held while the kit is called); on the first ship of a step, the step itself (the boats stepped from the show's
	 * ships, what is due handed to the kit, the charges flown, the flares lit, the mesh laid). Returns the heave she is
	 * steered with: a boat's own; any other ship's as the scene had it (her Heave less Dived). A clock gone back (another
	 * battle) starts it afresh.
	 */
	static double Steer(TUniquePtr<FConvoyLooks>& Held, USceneComponent* InRoot, AAirStage* InStage, FBattleEffects* InKit, const SeaShow::Show& InShow, double InUnitsPerMetre,
	                    double InNow, bool bInSkip, bool& bOnWater, const SeaShow::ShipOut& Ship);

	/** PlayEffects' hooks (its marked case labels): ChargeDrop, ChargeBurst, Dive, Starshell, Rescue, Surrender and Sink are
	 * taken, the rest left. bInSkip: a picture run skipping ahead (only what lasts is kept: a boat scuttled is still brought
	 * up or her vents opened, a boat forced up or struck rides high, a rescuer's nets are kept). */
	void Effect(const SeaShow::Fx& E, double InNow, bool bInSkip);

	/** The star shells' lamps as a share of what they are under the battle's own lens: a film night opens the lens (ASeaBattle's
	 * bFilmNight), and a lamp made for the closed one would turn the sea under it to turquoise. */
	void SetLamps(double Share) { LampShare = Share; }

	/** The row "seaunder": the charges of a pattern go off one after another (at the moments the film under the water has them),
	 * and a deep one throws a plume where its gas breaks out. */
	void SetFilm(bool bOn) { bFilm = bOn; }

	/** A boat whose periscope alone cuts the sea now: where, and how white the water is at it (0 to 1, by her speed). The foam it
	 * leaves behind it is the scene's to lay, with the ships' wakes. */
	bool ScopeAt(int32 Key, FVector2D& OutAt, double& OutFeather) const
	{
		const FBoatKept* Boat = Boats.Find(Key);
		if (!Boat || !Boat->Out.bScopeShown)
		{
			return false;
		}
		OutAt = FVector2D(Boat->Out.ScopeHead.X, Boat->Out.ScopeHead.Y);
		OutFeather = Boat->Out.Feather;
		return true;
	}

private:
	double LampShare = 1.0;
	bool bFilm = false;
	/** A burst of the show's this step, as its spouts are laid out from it (FireFresh): where, its charge, whether it was the
	 * booked one, whose pattern. */
	struct FFresh
	{
		ConvoyLook::P3 At;
		double Kg = 0.0;
		bool bHit = false, bAhead = false;
		int32 Key = 0;
	};
	/** A boat as kept from step to step: what the show said of her last (In), and since when she has struck as it has her
	 * up and since when her flag has been coming down (the show's ShipOut Struck and Lowered; below 0, not). */
	struct FBoatKept
	{
		ConvoyLook::BoatState State;
		ConvoyLook::BoatModel Model;
		ConvoyLook::Drawn Drawn;
		ConvoyLook::BoatIn In;
		ConvoyLook::BoatOut Out;
		ConvoyLook::P3 At;
		double SeenAt = -1.0;
		double Struck = -1.0, Lowered = -1.0;
	};
	/** Something for the kit, due at a moment (battle time): a spout of a size row on the water, a low spurt (the kit's
	 * Skip, along Way), a thrower's discharge (the kit's Muzzle, along Way), a white jet (the kit's Steam, its vent, Across
	 * wide for Seconds, by its Id) or a smoke puff (the kit's CookOff: one pop over Seconds, Across wide, no jet). */
	enum class EDue : uint8
	{
		Spout,
		Spurt,
		Discharge,
		Jet,
		Puff,
	};
	struct FDue
	{
		double At = 0.0;
		EDue Kind = EDue::Spout;
		ConvoyLook::P3 Where, Way;
		FString Row;
		double Across = 0.0, Seconds = 0.0;
		int32 Id = 0;
	};
	/** A charge of a pattern or a bomb of the ahead thrower: when the pattern went in, and its shot. */
	struct FCharge
	{
		double T0 = 0.0;
		ConvoyLook::DropShot Shot;
		bool bAhead = false;
	};
	struct FStar
	{
		int32 Key = 0;
		ConvoyLook::StarIn In;
		bool bTrail = false;
	};
	/** A rescuer (the show's Rescue): her key, until when the scene has her standing by, her nets. */
	struct FRescue
	{
		int32 Key = 0;
		double Until = 0.0, SteppedAt = -1.0;
		std::vector<ConvoyLook::NetHung> Nets;
	};

	TWeakObjectPtr<USceneComponent> Root;
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	TArray<TWeakObjectPtr<UPointLightComponent>> Lamps;
	/** Bound each step (Steer): good only for that step. */
	AAirStage* Stage = nullptr;
	FBattleEffects* Kit = nullptr;
	const SeaShow::Show* Show = nullptr;
	bool* OnWater = nullptr;
	double UnitsPerMetre = 100.0;
	double Now = 0.0, SteppedAt = -1.0;
	bool bSkipping = false;
	bool bBegun = false;
	int32 SectionsLaid = 0;
	/** Each section's shape as last made (ConvoyLooksParts::Sections of them): made afresh only when it changes. */
	ConvoyLook::MeshShape Shapes[3];

	TMap<int32, FBoatKept> Boats;
	TArray<FDue> Due;
	TArray<FFresh> Fresh;
	TArray<FCharge> Charges;
	TArray<FStar> Stars;
	TArray<FRescue> Rescues;
	TSet<int32> Ended;

	void Begin();
	void Clear();
	void Step();
	void StepBoats();
	void PlayDue();
	void FlyCharges();
	void LightStars();
	void StepNets();
	void Lay();
	void Drop(const SeaShow::Fx& E);
	void Burst(const SeaShow::Fx& E);
	/** The step's bursts, each at its own moment of the ripple (bFilm; without it Burst lays each at once). */
	void FireFresh();
	/** One burst's spouts, from the moment T it goes off. */
	void LaySpouts(const FFresh& B, double T);
	void End(const SeaShow::Fx& E, bool bInSkip);
	/** The light on the sea at a board point (0 to 1): the sky's and the burning flares'. */
	double LitAt(const ConvoyLook::P3& At) const;
	FVector World(const ConvoyLook::P3& P) const;
};
