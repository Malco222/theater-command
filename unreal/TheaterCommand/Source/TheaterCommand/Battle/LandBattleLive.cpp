// The ground battle fought live (release 2; Brian, 22 November 2026: "i want the ground battles to be playable. im the
// general who controls their deployment and who to attack and move on a map with tactics"; "i also want the game play to
// be smooth, fun, and realistic").
//
// ALandBattle's part that feeds the scene from the rules' own thread (LandLive). The scene is the one that plays a
// recording: here the recording only grows. The rules open the battle and hand over its header (the recording with
// nothing fought yet), and the scene opens on it as on a whole one; then each frame the pieces they have fought are laid
// into the recording (LandFeed::AppendDelta) and into each core that keeps its own copy (the fire, the men, the tanks,
// the camera), and the battle's clock is held from ever passing what the rules have decided. The general's orders go the
// other way, to the rules' thread, which gives them between its steps.
//
// Like a printing house a page ahead of its reader: the screen only ever reads pages that are printed, a little behind
// the press, and if the press is slow the reader waits on the last line printed rather than guessing the next.

#include "Battle/LandBattle.h"
#include "Battle/LandArmourInk.h"
#include "Battle/LandCrewEye.h"

#include "Battle/LandBattleState.h"
#include "Battle/LandFell.h"
#include "Battle/LandHudWords.h"
#include "Battle/LandLive.h"
#include "Battle/LandMen.h"
#include "Battle/LandCloth.h"
#include "Battle/LandTrench.h"
#include "Battle/LandVat.h"
#include "Campaign/TheaterSpeed.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Tasks/Task.h"
#include "TheaterCommand.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
	FString WideOf(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}

	std::string NarrowOf(const FString& Text)
	{
		const FTCHARToUTF8 Utf8(*Text);
		return std::string(Utf8.Get(), static_cast<size_t>(Utf8.Length()));
	}

	/** Whether a piece places the men again before the clock runs (its "reset"), read off its head: the rules write it
	 * after the time and before the men (src/battle/land/live.ts, delta). A piece with no men in it is no piece: true, so
	 * it is read, and refused, as before. */
	bool PlacedAgain(const std::string& Delta)
	{
		const size_t Men = Delta.find("\"men\"");
		return Men == std::string::npos || std::string_view(Delta).substr(0, Men).find("\"reset\"") != std::string_view::npos;
	}

	/** Whether the drawn vehicles cross a river only by its bridges as drawn (release 2, the trial word "bridgeonly").
	 * -TheaterLandNoBridgeOnly: as before, for a picture of the two. */
	bool BridgesOnlyOn()
	{
		FString Trial;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterLandTrial="), Trial, false) || FParse::Param(FCommandLine::Get(), TEXT("TheaterLandNoBridgeOnly")))
		{
			return false;
		}
		TArray<FString> Words;
		Trial.Replace(TEXT(" "), TEXT("")).ParseIntoArray(Words, TEXT(","), true);
		return Words.ContainsByPredicate([](const FString& Word) { return Word.Equals(TEXT("bridgeonly"), ESearchCase::IgnoreCase) || Word.Equals(TEXT("all"), ESearchCase::IgnoreCase); });
	}

	/** The screen's middle note is said in capitals, as every other. */
	std::string NoteOf(const FString& Text)
	{
		// ("block" never goes on the screen: units, the UI director's word, 22 November 18:26Z)
		return NarrowOf(Text.ToUpper().Replace(TEXT("BLOCKS"), TEXT("UNITS"), ESearchCase::CaseSensitive).Replace(TEXT("BLOCK"), TEXT("UNIT"), ESearchCase::CaseSensitive));
	}

	/** How far behind what the rules have fought the screen may come, battle seconds: a piece is up to half a second,
	 * the men sample up to 0.2 s behind the frame, and a moving man's last point is provisional until the next piece. */
	constexpr double LiveMargin = 1.0;

	/** How far ahead of the screen the rules are kept, battle seconds at life's pace and more at a higher speed (the
	 * camera thread, 22 November: its cut on action wants 2.2 real seconds of lead and a tank's knock-out 5.2: "2.5 battle
	 * s at 1x, 5 at 2x, 10 at 4x"). */
	constexpr double LiveLead = 2.5;

	/** Milliseconds of one frame the pieces may take while the screen waits on the rules (PumpLive): past it, the rest wait
	 * for the next frame, so a backlog of pieces is laid over a few frames and never holds the picture. */
	constexpr double LivePumpMs = 12.0;

	/** (SCREEN-4) Real seconds the screen may wait on the rules with no piece read before the battle counts as stopped
	 * coming through (a heavy piece on the Mac is under a second; the rules' opening has its own 90 s); and how long his
	 * staff are given to finish a stopped battle before the field closes. */
	constexpr double LiveStallSecs = 30.0;
	constexpr double LiveStaffSecs = 20.0;

	/** The campaign's own land battles fought live from their tickets (ALandBattle::CampaignLiveOn): on (Brian, 22 November 21:21Z). */
	TAutoConsoleVariable<int32> CampaignLiveSwitch(TEXT("TheaterLandCampaignLive"), 1,
		TEXT("1: the attack card offers FIGHT IT YOURSELF, the campaign's land battle fought live in the land rules from its ticket (release 2). 0: SEND THEM IN only."));
}

bool ALandBattle::WantsLive(FString& OutKey)
{
	return FParse::Value(FCommandLine::Get(), TEXT("TheaterLandLive="), OutKey) && !OutKey.IsEmpty();
}

void ALandBattle::LiveWhenReady(const FString& InKey)
{
	FString Side = TEXT("att");
	FParse::Value(FCommandLine::Get(), TEXT("TheaterLandSide="), Side);
	Side = Side.ToLower();
	LiveMe = Side == TEXT("def") ? TEXT("def") : Side == TEXT("none") || Side == TEXT("film") ? FString() : TEXT("att");
	LiveSeed = 0;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterLandSeed="), LiveSeed);
	bLiveDeploy = !LiveMe.IsEmpty() && !FParse::Param(FCommandLine::Get(), TEXT("TheaterLandNoDeploy"));
	PendingLive = InKey;
	SetActorTickEnabled(true);
}

void ALandBattle::LiveWhenReady(const FString& InKey, const FString& Me, int32 Seed, bool bDeploy)
{
	LiveMe = Me == TEXT("def") ? TEXT("def") : Me == TEXT("att") ? TEXT("att") : FString();
	LiveSeed = Seed;
	bLiveDeploy = bDeploy && !LiveMe.IsEmpty();
	PendingLive = InKey;
	SetActorTickEnabled(true);
}

bool ALandBattle::WantsLiveTicket(FString& OutLookJson)
{
	FString File;
	if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterLandTicket="), File) || File.IsEmpty())
	{
		return false;
	}
	if (!FFileHelper::LoadFileToString(OutLookJson, *File) || !OutLookJson.TrimStart().StartsWith(TEXT("{")))
	{
		UE_LOG(LogTheater, Warning, TEXT("Land battle (live): -TheaterLandTicket=%s is not a ticket (JSON) this game can read"), *File);
		OutLookJson.Empty();
		return false;
	}
	return true;
}

bool ALandBattle::CampaignLiveOn()
{
	return CampaignLiveSwitch.GetValueOnGameThread() != 0 && !FParse::Param(FCommandLine::Get(), TEXT("TheaterLandNoCampaignLive"));
}

void ALandBattle::LiveTicketWhenReady(const FString& LookJson)
{
	// (its side and setup by the set piece's own switches)
	LiveWhenReady(TEXT("field"));
	PendingTicket = LookJson;
}

void ALandBattle::LiveTicketWhenReady(const FString& LookJson, const FString& Me, bool bDeploy)
{
	LiveWhenReady(TEXT("field"), Me, 0, bDeploy);
	PendingTicket = LookJson;
}

bool ALandBattle::LiveResult(FString& OutJson) const
{
	return Live.IsValid() && Live->Result(OutJson);
}

bool ALandBattle::BeginLive(const FString& InKey, int32 Seed, const FString& Me, bool bDeploy)
{
	return BeginLiveFrom(InKey, Seed, Me, bDeploy, FString());
}

bool ALandBattle::BeginLiveTicket(const FString& LookJson, const FString& Me, bool bDeploy)
{
	return BeginLiveFrom(TEXT("field"), 0, Me, bDeploy, LookJson);
}

bool ALandBattle::BeginLiveFrom(const FString& InKey, int32 Seed, const FString& Me, bool bDeploy, const FString& LookJson)
{
	if (Live.IsValid() || State.IsValid())
	{
		UE_LOG(LogTheater, Warning, TEXT("Land battle (live): %s not begun: a battle is already open in this scene"), *InKey);
		return false;
	}
	Key = InKey;
	LiveMe = Me;
	bLiveDeploy = bDeploy && !Me.IsEmpty();
	TSharedPtr<FLandLive> Made = MakeShared<FLandLive>();
	if (LookJson.IsEmpty() ? !Made->Start(InKey, Seed, Me, bLiveDeploy) : !Made->StartTicket(LookJson, Me, bLiveDeploy))
	{
		UE_LOG(LogTheater, Warning, TEXT("Land battle (live): %s not begun: the rules' thread could not start"), *InKey);
		return false;
	}
	Live = Made;
	// (the general's walk pressed in code for a builder with no hand on the mouse: LandBattleCommand.cpp)
	ScriptFolder.Empty();
	ScriptStep = 0;
	ScriptAt = RealT;
	ScriptUsed.Reset();
	ScriptTaken.Reset();
	if (!Me.IsEmpty() && FParse::Value(FCommandLine::Get(), TEXT("TheaterLandScript="), ScriptFolder) && !ScriptFolder.IsEmpty())
	{
		UE_LOG(LogTheater, Display, TEXT("Land battle (script): his steps will be pressed in code, stills into %s"), *ScriptFolder);
	}
	// (the lorry pan, the Mac's stills of the men in lorries: "-TheaterLandLorryPan=<battle s>[,<seconds>[,<block>]]",
	// read past its commas; LorryPan in LandBattle.cpp)
	LorryPanAt = -1.0;
	LorryPanVehicle = -1;
	LorryPanStills = 0;
	LorryPanTries = 12;
	FString LorryPanAsked;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterLandLorryPan="), LorryPanAsked, false))
	{
		TArray<FString> Parts;
		LorryPanAsked.ParseIntoArray(Parts, TEXT(","), false);
		LorryPanAt = Parts.Num() > 0 && !Parts[0].TrimStartAndEnd().IsEmpty() ? FMath::Max(0.0, FCString::Atod(*Parts[0])) : 80.0;
		if (Parts.Num() > 1 && !Parts[1].TrimStartAndEnd().IsEmpty())
		{
			LorryPanFor = FMath::Clamp(FCString::Atod(*Parts[1]), 4.0, 180.0);
		}
		if (Parts.Num() > 2 && !Parts[2].TrimStartAndEnd().IsEmpty())
		{
			LorryPanBlock = FCString::Atoi(*Parts[2]);
		}
		UE_LOG(LogTheater, Display, TEXT("Land battle (live): the lorry pan asked: from %.0f s for %.0f s, beside a lorry with men aboard%s"),
			LorryPanAt, LorryPanFor, LorryPanBlock >= 0 ? *FString::Printf(TEXT(" of block %d"), LorryPanBlock) : TEXT(""));
	}
	// (the placed eyes: "-TheaterLandEyes=<battle s>/<seconds>/<x>/<y>/<up>/<look x>/<look y>/<look up>[/<fov>]", a comma
	// between two; PlacedEye in LandBattle.cpp; "/<to x>/<to y>/<to up>" after the fov and it rides there; or
	// "mg/<battle s>/<seconds>": by the first such crew at work then)
	PlacedEyes.Reset();
	PlacedEyeNow = -1;
	PlacedPace = 1.0;
	PlacedEvery = 1.0;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterLandEyesEvery="), PlacedEvery);
	FString EyesAsked;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterLandEyes="), EyesAsked, false))
	{
		TArray<FString> Each;
		EyesAsked.ParseIntoArray(Each, TEXT(","), true);
		for (const FString& One : Each)
		{
			TArray<FString> N;
			One.ParseIntoArray(N, TEXT("/"), false);
			// (by a crew at work, wherever it stands then)
			if (N.Num() >= 3 && LandCrewEye::Names(TCHAR_TO_UTF8(*N[0])))
			{
				FPlacedEye E;
				E.By = N[0];
				E.At = FMath::Max(0.0, FCString::Atod(*N[1]));
				E.For = FMath::Clamp(FCString::Atod(*N[2]), 1.0, 180.0);
				const double Far = N.Num() > 3 ? FCString::Atod(*N[3]) : 0.0, Up = N.Num() > 4 ? FCString::Atod(*N[4]) : 0.0, Turn = N.Num() > 5 ? FCString::Atod(*N[5]) : 0.0;
				E.Far = Far > 0.0 ? FMath::Clamp(Far, 1.5, 60.0) : LandCrewEye::FarFor(TCHAR_TO_UTF8(*N[0]));
				E.Up = Up > 0.0 ? FMath::Clamp(Up, 0.3, 60.0) : 1.4;
				E.Turn = Turn != 0.0 ? Turn : LandCrewEye::Stand::Own;
				E.Fov = N.Num() > 6 ? FMath::Clamp(FCString::Atod(*N[6]), 5.0, 90.0) : 45.0;
				PlacedEyes.Add(E);
				continue;
			}
			if (N.Num() < 8)
			{
				UE_LOG(LogTheater, Warning, TEXT("Land battle (live): a placed eye takes eight numbers or nine, or twelve to ride: %s"), *One);
				continue;
			}
			FPlacedEye E;
			E.At = FMath::Max(0.0, FCString::Atod(*N[0]));
			E.For = FMath::Clamp(FCString::Atod(*N[1]), 1.0, 180.0);
			E.X = FCString::Atod(*N[2]);
			E.Y = FCString::Atod(*N[3]);
			E.Up = FMath::Clamp(FCString::Atod(*N[4]), 0.3, 200.0);
			E.LookX = FCString::Atod(*N[5]);
			E.LookY = FCString::Atod(*N[6]);
			E.LookUp = FCString::Atod(*N[7]);
			E.Fov = N.Num() > 8 ? FMath::Clamp(FCString::Atod(*N[8]), 5.0, 90.0) : 40.0;
			if (N.Num() > 11)
			{
				E.bRides = true;
				E.ToX = FCString::Atod(*N[9]);
				E.ToY = FCString::Atod(*N[10]);
				E.ToUp = FMath::Clamp(FCString::Atod(*N[11]), 0.3, 200.0);
			}
			PlacedEyes.Add(E);
		}
		UE_LOG(LogTheater, Display, TEXT("Land battle (live): %d placed eyes asked"), PlacedEyes.Num());
	}
	// The crash locator (LandFell): on for the walk, or by -TheaterLandFell=<folder> for any live battle; a crash then
	// leaves fell-over.txt (where it fell, its stack as library and offset) and fell-over-ring.txt (the frame's last
	// parts, kept as it goes) in that folder.
	FString FellFolder = ScriptFolder;
	FParse::Value(FCommandLine::Get(), TEXT("TheaterLandFell="), FellFolder);
	if (!FellFolder.IsEmpty() && !LandFell::Armed())
	{
		IFileManager::Get().MakeDirectory(*FellFolder, true);
		const FString Report = FPaths::ConvertRelativePathToFull(FPaths::Combine(FellFolder, TEXT("fell-over.txt")));
		const FString Ring = FPaths::ConvertRelativePathToFull(FPaths::Combine(FellFolder, TEXT("fell-over-ring.txt")));
		const bool bOn = LandFell::Arm(TCHAR_TO_UTF8(*Report), TCHAR_TO_UTF8(*Ring));
		UE_LOG(LogTheater, Display, TEXT("Land battle (live): the crash locator %s: %s"), bOn ? TEXT("on") : TEXT("not on this machine"), *Report);
	}
	bLiveWaiting = true;
	bLiveBroken = false;
	LiveBrokenAt = -1.0;
	LiveWaited = 0.0;
	LiveHeld = 0.0;
	LiveEase.Rest();
	LiveTally = LandLivePace::Tally();
	LiveUnread = 0;
	// (tc.Speed.PlainPiece: a piece's two long lists of plain numbers, the moving men's places now and the kept points of
	// the men who only moved, read as they go and not into a tree; the battle laid from them the same to the bit)
	bLivePlain = TheaterSpeed::PlainPiece();
	LivePieces = 0;
	LivePlain = 0;
	LiveStaffAt = -1.0;
	LiveOverAt = -1.0;
	SetActorTickEnabled(true);
	UE_LOG(LogTheater, Display, TEXT("Land battle (live): %s: the rules are opening it, the player %s%s"), *InKey,
		Me.IsEmpty() ? TEXT("watching") : *Me, bLiveDeploy ? TEXT(", deploying first") : TEXT(""));
	return true;
}

bool ALandBattle::TickLiveOpening(float DeltaSeconds)
{
	if (!PendingLive.IsEmpty())
	{
		// (two seconds in, as a recording: the table and its light are up, so that they are put away after)
		if (GetWorld() && GetWorld()->GetTimeSeconds() > 2.0)
		{
			const FString Asked = PendingLive, Look = PendingTicket;
			PendingLive.Empty();
			PendingTicket.Empty();
			if (!BeginLiveFrom(Asked, LiveSeed, LiveMe, bLiveDeploy, Look))
			{
				LiveWayOut(TEXT("its rules could not be started"));
			}
		}
		return true;
	}
	if (!bLiveWaiting || !Live.IsValid())
	{
		return false;
	}
	LiveWaited += FMath::Clamp(static_cast<double>(DeltaSeconds), 0.0, 0.1);
	FString Why;
	if (Live->Failed(Why) || LiveWaited > 90.0)
	{
		UE_LOG(LogTheater, Warning, TEXT("Land battle (live): %s did not open: %s"), *Key, Why.IsEmpty() ? TEXT("the rules did not answer in 90 s") : *Why);
		bLiveWaiting = false;
		CloseLive();
		LiveWayOut(TEXT("it did not open"));
		return true;
	}
	if (!Readied.IsValid())
	{
		std::string Header;
		if (!Live->TakeHeader(Header))
		{
			return true;
		}
		const double Began = FPlatformTime::Seconds();
		Readied = MakeShared<FLandBattleState>();
		FLandBattleState& R = *Readied;
		R.RecText = std::move(Header);
		std::string Error;
		if (!LandFeed::ReadRecording(R.RecText, R.Rec, Error) || !R.Rec.bLive)
		{
			UE_LOG(LogTheater, Warning, TEXT("Land battle (live): %s: the rules' header is unreadable: %s"), *Key, Error.empty() ? TEXT("not a live battle") : *WideOf(Error));
			CloseLive();
			LiveWayOut(TEXT("its header could not be read"));
			return true;
		}
		UE_LOG(LogTheater, Display, TEXT("Land battle (live): %s header read in %.0f ms: \"%s\", %s, %d blocks%s"), *Key, (FPlatformTime::Seconds() - Began) * 1000.0,
			*WideOf(R.Rec.Title), *WideOf(R.Rec.Date), static_cast<int32>(R.Rec.Blocks.size()), R.Rec.bSetup ? TEXT(", the setup step open") : TEXT(""));
	}
	// (tc.Speed.BattleCard: its title card drawn first, for the field below is laid in one long frame)
	if (RaiseCard())
	{
		return true;
	}
	bLiveWaiting = false;
	State = MoveTemp(Readied);
	Readied.Reset();
	FLandBattleState& S = *State;
	if (!Open())
	{
		State.Reset();
		CloseLive();
		LiveWayOut(TEXT("its field could not be laid"));
		return true;
	}
	S.bOpening = Card.IsValid();
	LiveLastPiece = RealT;
	// (the general sets his own pace, at life's to begin with, the keys 1 to 3 faster; a film keeps the scene's own,
	// fast until the armies are about to meet)
	if (S.Rec.Me >= 0)
	{
		S.bOwnSpeed = false;
		S.Speed = 1.0;
	}
	// (his clipboard: the blocks' names and his side, from the header)
	S.General.Clipboard.Begin(S.Rec);
	// The field as laid: its hedge lines and gateways to the rules before the clock runs (the historian's check, 22
	// November: a block on a hedge line hides as in woods, and the men on foot go through the gates). The wood's edges
	// are the woods' own, and the far strips lie off the field.
	{
		static const TCHAR* const KindWord[] = { TEXT("hedgerow"), TEXT("bank"), nullptr, TEXT("garden"), TEXT("wall"), nullptr };
		FString Hedges = TEXT("["), Gates = TEXT("[");
		int32 Lines = 0, Ways = 0;
		if (S.Field)
		{
			for (const LandField::HedgeLine& H : S.Field->Hedges())
			{
				const TCHAR* Word = H.Kind >= 0 && H.Kind < 6 ? KindWord[H.Kind] : nullptr;
				if (!Word || H.Points.size() < 2) continue;
				Hedges += FString::Printf(TEXT("%s{\"kind\":\"%s\",\"points\":["), Lines ? TEXT(",") : TEXT(""), Word);
				for (size_t P = 0; P < H.Points.size(); ++P)
				{
					Hedges += FString::Printf(TEXT("%s[%.1f,%.1f]"), P ? TEXT(",") : TEXT(""), H.Points[P].first, H.Points[P].second);
				}
				Hedges += TEXT("]}");
				++Lines;
			}
			for (const LandField::HedgeOpening& O : S.Field->Openings())
			{
				if (O.Kind != 0) continue;
				Gates += FString::Printf(TEXT("%s{\"x\":%.1f,\"y\":%.1f,\"yaw\":%.4f,\"width\":%.1f,\"kind\":\"gate\"}"), Ways ? TEXT(",") : TEXT(""), O.X, O.Y, O.Yaw, O.Width);
				++Ways;
			}
		}
		Hedges += TEXT("]");
		Gates += TEXT("]");
		// (and the houses and stone walls as laid, for the drawn men only: they stand and walk clear of them; the rules'
		// fight knows nothing of them. Land fix 15 Dec, GROUND-5 and GROUND-13: men, lorries and a gun's crew were drawn
		// standing inside a house or a wall)
		FString Solids = TEXT("[");
		int32 Boxes = 0;
		if (S.Field)
		{
			for (const LandField::SolidBox& B : S.Field->Solids())
			{
				if (!(B.Long > 0.0) || !(B.Deep > 0.0)) continue;
				Solids += FString::Printf(TEXT("%s{\"x\":%.2f,\"y\":%.2f,\"yaw\":%.4f,\"long\":%.2f,\"deep\":%.2f%s}"), Boxes ? TEXT(",") : TEXT(""),
					B.X, B.Y, B.Yaw, B.Long, B.Deep, B.bWall ? TEXT(",\"wall\":true") : TEXT(""));
				++Boxes;
			}
		}
		Solids += TEXT("]");
		// (and the bridges' decks as laid over the river, for the drawn vehicles only: they cross it on them and nowhere
		// else; Brian, 23 December 2026: "the tanks are driving in the water", "they should only go over bridges")
		FString Decks = TEXT("[");
		int32 Spans = 0;
		if (S.Field && BridgesOnlyOn())
		{
			for (const LandField::Deck& D : S.Field->Decks())
			{
				Decks += FString::Printf(TEXT("%s{\"ax\":%.2f,\"ay\":%.2f,\"bx\":%.2f,\"by\":%.2f,\"half\":%.2f%s}"), Spans ? TEXT(",") : TEXT(""),
					D.AX, D.AY, D.BX, D.BY, D.Half, D.bBlown ? TEXT(",\"blown\":true") : TEXT(""));
				++Spans;
			}
		}
		Decks += TEXT("]");
		// (and its trees' trunks, for the drawn vehicles only: they go round the big ones, and push over the rest; without
		// the look nothing is sent, and they drive as before: LandBattleTopple.cpp)
		const FString Trunks = TrunksForTheRules();
		// (and the places in its trenches, for the men dug in there; without the look nothing is sent)
		const FString Digs = TrenchesForTheRules();
		Live->Field(Hedges, Gates, Solids, Decks, Trunks, Digs);
		UE_LOG(LogTheater, Display, TEXT("Land battle (live): %d hedge lines, %d gateways, %d houses' and walls' boxes and %d bridges handed to the rules (%d KB)"), Lines, Ways, Boxes, Spans, (Hedges.Len() + Gates.Len() + Solids.Len() + Decks.Len()) / 1024);
	}
	return true;
}

FString ALandBattle::TrenchesForTheRules()
{
	const LandTrench::Works* const Trenches = State.IsValid() && State->Field ? State->Field->Trenches() : nullptr;
	if (!Trenches)
	{
		return FString();
	}
	// (x and y in metres from the field's corner, what the place is in and which trench; 8 more on the third where the bank
	// is open for a machine gun: src/battle/land/digs.ts)
	const std::vector<LandTrench::Slot> Slots = Trenches->Slots();
	if (Slots.empty())
	{
		return FString();
	}
	FString Out = TEXT("[");
	int32 Guns = 0;
	for (size_t K = 0; K < Slots.size(); ++K)
	{
		const LandTrench::Slot& P = Slots[K];
		Out += FString::Printf(TEXT("%s%.2f,%.2f,%d,%d"), K ? TEXT(",") : TEXT(""), P.X, P.Y, static_cast<int32>(P.What) + (P.bGun ? 8 : 0), P.Run);
		Guns += P.bGun ? 1 : 0;
	}
	Out += TEXT("]");
	UE_LOG(LogTheater, Display, TEXT("Land battle (live): %d places in the trenches handed to the rules, %d of them for machine guns"), static_cast<int32>(Slots.size()), Guns);
	return Out;
}

void ALandBattle::PumpLive()
{
	if (!Live.IsValid() || !State.IsValid())
	{
		return;
	}
	FLandBattleState& S = *State;

	// The rules' answers to the general: a refusal said in the middle of the screen, in the rules' own plain words.
	TArray<FLandLive::FAnswer> Said;
	Live->Answers(Said);
	for (const FLandLive::FAnswer& A : Said)
	{
		// (what an attack would cost, for the words by his pointer: release 2, `odds`; asked every second he points, so not
		// in the log, and never the note in the middle of the screen)
		if (A.Kind == TEXT("outlook"))
		{
			S.General.Odds.Take(NarrowOf(A.Asked), NarrowOf(A.Note));
			continue;
		}
		// (the field's hedges are logged by the rules' thread with their count: "the field's hedges handed to the rules")
		if (A.Kind != TEXT("hedges"))
		{
			UE_LOG(LogTheater, Display, TEXT("Land battle (live): %s %s %s%s%s"), *A.Kind, *A.Asked, A.bOk ? TEXT("taken") : TEXT("refused"),
				A.Why.IsEmpty() ? TEXT("") : TEXT(": "), *A.Why);
		}
		// (ALL FALL BACK refused by the rules: the button comes back, and the note says why)
		if (!A.bOk && A.Kind == TEXT("order") && A.Asked.Contains(TEXT("land:fallBack")))
		{
			S.General.bAllBack = false;
		}
		// (after the break, release 2 `pursue`: an answer the rules would not take may be given again)
		if (!A.bOk && A.Kind == TEXT("order") && (A.Asked.Contains(TEXT("land:pursue")) || A.Asked.Contains(TEXT("land:end")) || A.Asked.Contains(TEXT("land:skip"))))
		{
			S.AfterSent = 0;
		}
		if (!A.bOk && A.Kind != TEXT("hedges"))
		{
			S.Note = NoteOf(!A.Why.IsEmpty() ? A.Why : A.Kind == TEXT("place") ? FString(TEXT("The block cannot stand there")) : FString(TEXT("The order was not taken")));
			S.NoteAge = 0.0;
			// (a formation the rules would not draw up is not lit)
			if (A.Kind == TEXT("drawup"))
			{
				S.General.DrawnUp.clear();
			}
		}
		else if (A.bOk && !A.Note.IsEmpty())
		{
			// (a yes with a word to it: some units left where they are dug in, or the formation stood a way off)
			S.Note = NoteOf(A.Note);
			S.NoteAge = 0.0;
		}
		// (an order taken with the rules' word on it: a block held in close combat pulls out only slowly, AI-8)
		else if (A.bOk && A.Kind == TEXT("order") && !A.Why.IsEmpty() && S.Stalled == 0)
		{
			S.Note = NoteOf(A.Why);
			S.NoteAge = 0.0;
		}
	}
	FString Why;
	if (!bLiveBroken && Live->Failed(Why))
	{
		// (the rules stopped: the battle shown up to what they fought, and then held; the log says why)
		bLiveBroken = true;
		LiveBrokenAt = RealT;
		S.Note = "SOMETHING WENT WRONG AND THE BATTLE HAD TO STOP. YOUR ARMIES ARE WHERE THEY WERE; BACK TO THE MAP IN A MOMENT";
		S.NoteAge = -1.0;
	}

	// The pieces fought: one a frame (each some milliseconds to read and lay), and more when the screen waits on them (the
	// opening, the setup step's placings, the rules catching up), up to LivePumpMs of the frame: the rest the next frame.
	// (release 1.5, the Mac's speed gate on 2dcc018b, 23 November: every live battle held its picture for 200 to 550 ms
	// every few seconds; a frame that took every waiting piece at once was one way. "-TheaterLandPumpAll": every waiting
	// piece in one frame, as before)
	static const bool bPumpAll = FParse::Param(FCommandLine::Get(), TEXT("TheaterLandPumpAll"));
	const bool bWaitedOn = !S.Rec.bOver && S.Battle >= S.Rec.Fought - LiveMargin - 1e-6;
	const double PumpFrom = FPlatformTime::Seconds();
	std::string Delta;
	int32 Taken = 0;
	while ((Taken == 0 || (bWaitedOn && (bPumpAll || (FPlatformTime::Seconds() - PumpFrom) * 1000.0 < LivePumpMs))) && Live->TakeOne(Delta))
	{
		++Taken;
		// (release 1.5, the Mac's speed gate on 2dcc018b, 23 November: on every battlefield fought live a piece took 200 to
		// 550 ms of one frame, the picture held every few seconds, where the cloud's reading of a whole piece was some 40 ms.
		// Each step of a piece timed, and a piece over 50 ms said in the log with its parts, so the Mac's next run names the
		// step to mend. Timing only: nothing here changes what is laid)
		const double PieceAt = FPlatformTime::Seconds();
		double StepAt = PieceAt;
		double MsRead = 0.0, MsPlay = 0.0, MsMen = 0.0, MsCrowd = 0.0, MsTanks = 0.0, MsMap = 0.0;
		auto Lap = [&StepAt](double& Ms)
		{
			const double Now = FPlatformTime::Seconds();
			Ms += (Now - StepAt) * 1000.0;
			StepAt = Now;
		};
		const int32 PieceKb = static_cast<int32>(Delta.size() / 1024);
		const int32 VehiclesBefore = S.Armour ? static_cast<int32>(S.Armour->Vehicles().size()) : 0;
		LandFeed::Grown G;
		std::string Error;
		LandFell::Phase("live: a piece read", Taken);
		// (tc.Speed.NewsCores: the piece's three readers at once. The recording and the men are plain data nobody else
		// touches here, each read on a worker; the vehicles stay with the game thread, for a new one's skin is Unreal's,
		// and it spreads the working out itself (LandKit::Battle::SetRun). All three are done before anything else of the
		// piece is. A piece cut short is refused by each, with nothing of it taken. Not for the men placed again before the
		// clock runs: there the vehicles are looked at first, below)
		const bool bNewsCores = TheaterSpeed::NewsCores() && S.Men && S.Armour && !PlacedAgain(Delta);
		bool bMenGrown = true, bArmourGrown = true;
		std::string MenWhy, ArmourWhy;
		if (bNewsCores)
		{
			bool bRead = false;
			UE::Tasks::TTask<void> Recording = UE::Tasks::Launch(TEXT("Land battle: a piece's recording"), [&S, &Delta, &G, &Error, &bRead, bPlain = bLivePlain]()
			{
				bRead = LandFeed::AppendDelta(Delta, S.Rec, G, Error, bPlain);
				if (bRead)
				{
					S.Play.Extend(G);
				}
			}, UE::Tasks::ETaskPriority::High);
			UE::Tasks::TTask<void> Men = UE::Tasks::Launch(TEXT("Land battle: a piece's men"), [&S, &Delta, &MenWhy, &bMenGrown]()
			{
				bMenGrown = S.Men->Extend(Delta, MenWhy);
			}, UE::Tasks::ETaskPriority::High);
			bArmourGrown = S.Armour->Extend(Delta, ArmourWhy);
			Lap(MsTanks);
			Recording.Wait();
			Men.Wait();
			if (!bRead)
			{
				++LiveUnread;
				UE_LOG(LogTheater, Warning, TEXT("Land battle (live): a piece at %.1f s not read: %s"), S.Rec.Fought, *WideOf(Error));
				continue;
			}
		}
		else if (!LandFeed::AppendDelta(Delta, S.Rec, G, Error, bLivePlain))
		{
			// (SCREEN-4: counted, so a battle whose last piece is not read is offered its way on, WatchLive)
			++LiveUnread;
			UE_LOG(LogTheater, Warning, TEXT("Land battle (live): a piece at %.1f s not read: %s"), S.Rec.Fought, *WideOf(Error));
			continue;
		}
		LiveLastPiece = RealT;
		++LivePieces;
		LivePlain += G.bPlain ? 1 : 0;
		Lap(MsRead);
		if (!bNewsCores)
		{
			S.Play.Extend(G);
		}
		// (after the break, release 2 `pursue`: the phase moved on, so his answer was taken; said once in the log. An army
		// that pursues, or is pursued, is not asked whether it all falls back)
		if (S.Rec.After != S.AfterSeen)
		{
			S.AfterSeen = S.Rec.After;
			S.AfterSent = 0;
			S.General.bAllBackAsk = S.General.bAllBackAsk && S.Rec.After == 0;
			UE_LOG(LogTheater, Display, TEXT("Land battle (live): after the break at %.1f s: %s"), S.Rec.AfterAt,
				S.Rec.After == 1 ? TEXT("the player who won is asked, PURSUE or END; the clock stands") : S.Rec.After == 2 ? TEXT("the winner pursues") : TEXT("over"));
		}
		Lap(MsPlay);
		LandFell::Phase("live: the men grown", G.bReset ? 1 : 0);
		if (S.Men && !bNewsCores)
		{
			bMenGrown = S.Men->Extend(Delta, MenWhy);
		}
		if (S.Men && !bMenGrown)
		{
			UE_LOG(LogTheater, Warning, TEXT("Land battle (live): the men not grown at %.1f s: %s"), G.T, *WideOf(MenWhy));
		}
		Lap(MsMen);
		// (the men's crowd, SO1: the body sets and helmets these men bring made now, before they are drawn; a set whose mid
		// part cannot be made has every mid man skinned, as MakeMen does)
		if (Vat && S.Men)
		{
			LandFell::Phase("live: the men's crowd grown");
			Vat->Grow(*S.Men, G.bReset);
			if (Vat->MidMissing())
			{
				S.Men->SetPoseBankMid(false);
			}
		}
		if (Cloth && S.Men)
		{
			LandFell::Phase("live: the dressed men grown");
			if (!Cloth->Grow(*S.Men, G.bReset))
			{
				UE_LOG(LogTheater, Warning, TEXT("Land battle (live): the dressed men could not be made at %.1f s: all %d men are drawn undressed, as before"), G.T, S.Men->Count());
				S.Men->SetCloth(false);
				Cloth->OutAll();
			}
		}
		Lap(MsCrowd);
		// (a reset made her vehicles again: kept as they are drawn if they are the same vehicles in the same order)
		std::vector<LandKit::TrackWords> WordsBefore;
		// (tc.Speed.NewsCores never has a reset: PlacedAgain. Were one missed, no words are kept here and they count as new)
		if (G.bReset && S.Armour && !bNewsCores)
		{
			for (const LandKit::Vehicle& V : S.Armour->Vehicles())
			{
				WordsBefore.push_back(V.Words());
			}
		}
		LandFell::Phase("live: the tanks grown", G.bReset ? 1 : 0);
		if (S.Armour && !bNewsCores)
		{
			bArmourGrown = S.Armour->Extend(Delta, ArmourWhy);
		}
		if (S.Armour && !bArmourGrown)
		{
			UE_LOG(LogTheater, Warning, TEXT("Land battle (live): the tanks not grown at %.1f s: %s"), G.T, *WideOf(ArmourWhy));
		}
		bool bVehiclesKept = true;
		if (G.bReset && S.Armour)
		{
			const std::vector<LandKit::Vehicle>& Now = S.Armour->Vehicles();
			bVehiclesKept = Now.size() == WordsBefore.size();
			for (size_t V = 0; bVehiclesKept && V < Now.size(); ++V)
			{
				const LandKit::TrackWords& W = Now[V].Words();
				bVehiclesKept = W.Block == WordsBefore[V].Block && W.K == WordsBefore[V].K && W.J == WordsBefore[V].J;
			}
		}
		Lap(MsTanks);
		LandFell::Phase("live: mapped to the drawn", bVehiclesKept ? 0 : 1);
		MapLive(static_cast<int32>(G.NewTracksFrom), VehiclesBefore, G.bReset, bVehiclesKept);
		GrowStretchers(G);
		// (the old wrecks, release 2: any one this piece's men or machines are to come near cleared away before they are
		// drawn there; nothing where none was laid)
		GuardOldWrecks(G.bReset);
		Lap(MsMap);
		const double PieceMs = (StepAt - PieceAt) * 1000.0;
		if (PieceMs > 50.0)
		{
			const int32 VehiclesNow = S.Armour ? static_cast<int32>(S.Armour->Vehicles().size()) : 0;
			UE_LOG(LogTheater, Display, TEXT("Land battle (live): a slow piece%s, %.0f ms at %.1f s (%d KB%s, piece %d of this frame; %d men, %d tracks, %d vehicles, %d new): read %.0f, play %.0f, men %.0f, crowd %.0f, tanks %.0f, mapped and bodies made %.0f"),
				bNewsCores ? TEXT(" (its readers at once: the tanks, then what was left to wait for)") : TEXT(""), PieceMs, G.T, PieceKb, G.bReset ? (bVehiclesKept ? TEXT(", a reset, vehicles kept") : TEXT(", a reset, vehicles made again")) : TEXT(""), Taken,
				S.Men ? S.Men->Count() : 0, static_cast<int32>(S.Rec.Tracks.size()), VehiclesNow, FMath::Max(0, VehiclesNow - VehiclesBefore),
				MsRead, MsPlay, MsMen, MsCrowd, MsTanks, MsMap);
		}
		if (G.bBegun)
		{
			UE_LOG(LogTheater, Display, TEXT("Land battle (live): the setup step closed; the clock runs"));
		}
		if (G.bOver)
		{
			UE_LOG(LogTheater, Display, TEXT("Land battle (live): over at %.1f s; the rules' slowest piece %.0f ms"), S.Rec.End, Live->MostMs());
			// (the result as the campaign takes it back, TC.battleSettleLand: in the log for a campaign battle's test run)
			FString Result;
			if (Live->Result(Result))
			{
				UE_LOG(LogTheater, Display, TEXT("Land battle (live): the result for the campaign (%d bytes): %s"), Result.Len(), *Result.Left(400));
			}
		}
	}
	// (several pieces in one frame, the screen waiting on them: said with their count when they took over 50 ms together,
	// so the Mac's run tells a backlog from one heavy piece)
	const double FrameMs = (FPlatformTime::Seconds() - PumpFrom) * 1000.0;
	if (Taken > 1 && FrameMs > 50.0)
	{
		UE_LOG(LogTheater, Display, TEXT("Land battle (live): %d pieces in one frame, %.0f ms (the screen waiting on the rules at %.1f s, %.1f s fought)%s"),
			Taken, FrameMs, S.Battle, S.Rec.Fought, bPumpAll ? TEXT(", every waiting piece taken: -TheaterLandPumpAll") : TEXT(""));
	}
}

void ALandBattle::WatchLive()
{
	if (!Live.IsValid() || !State.IsValid())
	{
		return;
	}
	FLandBattleState& S = *State;
	if (OnOver && Live->IsOver())
	{
		// (over by the rules, whether or not its end has come through to the screen yet: the campaign books it now)
		FString Fought;
		if (LiveResult(Fought))
		{
			TFunction<void(const FString&)> Book = MoveTemp(OnOver);
			OnOver = nullptr;
			Book(Fought);
		}
	}
	static const std::string Finishing = "YOUR STAFF IS FINISHING THE BATTLE";
	if (S.Rec.bOver)
	{
		// (it came through: the after card as ever)
		if (S.Stalled != 0 || LiveStaffAt >= 0.0)
		{
			UE_LOG(LogTheater, Display, TEXT("Land battle (live): its end came through after all"));
		}
		S.Stalled = 0;
		LiveStaffAt = -1.0;
		if (S.Note == Finishing)
		{
			S.Note.clear();
			S.NoteAge = -1.0;
		}
		return;
	}
	if (bLiveBroken || S.Rec.bSetup)
	{
		return;
	}
	FString Result;
	const bool bResult = LiveResult(Result);
	// (when the rules were first seen to have ended it: their last piece is in the queue then, and read within a frame or
	// two; three seconds on, not read)
	if (LiveOverAt < 0.0 && Live->IsOver())
	{
		LiveOverAt = RealT;
	}
	const bool bEndLost = LiveOverAt >= 0.0 && RealT - LiveOverAt > 3.0;
	if (LiveStaffAt >= 0.0)
	{
		// (handed to his staff: their end comes as any end does; where it does not come through, back with the rules' own
		// result, or with nothing where there is none)
		if (RealT - LiveStaffAt > LiveStaffSecs || bEndLost)
		{
			LiveStaffAt = -1.0;
			if (bResult)
			{
				UE_LOG(LogTheater, Warning, TEXT("Land battle (live): %s: his staff finished it, but its end did not come through to the screen; back with the rules' result"), *Key);
				Finish();
			}
			else
			{
				LiveWayOut(TEXT("his staff could not finish it either"));
			}
		}
		return;
	}
	const bool bQuiet = LiveHeld > LiveStallSecs && RealT - LiveLastPiece > LiveStallSecs;
	// (his staff may finish it only where the rules can still answer: not over, not stuck inside a call, and his battle)
	const bool bStaffCan = S.Rec.Me >= 0 && !Live->IsOver() && !Live->Stuck(LiveStallSecs);
	const int Want = !bEndLost && !bQuiet ? 0 : bResult ? 2 : bStaffCan ? 1 : 3;
	if (Want == 0 && S.Stalled != 0 && RealT - LiveLastPiece < 1.0)
	{
		// (the rules were only slow: on again)
		UE_LOG(LogTheater, Display, TEXT("Land battle (live): pieces coming through again"));
		S.Stalled = 0;
		return;
	}
	if (Want != 0 && Want != S.Stalled)
	{
		UE_LOG(LogTheater, Warning, TEXT("Land battle (live): %s stopped coming through at %.1f s (%s; %d pieces not read, the rules %s): he is asked how to go on"), *Key,
			S.Rec.Fought, bEndLost ? TEXT("its last piece not read") : *FString::Printf(TEXT("no piece read for %.0f s"), RealT - LiveLastPiece), LiveUnread,
			Live->IsOver() ? (bResult ? TEXT("over, with a result") : TEXT("over, with no result")) : TEXT("not over"));
		S.Stalled = Want;
		if (S.Note == "HOLDING A MOMENT WHILE THE FIGHT IS WORKED OUT")
		{
			S.Note.clear();
			S.NoteAge = -1.0;
		}
	}
}

void ALandBattle::StallDo(const FString& What)
{
	if (!State.IsValid() || State->Stalled == 0)
	{
		return;
	}
	FLandBattleState& S = *State;
	FString Result;
	if (LiveResult(Result))
	{
		// (the rules ended it: whatever he asked, back with their result)
		UE_LOG(LogTheater, Display, TEXT("Land battle (live): %s: back with the rules' result, its end not drawn"), *Key);
		Finish();
		return;
	}
	if (What == TEXT("staff") && S.Stalled == 1 && Live.IsValid() && !Live->IsOver() && !Live->Stuck(LiveStallSecs))
	{
		// (the rest rolled on the dice at the ratio then standing, as HAND IT TO THE STAFF does: the rules' 'dice')
		S.Stalled = 0;
		LiveStaffAt = RealT;
		S.Note = "YOUR STAFF IS FINISHING THE BATTLE";
		S.NoteAge = -1.0;
		// (once an army has broken the day is decided and there is nothing to roll: his staff end the pursuit, `pursue`)
		OrderLive(S.Rec.After != 0 ? TEXT("{\"do\":\"land:end\"}") : TEXT("{\"do\":\"dice\"}"));
		UE_LOG(LogTheater, Display, TEXT("Land battle (live): %s: handed to his staff to finish (dice)"), *Key);
		return;
	}
	LiveWayOut(What == TEXT("leave") ? TEXT("he left it when it stopped coming through") : TEXT("it stopped coming through"));
}

void ALandBattle::MapLive(int32 TracksFrom, int32 VehiclesFrom, bool bReset, bool bVehiclesKept)
{
	FLandBattleState& S = *State;
	const size_t Tracks = S.Rec.Tracks.size();
	const size_t From = bReset ? 0 : static_cast<size_t>(FMath::Max(0, TracksFrom));
	if (bReset)
	{
		S.ManOf.assign(Tracks, -1);
		S.VehicleOf.assign(Tracks, -1);
		// (every man made again: those who served a gun or a team's weapon are to be told so anew, also where there are as
		// many tracks as before, which their own counts of the tracks would pass over)
		S.CrewGuns.clear();
		S.CrewGunsSeen = 0;
		TeamGunTracksSeen = MAX_int32;
	}
	else
	{
		S.ManOf.resize(Tracks, -1);
		S.VehicleOf.resize(Tracks, -1);
	}

	// The men: each new track's man in the crowd, and back.
	if (S.Men)
	{
		const int Count = S.Men->Count();
		if (bReset)
		{
			S.TrackOfMan.assign(static_cast<size_t>(Count), -1);
		}
		else
		{
			S.TrackOfMan.resize(static_cast<size_t>(Count), -1);
		}
		for (size_t K = From; K < Tracks; ++K)
		{
			const LandFeed::Track& T = S.Rec.Tracks[K];
			if (!T.IsMan())
			{
				continue;
			}
			const int Man = S.Men->Find(T.Block, T.K, T.J);
			S.ManOf[K] = Man;
			if (Man >= 0 && Man < Count)
			{
				S.TrackOfMan[static_cast<size_t>(Man)] = static_cast<int>(K);
			}
		}
		// (placed again: every man drawn afresh, at his level, the next time he is in the picture)
		if (bReset)
		{
			for (FManDrawn& D : MenDrawn)
			{
				D.Lod = -1;
				D.Stamp = 0xFFFFFFFFu;
				if (D.Mesh.IsValid())
				{
					D.Mesh->SetVisibility(false);
				}
			}
		}
		MenDrawn.SetNum(FMath::Max(MenDrawn.Num(), Count));
	}

	// The vehicles: each new one's track and bodies; after a reset that changed them, every body made again.
	if (S.Armour)
	{
		const std::vector<LandKit::Vehicle>& All = S.Armour->Vehicles();
		int32 NewFrom = bReset ? static_cast<int32>(All.size()) : FMath::Max(0, VehiclesFrom);
		if (bReset && !bVehiclesKept)
		{
			for (FBodyDrawn& D : BodiesDrawn)
			{
				if (UProceduralMeshComponent* Mesh = D.Mesh.Get())
				{
					BodyMeshes.Remove(Mesh);
					Mesh->DestroyComponent();
				}
			}
			BodiesDrawn.Reset();
			if (ArmourInk.IsValid())
			{
				ArmourInk->Afresh(); // (their inks and loads go by their numbers)
			}
			++BodyRound;
			NewFrom = 0;
		}
		if (bReset)
		{
			S.TrackOfVehicle.assign(All.size(), -1);
		}
		else
		{
			S.TrackOfVehicle.resize(All.size(), -1);
		}
		for (size_t V = bReset ? 0 : static_cast<size_t>(NewFrom); V < All.size(); ++V)
		{
			const LandKit::TrackWords& W = All[V].Words();
			const int Track = S.Rec.TrackIndexOf(W.Block, W.K, W.J);
			S.TrackOfVehicle[V] = Track;
			if (Track >= 0 && static_cast<size_t>(Track) < Tracks)
			{
				S.VehicleOf[static_cast<size_t>(Track)] = static_cast<int>(V);
			}
		}
		if (NewFrom < static_cast<int32>(All.size()))
		{
			MakeBodies(NewFrom);
		}
		// The riders: after a reset the crowd's men were all made again, its riders gone with them, so the tank
		// commanders and the light cars' and motorcycles' men are seated afresh (never a stale number posing another
		// man); else the new light cars' and motorcycles' men.
		if (bReset)
		{
			S.Seated.clear();
			S.SeatedDone.clear();
			MakeRiders();
			SeatLight(0);
		}
		else
		{
			SeatLight(FMath::Max(0, VehiclesFrom));
			// (tanks that come up later have no commander of their own yet)
			ShutEmptyLids();
		}
	}
}

double ALandBattle::LiveClock(double From, double To, double Real)
{
	FLandBattleState& S = *State;
	if (!S.Rec.bOver)
	{
		// Never past what the rules have decided, less the margin: the clock waits there for them (forward only).
		// (After the break, release 2 `pursue`: while the player who won is asked nothing more is decided until he
		// answers, so the clock comes right up to the break, where the battle's last words are, and stands there for him:
		// no wait on the rules, so neither the note below nor the question of a battle that stopped coming through.)
		const double Cap = FMath::Max(From, S.Rec.After == 1 ? S.Rec.AfterAt : S.Rec.Fought - LiveMargin);
		const double Asked = To - From;
		// (tc.Speed.EasePace: above x1 the clock slows as what is decided runs short, in place of running into its end and
		// standing there until the next piece is in; not over a quiet stretch passed under the map, nor up to the break)
		if (TheaterSpeed::EasePace() && S.SpeedNow > 1.0 && S.Rec.After != 1 && !S.Rec.bSetup && !S.Pass.IsOn())
		{
			To = From + LiveEase.Give(Cap - From, Asked, Real);
		}
		else
		{
			LiveEase.Rest();
		}
		if (S.Rec.After != 1 && !S.Rec.bSetup && !bLiveBroken && !S.Pass.IsOn())
		{
			LiveTally.Frame(Asked, FMath::Min(To, Cap) - From, Real);
		}
		if (To > Cap + 1e-9)
		{
			To = Cap;
			LiveHeld = S.Rec.After == 1 && S.AfterSent == 0 ? 0.0 : LiveHeld + Real;
		}
		else
		{
			LiveHeld = 0.0;
		}
		// (said only once the wait is felt, and never in the setup step, whose clock stands still by design)
		static const std::string Waiting = "HOLDING A MOMENT WHILE THE FIGHT IS WORKED OUT";
		if (LiveHeld > 1.5 && !S.Rec.bSetup && !bLiveBroken && S.Stalled == 0 && S.Note.empty())
		{
			S.Note = Waiting;
			S.NoteAge = -1.0;
		}
		else if (LiveHeld == 0.0 && S.Note == Waiting)
		{
			S.Note.clear();
			S.NoteAge = -1.0;
		}
	}
	// (his army comes apart while ALL FALL BACK's question is up: it is taken no more, so the question goes, and says why)
	if (S.General.bAllBackAsk && LandHudWords::ComingApart(S.Rec, To))
	{
		S.General.bAllBackAsk = false;
		S.Note = "TOO LATE: YOUR ARMY IS COMING APART";
		S.NoteAge = 0.0;
	}
	const bool bAskUp = !S.Rec.bOver && !bLiveBroken && S.Rec.After == 1 && S.Rec.AfterWinner == S.Rec.Me && S.AfterSent == 0 && To >= S.Rec.AfterAt - 1e-6;
	S.AfterUp = bAskUp ? S.AfterUp + FMath::Max(Real, 1e-4) : 0.0;
	// (a run with nobody at the keys must not stand at the question for ever: "-TheaterLandAfterBreak=pursue" or "=end"
	// answers it in code once it has stood four seconds; a picture run and the walk pressed in code, -TheaterLandScript,
	// pursue where that is not given, the walk with a still of the question and one of the pursuit 15 battle seconds on.
	// A run by a step file, -TheaterSteps, ends the battle there where nothing else is given, won or lost, as every file
	// written before the pursuit expects of it; the question stands ten seconds first, so that a step may answer it)
	static const FString InCode = [] { FString Given; FParse::Value(FCommandLine::Get(), TEXT("TheaterLandAfterBreak="), Given); return Given; }();
	static const bool bBySteps = [] { FString Given; return FParse::Value(FCommandLine::Get(), TEXT("TheaterSteps="), Given, false); }();
	const bool bFolder = !ScriptFolder.IsEmpty() || !ShotFolder.IsEmpty();
	if (InCode.IsEmpty() && !bFolder && bBySteps && S.Rec.Me >= 0)
	{
		if (S.AfterUp > 10.0 || (S.Rec.After == 2 && S.Rec.AfterWinner != S.Rec.Me && !S.Rec.bOver && !bLiveBroken && To >= S.Rec.AfterAt + 5.0))
		{
			GeneralDo(TEXT("endbattle")); // (sent once: GeneralDo keeps what is already on its way)
		}
	}
	else if ((!InCode.IsEmpty() || bFolder) && S.Rec.Me >= 0)
	{
		if (S.AfterStills == 0 && S.AfterUp > 2.0)
		{
			S.AfterStills = 1;
			ScriptStill(TEXT("break-asked"));
		}
		else if (S.AfterStills < 2 && !S.Rec.bOver && S.Rec.After == 2 && To >= S.Rec.AfterAt + 15.0)
		{
			S.AfterStills = 2;
			ScriptStill(TEXT("break-pursuit"));
		}
		if (S.AfterUp > 4.0)
		{
			GeneralDo(InCode == TEXT("end") ? TEXT("endbattle") : TEXT("pursue"));
		}
	}
	if (Live.IsValid())
	{
		// (release 2, `nextmoment`: while a quiet stretch is passed over, only as far as the next moment needs, so that what
		// he orders once he is back waits no longer than ever)
		Live->Want(To, S.Pass.IsOn() ? S.Pass.AheadOf(To) : LiveLead * FMath::Max(1.0, S.SpeedNow));
		// (tc.Speed.WideStride: above x1, how long a battle second lasts, so that the men are moved on every other step only
		// while the rules cannot do it in time)
		const int32 Wide = TheaterSpeed::WideStride();
		Live->Room(Wide != 0 && S.SpeedNow > 1.0 ? 1000.0 * S.Life / S.SpeedNow : 0.0, Wide == 2);
	}
	return To;
}

void ALandBattle::OrderLive(const FString& CommandJson)
{
	if (!Live.IsValid() || !State.IsValid())
	{
		return;
	}
	// (given now: the battle time shown, so the radio's delay runs from the moment he gave it, not from where the rules
	// have reached, a couple of seconds on)
	FString Command = CommandJson.TrimStartAndEnd();
	if (!Command.Contains(TEXT("\"at\"")) && Command.EndsWith(TEXT("}")))
	{
		Command = Command.LeftChop(1) + FString::Printf(TEXT(",\"at\":%.2f}"), State->Battle);
	}
	Live->Order(Command);
	++State->FieldOrders; // (field notes: an order given)
}

void ALandBattle::PlaceLive(int32 Block, double X, double Y, double Face)
{
	if (Live.IsValid())
	{
		Live->Place(Block, X, Y, Face);
		if (State.IsValid())
		{
			++State->FieldPlaced; // (field notes: a unit set down)
		}
	}
}

void ALandBattle::PlaceManyLive(const FString& ListJson)
{
	if (Live.IsValid() && !ListJson.IsEmpty())
	{
		Live->PlaceMany(ListJson);
	}
}

void ALandBattle::DrawUpLive(const FString& Kind)
{
	if (Live.IsValid() && State.IsValid())
	{
		Live->DrawUp(WideOf(State->General.Clipboard.DrawUp(NarrowOf(Kind))), Kind);
		// (lit at once; put out again if the rules refuse it, PumpLive)
		State->General.DrawnUp = NarrowOf(Kind);
	}
}

void ALandBattle::BeginFight()
{
	if (Live.IsValid() && State.IsValid() && State->Rec.bSetup)
	{
		Live->Begin();
	}
}

void ALandBattle::LiveWayOut(const TCHAR* Why)
{
	UE_LOG(LogTheater, Warning, TEXT("Land battle (live): %s: %s; the field closes with no result%s"), *Key, Why,
		HandBack ? TEXT(", the campaign's attack card back as he left it") : TEXT(""));
	Finish(); // (as CONTINUE: the screen down, the table up, an empty result handed back, and the scene destroyed)
}

void ALandBattle::CloseLive()
{
	if (Live.IsValid())
	{
		UE_LOG(LogTheater, Display, TEXT("Land battle (live): closed at %.1f s fought; the rules' last piece %.0f ms, the slowest %.0f ms"), Live->Fought(), Live->LastMs(), Live->MostMs());
		UE_LOG(LogTheater, Display, TEXT("Land battle (live): %d pieces read, %d of them with their men's places and kept points read as they went, the rest whole into a tree (tc.Speed.PlainPiece %d)"),
			LivePieces, LivePlain, bLivePlain ? 1 : 0);
		LandFell::Disarm();
		if (Live->Stuck(LiveStallSecs))
		{
			// (SCREEN-4: its thread is inside a call that does not come back: waited on, the game would stand still for
			// good. Told to stop and let go, never freed, so the call coming back late finds it still there)
			UE_LOG(LogTheater, Warning, TEXT("Land battle (live): the rules' thread is stuck in a call; it is let go, not waited on"));
			static TArray<TSharedPtr<FLandLive>>* LetGo = new TArray<TSharedPtr<FLandLive>>();
			LetGo->Add(Live);
			Live->Stop();
		}
		else
		{
			Live->Close();
		}
		Live.Reset();
	}
	bLiveWaiting = false;
	Readied.Reset();
	PendingLive.Empty();
}
