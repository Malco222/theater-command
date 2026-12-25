#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/TheaterSpeed.h"
#include "Battle/CardShip.h"
#include "TheaterCommand.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"

#include <string>
#include <vector>

/**
 * (Release 2, tc.UI.WornCards, the row cardpaint.) The warships on the units' cards as the sea battles draw them, in place of the
 * campaign's own, which are built in code to be seen an inch long on the map. Only the cards: the map keeps its own. A model file is
 * two to four megabytes, so it is read aside (FMiniatureMesh::WarmFile); the code-built ship stands until it has come, and her
 * pictures are taken again then. tc.UI.CardSeaShips 0 keeps the code-built ones and leaves the rest of the worn cards as they are.
 */
namespace CardShipStudio
{
	TAutoConsoleVariable<int32> CVarCardSeaShips(
		TEXT("tc.UI.CardSeaShips"), 1,
		TEXT("1 shows the sea battles' own warships on the unit cards, a carrier with aircraft on her deck; 0: the campaign's plain ones, as before. Only with tc.UI.WornCards. Release 2."));

	/** How long a ship's file is waited for, seconds, before the code-built one is left standing for good. */
	constexpr double WaitMost = 60.0;

	/** The file she is drawn from, as FMiniatureMesh::Vehicle takes it ("Ships/Battleship_UK"); empty for none. */
	FString FileOf(const FString& Kind, const FString& Tag)
	{
		static TMap<FString, FString> Found;
		const FString Asked = Kind + TEXT(":") + Tag;
		if (const FString* Known = Found.Find(Asked))
		{
			return *Known;
		}
		FString Out;
		for (const std::string& Each : CardShip::FilesOf(TCHAR_TO_UTF8(*Kind), TCHAR_TO_UTF8(*Tag)))
		{
			const FString Name = TEXT("Ships/") + FString(UTF8_TO_TCHAR(Each.c_str()));
			if (Out.IsEmpty() && FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Models") / (Name + TEXT(".json"))))
			{
				Out = Name;
			}
		}
		return Found.Add(Asked, Out);
	}

	/** What she needs read: her own file, and the fighter's on a carrier's deck. False, and both empty, for any other model. */
	bool FilesFor(const FString& Model, FString& OutShip, FString& OutPlane, FString& OutTag)
	{
		FString Kind;
		if (CVarCardSeaShips.GetValueOnGameThread() == 0 || FMiniatureMesh::bCodeBuilt || !Model.Split(TEXT(":"), &Kind, &OutTag) || !CardShip::OnCards(TCHAR_TO_UTF8(*Kind)))
		{
			return false;
		}
		OutShip = FileOf(Kind, OutTag);
		OutPlane = Kind == TEXT("Carrier") ? FString(UTF8_TO_TCHAR(CardShip::DeckPlane(TCHAR_TO_UTF8(*OutTag), FMiniatureMesh::YearOf(OutTag, 1)).c_str())) : FString();
		return !OutShip.IsEmpty();
	}

	/** Whether her files are read; the first that is not is read next. */
	bool AreRead(const FString& Ship, const FString& Plane)
	{
		return FMiniatureMesh::WarmFile(Ship) && (Plane.IsEmpty() || FMiniatureMesh::WarmFile(Plane));
	}
}

bool ACampaignMapActor::BuildSeaShip(const FString& Model, FMiniatureMesh& Built)
{
	FString Ship, Plane, Tag;
	if (!IsWornCardStyle() || CardShipsGivenUp.Contains(Model) || !CardShipStudio::FilesFor(Model, Ship, Plane, Tag))
	{
		return false;
	}
	// (a run that only takes pictures reads her here and now, as it does the worn machines: CampaignWornCards.cpp)
	const bool bAtOnce = TheaterSpeed::PictureRun() || !TheaterSpeed::PicturesAside();
	if (!bAtOnce && !CardShipStudio::AreRead(Ship, Plane))
	{
		if (CardShipsWaiting.Num() == 0)
		{
			CardShipsSince = FPlatformTime::Seconds();
		}
		CardShipsWaiting.AddUnique(Model);
		return false; // (the code-built one for now, and this picture again as her file comes: UpdateCardShips)
	}
	const double Metre = 100.0; // (StageModel's scale)
	if (!Built.Vehicle(Ship + TEXT(":") + Tag, FVector::ZeroVector, Metre, 0.0, true))
	{
		return false;
	}
	if (!Plane.IsEmpty())
	{
		// Her air group, on their wheels. The far shape is enough: a machine is some twenty pixels long on the largest card.
		std::vector<float> At;
		At.reserve(static_cast<size_t>(Built.Vertices.Num()) * 3);
		for (const FVector& Point : Built.Vertices)
		{
			for (const double V : { Point.X, Point.Y, Point.Z }) { At.push_back(static_cast<float>(V)); }
		}
		std::vector<uint32_t> Corners;
		Corners.reserve(static_cast<size_t>(Built.Triangles.Num()));
		for (const int32 Corner : Built.Triangles) { Corners.push_back(static_cast<uint32_t>(Corner)); }
		const FLinearColor Leg(FColor::FromHex(TEXT("2B2A28")));
		for (const CardShip::Spot& Spot : CardShip::Park(At, Corners, Metre))
		{
			const FVector Deck(Spot.X, Spot.Y, Spot.Deck);
			if (!Built.Vehicle(Plane + TEXT(":") + Tag, Deck + FVector(0.0, 0.0, CardShip::Stands * Metre), Metre, 0.0, false))
			{
				break;
			}
			for (const double Side : { -1.2, 1.2 })
			{
				Built.Box(Deck + FVector(-0.8, Side, 0.7) * Metre, FVector(0.6, 0.25, 1.4) * Metre, Leg);
			}
		}
	}
	return true;
}

void ACampaignMapActor::UpdateCardShips()
{
	if (!IsWornCardStyle())
	{
		CardShipsWaiting.Reset();
	}
	if (CardShipsWaiting.Num() == 0)
	{
		return;
	}
	const FString Model = CardShipsWaiting[0];
	FString Ship, Plane, Tag;
	const bool bRead = !CardShipStudio::FilesFor(Model, Ship, Plane, Tag) || CardShipStudio::AreRead(Ship, Plane);
	const double Clock = FPlatformTime::Seconds();
	if (!bRead && Clock - CardShipsSince < CardShipStudio::WaitMost)
	{
		return;
	}
	if (bRead)
	{
		PortraitsToRetake.AddUnique(Model);
	}
	else
	{
		UE_LOG(LogTheater, Warning, TEXT("Card ships: %s: her file %s is not read after %.0f s (the code-built ship stands)"), *Model, *Ship, CardShipStudio::WaitMost);
		CardShipsGivenUp.Add(Model);
	}
	CardShipsWaiting.RemoveAt(0);
	CardShipsSince = Clock;
}
