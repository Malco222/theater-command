#include "Battle/AirStage.h"

#include "Async/ParallelFor.h"
#include "Battle/StageClosing.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

// ---------------------------------------------------------------------------------------------------------------------
// The sea closing over a ship that goes down (the row sinkfoam; Battle/SeaClosing.h, Battle/HULL-SEA.md, "Ships that go
// down"). Here are the ships and the eye: which of them it is worked out for, and how each lies at this moment. The foam is
// drawn with the wakes', by whoever draws those (ASeaBattle::GatherWakes, LayWakes).

namespace StageClosingParts
{
	/** How many ships at once, and how far off they may be (metres; one that has it keeps it a little further). */
	static constexpr int32 Most = 3;
	static constexpr double Far = 1400.0, Keeps = 1.2;
	/** How often it goes on, a second. */
	static constexpr double Often = 40.0;
}

void AAirStage::SetClosing(bool bOn)
{
	Closing.Reset();
	if (bOn)
	{
		Closing = MakeShared<FStageClosing>();
	}
}

void AAirStage::StepClosing(double Now)
{
	using namespace StageClosingParts;
	FStageClosing& C = *Closing;
	// (a ship laid anew, or one whose battle has been run back to before her end, has no such water)
	for (auto It = C.Ships.CreateIterator(); It; ++It)
	{
		const FShip* Ship = Ships.Find(It.Key());
		if (!Ship || Ship->How.IsEmpty() || Now < Ship->SunkAt)
		{
			It.RemoveCurrent();
		}
	}
	FEyeSeen Seen;
	const UWorld* Here = GetWorld();
	if (!Here || !EyeNow(Seen))
	{
		return;
	}
	const FVector Eye = GetActorTransform().InverseTransformPosition(Seen.At);
	struct FNear
	{
		int32 Id = 0;
		double Off = 0.0;
	};
	TArray<FNear, TInlineAllocator<16>> Near;
	for (const TPair<int32, FShip>& Pair : Ships)
	{
		const FShip& Ship = Pair.Value;
		if (Ship.How.IsEmpty() || Ship.How == TEXT("burn") || Ship.bHarbour || Ship.bDocked || Ship.bGone || Ship.bHidden || !Ship.Hull || Ship.Given.Class == TEXT("ss") || Now < Ship.SunkAt)
		{
			continue;
		}
		const TSharedPtr<FStageClosing::FHers>* Known = C.Ships.Find(Pair.Key);
		const double Off = FVector::Dist(Eye, Ship.Base) / UnitsPerMetre / (Known && (*Known)->bNow ? Keeps : 1.0);
		if (Off < Far)
		{
			Near.Add(FNear{ Pair.Key, Off });
		}
	}
	const double Real = Here->GetRealTimeSeconds();
	if (Near.Num() == 0 && C.Ships.Num() == 0)
	{
		return;
	}
	// (forty times a second is as often as anyone could tell; quicker pictures show it as it was. A step back or a long one is
	// Water's own to deal with)
	if (Real >= C.SteppedAt && Real - C.SteppedAt < 1.0 / Often)
	{
		return;
	}
	C.SteppedAt = Real;
	Near.Sort([](const FNear& A, const FNear& B) { return A.Off < B.Off; });
	for (TPair<int32, TSharedPtr<FStageClosing::FHers>>& Pair : C.Ships)
	{
		Pair.Value->bNow = false;
	}
	struct FTask
	{
		FStageClosing::FHers* Hers = nullptr;
		SeaClosing::Pose Lies;
		double Been = 0.0, Bare = 0.0;
	};
	TArray<FTask, TInlineAllocator<8>> Tasks;
	for (int32 K = 0; K < Near.Num() && Tasks.Num() < Most; ++K)
	{
		const FShip& Ship = Ships.FindChecked(Near[K].Id);
		TSharedPtr<FStageClosing::FHers>& Hers = C.Ships.FindOrAdd(Near[K].Id);
		if (!Hers.IsValid())
		{
			Hers = MakeShared<FStageClosing::FHers>();
		}
		if (!Hers->Skin.Good())
		{
			// (her decks were read while she was whole, Sink)
			if (const ShipDecks::Grid* Decks = DecksOf(Ship))
			{
				SeaClosing::Take(*Decks, Hers->Skin);
			}
			if (!Hers->Skin.Good())
			{
				continue;
			}
		}
		Hers->bNow = true;
		// (the board's metres: X east, the actor's Y; Y north, its X. Her model's bow is its -X, her right hand its -Y)
		const double U = UnitsPerMetre, SeaZ = Ship.Base.Z;
		auto Lie = [U, SeaZ](const USceneComponent& Part)
		{
			const FVector At = Part.GetRelativeLocation();
			const FQuat Turn = Part.GetRelativeRotation().Quaternion();
			SeaClosing::Lie Is;
			auto Put = [](const FVector& V, double (&Out)[3])
			{
				Out[0] = V.Y;
				Out[1] = V.X;
				Out[2] = V.Z;
			};
			Put(FVector(At.X, At.Y, At.Z - SeaZ) / U, Is.At);
			Put(Turn.RotateVector(-FVector::ForwardVector), Is.Ahead);
			Put(Turn.RotateVector(-FVector::RightVector), Is.Right);
			Put(Turn.RotateVector(FVector::UpVector), Is.Up);
			return Is;
		};
		FTask& Task = Tasks.AddDefaulted_GetRef();
		Task.Hers = Hers.Get();
		Task.Been = Now - Ship.SunkAt;
		Task.Bare = SeaClosing::Bares(TCHAR_TO_UTF8(*Ship.How), Task.Been);
		Task.Lies.Rest = Lie(*Ship.Hull);
		Task.Lies.Fore = Ship.Fore ? Lie(*Ship.Fore) : Task.Lies.Rest;
		Task.Lies.bBroken = Ship.Fore != nullptr;
		Task.Lies.Cut = -Ship.Cut * Ship.Long; // (PartHull: her fore part is what lies at less than Cut along her model)
	}
	for (auto It = C.Ships.CreateIterator(); It; ++It)
	{
		if (!It.Value()->bNow)
		{
			It.Value()->Water.Fade(Now);
			if (!It.Value()->Water.Any())
			{
				It.RemoveCurrent();
			}
		}
	}
	ParallelFor(Tasks.Num(), [&Tasks, Now](int32 K)
	{
		const FTask& Task = Tasks[K];
		Task.Hers->Water.Step(Now, Task.Hers->Skin, Task.Lies, Task.Been, Task.Bare);
	}, Tasks.Num() > 1 ? EParallelForFlags::Unbalanced : EParallelForFlags::ForceSingleThread);
}

void AAirStage::TellClosing(FleetWake::Scene& Out) const
{
	size_t Many = 0;
	if (Closing.IsValid())
	{
		for (const TPair<int32, TSharedPtr<FStageClosing::FHers>>& Pair : Closing->Ships)
		{
			if (Pair.Value->Water.Any())
			{
				if (Out.Closings.size() <= Many)
				{
					Out.Closings.emplace_back();
				}
				Out.Closings[Many++] = Pair.Value->Water.Net(); // (into the last picture's room)
			}
		}
	}
	Out.Closings.resize(Many);
}

bool AAirStage::ClosesOver(int32 Id) const
{
	const TSharedPtr<FStageClosing::FHers>* Hers = Closing.IsValid() ? Closing->Ships.Find(Id) : nullptr;
	return Hers && (*Hers)->Water.Any();
}
