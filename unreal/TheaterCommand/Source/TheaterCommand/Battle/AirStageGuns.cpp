#include "Battle/AirStage.h"

#include "Battle/AirStageGunsTurn.h"
#include "Battle/ShipFineMesh.h"
#include "Battle/ShipGunReach.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

// ---------------------------------------------------------------------------------------------------------------------
// The light guns on the finer ships' models that turn after the aircraft they fire at (rows seagunsturn and
// flyShipGunsTurn; Battle/ShipGunMounts has how each is laid, Battle/ShipGunPlaces which gun fires which stream). The owner,
// 25 December 2026: "how about the machine gun fire from the ships". And the guns of her second battery, along her sides (rows
// seasideguns and flyShipSideGuns; the owner, 26 December 2026: "make sure all cannons can move around and shoot in a realistic
// range of motion"): Battle/ShipSideGuns has what each fires at, and the same pieces draw them.
//
// A ship's near form keeps the pieces of every such gun last among her hull's triangles (FShipFineStore::GunsApart), and her
// hull is drawn whole until one of them moves. Then that gun's pieces, what turns and what lifts besides, are drawn as two of
// their own on her hull, and her hull without them. Only near the eye: a few dozen drawings more, never one a gun of the
// fleet. Her frame has her bow toward -X and her starboard toward -Y.

namespace AirStageGuns
{
	/** The most guns that may turn at once, and how far from the eye (metres). One that no longer may is still swung home. */
	constexpr int32 Most = 20;
	constexpr double Reach = 300.0;
	/** The most drawn as pieces of their own, those on their way home with them. */
	constexpr int32 MostOut = 32;
	/** The same three of the guns along her sides, which are a good deal bigger and seen from farther off. */
	constexpr int32 SidesMost = 14, SidesOut = 16;
	constexpr double SidesReach = 1500.0;
	/** Which may is looked at again so often (seconds, on the wall's clock: a hull's drawing is made anew when they change). */
	constexpr double ChooseEvery = 0.25;
	/** A step of the battle's clock longer than this is a leap: the guns are swung on that far and no farther. */
	constexpr double LongestStep = 3.0;
}

bool AAirStage::FGunsTurn::AnyMay(bool bSides) const
{
	return Guns.ContainsByPredicate([bSides](const FGun& Gun) { return Gun.bMay && Gun.bSide == bSides; });
}

void AAirStage::SetGunsTurn(bool bOn)
{
	DropGunPieces();
	for (TPair<int32, FShip>& Pair : Ships)
	{
		Pair.Value.GunsTurn.Reset();
	}
	bGunsTurn = bOn && FineShips.IsValid();
	bSideGuns = false;
	SideShots.Reset();
	GunsTurnedAt = GunsChosenAt = -1.0;
}

void AAirStage::GunsMayTurnOn(std::vector<int>& Out) const
{
	Out.clear();
	for (const TPair<int32, FShip>& Pair : Ships)
	{
		if (Pair.Value.GunsTurn.IsValid() && Pair.Value.GunsTurn->AnyMay(false))
		{
			Out.push_back(Pair.Key);
		}
	}
}

void AAirStage::LayTurningGuns(FShip& Ship)
{
	Ship.GunsTurn.Reset();
	const TSharedPtr<ShipGunMounts::File, ESPMode::ThreadSafe> File = FineShips->GunsApart(Ship.FineName);
	if (!File.IsValid())
	{
		return;
	}
	const TSharedPtr<FGunsTurn> Hers = MakeShared<FGunsTurn>();
	Hers->File = File;
	Hers->Guns.SetNum(static_cast<int32>(File->Many()));
	const std::vector<ShipGunPlaces::Place>& Places = LightGunsOf(Ship).Places();
	for (int32 K = 0; K < Hers->Guns.Num(); ++K)
	{
		Hers->Guns[K].bSide = !Hers->Of(K).Gun.empty();
		for (size_t G = 0; !Hers->Guns[K].bSide && G < Places.size(); ++G)
		{
			if (Places[G].N == Hers->Of(K).N)
			{
				Hers->Guns[K].Place = static_cast<int32>(G);
			}
		}
	}
	Ship.GunsTurn = Hers;
}

void AAirStage::FoldGuns(FShip& Ship)
{
	if (!Ship.GunsTurn.IsValid())
	{
		return;
	}
	for (FGunsTurn::FGun& Gun : Ship.GunsTurn->Guns)
	{
		for (TObjectPtr<UShipFineComponent>* Piece : { &Gun.Base, &Gun.Barrels })
		{
			if (*Piece)
			{
				(*Piece)->SetVisibility(false);
				(*Piece)->DrawApart(nullptr, 0); // (lets go of her mesh)
				GunPiecesFree.Add(Piece->Get());
				*Piece = nullptr;
			}
		}
		if (Gun.bMay && Gun.Place >= 0)
		{
			LightGunsOf(Ship).SetTurns(static_cast<size_t>(Gun.Place), nullptr);
		}
		if (!Gun.Lay.bOut) // (one that was hit stands as it came to rest whenever she is seen near again)
		{
			Gun.Lay = ShipGunMounts::Lay();
		}
		Gun.Side = ShipSideGuns::Gun();
		Gun.bMay = false;
	}
	if (Ship.GunsTurn->Out + Ship.GunsTurn->SidesOut > 0 && Ship.FineHull)
	{
		Ship.FineHull->LeavePieces(TArray<int32>());
	}
	Ship.GunsTurn->Out = Ship.GunsTurn->SidesOut = 0;
}

void AAirStage::DropGunPieces()
{
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FoldGuns(Pair.Value);
	}
	for (TObjectPtr<UShipFineComponent>& Piece : GunPieces)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	GunPieces.Reset();
	GunPiecesFree.Reset();
}

void AAirStage::TurnGuns(double Now)
{
	const double Took = GunsTurnedAt >= 0.0 ? FMath::Clamp(Now - GunsTurnedAt, 0.0, AirStageGuns::LongestStep) : 0.0;
	GunsTurnedAt = Now;
	FEyeSeen Seen;
	if (!EyeNow(Seen))
	{
		return;
	}
	const FVector Eye = Seen.At;
	const double U = UnitsPerMetre, Wall = FPlatformTime::Seconds();

	// Which may turn: those near the eye, on a ship whole and in her near form. A ship that leaves it gives up her pieces at once.
	int32 Out = 0, SidesOut = 0;
	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		if (!Ship.GunsTurn.IsValid())
		{
			continue;
		}
		const bool bNear = Ship.FineHull && Ship.Hull && !Ship.bGone && !Ship.bHidden && Ship.FineForm == ShipFineCore::Form::Near
			&& UShipFineComponent::PiecesOf(Ship.FineHull->Shape()) == 2 * Ship.GunsTurn->Guns.Num();
		if (!bNear && (Ship.GunsTurn->Out + Ship.GunsTurn->SidesOut > 0 || Ship.GunsTurn->AnyMay(false) || Ship.GunsTurn->AnyMay(true)))
		{
			FoldGuns(Ship);
		}
		Out += Ship.GunsTurn->Out;
		SidesOut += Ship.GunsTurn->SidesOut;
	}
	const bool bChoose = GunsChosenAt < 0.0 || Wall < GunsChosenAt || Wall - GunsChosenAt >= AirStageGuns::ChooseEvery || bFineAtOnce;
	if (bChoose)
	{
		GunsChosenAt = Wall;
		std::vector<ShipGunMounts::Near> Around, Beside; // (her light guns, and those along her sides)
		TArray<TPair<FShip*, int32>> Whose;
		for (TPair<int32, FShip>& Pair : Ships)
		{
			FShip& Ship = Pair.Value;
			if (!Ship.GunsTurn.IsValid() || !Ship.FineHull || !Ship.Hull || Ship.bGone || Ship.bHidden || Ship.SunkAt >= 0.0 || Ship.FineForm != ShipFineCore::Form::Near
				|| UShipFineComponent::PiecesOf(Ship.FineHull->Shape()) != 2 * Ship.GunsTurn->Guns.Num())
			{
				continue;
			}
			const FTransform Frame = Ship.Hull->GetComponentTransform();
			if (FVector::Dist(Frame.GetLocation(), Eye) > ((bSideGuns ? AirStageGuns::SidesReach : AirStageGuns::Reach) * 1.2 + Ship.Long * 0.6) * U)
			{
				continue; // (none of hers is near)
			}
			for (int32 K = 0; K < Ship.GunsTurn->Guns.Num(); ++K)
			{
				const ShipGunMounts::Mount& Of = Ship.GunsTurn->Of(K);
				const bool bSide = Ship.GunsTurn->Guns[K].bSide;
				if (bSide ? bSideGuns : Ship.GunsTurn->Guns[K].Place >= 0)
				{
					ShipGunMounts::Near& One = (bSide ? Beside : Around).emplace_back();
					One.Key = Whose.Emplace(&Ship, K);
					One.Away = FVector::Dist(Frame.TransformPosition(FVector(-Of.Fore, -Of.Right, Of.Up) * U), Eye) / U;
					One.bNow = Ship.GunsTurn->Guns[K].bMay;
				}
			}
		}
		ShipGunMounts::Choose(Around, AirStageGuns::Most, AirStageGuns::Reach);
		ShipGunMounts::Choose(Beside, AirStageGuns::SidesMost, AirStageGuns::SidesReach);
		TSet<int32> May;
		for (const std::vector<ShipGunMounts::Near>* Chosen : { &Around, &Beside })
		{
			for (const ShipGunMounts::Near& One : *Chosen)
			{
				May.Add(One.Key);
			}
		}
		for (int32 Key = 0; Key < Whose.Num(); ++Key)
		{
			FShip& Ship = *Whose[Key].Key;
			FGunsTurn::FGun& Gun = Ship.GunsTurn->Guns[Whose[Key].Value];
			if (Gun.bMay != May.Contains(Key))
			{
				Gun.bMay = !Gun.bMay;
				if (!Gun.bSide)
				{
					LightGunsOf(Ship).SetTurns(static_cast<size_t>(Gun.Place), Gun.bMay ? &Ship.GunsTurn->Of(Whose[Key].Value) : nullptr);
				}
			}
		}
	}

	for (TPair<int32, FShip>& Pair : Ships)
	{
		FShip& Ship = Pair.Value;
		if (!Ship.GunsTurn.IsValid() || !Ship.FineHull || Ship.SunkAt >= 0.0)
		{
			continue; // (going down, they stay as they were left, on her)
		}
		FGunsTurn& Hers = *Ship.GunsTurn;
		bool bOther = false; // (her hull is drawn without other pieces than before)
		for (int32 K = 0; K < Hers.Guns.Num(); ++K)
		{
			FGunsTurn::FGun& Gun = Hers.Guns[K];
			const ShipGunMounts::Mount& Of = Hers.Of(K);
			const bool bFires = Gun.bSide && Gun.bMay && ServeSideGun(Ship, K, Now);
			if (Gun.Lay.bAway && !Gun.Base && bChoose && Gun.bMay && (Gun.bSide ? SidesOut < AirStageGuns::SidesOut : Out < AirStageGuns::MostOut))
			{
				if (Gun.bSide)
				{
					ShipGunMounts::Settle(Gun.Lay, Of); // (it has been laid on her all along, while she was too far off for it to be seen)
				}
				PartGun(Ship, K);
				++(Gun.bSide ? SidesOut : Out);
				bOther = true;
			}
			if (!Gun.Base)
			{
				continue;
			}
			if (!Gun.bMay)
			{
				Gun.Lay.ToldAt = FMath::Min(Gun.Lay.ToldAt, Now - ShipGunMounts::IdleS - 1.0); // (nobody follows with it any more: it is swung home)
			}
			ShipGunMounts::Move(Gun.Lay, Of, Took, Now);
			// (one that was hit is not swung home: too far off to be told from the others, she is drawn whole again)
			if ((!Gun.Lay.bAway || (Gun.Lay.bOut && !Gun.bMay)) && bChoose)
			{
				for (TObjectPtr<UShipFineComponent>* Piece : { &Gun.Base, &Gun.Barrels })
				{
					(*Piece)->SetVisibility(false);
					(*Piece)->DrawApart(nullptr, 0);
					GunPiecesFree.Add(Piece->Get());
					*Piece = nullptr;
				}
				--(Gun.bSide ? Hers.SidesOut : Hers.Out);
				--(Gun.bSide ? SidesOut : Out);
				bOther = true;
				continue;
			}
			LayGun(Ship, K);
			if (bFires)
			{
				SideGunFires(Ship, K);
			}
		}
		if (bOther)
		{
			LeaveGuns(Ship);
		}
	}
}

void AAirStage::PartGun(FShip& Ship, int32 K)
{
	FGunsTurn::FGun& Gun = Ship.GunsTurn->Guns[K];
	for (TObjectPtr<UShipFineComponent>* Piece : { &Gun.Base, &Gun.Barrels })
	{
		UShipFineComponent* Taken = GunPiecesFree.Num() > 0 ? GunPiecesFree.Pop() : nullptr;
		if (!Taken)
		{
			Taken = NewObject<UShipFineComponent>(this);
			Taken->SetupAttachment(Root);
			Taken->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Taken->SetCastShadow(true);
			Taken->RegisterComponent();
			GunPieces.Add(Taken);
		}
		Taken->AttachToComponent(Ship.Hull, FAttachmentTransformRules::KeepRelativeTransform);
		Taken->SetRelativeTransform(FTransform::Identity);
		Taken->SetMaterial(0, Ship.FineHull->GetMaterial(0));
		Taken->DrawApart(Ship.FineHull->Shape(), 2 * K + (Piece == &Gun.Barrels ? 1 : 0));
		Taken->SetVisibility(true);
		*Piece = Taken;
	}
	++(Gun.bSide ? Ship.GunsTurn->SidesOut : Ship.GunsTurn->Out);
}

void AAirStage::LayGun(FShip& Ship, int32 K)
{
	FGunsTurn::FGun& Gun = Ship.GunsTurn->Guns[K];
	for (const bool bGuns : { false, true })
	{
		const ShipGunMounts::Stance Stands = ShipGunMounts::Stands(Gun.Lay, Ship.GunsTurn->Of(K), bGuns);
		(bGuns ? Gun.Barrels : Gun.Base)->SetRelativeLocationAndRotation(FVector(Stands.X, Stands.Y, Stands.Z) * UnitsPerMetre, FQuat(Stands.QX, Stands.QY, Stands.QZ, Stands.QW));
	}
}

void AAirStage::LeaveGuns(FShip& Ship)
{
	TArray<int32> Left;
	for (int32 K = 0; K < Ship.GunsTurn->Guns.Num(); ++K)
	{
		if (Ship.GunsTurn->Guns[K].Base)
		{
			Left.Add(2 * K);
			Left.Add(2 * K + 1);
		}
	}
	Ship.FineHull->LeavePieces(Left);
}

void AAirStage::LightGunStands(FShip& Ship, int32 Place)
{
	// (it is drawn knocked aside where she is near enough for her guns to turn; farther off it only fires no more)
	for (int32 K = 0; K < Ship.GunsTurn->Guns.Num(); ++K)
	{
		FGunsTurn::FGun& Gun = Ship.GunsTurn->Guns[K];
		if (Gun.Place == Place)
		{
			ShipGunMounts::PutOut(Gun.Lay, Ship.GunsTurn->Of(K), ShipGunReach::Chance(Ship.Given.Id, Place, 3));
		}
	}
}

bool AAirStage::GunsCanTurn(const FShip& Ship) const
{
	return bGunsTurn && Ship.GunsTurn.IsValid() && Ship.FineHull && Ship.Hull && !Ship.bGone && !Ship.bHidden && Ship.SunkAt < 0.0 && Ship.FineForm == ShipFineCore::Form::Near
		&& UShipFineComponent::PiecesOf(Ship.FineHull->Shape()) == 2 * Ship.GunsTurn->Guns.Num();
}

const ShipGunMounts::File* AAirStage::GunMountsOf(int32 Id) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !bGunsTurn || !Ship->GunsTurn.IsValid() || Ship->bGone || Ship->bHidden || Ship->SunkAt >= 0.0
		|| !(GunsCanTurn(*Ship) || bFineAtOnce || FineShips->InHand(Ship->FineName, ShipFineCore::Form::Near, Id)))
	{
		return nullptr;
	}
	return Ship->GunsTurn->File.Get();
}

void AAirStage::GunsAreOn(int32 Id, const TArray<TPair<int32, FVector>>& Aims, double Now)
{
	FShip* Ship = Ships.Find(Id);
	if (!Ship || !GunsCanTurn(*Ship))
	{
		return;
	}
	FGunsTurn& Hers = *Ship->GunsTurn;
	const FTransform Frame = Ship->Hull->GetComponentTransform();
	const FVector Fit = Ship->Stretch * UnitsPerMetre;
	int32 Out = 0;
	for (const TPair<int32, FShip>& Pair : Ships)
	{
		Out += Pair.Value.GunsTurn.IsValid() ? Pair.Value.GunsTurn->Out : 0;
	}
	bool bOther = false;
	for (int32 I = 0; I < FMath::Min(Aims.Num(), AirStageGuns::Most); ++I)
	{
		for (int32 K = 0; K < Hers.Guns.Num(); ++K)
		{
			FGunsTurn::FGun& Gun = Hers.Guns[K];
			const ShipGunMounts::Mount& Of = Hers.Of(K);
			// (the first is the one the camera goes to: it turns whatever else is out)
			if (Of.N != Aims[I].Key || Gun.Place < 0 || Gun.Base || Gun.Lay.bOut || (Out >= AirStageGuns::MostOut && I > 0))
			{
				continue;
			}
			const FVector On = Frame.InverseTransformPosition(Aims[I].Value) / Fit;
			ShipGunMounts::Follow(Gun.Lay, Of, -On.X - Of.Fore, -On.Y - Of.Right, On.Z - Of.Up, Now);
			ShipGunMounts::Settle(Gun.Lay, Of);
			if (!Gun.Lay.bAway)
			{
				continue;
			}
			if (!Gun.bMay)
			{
				Gun.bMay = true;
				LightGunsOf(*Ship).SetTurns(static_cast<size_t>(Gun.Place), &Of);
			}
			PartGun(*Ship, K);
			LayGun(*Ship, K);
			++Out;
			bOther = true;
		}
	}
	if (bOther)
	{
		LeaveGuns(*Ship);
	}
}

int32 AAirStage::PickLightGun(int32 Id, FShip& Ship, int32 Stream, double Now, bool bFires, FVector& InOutAim, FVector& InOutMuzzle, bool& OutHolds)
{
	OutHolds = false;
	// (in her model's frame, metres: her bow its -X, her starboard its -Y, as her sockets are kept; drawn Stretch times that)
	const FTransform Frame = Ship.Hull->GetComponentTransform();
	const FVector Fit = Ship.Stretch * UnitsPerMetre;
	const FVector Row = Frame.InverseTransformPosition(InOutMuzzle), Way = Frame.InverseTransformVectorNoScale(InOutAim - InOutMuzzle);
	ShipGunPlaces::Ship& Guns = LightGunsOf(Ship);
	if (!Guns.Served)
	{
		Guns.Served = [this, Id](int N) { return CrewAtGun(Id, N); }; // (a gun whose men are gone fires only when no other can)
	}
	const int32 Gun = Guns.Of(Stream / 2, -Row.X / Fit.X, -Row.Y / Fit.Y, -Way.X, -Way.Y, Now, Way.Z, bFires);
	if (Gun < 0)
	{
		OutHolds = Gun == ShipGunPlaces::Ship::Silent; // (SetGunsOut: the gun it had is out)
		return 0;
	}
	const ShipGunPlaces::Place& At = Guns.Places()[static_cast<size_t>(Gun)];
	FGunsTurn::FGun* Turning = At.Turns && Ship.GunsTurn.IsValid() ? Ship.GunsTurn->Guns.FindByPredicate([Gun](const FGunsTurn::FGun& Each) { return Each.Place == Gun; }) : nullptr;
	if (!Turning)
	{
		// (a mount's second stream a barrel's breadth beside the first)
		const double Beside = Stream % 2 ? 0.3 / FMath::Max(1.0e-6, FMath::Sqrt(At.WayFore * At.WayFore + At.WayRight * At.WayRight)) : 0.0;
		InOutMuzzle = Frame.TransformPosition(FVector(-(At.Fore - At.WayRight * Beside), -(At.Right + At.WayFore * Beside), At.Up) * Fit);
		return At.N;
	}
	const ShipGunMounts::Mount& Of = *At.Turns;
	const FVector On = Frame.InverseTransformPosition(InOutAim) / Fit;
	if (!ShipGunMounts::Claims(Turning->Lay, Stream / 2, bFires, Now))
	{
		OutHolds = true; // (another mount's: her model has fewer guns than she has in the gunnery)
		return At.N;
	}
	ShipGunMounts::Follow(Turning->Lay, Of, -On.X - Of.Fore, -On.Y - Of.Right, On.Z - Of.Up, Now);
	OutHolds = !ShipGunMounts::Fires(Turning->Lay, Of);
	double Fore = 0.0, Right = 0.0, Up = 0.0;
	ShipGunMounts::Muzzle(Turning->Lay, Of, Stream % 2 ? 0.3 : 0.0, Fore, Right, Up);
	double ToFore = -On.X - Fore, ToRight = -On.Y - Right, ToUp = On.Z - Up;
	ShipGunMounts::Goes(Turning->Lay, Of, ToFore, ToRight, ToUp);
	InOutMuzzle = Frame.TransformPosition(FVector(-Fore, -Right, Up) * Fit);
	InOutAim = Frame.TransformPosition(FVector(-Fore - ToFore, -Right - ToRight, Up + ToUp) * Fit);
	return At.N;
}

void AAirStage::LightGunFollows(int32 Id, int32 Stream, double Now, const FVector& Aim, const FVector& Muzzle)
{
	FShip* Ship = bGunsTurn ? Ships.Find(Id) : nullptr;
	if (!Ship || Stream < 0 || !Ship->Hull || Ship->bGone || Ship->SunkAt >= 0.0 || Ship->bHidden || !Ship->GunsTurn.IsValid())
	{
		return;
	}
	bool bHolds = false;
	FVector To = Aim, From = Muzzle;
	PickLightGun(Id, *Ship, Stream, Now, false, To, From, bHolds);
}

bool AAirStage::LightGunPose(int32 Id, int32 N, double& OutTurn, double& OutRaise, FVector2D& OutAxis, FVector& OutTrunnions) const
{
	const FShip* Ship = Ships.Find(Id);
	if (!Ship || !Ship->GunsTurn.IsValid())
	{
		return false;
	}
	for (int32 K = 0; K < Ship->GunsTurn->Guns.Num(); ++K)
	{
		const ShipGunMounts::Mount& Of = Ship->GunsTurn->Of(K);
		if (Of.N == N && !Ship->GunsTurn->Guns[K].bSide && Ship->GunsTurn->Guns[K].Base)
		{
			OutTurn = Ship->GunsTurn->Guns[K].Lay.Turn;
			OutRaise = Ship->GunsTurn->Guns[K].Lay.Raise;
			OutAxis = FVector2D(Of.AxisFore, Of.AxisRight);
			OutTrunnions = FVector(Of.Fore, Of.Right, Of.Up);
			return true;
		}
	}
	return false;
}
