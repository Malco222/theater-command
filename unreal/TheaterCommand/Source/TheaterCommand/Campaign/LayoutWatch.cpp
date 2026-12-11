#include "Campaign/LayoutWatch.h"

#include "Campaign/SteadyLayout.h"
#include "TheaterCommand.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** Where a line of words was drawn, in the window's pixels. */
	struct FDrawn
	{
		float X = 0.0f, Y = 0.0f, W = 0.0f, H = 0.0f;
		TWeakPtr<SWidget> Widget;
	};

	/** One frame as drawn: each line by its words (and, for words drawn more than once, which time it is). */
	struct FFrame
	{
		uint64 Number = 0;
		TMap<FString, FDrawn> Lines;
	};

	FTSTicker::FDelegateHandle Handle;
	FFrame Last;
	bool bSettling = false;
	int32 Quiet = 0;
	TArray<FFrame> Changing; // the frames since the screen changed, the first changed frame first
	TMap<FString, uint32> Moved; // the last 32 frames of each line: a bit for each frame it moved in
	int32 Changes = 0, Jumps = 0, Endless = 0;

	constexpr float Slack = 1.5f; // (pixels a line may differ by without being said to have moved)
	constexpr int32 RestFrames = 4; // (frames without a change that count as at rest)
	constexpr int32 MostFrames = 120; // (a change still going after this many frames is let go, as the map's own)

	/** A line that moves in many of the last frames rides something that moves: a map label as the camera glides. */
	bool Rides(const FString& Key)
	{
		const uint32* Bits = Moved.Find(Key);
		int32 Count = 0;
		for (uint32 Left = Bits ? (*Bits & 0xFFFFFu) : 0u; Left != 0u; Left &= Left - 1u)
		{
			++Count;
		}
		return Count >= 6;
	}

	bool Apart(const FDrawn& A, const FDrawn& B)
	{
		return FMath::Abs(A.X - B.X) > Slack || FMath::Abs(A.Y - B.Y) > Slack || FMath::Abs(A.W - B.W) > Slack || FMath::Abs(A.H - B.H) > Slack;
	}

	void Gather(const TSharedRef<SWidget>& Widget, TMap<FString, int32>& Seen, FFrame& Into)
	{
		if (!Widget->GetVisibility().IsVisible() || Widget->GetRenderOpacity() <= 0.001f || SteadyLayout::IsVeiled(*Widget))
		{
			return; // (put away, or drawn unseen: not in sight)
		}
		if (Widget->GetType() == FName(TEXT("STextBlock")))
		{
			const FString Words = StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString().TrimStartAndEnd();
			const FGeometry& Drawn = Widget->GetPaintSpaceGeometry();
			const FVector2f At = FVector2f(Drawn.GetAbsolutePosition());
			const FVector2f Size = FVector2f(Drawn.GetAbsoluteSize());
			if (!Words.IsEmpty() && Size.X > 0.5f && Size.Y > 0.5f)
			{
				int32& Count = Seen.FindOrAdd(Words);
				const FString Key = Count == 0 ? Words : FString::Printf(TEXT("%s #%d"), *Words, Count + 1);
				++Count;
				FDrawn& Line = Into.Lines.Add(Key);
				Line.X = At.X;
				Line.Y = At.Y;
				Line.W = Size.X;
				Line.H = Size.Y;
				Line.Widget = Widget;
			}
		}
		if (FChildren* Children = Widget->GetChildren())
		{
			for (int32 Index = 0; Index < Children->Num(); ++Index)
			{
				Gather(Children->GetChildAt(Index), Seen, Into);
			}
		}
	}

	bool Differs(const FFrame& A, const FFrame& B)
	{
		for (const TPair<FString, FDrawn>& Each : B.Lines)
		{
			if (Rides(Each.Key))
			{
				continue;
			}
			const FDrawn* Was = A.Lines.Find(Each.Key);
			if (!Was || Apart(*Was, Each.Value))
			{
				return true;
			}
		}
		for (const TPair<FString, FDrawn>& Each : A.Lines)
		{
			if (!Rides(Each.Key) && !B.Lines.Contains(Each.Key))
			{
				return true;
			}
		}
		return false;
	}

	FString Short(const FString& Words)
	{
		const FString One = Words.Replace(TEXT("\n"), TEXT(" "));
		return One.Len() > 40 ? One.Left(37) + TEXT("...") : One;
	}

	/** The change has come to rest: were all its frames drawn as it rests, or did lines stand elsewhere on the way? */
	void Judge()
	{
		++Changes;
		const FFrame& Rest = Changing.Last();
		struct FOff
		{
			int32 Frames = 0;
			float Worst = 0.0f, DX = 0.0f, DY = 0.0f;
		};
		TMap<FString, FOff> Off;
		int32 LateFrames = 0, LateMost = 0, Wrong = 0;
		const int32 Weighed = Changing.Num() - RestFrames; // (the frames before the rest)
		for (int32 Index = 0; Index < Weighed; ++Index)
		{
			const FFrame& Frame = Changing[Index];
			bool bWrong = false;
			int32 Late = 0;
			for (const TPair<FString, FDrawn>& Each : Rest.Lines)
			{
				if (Rides(Each.Key))
				{
					continue;
				}
				const FDrawn* Then = Frame.Lines.Find(Each.Key);
				if (!Then)
				{
					++Late;
					continue;
				}
				if (Apart(*Then, Each.Value))
				{
					FOff& Line = Off.FindOrAdd(Each.Key);
					++Line.Frames;
					const float DX = Then->X - Each.Value.X, DY = Then->Y - Each.Value.Y;
					const float Far = FMath::Max3(FMath::Abs(DX), FMath::Abs(DY), FMath::Abs(Then->H - Each.Value.H));
					if (Far > Line.Worst)
					{
						Line.Worst = Far;
						Line.DX = DX;
						Line.DY = DY;
					}
					bWrong = true;
				}
			}
			// (lines missing from a frame they rest in: a blink, when many go missing at once)
			if (Late > 0)
			{
				++LateFrames;
				LateMost = FMath::Max(LateMost, Late);
			}
			Wrong += bWrong ? 1 : 0;
		}
		if (Off.Num() == 0)
		{
			UE_LOG(LogTheater, Display, TEXT("Layout watch: steady (frame %llu, %d lines at rest%s)"), Rest.Number, Rest.Lines.Num(),
				LateFrames > 0 ? *FString::Printf(TEXT("; up to %d lines came a frame late"), LateMost) : TEXT(""));
			return;
		}
		++Jumps;
		Off.ValueSort([](const FOff& A, const FOff& B) { return A.Worst > B.Worst; });
		TArray<FString> Said;
		float Worst = 0.0f;
		for (const TPair<FString, FOff>& Each : Off)
		{
			Worst = FMath::Max(Worst, Each.Value.Worst);
			if (Said.Num() < 6)
			{
				const FDrawn* At = Rest.Lines.Find(Each.Key);
				const TSharedPtr<SWidget> Widget = At ? At->Widget.Pin() : nullptr;
				Said.Add(FString::Printf(TEXT("\"%s\" %+.0f,%+.0f for %d frame%s%s"), *Short(Each.Key), Each.Value.DX, Each.Value.DY, Each.Value.Frames,
					Each.Value.Frames == 1 ? TEXT("") : TEXT("s"), Widget.IsValid() ? *FString::Printf(TEXT(" [%s]"), *Widget->GetReadableLocation()) : TEXT("")));
			}
		}
		// Frame by frame, for the three worst lines: where each stood against its rest ("." at rest, "-" not drawn).
		TArray<FString> Trails;
		for (const TPair<FString, FOff>& Each : Off)
		{
			if (Trails.Num() >= 3)
			{
				break;
			}
			const FDrawn* At = Rest.Lines.Find(Each.Key);
			TArray<FString> Steps;
			for (int32 Index = 0; Index < Weighed && At; ++Index)
			{
				const FDrawn* Then = Changing[Index].Lines.Find(Each.Key);
				Steps.Add(!Then ? FString(TEXT("-")) : !Apart(*Then, *At) ? FString(TEXT("."))
					: FString::Printf(TEXT("%+.0f,%+.0f"), Then->X - At->X, Then->Y - At->Y));
			}
			Trails.Add(FString::Printf(TEXT("\"%s\" %s"), *Short(Each.Key), *FString::Join(Steps, TEXT(" "))));
		}
		UE_LOG(LogTheater, Warning, TEXT("Layout watch: JUMP (frame %llu): %d of %d lines stood elsewhere in %d of the %d frames before they came to rest, worst %.0f px%s: %s || frame by frame: %s"),
			Rest.Number, Off.Num(), Rest.Lines.Num(), Wrong, Weighed, Worst,
			LateFrames > 0 ? *FString::Printf(TEXT("; up to %d lines missing in %d frames"), LateMost, LateFrames) : TEXT(""), *FString::Join(Said, TEXT("; ")),
			*FString::Join(Trails, TEXT(" | ")));
	}

	bool Watch(float)
	{
		if (!FSlateApplication::IsInitialized() || !GEngine || !GEngine->GameViewport)
		{
			return true;
		}
		const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
		if (!Window.IsValid())
		{
			return true;
		}
		FFrame Now;
		Now.Number = GFrameCounter;
		TMap<FString, int32> Seen;
		Gather(Window.ToSharedRef(), Seen, Now);

		// Each line's moves, for the lines that ride the map.
		for (TPair<FString, uint32>& Each : Moved)
		{
			Each.Value <<= 1;
		}
		for (const TPair<FString, FDrawn>& Each : Now.Lines)
		{
			const FDrawn* Was = Last.Lines.Find(Each.Key);
			if (Was && Apart(*Was, Each.Value))
			{
				Moved.FindOrAdd(Each.Key) |= 1u;
			}
		}
		if (Moved.Num() > 20000)
		{
			for (auto It = Moved.CreateIterator(); It; ++It)
			{
				if (It.Value() == 0) { It.RemoveCurrent(); }
			}
		}

		const bool bChanged = Last.Number > 0 && Differs(Last, Now);
		if (bChanged)
		{
			if (!bSettling)
			{
				bSettling = true;
				Changing.Reset();
			}
			Changing.Add(Now);
			Quiet = 0;
		}
		else if (bSettling)
		{
			Changing.Add(Now);
			if (++Quiet >= RestFrames)
			{
				Judge();
				bSettling = false;
				Changing.Reset();
			}
		}
		if (bSettling && Changing.Num() > MostFrames)
		{
			++Endless;
			UE_LOG(LogTheater, Display, TEXT("Layout watch: the screen kept changing for %d frames (frame %llu): let go"), MostFrames, Now.Number);
			bSettling = false;
			Changing.Reset();
		}
		Last = MoveTemp(Now);
		return true;
	}
}

namespace LayoutWatch
{
	void Start()
	{
		if (Handle.IsValid() || !FParse::Param(FCommandLine::Get(), TEXT("TheaterLayoutWatch")))
		{
			return;
		}
		Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Watch));
		UE_LOG(LogTheater, Display, TEXT("Layout watch: on (-TheaterLayoutWatch): every change of the screen is weighed for lines that jump"));
	}

	void Stop()
	{
		if (Handle.IsValid())
		{
			FTSTicker::GetCoreTicker().RemoveTicker(Handle);
			Handle.Reset();
			UE_LOG(LogTheater, Display, TEXT("Layout watch: %d changes of the screen, %d with lines that jumped, %d that never came to rest"), Changes, Jumps, Endless);
		}
	}
}
