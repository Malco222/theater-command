// The air battle's deep sound (the ship list's row "deepsound", -TheaterDeepSound; Brian, 25 December 2026: "I want
// dramatic and deep sounds"): a bomb or a torpedo striking a ship, a ship blowing up, and the loops of the ships and the
// cities that burn, as the deep mix's "air" block names them (Battle/DeepSound.h, Content/Data/Sound/mix-deep.json). The
// takes that stand in for today's are swapped in where every take starts (AAirBattle::Sound). With the row off the kit is
// empty and nothing here is reached, or it returns at once.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirStage.h"
#include "Battle/BattleMix.h"
#include "Camera/CameraActor.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TheaterCommand.h"

#include <string>
#include <vector>

namespace
{
	float AirDeepGain(double Db)
	{
		return static_cast<float>(FMath::Pow(10.0, Db / 20.0));
	}
}

void AAirBattle::DeepOpen(const FString& MixText)
{
	FAirBattleState& S = *State;
	BattleMix::ReadKit(MixText, "air", S.Recording.Seed ? S.Recording.Seed : 238, S.Deep);
	TWeakObjectPtr<AAirBattle> Weak(this);
	S.Deep.Dice.Has = [Weak](const std::string& Name) { return Weak.IsValid() && Weak->SoundOf(UTF8_TO_TCHAR(Name.c_str())) != nullptr; };
	for (const std::string& Name : S.Deep.Names())
	{
		SoundOf(UTF8_TO_TCHAR(Name.c_str())); // (fetched now, not in the fight)
	}
	BattleMix::ReadLightGuns(MixText, S.Recording.Seed ? S.Recording.Seed : 238, S.LightGuns);
	S.LightGuns.Dice.Has = S.Deep.Dice.Has;
	for (const std::string& Name : S.LightGuns.Names())
	{
		SoundOf(UTF8_TO_TCHAR(Name.c_str()));
	}
	if (S.LightGuns.bOn)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the ships' light guns have takes of their own: 20 and 25 mm %s, 40 mm %s."), S.LightGuns.Plays(1) ? TEXT("yes") : TEXT("no"), S.LightGuns.Plays(2) ? TEXT("yes") : TEXT("no"));
	}
}

void AAirBattle::ArmsOpen(const FString& MixText)
{
	ArmsSound::Air& Arms = State->Arms;
	BattleMix::ReadArms(MixText, Arms);
	if (!Arms.bOn)
	{
		return;
	}
	int32 There = 0;
	for (const std::string& Name : Arms.Takes)
	{
		There += SoundOf(UTF8_TO_TCHAR(Name.c_str())) ? 1 : 0; // (fetched now, not in the fight)
	}
	UE_LOG(LogTheater, Display, TEXT("Air battle: the aircraft's guns, the rounds that strike and two aircraft colliding have takes of their own: %d of %d found."), There, static_cast<int32>(Arms.Takes.size()));
}

void AAirBattle::GunRings(int32 Gun, const UAudioComponent* Burst)
{
	const FVector At = Burst ? Burst->GetComponentLocation() : FVector::ZeroVector;
	const double Metres = Burst && Eye ? FVector::Dist(At, Eye->GetActorLocation()) / UnitsPerMetre : 0.0;
	ArmsSound::Air::Burst Last;
	if (!State->Arms.Rings(Gun, Burst != nullptr, Metres, RealT, Last))
	{
		return;
	}
	const std::string Picked = State->Deep.Dice.Pick(*Last.End, Metres);
	if (Picked.empty())
	{
		return;
	}
	const FString Take = UTF8_TO_TCHAR(Picked.c_str());
	const float Volume = static_cast<float>(Last.Power) * AirDeepGain(Last.End->Db);
	if (Last.bOwn)
	{
		SoundAtEye(*Take, Volume, 0.0f, false, 4.0f);
		return;
	}
	SoundNow(*Take, *Take, At, TEXT("air_guns"), Volume, 0.0f, 0.0f, Metres < 300.0 ? 3.0f : 1.0f, 0.0);
}

void AAirBattle::LightGunsHeard()
{
	ShipGunSound::Guns& LightGuns = State->LightGuns;
	if (!LightGuns.bOn)
	{
		return;
	}
	std::vector<ShipGunSound::Cue> Begin;
	std::vector<int> Hush;
	LightGuns.Frame(RealT, Begin, Hush);
	for (const int Battery : Hush)
	{
		TArray<TWeakObjectPtr<UAudioComponent>> Playing;
		GunTakes.MultiFind(Battery, Playing);
		GunTakes.Remove(Battery);
		for (const TWeakObjectPtr<UAudioComponent>& Take : Playing)
		{
			if (Take.IsValid())
			{
				Take->FadeOut(static_cast<float>(LightGuns.FadeOut), 0.0f);
			}
		}
	}
	for (const ShipGunSound::Cue& Cue : Begin)
	{
		const FString Take = UTF8_TO_TCHAR(Cue.Take.c_str());
		if (UAudioComponent* Played = SoundNow(*Take, *Take, FVector(Cue.X, Cue.Y, Cue.Z), UTF8_TO_TCHAR(LightGuns.Family.c_str()), AirDeepGain(Cue.Db), 0.0f, 0.0f, 0.0f, 0.0))
		{
			GunTakes.Remove(Cue.Battery); // (the take before it, its firing over, is left to ring out under this one)
			GunTakes.Add(Cue.Battery, Played);
		}
	}
}

bool AAirBattle::SoundDeep(const DeepSound::Choice* Row, const FVector& Where, const TCHAR* Family)
{
	// (false with the row off, for a row the deep mix has not, or when the game has none of its takes)
	if (!Row || !State.IsValid())
	{
		return false;
	}
	DeepSound::Kit& Deep = State->Deep;
	const double Metres = Eye ? FVector::Dist(Where, Eye->GetActorLocation()) / UnitsPerMetre : 0.0;
	const std::string Take = Deep.Dice.Pick(*Row, Metres);
	if (Take.empty())
	{
		return false;
	}
	// (after its flash, as a bomb's burst is: none within 150 m, at most 3 s)
	const float After = static_cast<float>(Row->After + (Metres < 150.0 ? 0.0 : FMath::Min(3.0, Metres / 343.0)));
	const FString Kin = Row->Family.empty() ? FString(Family) : FString(UTF8_TO_TCHAR(Row->Family.c_str()));
	Sound(UTF8_TO_TCHAR(Take.c_str()), Where, *Kin, AirDeepGain(Row->Db), After, 0.0f, 0.0f, 0.0f, Deep.BigWithin(*Row));
	return true;
}

bool AAirBattle::SoundShipHit(int32 Ship, const std::string& What, double Weight, const FVector& Where)
{
	// (air.shipHits: the blow on the ship itself, where today only the bomb's crump is heard, and nothing at all of a
	// torpedo's. The flight core tells a bomb that carries a blow twice in one frame, as the bomb and as the ship's hit: the
	// second is heard in the first)
	FAirBattleState& S = *State;
	const DeepSound::Choice* Row = S.Deep.Struck(What, Weight);
	if (!Row)
	{
		return false;
	}
	double& Last = S.DeepHitAt.emplace(Ship, -10.0).first->second;
	if (RealT - Last < 0.25)
	{
		return true;
	}
	if (!SoundDeep(Row, Where, TEXT("explosions")))
	{
		return false;
	}
	Last = RealT;
	SoundDeep(S.Deep.Shed(DeepSound::Kit::ShedBy(What, Weight), RealT), Where, TEXT("explosions")); // (air.debris: what it tore off, falling in the sea)
	return true;
}

void AAirBattle::DeepFires()
{
	// (what burns in the picture: a ship by the fires the stage draws on her or the oil that burns where she went down; a
	// city by the fires lit so far, those near each other heard as one)
	FAirBattleState& S = *State;
	const double Now = S.Show.AirNow();
	std::vector<DeepSound::Fire> Alight;
	if (S.Deep.ShipFires.Any() && Stage)
	{
		const double SeaUp = World(0.0, 0.0, 0.0).Z / UnitsPerMetre;
		for (const TPair<int32, FString>& Named : ShipNames)
		{
			FVector At = FVector::ZeroVector;
			const int32 OnDeck = Stage->FiresOn(Named.Key, Now);
			const bool bOil = Stage->OilBurns(Named.Key);
			if ((OnDeck <= 0 && !bOil) || !Stage->ShipAt(Named.Key, At))
			{
				continue;
			}
			At /= UnitsPerMetre;
			if (At.Z < SeaUp - 8.0)
			{
				if (!bOil)
				{
					continue; // (gone under, and her fires with her)
				}
				At.Z = SeaUp;
			}
			Alight.push_back({ Named.Key, At.X, At.Y, At.Z + 8.0, FMath::Max(static_cast<double>(OnDeck), bOil ? 3.0 : 1.0) });
		}
	}
	DeepLoops(S.Deep.ShipFires, Alight, ShipFireLoops);
	Alight.clear();
	if (S.Deep.CityFires.Any())
	{
		const std::vector<AirCityFire::Fire>& Lit = S.City.Fires();
		for (size_t K = 0; K < S.CityLit && K < Lit.size(); ++K)
		{
			const FVector At = World(Lit[K].X, Lit[K].Y, S.Show.Ground ? S.Show.Ground(Lit[K].X, Lit[K].Y) : 0.0) / UnitsPerMetre;
			Alight.push_back({ Lit[K].Number, At.X, At.Y, At.Z + 10.0, 1.0 });
		}
		Alight = DeepSound::FiresTogether(Alight, S.Deep.CityFires.Together);
	}
	DeepLoops(S.Deep.CityFires, Alight, CityFireLoops);
}

void AAirBattle::DeepLoops(const DeepSound::Blaze& Burn, const std::vector<DeepSound::Fire>& Alight, TMap<int32, TObjectPtr<UAudioComponent>>& Loops)
{
	if (!Eye || (Alight.empty() && Loops.Num() == 0))
	{
		return;
	}
	USoundAttenuation* const Kin = FamilyOf(UTF8_TO_TCHAR(Burn.Family.c_str()));
	const double Reach = Burn.Reach(Kin ? (Kin->Attenuation.AttenuationShapeExtents.X + Kin->Attenuation.FalloffDistance) / UnitsPerMetre : 0.0);
	const FVector Ear = Eye->GetActorLocation() / UnitsPerMetre;
	std::vector<long long> Heard;
	for (const TPair<int32, TObjectPtr<UAudioComponent>>& Pair : Loops)
	{
		Heard.push_back(Pair.Key);
	}
	const std::vector<size_t> Keep = DeepSound::NearestFires(Alight, Ear.X, Ear.Y, Ear.Z, Reach, Burn.Most, Heard);
	for (auto It = Loops.CreateIterator(); It; ++It)
	{
		bool bKept = false;
		for (const size_t K : Keep)
		{
			bKept = bKept || Alight[K].Number == It.Key();
		}
		UAudioComponent* Player = It.Value().Get();
		const bool bPlays = IsValid(Player) && Player->IsPlaying();
		if (bKept && bPlays)
		{
			continue;
		}
		if (bPlays)
		{
			Player->FadeOut(static_cast<float>(Burn.FadeOut), 0.0f);
		}
		It.RemoveCurrent(); // (put out, or out of hearing and stopped by the engine: begun again below if it is kept)
	}
	for (const size_t K : Keep)
	{
		const DeepSound::Fire& One = Alight[K];
		const int32 Key = static_cast<int32>(One.Number);
		const FVector At = FVector(One.X, One.Y, One.Z) * UnitsPerMetre;
		const float Volume = AirDeepGain(Burn.Loops.Db + DeepSound::LouderBy(One.Size)) * MasterGain * DuckLoopsGain;
		TObjectPtr<UAudioComponent>* Found = Loops.Find(Key);
		if (UAudioComponent* Player = Found ? Found->Get() : nullptr)
		{
			Player->SetWorldLocation(At);
			Player->SetVolumeMultiplier(Volume);
			continue;
		}
		const std::string Take = State->Deep.Dice.Loop(Burn.Loops, One.Number);
		USoundBase* Loop = Take.empty() ? nullptr : SoundOf(UTF8_TO_TCHAR(Take.c_str()), true);
		if (UAudioComponent* Made = Loop ? Lay(Loop, &At, Kin, Volume, 0.0f, 0.0f) : nullptr)
		{
			Made->FadeIn(static_cast<float>(Burn.FadeIn), 1.0f); // (a share of the player's own volume)
			Loops.Add(Key, Made);
		}
	}
}

void AAirBattle::DeepEnd()
{
	for (TMap<int32, TObjectPtr<UAudioComponent>>* Loops : { &ShipFireLoops, &CityFireLoops })
	{
		for (const TPair<int32, TObjectPtr<UAudioComponent>>& Pair : *Loops)
		{
			if (IsValid(Pair.Value))
			{
				Pair.Value->Stop();
			}
		}
		Loops->Reset();
	}
}
