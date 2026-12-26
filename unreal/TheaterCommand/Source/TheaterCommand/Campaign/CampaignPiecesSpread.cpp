#include "Campaign/ArmyPiece.h"

#include "Camera/PlayerCameraManager.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/TheaterSpeed.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"

/*
 * (Speed, 25 December 2026: tc.Speed.PiecesSpread; TheaterSpeed.h.) The campaign map's pieces made again when they can be seen.
 *
 * At a month's end some 180 of the whole world's 310 armies and fleets change in something their piece shows (their
 * strength by a thousand men, a camp, a corps come or gone, a cruiser lost), and each of those pieces was made again whole
 * in the frame that laid the war: 270 to 360 ms of it on the Mac (its logs of 24 December, as the thread "Make the whole
 * game faster" read them). Most of them stand where nobody is looking: a fleet of 200,000 points off Java while the eye is
 * on Smolensk.
 *
 * So a piece out of sight only notes what it stands for (AArmyPiece::StandFor) and wears its old model on, or none. Those in
 * sight are made as before. The others follow a few ms a frame, the nearest to the eye's point first, so that the eye finds
 * them ready when it moves on; one that takes more than a frame's share (a great fleet) is made whole, and the frames after
 * it make none until the time is paid back. And last thing in every frame, with everything moved and the camera where the
 * picture is taken from, whatever is in sight and still owed is made, however much it is: no old number and no gap is ever
 * in the picture.
 *
 * What a piece stands for (its corps, its men, its general, its camp and its supply), where it stands and how wide it is are
 * right from the frame that says so, waiting or not: whoever asks a piece about its army is told as before.
 */

namespace
{
	/** How far a piece reaches from its foot: a great fleet's wake, 960 as Tools/pieces_spread measures it, and room for a greater. */
	constexpr double PieceRoom = 1300.0;
	/** The way from the middle of the picture to its corner, in tangents of half its width: a wide window shows more than the lens says. */
	constexpr double CornerOut = 1.5;
	constexpr double BesideView = 2.0; // and this many degrees over
}

bool ACampaignMapActor::IsPieceSeen(const FVector& Stands) const
{
	const UWorld* World = GetWorld();
	const APlayerController* Viewer = World ? World->GetFirstPlayerController() : nullptr;
	if (!Viewer || !Viewer->PlayerCameraManager)
	{
		return true;
	}
	const FVector To = BesideEye(Stands) - Viewer->PlayerCameraManager->GetCameraLocation(); // (the far side: in the turn of the world it is shown in)
	const double Far = To.Size();
	if (Far <= PieceRoom)
	{
		return true;
	}
	const double HalfWide = FMath::DegreesToRadians(0.5 * FMath::Clamp(static_cast<double>(Viewer->PlayerCameraManager->GetFOVAngle()), 5.0, 160.0));
	const double Within = FMath::Atan(CornerOut * FMath::Tan(HalfWide)) + FMath::DegreesToRadians(BesideView) + FMath::Asin(PieceRoom / Far);
	const double Off = FMath::Acos(FMath::Clamp(FVector::DotProduct(To / Far, Viewer->PlayerCameraManager->GetCameraRotation().Vector()), -1.0, 1.0));
	return Off < Within;
}

void ACampaignMapActor::LetPieceWait(AArmyPiece* Piece, const FVector& Goes)
{
	// (Before the first view is asked nobody has looked at this war yet: what the first picture shows is made as it is taken.)
	const bool bWait = TheaterSpeed::PiecesSpread() > 0.0
		&& (!bViewAsked || Piece->IsHidden() || (!IsPieceSeen(Goes) && !IsPieceSeen(Piece->GetActorLocation())));
	Piece->SetMayWait(bWait);
	if (bWait && !BeforePicture.IsValid())
	{
		BeforePicture = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &ACampaignMapActor::MakePiecesSeen);
	}
}

void ACampaignMapActor::EachPiece(TFunctionRef<void(AArmyPiece*, bool)> Do) const
{
	for (AArmyPiece* Piece : Pieces)
	{
		Do(Piece, true);
	}
	for (const TPair<int32, TObjectPtr<AArmyPiece>>& Pair : FleetPieces)
	{
		Do(Pair.Value, true);
	}
	for (const TPair<int32, TObjectPtr<AArmyPiece>>& Pair : AirPieces)
	{
		Do(Pair.Value, true);
	}
	for (const TWeakObjectPtr<AArmyPiece>& Sent : SentUnmade)
	{
		Do(Sent.Get(), false); // (on their way to join an army and gone as they arrive: no frame's share is spent on them)
	}
}

void ACampaignMapActor::KeepPieces()
{
	if (!bPiecesOwed)
	{
		return;
	}
	THEATER_SPEED_SCOPE(KeepPieces);
	const double Share = TheaterSpeed::PiecesSpread();
	struct FWaits
	{
		AArmyPiece* Piece;
		double Far;
	};
	TArray<FWaits> Unseen;
	int32 Owed = 0;
	EachPiece([this, Share, &Unseen, &Owed](AArmyPiece* Piece, bool bStays)
	{
		if (!Piece || !Piece->IsOwed())
		{
			return;
		}
		const FVector Stands = Piece->GetActorLocation();
		if (Share <= 0.0 || (!Piece->IsHidden() && IsPieceSeen(Stands))) // (the switch turned off: nothing waits any more)
		{
			Piece->MakeOwed(this);
			return;
		}
		++Owed;
		if (bStays)
		{
			Unseen.Add(FWaits{ Piece, FVector::DistSquared2D(BesideEye(Stands), LastAskedFocus) });
		}
	});
	Unseen.Sort([](const FWaits& A, const FWaits& B) { return A.Far < B.Far; });
	PiecesCredit = FMath::Min(PiecesCredit + Share, Share);
	for (int32 Index = 0; Index < Unseen.Num() && PiecesCredit > 0.0 && !bTroopsComing; ++Index) // (troops in sight first: tc.Map.TrueArmies)
	{
		const double Began = FPlatformTime::Seconds();
		Unseen[Index].Piece->MakeOwed(this);
		PiecesCredit -= 1000.0 * (FPlatformTime::Seconds() - Began);
		--Owed;
	}
	bPiecesOwed = Owed > 0;
	if (!bPiecesOwed)
	{
		SentUnmade.Reset();
	}
}

void ACampaignMapActor::MakePiecesSeen(UWorld* Ticked, ELevelTick /*Kind*/, float /*DeltaSeconds*/)
{
	if (!bPiecesOwed || Ticked != GetWorld())
	{
		return;
	}
	THEATER_SPEED_SCOPE(KeepPieces);
	EachPiece([this](AArmyPiece* Piece, bool)
	{
		if (Piece && Piece->IsOwed() && !Piece->IsHidden() && IsPieceSeen(Piece->GetActorLocation()))
		{
			Piece->MakeOwed(this);
		}
	});
}
