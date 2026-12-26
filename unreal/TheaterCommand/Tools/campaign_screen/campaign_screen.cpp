// Draws the campaign's real screen in the cloud: the game's own mode, hand, rules and Slate code run here, frame after frame,
// and a small script plays on them as his hand would. See README.md.
#include "Campaign/CampaignCameraPawn.h"
#include "Campaign/CampaignGameMode.h"
#include "Campaign/CampaignHUD.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignPlayerController.h"
#include "Campaign/CampaignSession.h"
#include "Release2Ship.h"
#include "Painter.h"
#include "Stage.h"
#include <chrono>
#include <fstream>
#include <iostream>

void RunOwed(); // (CoreBody.cpp: what other threads asked the game's own to do)
namespace
{
	struct FGame
	{
		UWorld World;
		UGameViewportClient View;
		ACampaignGameMode* Mode = nullptr;
		ACampaignPlayerController* Hand = nullptr;
		ACampaignHUD* Screen = nullptr;
		ACampaignCameraPawn* Eye = nullptr;
		FSlateWindowElementList Drawn;
		std::string Folder;
		FSlateVec Pointer = {-1, -1};

		void Begin()
		{
			GEngine->GameViewport = &View;
			const TSharedRef<SOverlay> Laid = SNew(SOverlay);
			StageWindow.Laid = Laid;
			// (the engine draws everything laid over the game at the window's height over 1080: its scale by the screen's size)
			const TSharedRef<SViewport> Port = SNew(SViewport);
			Port->ChildSlot[SNew(SDPIScaler).DPIScale(StageWindow.H / 1080.0f)[Laid]];
			StageWindow.View = Port;
			const TSharedRef<SWindow> Window = SNew(SWindow);
			Window->ChildSlot[Port];
			Window->Big = {(double)StageWindow.W, (double)StageWindow.H};
			StageWindow.Window = Window;
			FSlateApplication::Get().Windows.Add(Window);

			Mode = World.SpawnActor<ACampaignGameMode>();
			World.Mode = Mode;
			FString Error;
			Mode->InitGame(TEXT("Theater"), TEXT(""), Error);
			Hand = World.SpawnActor<ACampaignPlayerController>();
			World.Hand = Hand;
			Eye = World.SpawnActor<ACampaignCameraPawn>(FVector::ZeroVector, FRotator::ZeroRotator);
			Eye->Controller = Hand;
			Hand->Pawn = Eye;
			Hand->ViewTarget = Eye;
			Hand->SetupInputComponent();
			Screen = World.SpawnActor<ACampaignHUD>();
			Screen->PlayerOwner = Hand;
			Hand->MyHUD = Screen;
			World.bBegun = true;
			while (!World.Unbegun.empty())
			{
				const std::vector<AActor*> Now = std::move(World.Unbegun);
				World.Unbegun.clear();
				for (AActor* A : Now)
					if (!A->bGone) A->BeginPlay();
			}
			FSlateApplication::Get().OnGameKey = [this](const FKey& K, bool bDown) {
				if (bDown)
				{
					Hand->Down.push_back(K);
					Hand->Fresh.push_back(K);
				}
				else
				{
					std::erase(Hand->Down, K);
					Hand->Let.push_back(K);
				}
				for (size_t I = 0; I < Hand->InputComponent->All.size(); ++I)
					if (Hand->InputComponent->All[I].Key == K && Hand->InputComponent->All[I].When == (bDown ? IE_Pressed : IE_Released)) Hand->InputComponent->All[I].Do();
				return true;
			};
		}
		void Frame()
		{
			++GFrameCounter;
			GClock += GStep;
			World.Now += GStep;
			World.Step = (float)GStep;
			RunOwed();
			FCoreDelegates::OnBeginFrame.Broadcast();
			FTSTicker::GetCoreTicker().Tick((float)GStep);
			FSlateApplication& App = FSlateApplication::Get();
			for (const TSharedPtr<IInputProcessor>& P : TArray<TSharedPtr<IInputProcessor>>(App.Before)) P->Tick((float)GStep, App, App.Mouse);
			Hand->PlayerTick((float)GStep);
			for (size_t I = 0; I < World.Actors.size(); ++I)
				if (AActor* A = World.Actors[I]; !A->bGone && A->bTicks) A->Tick((float)GStep);
			World.Timers.Tick(GStep);
			Hand->Fresh.clear();
			Hand->Let.clear();
			FCoreDelegates::OnEndFrame.Broadcast();

			Drawn.All.clear();
			Drawn.Clips.clear();
			SWindow& W = *StageWindow.Window;
			W.SlatePrepass(1);
			const FSlateRect Whole(0, 0, W.Big.X, W.Big.Y);
			FPaintArgs Args;
			Args.Time = GClock;
			Args.Delta = (float)GStep;
			W.Paint(Args, FGeometry::MakeRoot(W.Big, FSlateLayoutTransform()), Whole, Drawn, 0, FWidgetStyle(), true);
		}
		void Wait(double Seconds)
		{
			for (double Left = Seconds; Left > 0; Left -= GStep) Frame();
		}

		// ---- what stands on the screen ----
		struct FFound
		{
			TSharedPtr<SWidget> W;
			FString Words;
			FSlateRect At, Seen;
			bool bOn = true;
		};
		static FString WordsIn(SWidget& W)
		{
			FString S;
			if (W.GetVisibility() == EVisibility::Collapsed || W.GetVisibility() == EVisibility::Hidden) return S;
			if (STextBlock* T = dynamic_cast<STextBlock*>(&W)) return T->GetText().ToString();
			if (SRichTextBlock* T = dynamic_cast<SRichTextBlock*>(&W))
			{
				for (const FWordPiece& P : T->Pieces()) S += P.Words;
				return S;
			}
			if (FChildren* C = W.GetChildren())
				for (int32 I = 0; I < C->Num(); ++I)
				{
					const FString One = WordsIn(C->GetChildAt(I).Get());
					if (!One.IsEmpty()) S += S.IsEmpty() ? One : TEXT(" ") + One;
				}
			return S;
		}
		void Gather(const TSharedRef<SWidget>& W, bool bOn, std::vector<FFound>& Out, bool bAll) const
		{
			if (W->PaintedAt != GFrameCounter || !W->GetVisibility().IsVisible()) return;
			bOn &= W->IsEnabled();
			const bool bButton = dynamic_cast<SButton*>(&W.Get()) != nullptr;
			if (bButton || (bAll && (W->Down || W->Tip.IsValid())))
			{
				const FSlateRect R = W->Placed.GetRenderBoundingRect();
				Out.push_back({W.ToSharedPtr(), WordsIn(W.Get()), R, R.IntersectionWith(W->PaintClip), bOn});
			}
			if (FChildren* C = W->GetChildren())
				for (int32 I = 0; I < C->Num(); ++I) Gather(C->GetChildAt(I), bOn, Out, bAll);
		}
		std::vector<FFound> Buttons(bool bAll = false) const
		{
			std::vector<FFound> Out;
			Gather(StaticCastSharedRef<SWidget>(StageWindow.Window.ToSharedRef()), true, Out, bAll);
			return Out;
		}
		static FString Flat(const FString& S) { return S.Replace(TEXT("\n"), TEXT(" ")).TrimStartAndEnd().ToUpper(); }
		/** The button whose words are these, or begin with them, or hold them, in that order; "WORDS #2" for the second. */
		bool Find(FString Words, FFound& Out, bool bAll = false) const
		{
			int32 Nth = 1, Hash = INDEX_NONE;
			if (Words.FindLastChar(TEXT('#'), Hash) && Words.Mid(Hash + 1).IsNumeric())
			{
				Nth = FCString::Atoi(*Words.Mid(Hash + 1));
				Words = Words.Left(Hash).TrimEnd();
			}
			const FString Want = Flat(Words);
			const std::vector<FFound> All = Buttons(bAll);
			for (int32 Pass = 0; Pass < 3; ++Pass)
			{
				int32 N = 0;
				for (const FFound& F : All)
				{
					const FString Has = Flat(F.Words);
					if (F.Seen.Right - F.Seen.Left < 2 || F.Seen.Bottom - F.Seen.Top < 2) continue;
					if (Pass == 0 ? Has == Want : Pass == 1 ? Has.StartsWith(Want) : Has.Contains(Want))
						if (++N == Nth)
						{
							Out = F;
							return true;
						}
				}
			}
			return false;
		}

		// ---- the hand ----
		void Move(const FSlateVec& To)
		{
			FSlateApplication& App = FSlateApplication::Get();
			App.ProcessMouseMoveEvent(FPointerEvent(0, To, Pointer, App.Held, FKey(), 0, FModifierKeysState()));
			Pointer = To;
			Hand->Pointer = To;
		}
		// (As the Mac tells it to Slate: a second click soon enough on the same spot comes as a double click, a third as a click again.)
		static constexpr double TwiceWithin = 0.4;
		double ClickedAt = -1;
		FSlateVec ClickedOn = {-1000, -1000};
		FKey ClickedWith;
		void Click(const FSlateVec& At, const FKey& Which)
		{
			FSlateApplication& App = FSlateApplication::Get();
			Move(At);
			Frame();
			Frame();
			const FPointerEvent Down(0, At, At, App.Held, Which, 0, FModifierKeysState());
			const bool bTwice = ClickedAt >= 0 && GClock - ClickedAt < TwiceWithin && Which == ClickedWith && std::abs(At.X - ClickedOn.X) < 4 && std::abs(At.Y - ClickedOn.Y) < 4;
			ClickedAt = bTwice ? -1 : GClock;
			ClickedOn = At;
			ClickedWith = Which;
			if (bTwice) App.ProcessMouseButtonDoubleClickEvent(nullptr, Down);
			else App.ProcessMouseButtonDownEvent(nullptr, Down);
			Frame();
			App.ProcessMouseButtonUpEvent(FPointerEvent(0, At, At, App.Held, Which, 0, FModifierKeysState()));
			Frame();
		}
		void Wheel(double Notches)
		{
			FSlateApplication& App = FSlateApplication::Get();
			const FPointerEvent E(0, Pointer, Pointer, App.Held, EKeys::MouseWheelAxis, (float)Notches, FModifierKeysState());
			if (!App.ProcessMouseWheelOrGestureEvent(E, nullptr))
				for (int32 I = 0; I < std::abs((int32)Notches); ++I) App.OnGameKey(Notches > 0 ? EKeys::MouseScrollUp : EKeys::MouseScrollDown, true);
			Frame();
		}

		// ---- what is kept of it ----
		void Picture(const std::string& Name)
		{
			FPicture P(StageWindow.W, StageWindow.H, FLinearColor(0.095f, 0.105f, 0.085f));
			P.Paint(Drawn);
			P.Save(Folder + "/" + Name + ".png");
			std::string Left;
			for (const auto& [What, N] : P.Unknown) Left += " " + What + "x" + std::to_string(N);
			if (!Left.empty()) std::printf("  (not painted:%s)\n", Left.c_str());
			Words(Folder + "/" + Name + ".txt");
		}
		/** Every line of words with its place, what is cut of it, and who made it; then the buttons and the tips. */
		void Words(const std::string& File) const
		{
			FILE* F = std::fopen(File.c_str(), "w");
			std::fprintf(F, "size %d %d\n", StageWindow.W, StageWindow.H);
			for (const FDrawn& D : Drawn.All)
			{
				if (D.Kind != FDrawn::Text || D.Ink.A * 1.0f < 0.05f) continue;
				const FSlateVec A = D.On.Turn.TransformPoint({0, 0}), B = D.On.Turn.TransformPoint(D.On.Size);
				const FSlateRect R(std::min(A.X, B.X), std::min(A.Y, B.Y), std::max(A.X, B.X), std::max(A.Y, B.Y));
				const FSlateRect C = D.bClip ? D.Clip : FSlateRect(0, 0, StageWindow.W, StageWindow.H);
				std::fprintf(F, "words\t%.1f\t%.1f\t%.1f\t%.1f\t%d\t%.1f\t%.0f\t%.0f\t%.0f\t%.0f\t%s\t%s\n", R.Left, R.Top, R.Right, R.Bottom, D.Layer, D.Font.Size, C.Left, C.Top, C.Right, C.Bottom, D.By ? TCHAR_TO_UTF8(*D.By->Made) : "?", TCHAR_TO_UTF8(*D.Words));
			}
			for (const FFound& B : Buttons(true))
			{
				const bool bButton = dynamic_cast<SButton*>(B.W.Get()) != nullptr;
				const FString Tip = B.W->Tip.IsValid() ? B.W->Tip->Words().ToString().Replace(TEXT("\n"), TEXT(" / ")) : FString();
				std::fprintf(F, "%s\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\t%.0f\t%s\t%s\t%s\t%s\n", bButton ? "button" : "spot", B.At.Left, B.At.Top, B.At.Right, B.At.Bottom, B.Seen.Right - B.Seen.Left, B.Seen.Bottom - B.Seen.Top, B.bOn ? "on" : "grey", TCHAR_TO_UTF8(*B.W->Made),
					TCHAR_TO_UTF8(*B.Words.Replace(TEXT("\n"), TEXT(" / "))), TCHAR_TO_UTF8(*Tip));
			}
			std::fclose(F);
		}
		bool Do(const std::string& Line)
		{
			const FString All = FString(UTF8_TO_TCHAR(Line.c_str())).TrimStartAndEnd();
			FString Verb = All, Rest;
			All.Split(TEXT(" "), &Verb, &Rest);
			Rest = Rest.TrimStartAndEnd();
			TArray<FString> P;
			Rest.ParseIntoArray(P, TEXT(" "));
			const auto Number = [&](int32 I, double Else) { return P.IsValidIndex(I) ? FCString::Atod(*P[I]) : Else; };
			FFound F;
			if (Verb == TEXT("wait")) Wait(Number(0, 1));
			else if (Verb == TEXT("shot"))
			{
				Frame();
				Picture(TCHAR_TO_UTF8(*Rest));
			}
			else if (Verb == TEXT("words"))
			{
				Frame();
				Words(Folder + "/" + TCHAR_TO_UTF8(*Rest) + ".txt");
			}
			else if (Verb == TEXT("press") || Verb == TEXT("hover") || Verb == TEXT("press-right") || Verb == TEXT("press-twice"))
			{
				Frame();
				if (!Find(Rest, F) && !Find(Rest, F, true))
				{
					std::printf("  no such button: %s\n", TCHAR_TO_UTF8(*Rest));
					return false;
				}
				const FSlateVec At((F.Seen.Left + F.Seen.Right) / 2, (F.Seen.Top + F.Seen.Bottom) / 2);
				if (!F.bOn) std::printf("  grey: %s\n", TCHAR_TO_UTF8(*F.Words));
				if (Verb == TEXT("hover")) Move(At);
				else Click(At, Verb == TEXT("press-right") ? EKeys::RightMouseButton : EKeys::LeftMouseButton);
				if (Verb == TEXT("press-twice")) Click(At, EKeys::LeftMouseButton); // (where the button lay, whatever lies there now)
				Wait(0.2);
			}
			else if (Verb == TEXT("move")) Move({Number(0, 0), Number(1, 0)});
			else if (Verb == TEXT("click")) Click({Number(0, 0), Number(1, 0)}, P.Num() > 2 ? EKeys::RightMouseButton : EKeys::LeftMouseButton);
			else if (Verb == TEXT("wheel")) Wheel(Number(0, -1));
			else if (Verb == TEXT("key"))
			{
				FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(FKey(*Rest), FModifierKeysState()));
				Frame();
				FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(FKey(*Rest), FModifierKeysState()));
				Frame();
			}
			else if (Verb == TEXT("buttons"))
			{
				Frame();
				for (const FFound& B : Buttons()) std::printf("  %s[%s] %.0f %.0f %.0fx%.0f\n", B.bOn ? "" : "grey ", TCHAR_TO_UTF8(*Flat(B.Words)), B.Seen.Left, B.Seen.Top, B.Seen.Right - B.Seen.Left, B.Seen.Bottom - B.Seen.Top);
			}
			else if (Verb == TEXT("say")) std::printf("  the game says: %s\n", TCHAR_TO_UTF8(*Hand->GetNotice().ToString()));
			else
			{
				std::printf("  not a verb: %s\n", Line.c_str());
				return false;
			}
			return true;
		}
	};
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::fprintf(stderr, "campaign_screen SCRIPT|- FOLDER WIDTHxHEIGHT [-Theater... switches]\n");
		return 2;
	}
	std::sscanf(Argv[3], "%dx%d", &StageWindow.W, &StageWindow.H);
	GStep = std::getenv("CAMPAIGN_SCREEN_STEP") ? std::atof(std::getenv("CAMPAIGN_SCREEN_STEP")) : 1.0 / 20;
	for (int I = 4; I < Argc; ++I) GCommandLine += FString(TEXT(" ")) + UTF8_TO_TCHAR(Argv[I]);
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	GProjectDir = TEXT("./");
	GContentDir = TEXT("./Content/");
	GSavedDir = FString(UTF8_TO_TCHAR(Argv[2])) + TEXT("/Saved/");
	IFileManager::Get().MakeDirectory(*GSavedDir, true);
	Release2Ship::Apply(); // (the module's start: the ship list sets the switches before anything reads them)
	static FGame Game;
	Game.Folder = Argv[2];
	Game.Begin();
	Game.Wait(0.5);
	std::ifstream File(Argv[1]);
	std::istream& In = std::string(Argv[1]) == "-" ? std::cin : File;
	std::string Line;
	const auto Began = std::chrono::steady_clock::now();
	while (std::getline(In, Line))
	{
		if (Line.empty() || Line[0] == '#') continue;
		if (Line == "end") break;
		std::printf("%.1f %s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - Began).count(), Line.c_str());
		Game.Do(Line);
		std::printf("done\n");
	}
	std::fflush(stdout);
	_exit(0);
}
