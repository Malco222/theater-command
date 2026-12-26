// The camera (11 December 2026, Brian's items 13, 14, 15 and 25 after his play of a 3D air battle; the camera helper,
// branch air/camera). The scene's side of five rows of the Battle rules card, each read once as a battle opens
// (CameraRowsRead); their plain C++ is AirDesk's (PaceEase, KeepRide, NearestSquadron, GoneWords, Flyover::BeginClimb,
// PlaneAt, ModelName, LockLabel, LockFov), Battle/FreeEye's and the flight core's (AirShow::Show::SetNoStall), all
// flown by the cloud's Tools/air_show/air_camera_test. Looks only: nothing here is read by the rules, and with a row
// off its part here is never called or returns at once.
//   "The clock eases between its speeds" (flyPaceEase, item 14): AAirBattle::Tick.
//   "No fighter stops in the air" (flyNoStall, item 14): the flight core.
//   "A squadron you follow stays followed" (flyFollowKeep, item 13): PickCamera, RideCamera, FollowWatch, FollowOn and
//     AimEye's close view.
//   "The defence climbs in the opening" (flyClimbShot, item 15): Tick's flyover and Draw.
//   "Click an aircraft to fly with it" (flyLockOn, item 25): PickCamera, LockOn, AimLock, LockLetGo, LockGlide; and a ship
//     the same (24 December 2026, AIR-SCENE.md item 158): ShipUnder, AimShip, Battle/AirShipStay.
// And the eye's lens: "The dark film look in the air" (flyFilmLook, 24 December 2026): FilmLook, as the eye is made.

#include "Battle/AirBattle.h"

#include "Battle/AirBattleState.h"
#include "Battle/AirDesk.h"
#include "Battle/AirFilmLook.h"
#include "Battle/AirShipStay.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"
#include "Battle/FreeEye.h"
#include "Battle/LandLive.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Campaign/FilmCritic.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TheaterCommand.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace
{
	/** (AirParts::TellCut's twin: AirParts is AirBattle.cpp's own) The camera manager told the frame is a cut, so the
	 * upscaler's history and the motion blur are not carried across it. */
	void CameraCut(UWorld* Here)
	{
		if (FilmCritic::On()) { FilmCritic::NoteCut(); }
		if (APlayerController* Controller = Here ? Here->GetFirstPlayerController() : nullptr)
		{
			if (Controller->PlayerCameraManager)
			{
				Controller->PlayerCameraManager->SetGameCameraCutThisFrame();
			}
		}
	}

	/** (AirParts::Wide's twin) UTF-8 to the engine's text. */
	FString CameraWide(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}

	/** The ground under the locked eye for FreeEye (the sea 0, as the flight core has it). */
	struct FLockFloor : FreeEye::World
	{
		const AirShow::Show* Show = nullptr;
		double Floor(double X, double Y) const override
		{
			return Show && Show->Ground ? Show->Ground(X, Y) : 0.0;
		}
	};

	const AirShow::PlaneOut* PlaneOf(const std::vector<AirShow::PlaneOut>& Planes, int Key)
	{
		for (const AirShow::PlaneOut& P : Planes)
		{
			if (P.Key == Key)
			{
				return &P;
			}
		}
		return nullptr;
	}

	/** The picture's width over its height (16:9 when the viewport is not known yet). */
	double AspectOf(const FAirBattleState& S)
	{
		return S.ViewportPixels.X > 0.0 && S.ViewportPixels.Y > 0.0 ? S.ViewportPixels.X / S.ViewportPixels.Y : 16.0 / 9.0;
	}
}

void AAirBattle::FilmLook(FPostProcessSettings& Lens) const
{
	// (without the battles' grade there is nothing to lay it over)
	if (!State.IsValid() || !FLandLive::RuleNow(TEXT("flyFilmLook")) || FParse::Param(FCommandLine::Get(), TEXT("TheaterNoBattleGrade")))
	{
		return;
	}
	const bool bOverLand = State->Board.StageKey.empty() && !State->Board.Land.empty(); // (as the grade's warmth is told)
	const AirFilmLook::Lens* Film = AirFilmLook::Of(State->Board.bNight, bOverLand);
	if (!Film)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the dark film look is left out by night."));
		return;
	}
	AirFilmLook::Lens L = *Film;
	FString Asked;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterAirFilm="), Asked, false)) // (others to try, in the header's order)
	{
		TArray<FString> Parts;
		Asked.ParseIntoArray(Parts, TEXT(","), false);
		double* Into[] = { &L.Stops, &L.Contrast, &L.DarkGain, &L.DarkMost, &L.Darks, &L.Middles, &L.Brights, &L.Red, &L.Blue };
		for (int32 K = 0; K < Parts.Num() && K < static_cast<int32>(UE_ARRAY_COUNT(Into)); ++K)
		{
			if (!Parts[K].TrimStartAndEnd().IsEmpty())
			{
				*Into[K] = FCString::Atod(*Parts[K]);
			}
		}
	}
	const auto All = [](double Of) { return FVector4(Of, Of, Of, 1.0); };
	Lens.bOverride_AutoExposureBias = true;
	Lens.AutoExposureBias = static_cast<float>(FMath::Clamp(L.Stops, -4.0, 4.0));
	Lens.bOverride_ColorContrast = true;
	Lens.ColorContrast = All(FMath::Clamp(L.Contrast, 0.5, 2.0));
	Lens.bOverride_ColorGainShadows = true;
	Lens.ColorGainShadows = All(FMath::Clamp(L.DarkGain, 0.25, 4.0));
	Lens.bOverride_ColorCorrectionShadowsMax = true;
	Lens.ColorCorrectionShadowsMax = static_cast<float>(FMath::Clamp(L.DarkMost, 0.01, 0.5));
	Lens.bOverride_ColorSaturationShadows = true;
	Lens.ColorSaturationShadows = All(FMath::Clamp(L.Darks, 0.0, 2.0));
	Lens.bOverride_ColorSaturationMidtones = true;
	Lens.ColorSaturationMidtones = All(FMath::Clamp(L.Middles, 0.0, 2.0));
	Lens.bOverride_ColorSaturationHighlights = true;
	Lens.ColorSaturationHighlights = All(FMath::Clamp(L.Brights, 0.0, 2.0));
	Lens.bOverride_ColorGain = true;
	Lens.ColorGain = FVector4(FMath::Clamp(L.Red, 0.5, 1.5), 1.0, FMath::Clamp(L.Blue, 0.5, 1.5), 1.0);
	UE_LOG(LogTheater, Display, TEXT("Air battle: the dark film look is on (%s): %.2f stops, contrast %.2f, the darks up to %.2f given %.2f times their light back; colour kept %.2f, %.2f, %.2f; red %.2f, blue %.2f."),
		bOverLand ? TEXT("over land") : TEXT("at sea or over an island"), L.Stops, L.Contrast, L.DarkMost, L.DarkGain, L.Darks, L.Middles, L.Brights, L.Red, L.Blue);
}

void AAirBattle::CameraRowsRead()
{
	FAirBattleState& S = *State;
	S.bPaceEase = FLandLive::RuleNow(TEXT("flyPaceEase"));
	S.bFollowKeep = FLandLive::RuleNow(TEXT("flyFollowKeep"));
	S.bClimbShot = FLandLive::RuleNow(TEXT("flyClimbShot"));
	S.bHomeField = S.bClimbShot && FLandLive::RuleNow(TEXT("flyHomeField")); // (AirBattleHome.cpp)
	S.bLockOn = FLandLive::RuleNow(TEXT("flyLockOn"));
	const bool bNoStall = FLandLive::RuleNow(TEXT("flyNoStall"));
	S.Show.SetNoStall(bNoStall);
	// (in the log only with one of them on, so that with all off the log is as it was, line for line)
	if (S.bPaceEase || S.bFollowKeep || S.bClimbShot || S.bLockOn || bNoStall)
	{
		UE_LOG(LogTheater, Display, TEXT("Air battle: the camera's rows: \"The clock eases between its speeds\" (flyPaceEase) %s; \"No fighter stops in the air\" (flyNoStall) %s; \"A squadron you follow stays followed\" (flyFollowKeep) %s; \"The defence climbs in the opening\" (flyClimbShot) %s; \"Click an aircraft to fly with it\" (flyLockOn) %s."),
			S.bPaceEase ? TEXT("on") : TEXT("off"), bNoStall ? TEXT("on") : TEXT("off"), S.bFollowKeep ? TEXT("on") : TEXT("off"),
			S.bClimbShot ? TEXT("on") : TEXT("off"), S.bLockOn ? TEXT("on") : TEXT("off"));
	}
}

int32 AAirBattle::TagBoxUnder(const FVector2D& Pixel) const
{
	const FAirBattleState& S = *State;
	for (auto Box = S.TagBoxes.rbegin(); Box != S.TagBoxes.rend(); ++Box)
	{
		if (S.TagAt.count(Box->Id) && Pixel.X >= Box->Min.X && Pixel.X <= Box->Max.X && Pixel.Y >= Box->Min.Y && Pixel.Y <= Box->Max.Y)
		{
			return Box->Id;
		}
	}
	return -1;
}

int32 AAirBattle::PlaneUnder(const FVector2D& Pixel) const
{
	const FAirBattleState& S = *State;
	APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Controller || !Eye || S.ViewportPixels.X <= 0.0)
	{
		return -1;
	}
	// (each aircraft's spot: its middle on the picture, its half span there through the lens across, its distance)
	const FVector EyeAt = Eye->GetActorLocation();
	const FVector Ahead = Eye->GetActorForwardVector();
	const double Across = FMath::Clamp(static_cast<double>(Eye->GetCameraComponent()->FieldOfView), 5.0, 150.0);
	const double PixelsPerUnit = S.ViewportPixels.X * 0.5 / FMath::Tan(FMath::DegreesToRadians(Across * 0.5));
	std::vector<AirDesk::Spot> Spots;
	for (const AirShow::PlaneOut& P : S.Show.Planes())
	{
		if (!P.bShown || P.bFalling || P.bOnGround || P.Group < 0)
		{
			continue;
		}
		const FVector At = World(P.At.X, P.At.Y, P.At.Z);
		const double Depth = FVector::DotProduct(At - EyeAt, Ahead);
		FVector2D OnScreen;
		if (Depth <= 0.0 || !Controller->ProjectWorldLocationToScreen(At, OnScreen, false))
		{
			continue;
		}
		AirDesk::Spot& Spot = Spots.emplace_back();
		Spot.Key = P.Key;
		Spot.X = OnScreen.X;
		Spot.Y = OnScreen.Y;
		Spot.Radius = 0.5 * FMath::Max(P.Span, 8.0) * UnitsPerMetre / Depth * PixelsPerUnit;
		Spot.Depth = Depth / UnitsPerMetre;
	}
	return AirDesk::PlaneAt(Spots, Pixel.X, Pixel.Y);
}

int32 AAirBattle::ShipUnder(const FVector2D& Pixel) const
{
	static const bool bLeftOut = FParse::Param(FCommandLine::Get(), TEXT("TheaterAirNoShipStay"));
	const FAirBattleState& S = *State;
	APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (bLeftOut || !Controller || !Eye || S.ViewportPixels.X <= 0.0)
	{
		return -1;
	}
	// (each ship's line from bow to stern on the picture, half way up her sides, and how far about it she reaches there: her
	// beam, or her height from the side)
	const FVector EyeAt = Eye->GetActorLocation();
	const FVector Ahead = Eye->GetActorForwardVector();
	const double Across = FMath::Clamp(static_cast<double>(Eye->GetCameraComponent()->FieldOfView), 5.0, 150.0);
	const double PixelsPerUnit = S.ViewportPixels.X * 0.5 / FMath::Tan(FMath::DegreesToRadians(Across * 0.5));
	std::vector<AirShipStay::Hull> Hulls;
	for (const AirShow::Ship& Ship : S.Show.Ships())
	{
		const double Half = 0.5 * Ship.Long, Up = 0.04 * Ship.Long;
		const double East = FMath::Sin(Ship.Face) * Half, North = FMath::Cos(Ship.Face) * Half;
		const FVector Bow = World(Ship.At.X + East, Ship.At.Y + North, Up), Stern = World(Ship.At.X - East, Ship.At.Y - North, Up);
		const double Depth = FVector::DotProduct((Bow + Stern) * 0.5 - EyeAt, Ahead);
		FVector2D BowOn, SternOn;
		if (FVector::DotProduct(Bow - EyeAt, Ahead) <= 0.0 || FVector::DotProduct(Stern - EyeAt, Ahead) <= 0.0
			|| !Controller->ProjectWorldLocationToScreen(Bow, BowOn, false) || !Controller->ProjectWorldLocationToScreen(Stern, SternOn, false))
		{
			continue;
		}
		AirShipStay::Hull& Hull = Hulls.emplace_back();
		Hull.Id = Ship.Id;
		Hull.BowX = BowOn.X;
		Hull.BowY = BowOn.Y;
		Hull.SternX = SternOn.X;
		Hull.SternY = SternOn.Y;
		Hull.About = 0.5 * FMath::Max(Ship.Beam, 0.1 * Ship.Long) * UnitsPerMetre / Depth * PixelsPerUnit;
		Hull.Depth = Depth / UnitsPerMetre;
	}
	const int Id = AirShipStay::ShipAt(Hulls, Pixel.X, Pixel.Y);
	return Id >= 0 ? AirShipStay::KeyOf(Id) : -1;
}

FString AAirBattle::ShipHint(const FVector2D& Pixel) const
{
	if (!State.IsValid() || !State->bLockOn || State->bClose || State->bCard || State->bFlying)
	{
		return FString();
	}
	const int32 Key = ShipUnder(Pixel);
	const AirShow::Ship* Her = Key != State->LockKey ? AirShipStay::ShipOf(State->Show, Key) : nullptr;
	if (!Her || TagBoxUnder(Pixel) >= 0 || PlaneUnder(Pixel) >= 0) // (a squadron's mark or an aircraft over her is what a click takes)
	{
		return FString();
	}
	return CameraWide(AirShipStay::Words(*Her, State->Desk.ShipSeen(Her->Id), ", ")) + TEXT(". Click to stay with her.");
}

bool AAirBattle::PickCamera(const FVector2D& Pixel, bool bAdd)
{
	FAirBattleState& S = *State;
	if (S.bCard || S.bFlying)
	{
		return false;
	}
	const int32 Id = TagBoxUnder(Pixel);
	// The lock (flyLockOn), outside the close view: an aircraft under the click (not a tag) is flown with; a click off
	// it lets go, and on the sky that is all it does (Brian: "if you click off it then you can move around again").
	if (S.bLockOn && !S.bClose)
	{
		const int32 Key = Id < 0 ? PlaneUnder(Pixel) : -1;
		if (Key >= 0)
		{
			LockOn(Key);
			return true;
		}
		// (else a ship under it is gone to and stayed with; a click on the one he is with changes nothing)
		const int32 Ship = Id < 0 ? ShipUnder(Pixel) : -1;
		if (Ship >= 0)
		{
			if (Ship != S.LockKey)
			{
				LockOn(Ship);
			}
			return true;
		}
		if (S.LockKey >= 0)
		{
			LockLetGo(TEXT("a click off it"));
			if (Id < 0)
			{
				return true;
			}
		}
	}
	if (!S.bFollowKeep)
	{
		return false; // (the lock's row alone: the old pick, its nearest formation within 60 px included)
	}
	// The follow (flyFollowKeep): a squadron is taken only on its tag as drawn, or in the close view on one of its
	// aircraft (that aircraft ridden); never the formation nearest the click within 60 px, which took another squadron
	// on a click beside the one watched (item 13). The sky clicked lets go of the hand as before, and the camera stays.
	if (Id < 0 && S.bClose)
	{
		const int32 Key = PlaneUnder(Pixel);
		const AirShow::PlaneOut* P = Key >= 0 ? PlaneOf(S.Show.Planes(), Key) : nullptr;
		if (P && S.TagOf(P->Group))
		{
			RideOn(P->Group, Key);
			return true;
		}
	}
	const AirDesk::Tag* Tag = Id >= 0 ? S.TagOf(Id) : nullptr;
	if (!bAdd)
	{
		S.Hand.clear();
	}
	if (!Tag)
	{
		return true;
	}
	if (Tag->bMine && std::find(S.Hand.begin(), S.Hand.end(), Id) == S.Hand.end())
	{
		S.Hand.push_back(Id);
	}
	if (Tag->bMine)
	{
		TakeWithIt(Pixel, Id); // (release 2, the row flyWingCards: one name for a formation's squadrons)
	}
	S.Watch = Id;
	if (S.bClose && Id != S.RideGroup)
	{
		const int Key = AirDesk::RideStep(S.Show.Planes(), Id, -1, 0);
		if (Key >= 0)
		{
			RideOn(Id, Key);
		}
	}
	return true;
}

bool AAirBattle::RideCamera(const FVector2D& Pixel)
{
	FAirBattleState& S = *State;
	const int32 Id = TagBoxUnder(Pixel);
	if (Id < 0)
	{
		// (the aircraft under the double click ridden, not its squadron's leader nor the nearest formation's)
		const int32 Key = PlaneUnder(Pixel);
		const AirShow::PlaneOut* P = Key >= 0 ? PlaneOf(S.Show.Planes(), Key) : nullptr;
		if (P && S.TagOf(P->Group))
		{
			RideOn(P->Group, Key);
			if (S.bFollowKeep)
			{
				S.Watch = P->Group;
			}
			return true;
		}
	}
	if (!S.bFollowKeep)
	{
		return false; // (the lock's row alone: the old double click on a tag)
	}
	if (Id < 0 || !S.TagOf(Id))
	{
		return true; // (the sky: nothing)
	}
	const int Key = AirDesk::RideStep(S.Show.Planes(), Id, -1, 0);
	if (Key < 0)
	{
		S.Note = "That squadron has no aircraft in the air to ride.";
		S.NoteAge = 0.0;
		return true;
	}
	S.Watch = Id;
	RideOn(Id, Key);
	return true;
}

void AAirBattle::LockOn(int32 Key)
{
	FAirBattleState& S = *State;
	const bool bWasShip = AirShipStay::IdOf(S.LockKey) >= 0;
	if (const AirShow::Ship* Her = AirShipStay::ShipOf(S.Show, Key))
	{
		// (from the strategy view, or from an aircraft, the eye begins where it stands, AimShip; from another ship it is
		// FreeEye's glide, or its cut where she is far across the fleet)
		if (bWasShip && S.bLockBegun)
		{
			WantShip(*Her);
		}
		else
		{
			S.bLockBegun = false;
		}
		S.LockKey = Key;
		S.LockFallT = -1.0;
		S.LockGlideT = -1.0;
		S.LockTurn = S.LockTilt = S.LockZoom = 0.0;
		S.LockLabel = AirShipStay::Words(*Her, S.Desk.ShipSeen(Her->Id), " \xC2\xB7 ");
		UE_LOG(LogTheater, Display, TEXT("Air battle: the camera stays with ship %d, %s (\"Click an aircraft to fly with it\", flyLockOn; -TheaterAirNoShipStay: aircraft only)."), Her->Id, *CameraWide(S.LockLabel));
		return;
	}
	const AirShow::PlaneOut* P = PlaneOf(S.Show.Planes(), Key);
	if (!P)
	{
		return;
	}
	// (from the strategy view the eye begins where it stands, AimLock; a second aircraft is a skip, FreeEye's glide onto
	// it from where the eye is, the same heading, tilt and boom in spans)
	if (S.LockKey < 0 || bWasShip)
	{
		S.bLockBegun = false;
	}
	else
	{
		S.Lock.Want(S.Lock.WantHeading(), S.Lock.WantTilt(), S.Lock.ZoomOf(FMath::Max(P->Span, 8.0) * AirDesk::LockArmSpans));
	}
	S.LockKey = Key;
	S.LockFallT = -1.0;
	S.LockGlideT = -1.0;
	S.LockTurn = S.LockTilt = S.LockZoom = 0.0;
	// Its label: its type, its squadron, and who flies her where the battle knows (the group's named ace in its lead).
	std::string Unit, Who;
	const auto Found = S.Show.Groups().find(P->Group);
	if (const AirDesk::Tag* Tag = S.TagOf(P->Group))
	{
		Unit = Tag->Name;
	}
	else if (Found != S.Show.Groups().end())
	{
		Unit = Found->second.Name;
	}
	if (Found != S.Show.Groups().end() && !Found->second.AceName.empty())
	{
		int32 Lead = TNumericLimits<int32>::Max();
		if (const int32* Known = AceLead.Find(P->Group))
		{
			Lead = *Known;
		}
		else
		{
			for (const AirShow::PlaneOut& Each : S.Show.Planes())
			{
				if (Each.Group == P->Group)
				{
					Lead = FMath::Min(Lead, Each.Key);
				}
			}
		}
		if (Lead == Key)
		{
			Who = Found->second.AceName;
		}
	}
	S.LockLabel = AirDesk::LockLabel(AirDesk::ModelName(P->Model), Unit, Who);
	UE_LOG(LogTheater, Display, TEXT("Air battle: the camera flies with aircraft %d, %s (\"Click an aircraft to fly with it\", flyLockOn)."), Key, *CameraWide(S.LockLabel));
}

void AAirBattle::LockDrop()
{
	FAirBattleState& S = *State;
	S.LockKey = -1;
	S.bLockBegun = false;
	S.LockGlideT = -1.0;
	S.LockFallT = -1.0;
	S.LockLabel.clear();
	S.LockLabelAt = FVector2D(-1.0, -1.0);
}

void AAirBattle::LockLetGo(const TCHAR* Why)
{
	FAirBattleState& S = *State;
	if (S.LockKey < 0)
	{
		return;
	}
	const AirShow::PlaneOut* P = PlaneOf(S.Show.Planes(), S.LockKey);
	const int Group = P ? P->Group : -1;
	UE_LOG(LogTheater, Display, TEXT("Air battle: the camera lets go of aircraft %d (%s)."), S.LockKey, Why);
	const bool bWasBegun = S.bLockBegun;
	LockDrop();
	if (Eye && bWasBegun)
	{
		// (the strategy view takes the lock's heading and tilt, and the eye glides into it from where it was)
		S.LockGlideT = 0.0;
		S.LockGlideEye = Eye->GetActorLocation();
		S.LockGlideFacing = Eye->GetActorRotation();
		Yaw = FMath::RadiansToDegrees(S.Lock.Heading());
		Pitch = FMath::Clamp(-FMath::RadiansToDegrees(S.Lock.Tilt()), -80.0, 10.0);
		S.ViewTurn = AirView::Turn();
		S.bViewHand = true; // (row flyFightView: the way he looked from the lock is his)
	}
	bLookSet = false;
	// (with the follow's row on, the strategy view stays on its squadron, not the fight)
	if (S.bFollowKeep && Group >= 0 && !AirDesk::RideLine(S.Show.Planes(), Group).empty())
	{
		S.Watch = Group;
	}
}

bool AAirBattle::AimLock(double Real)
{
	FAirBattleState& S = *State;
	if (S.LockKey < 0 || !Eye)
	{
		return false;
	}
	if (AirShipStay::IdOf(S.LockKey) >= 0)
	{
		return AimShip(Real);
	}
	const AirShow::PlaneOut* P = PlaneOf(S.Show.Planes(), S.LockKey);
	if (!P || !P->bShown)
	{
		LockLetGo(TEXT("it is out of sight"));
		return false;
	}
	// (shot down, or down on the ground: the eye stays on the fall LockFallS real seconds, then lets go)
	if (P->bFalling || P->bOnGround)
	{
		S.LockFallT = S.LockFallT < 0.0 ? 0.0 : S.LockFallT + Real;
		if (S.LockFallT > AirDesk::LockFallS)
		{
			LockLetGo(P->bFalling ? TEXT("it went down") : TEXT("it is on the ground"));
			return false;
		}
	}
	UCameraComponent* Lens = Eye->GetCameraComponent();
	const double U = UnitsPerMetre;
	const double Aspect = AspectOf(S);
	const double Span = FMath::Max(P->Span, 8.0);
	const FreeEye::Vec Anchor{ P->At.X, P->At.Y, P->At.Z };
	if (!S.bLockBegun)
	{
		// The boom about the aircraft (Battle/FreeEye; FREE-EYE.md's air settings): the strategy camera's lens, held
		// still; from 6 m to 3 km out; looking up at it from under it to straight down; the eye 20 m over the ground.
		FreeEye::Settings Set;
		Set.ArmNear = 6.0;
		Set.ArmFar = 3000.0;
		Set.TiltLeast = -80.0;
		Set.FovNear = Set.FovFar = AirDesk::LockFov(AirDesk::LockLens, Aspect);
		Set.FloorClear = 20.0;
		S.Lock.Set = Set;
		// (from the eye as it stands, looking where it looks, the pivot as far along that look as the aircraft is)
		const FVector EyeNow = Eye->GetActorLocation();
		const double Far = FMath::Max(FVector::Dist(EyeNow, World(Anchor.X, Anchor.Y, Anchor.Z)), 10.0 * U);
		const FVector LookNow = EyeNow + Eye->GetActorForwardVector() * Far;
		S.Lock.Begin(FreeEye::Vec{ EyeNow.Y / U, EyeNow.X / U, EyeNow.Z / U }, FreeEye::Vec{ LookNow.Y / U, LookNow.X / U, LookNow.Z / U }, Anchor);
		// (and wanting it from behind, LockLookDown above, LockArmSpans of its span out: its own spring takes it there)
		S.Lock.Want(FMath::DegreesToRadians(P->Heading), FMath::DegreesToRadians(AirDesk::LockLookDown), S.Lock.ZoomOf(Span * AirDesk::LockArmSpans));
		S.bLockBegun = true;
	}
	// (the camera rules' 13: an eye within a fuel ball's reach in its first 2 s backs off along its boom, eased)
	if (BallsNear.Num() > 0 && IntoFuelBall(Eye->GetActorLocation()) > 0.0)
	{
		S.Lock.Want(S.Lock.WantHeading(), S.Lock.WantTilt(), S.Lock.ZoomOf(S.Lock.Arm() * 2.5));
	}
	FreeEye::Input In;
	In.bLock = true;
	In.AnchorId = S.LockKey;
	In.Anchor = Anchor;
	In.Frame = Anchor;
	In.FrameId = S.LockKey;
	In.Turn = S.LockTurn;
	In.Tilt = S.LockTilt;
	In.Zoom = S.LockZoom;
	In.Aspect = Aspect;
	In.AnchorClear = Span * AirDesk::LockClear;
	S.LockTurn = S.LockTilt = S.LockZoom = 0.0;
	FLockFloor Floor;
	Floor.Show = &S.Show;
	const FreeEye::Pose Pose = S.Lock.Update(In, Real, &Floor);
	const FVector From = World(Pose.Eye.X, Pose.Eye.Y, Pose.Eye.Z);
	const FVector Look = World(Pose.Look.X, Pose.Look.Y, Pose.Look.Z);
	if (Pose.bCut)
	{
		CameraCut(GetWorld());
	}
	Eye->SetActorLocationAndRotation(From, (Look - From).Rotation());
	// (FreeEye's lens is the vertical one; the camera's is across)
	Lens->SetFieldOfView(static_cast<float>(FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Pose.Fov * 0.5)) * Aspect))));
	Lens->PostProcessSettings.MotionBlurAmount = 0.0f;
	return true;
}

void AAirBattle::WantShip(const AirShow::Ship& Her)
{
	FAirBattleState& S = *State;
	const double U = UnitsPerMetre;
	const FVector EyeNow = Eye ? Eye->GetActorLocation() : FVector::ZeroVector;
	const FVector Sun = TowardSun(); // (the scene's X is the board's Y, its Y the board's X: World)
	const AirShipStay::View View = AirShipStay::ViewOf(S.Show, Her, AirShow::Vec(EyeNow.Y / U, EyeNow.X / U, EyeNow.Z / U), AirShow::Vec(Sun.Y, Sun.X, Sun.Z), AirSky::Wind);
	S.Lock.Want(View.Heading, View.Tilt, S.Lock.ZoomOf(AirShipStay::Arm(Her)));
}

bool AAirBattle::AimShip(double Real)
{
	FAirBattleState& S = *State;
	const AirShow::Ship* Her = AirShipStay::ShipOf(S.Show, S.LockKey);
	if (!Her)
	{
		LockLetGo(TEXT("she is not in the battle any more"));
		return false;
	}
	// (she is hit, and burns, while he watches)
	S.LockLabel = AirShipStay::Words(*Her, S.Desk.ShipSeen(Her->Id), " \xC2\xB7 ");
	UCameraComponent* Lens = Eye->GetCameraComponent();
	const double U = UnitsPerMetre;
	const double Aspect = AspectOf(S);
	const FreeEye::Vec Middle = AirShipStay::Middle(*Her);
	if (!S.bLockBegun)
	{
		S.Lock.Set = AirShipStay::Boom(Aspect);
		const FVector At = Eye->GetActorLocation(), Way = Eye->GetActorForwardVector();
		const FreeEye::Vec Stood{ At.Y / U, At.X / U, At.Z / U };
		S.Lock.Begin(Stood, AirShipStay::LooksAt(*Her, Stood, FreeEye::Vec{ Way.Y, Way.X, Way.Z }), Middle);
		WantShip(*Her);
		S.bLockBegun = true;
	}
	FreeEye::Input In;
	In.bLock = true;
	In.AnchorId = S.LockKey;
	In.Anchor = Middle;
	In.Frame = Middle;
	In.FrameId = S.LockKey;
	In.Turn = S.LockTurn;
	In.Tilt = S.LockTilt;
	In.Zoom = S.LockZoom;
	In.Aspect = Aspect;
	In.AnchorClear = AirShipStay::KeptOff(*Her, S.Lock);
	S.LockTurn = S.LockTilt = S.LockZoom = 0.0;
	FLockFloor Floor;
	Floor.Show = &S.Show;
	const FreeEye::Pose Pose = S.Lock.Update(In, Real, &Floor);
	const FVector From = World(Pose.Eye.X, Pose.Eye.Y, Pose.Eye.Z);
	const FVector Look = World(Pose.Look.X, Pose.Look.Y, Pose.Look.Z);
	if (Pose.bCut)
	{
		CameraCut(GetWorld());
	}
	Eye->SetActorLocationAndRotation(From, (Look - From).Rotation());
	// (the lens across, as AimLock's; from a filmed attack's longer one it opens in half a second, not in one frame)
	const double Wanted = FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Pose.Fov * 0.5)) * Aspect));
	const double LensNow = Lens->FieldOfView;
	Lens->SetFieldOfView(static_cast<float>(Pose.bCut ? Wanted : LensNow + (Wanted - LensNow) * FMath::Clamp(Real * 6.0, 0.0, 1.0)));
	Lens->PostProcessSettings.MotionBlurAmount = 0.0f;
	return true;
}

void AAirBattle::LockGlide(double Real, const FVector& From, const FVector& Look)
{
	FAirBattleState& S = *State;
	if (S.LockGlideT < 0.0 || !Eye)
	{
		return;
	}
	S.LockGlideT += Real;
	const double Into = FMath::Clamp(S.LockGlideT / AirDesk::LockGlideS, 0.0, 1.0);
	if (Into >= 1.0)
	{
		S.LockGlideT = -1.0;
		return;
	}
	const double Eased = Into * Into * (3.0 - 2.0 * Into);
	const FQuat Toward = FQuat::Slerp(S.LockGlideFacing.Quaternion(), (Look - From).Rotation().Quaternion(), Eased);
	Eye->SetActorLocationAndRotation(FMath::Lerp(S.LockGlideEye, From, Eased), Toward.Rotator());
}

void AAirBattle::CameraTags()
{
	FAirBattleState& S = *State;
	S.LockLabelAt = FVector2D(-1.0, -1.0);
	APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (const AirShow::Ship* Her = AirShipStay::ShipOf(S.Show, S.LockKey); Her && Controller && Eye)
	{
		// (on the water before her, toward the eye: never over her or her smoke)
		const FVector Mid = World(Her->At.X, Her->At.Y, 0.0);
		const FVector Toward = (Eye->GetActorLocation() - Mid).GetSafeNormal2D() * ((0.5 * Her->Beam + 0.07 * Her->Long) * UnitsPerMetre);
		FVector2D On;
		if (Controller->ProjectWorldLocationToScreen(Mid + Toward, On, false) && On.X >= 0.0 && On.Y >= 0.0 && On.X <= S.ViewportPixels.X && On.Y <= S.ViewportPixels.Y)
		{
			S.LockLabelAt = On;
		}
		return;
	}
	const AirShow::PlaneOut* P = S.LockKey >= 0 ? PlaneOf(S.Show.Planes(), S.LockKey) : nullptr;
	if (!Controller || !P || !P->bShown || S.LockLabel.empty())
	{
		return;
	}
	// (under the aircraft, a span below its middle, so the label never covers it)
	FVector2D OnScreen;
	if (Controller->ProjectWorldLocationToScreen(World(P->At.X, P->At.Y, P->At.Z - FMath::Max(P->Span, 8.0)), OnScreen, false)
		&& OnScreen.X >= 0.0 && OnScreen.Y >= 0.0 && OnScreen.X <= S.ViewportPixels.X && OnScreen.Y <= S.ViewportPixels.Y)
	{
		S.LockLabelAt = OnScreen;
	}
}

void AAirBattle::FollowWatch()
{
	FAirBattleState& S = *State;
	const auto Found = S.Show.Groups().find(S.Watch);
	if (Found != S.Show.Groups().end() && Found->second.Doing != AirShow::Act::Down)
	{
		// (up while any of it is shown and not falling: one waiting or landed on its field is kept to too)
		for (const AirShow::PlaneOut& P : S.Show.Planes())
		{
			if (P.Group == S.Watch && P.bShown && !P.bFalling)
			{
				return;
			}
		}
	}
	int32 Plane = -1;
	S.Watch = FollowOn(S.Watch, Plane);
}

int32 AAirBattle::FollowOn(int32 Gone, int32& OutPlane)
{
	FAirBattleState& S = *State;
	OutPlane = -1;
	int Side = -1;
	bool bFighter = true;
	std::string Name;
	const auto Found = S.Show.Groups().find(Gone);
	if (Found != S.Show.Groups().end())
	{
		Side = Found->second.Side;
		bFighter = Found->second.bFighter;
		Name = Found->second.Name;
	}
	if (const AirDesk::Tag* Tag = S.TagOf(Gone))
	{
		Side = Side >= 0 ? Side : Tag->Side;
		bFighter = Found != S.Show.Groups().end() ? bFighter : Tag->bFighter;
		Name = Tag->Name.empty() ? Name : Tag->Name;
	}
	const double U = UnitsPerMetre;
	const FVector EyeAt = Eye ? Eye->GetActorLocation() : World(S.Board.TargetX, S.Board.TargetY, 3000.0);
	const AirDesk::Nearest Next = Side >= 0 ? AirDesk::NearestSquadron(S.Show.Planes(), Side, bFighter, Gone, AirShow::Vec(EyeAt.Y / U, EyeAt.X / U, EyeAt.Z / U)) : AirDesk::Nearest();
	std::string NextName;
	if (Next.Group >= 0)
	{
		const AirDesk::Tag* Tag = S.TagOf(Next.Group);
		const auto Then = S.Show.Groups().find(Next.Group);
		NextName = Tag && !Tag->Name.empty() ? Tag->Name : Then != S.Show.Groups().end() && !Then->second.Name.empty() ? Then->second.Name : std::string("the nearest squadron");
	}
	S.Note = AirDesk::GoneWords(Name, NextName);
	S.NoteAge = 0.0;
	UE_LOG(LogTheater, Display, TEXT("Air battle: the squadron followed (group %d) has none left in the air; now group %d (\"A squadron you follow stays followed\", flyFollowKeep)."), Gone, Next.Group);
	OutPlane = Next.Plane;
	return Next.Group;
}

void AAirBattle::CameraPress(const FString& Button)
{
	FAirBattleState& S = *State;
	if (Button == TEXT("unlock"))
	{
		LockLetGo(TEXT("Esc"));
	}
	else if (Button == TEXT("unwatch"))
	{
		S.Watch = -1;
	}
}
