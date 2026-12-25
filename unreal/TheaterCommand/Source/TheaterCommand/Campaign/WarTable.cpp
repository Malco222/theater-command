#include "Campaign/WarTable.h"

#include "Campaign/CampaignCameraPawn.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignPlayerController.h"
#include "Campaign/CampaignSession.h"
#include "Campaign/CampaignSounds.h"
#include "Campaign/CampaignView.h"
#include "Campaign/TheaterSpeed.h"
#include "Campaign/WarTableLook.h"
#include "TheaterCommand.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreGlobals.h" // (GFrameCounter)
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "Input/CursorReply.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Layout/Geometry.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

#include <cmath>
#include <string>
#include <vector>

// (Release 2, row warmeeting: war meetings and messages to allies.) See WarTable.h. Its internals live in WarTable::Impl,
// never in an unnamed namespace, so that a unity build cannot mix them with another file's helpers of the same name.

namespace WarTable
{
	namespace Impl
	{
		using WarTableLook::EDraw;
		using WarTableLook::FDraw;
		using WarTableLook::FHit;
		using WarTableLook::FPt;

		// -----------------------------------------------------------------------------------------------------------
		// Words and colours: the look's are UTF-8 and sRGB, Slate's are wide and linear

		FString FromUtf8(const std::string& Text)
		{
			return Text.empty() ? FString() : FString(UTF8_TO_TCHAR(Text.c_str()));
		}

		std::string ToUtf8(const FString& Text)
		{
			const FTCHARToUTF8 Bytes(*Text);
			return std::string(Bytes.Get(), static_cast<size_t>(Bytes.Length()));
		}

		FLinearColor InkOf(const WarTableLook::FInk& Ink)
		{
			FLinearColor Out(FColor(static_cast<uint8>((Ink.Rgb >> 16) & 0xFF), static_cast<uint8>((Ink.Rgb >> 8) & 0xFF), static_cast<uint8>(Ink.Rgb & 0xFF)));
			Out.A = static_cast<float>(Ink.A);
			return Out;
		}

		// -----------------------------------------------------------------------------------------------------------
		// The kit's two faces, read as the HUD reads them (CampaignHUD.cpp's Serif and Typed, which are that file's own):
		// PT Serif and Courier Prime from Content/Fonts, else the engine's plain faces.

		TSharedPtr<FStandaloneCompositeFont> LoadFace(const TCHAR* Regular, const TCHAR* Bold, const TCHAR* Italic)
		{
			const FString Own = FPaths::ProjectContentDir() / TEXT("Fonts");
			if (!FPaths::FileExists(Own / Regular) || !FPaths::FileExists(Own / Bold) || !FPaths::FileExists(Own / Italic))
			{
				return nullptr;
			}
			TSharedPtr<FStandaloneCompositeFont> Face = MakeShared<FStandaloneCompositeFont>();
			auto Add = [](FTypeface& Into, const TCHAR* Name, const FString& File)
			{
				FTypefaceEntry& Entry = Into.Fonts.Emplace_GetRef(FName(Name));
				Entry.Font = FFontData(File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			};
			Add(Face->DefaultTypeface, TEXT("Regular"), Own / Regular);
			Add(Face->DefaultTypeface, TEXT("Bold"), Own / Bold);
			Add(Face->DefaultTypeface, TEXT("Italic"), Own / Italic);
			// (a letter that a face lacks is cut from the engine's own)
			const FString Plain = FPaths::EngineContentDir() / TEXT("Slate/Fonts/Roboto-Regular.ttf");
			if (FPaths::FileExists(Plain))
			{
				Add(Face->FallbackTypeface.Typeface, TEXT("Regular"), Plain);
			}
			return Face;
		}

		/** A face of the look as Slate's: its size is pixels at 96 to the inch, Slate's points are 72 (x 0.75). */
		FSlateFontInfo FontOf(const WarTableLook::FFace& Face)
		{
			static const TSharedPtr<FStandaloneCompositeFont> Serif = LoadFace(TEXT("PTSerif-Regular.ttf"), TEXT("PTSerif-Bold.ttf"), TEXT("PTSerif-Italic.ttf"));
			static const TSharedPtr<FStandaloneCompositeFont> Typed = LoadFace(TEXT("CourierPrime-Regular.ttf"), TEXT("CourierPrime-Bold.ttf"), TEXT("CourierPrime-Regular.ttf"));
			const bool bTyped = Face.Face == WarTableLook::EFace::Typed || Face.Face == WarTableLook::EFace::TypedBold;
			const bool bBold = Face.Face == WarTableLook::EFace::SerifBold || Face.Face == WarTableLook::EFace::TypedBold;
			const TCHAR* Weight = bBold ? TEXT("Bold") : Face.Face == WarTableLook::EFace::SerifItalic ? TEXT("Italic") : TEXT("Regular");
			const float Points = static_cast<float>(Face.Size * 0.75);
			const TSharedPtr<FStandaloneCompositeFont>& Kept = bTyped ? Typed : Serif;
			FSlateFontInfo Info = Kept.IsValid() ? FSlateFontInfo(Kept, Points, FName(Weight)) : FCoreStyle::GetDefaultFontStyle(bTyped ? TEXT("Mono") : Weight, Points);
			Info.LetterSpacing = Face.Spacing;
			return Info;
		}

		// -----------------------------------------------------------------------------------------------------------
		// A draw of the look, turned once into what Slate takes, so that painting it each frame makes little new

		struct FPaintDraw
		{
			EDraw Kind = EDraw::Box;
			int32 Layer = 0;
			FVector2D At = FVector2D::ZeroVector;
			FVector2D Size = FVector2D::ZeroVector;
			FLinearColor Fill = FLinearColor::Transparent;
			FLinearColor Edge = FLinearColor::Transparent;
			float EdgeW = 0.0f;
			float Radius = 0.0f;
			bool bAcross = false;
			FString Words; // a text's, or a flag's key
			FSlateFontInfo Font;
			double Turn = 0.0;
			FVector2D Mid = FVector2D::ZeroVector;
			TArray<FSlateGradientStop> Stops;
			/** Triangles, three corners each: a shape's or a glow's fill, and a line or a shape's rim over it. */
			TArray<FVector2f> FillAt, RimAt;
			TArray<FColor> FillInk, RimInk;
		};
		struct FPainting
		{
			TArray<FPaintDraw> Draws;
			int32 Layers = 0;
		};

		// -----------------------------------------------------------------------------------------------------------
		// What the table keeps

		struct FState
		{
			TWeakObjectPtr<ACampaignPlayerController> Player;
			WarTableLook::FView View;
			WarTableLook::FPicture Picture;
			FPainting Under, Marked, Panels, Over;
			std::vector<WarTableLook::FMark> Marks;
			std::vector<FHit> MarkHits;
			bool bLaid = false;
			bool bMarked = false;
			bool bOverOwed = false;

			/** The screen in the table's units, a unit in the layer's own, and the screen's pixels a unit (its words are measured there). */
			double W = 1920.0, H = 1080.0, Shrink = 1.0, PerUnit = 1.0;

			/** Cards of a long list rolled past; the part of a notch not yet rolled. */
			int32 Rolled = 0;
			double Notch = 0.0;

			/** The pointer on the table, what lies under it, and what a button was pressed on. */
			FPt Pointer;
			bool bPointer = false;
			bool bHot = false;
			FHit Hot;
			int32 HotRegion = INDEX_NONE;
			FString Pressed;
			bool bPress = false, bGrab = false, bSliding = false;
			FVector2D GrabFrom = FVector2D::ZeroVector, GrabLast = FVector2D::ZeroVector;

			FString Note;
			double NoteUntil = 0.0;
			/** A place the rules ask to be looked at, once the free part of the screen is known. */
			int32 LookOwed = INDEX_NONE;
			/** The frame it was last seen in: after a page or a paper lay over it, it is asked for afresh. */
			uint64 SeenAt = 0;

			TMap<FString, TSharedPtr<FSlateBrush>> Flags;
			TWeakObjectPtr<ACampaignMapActor> FlagsMap;
		};

		FState& State()
		{
			static FState Kept;
			return Kept;
		}

		FPt MeasureWords(std::string_view Text, const WarTableLook::FFace& Face)
		{
			if (Text.empty())
			{
				return FPt{ 0.0, 0.0 };
			}
			if (!FSlateApplication::IsInitialized())
			{
				return FPt{ static_cast<double>(Text.size()) * Face.Size * 0.55, Face.Size * 1.3 };
			}
			// (at the scale the words are drawn at: measured at another, a long line comes out longer on the screen)
			const float Scale = static_cast<float>(State().PerUnit);
			const FVector2D Size = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(FromUtf8(std::string(Text)), FontOf(Face), Scale) / Scale;
			return FPt{ Size.X, Size.Y };
		}

		void ToPaint(const std::vector<FDraw>& In, FPainting& Out)
		{
			std::vector<int> Layers;
			Out.Layers = WarTableLook::LayersOf(In, Layers);
			Out.Draws.Reset(static_cast<int32>(In.size()));
			// (an edge fades out over one of the screen's pixels)
			const double Soft = 1.0 / FMath::Max(0.25, State().PerUnit);
			auto Mesh = [](const std::vector<WarTableLook::FVert>& From, const FLinearColor& Clear, const FLinearColor& Full, TArray<FVector2f>& At, TArray<FColor>& Ink)
			{
				At.Reserve(static_cast<int32>(From.size()));
				Ink.Reserve(static_cast<int32>(From.size()));
				for (const WarTableLook::FVert& Corner : From)
				{
					At.Add(FVector2f(static_cast<float>(Corner.At.X), static_cast<float>(Corner.At.Y)));
					// (linear light in the bytes, as Slate packs its own corners)
					Ink.Add(FMath::Lerp(Clear, Full, static_cast<float>(Corner.A)).ToFColor(false));
				}
			};
			for (size_t Each = 0; Each < In.size(); ++Each)
			{
				const FDraw& Draw = In[Each];
				FPaintDraw& Paint = Out.Draws.AddDefaulted_GetRef();
				Paint.Kind = Draw.Kind;
				Paint.Layer = Layers[Each];
				Paint.At = FVector2D(Draw.At.X, Draw.At.Y);
				Paint.Size = FVector2D(Draw.At.W, Draw.At.H);
				Paint.Fill = InkOf(Draw.Fill);
				Paint.Edge = InkOf(Draw.Edge);
				Paint.EdgeW = static_cast<float>(Draw.EdgeW);
				Paint.Radius = static_cast<float>(Draw.Radius);
				Paint.bAcross = Draw.bAcross;
				Paint.Turn = Draw.Turn;
				Paint.Mid = FVector2D(Draw.Mid.X, Draw.Mid.Y);
				std::vector<WarTableLook::FVert> Corners;
				switch (Draw.Kind)
				{
				case EDraw::Box:
					if (Paint.EdgeW > 0.0f && Paint.Fill.A <= 0.0f)
					{
						Paint.Fill = Paint.Edge.CopyWithNewOpacity(1.0f / 255.0f); // (a hollow box: Slate draws none that has no fill at all)
					}
					break;
				case EDraw::Fade:
					Paint.Stops.Add(FSlateGradientStop(FVector2D::ZeroVector, Paint.Fill));
					Paint.Stops.Add(FSlateGradientStop(Paint.Size, Paint.Edge));
					break;
				case EDraw::Glow:
					WarTableLook::MeshGlow(Draw.At, Corners);
					Mesh(Corners, Paint.Fill, Paint.Edge, Paint.FillAt, Paint.FillInk);
					break;
				case EDraw::Text:
				{
					Paint.Words = FromUtf8(Draw.Text);
					Paint.Font = FontOf(Draw.Font);
					// (its line stands in the middle of its box)
					const FPt Room = MeasureWords(Draw.Text, Draw.Font);
					Paint.At.Y += (Paint.Size.Y - Room.Y) * 0.5;
					Paint.Size = FVector2D(Room.X, Room.Y);
					break;
				}
				case EDraw::Flag:
					Paint.Words = FromUtf8(Draw.Key);
					break;
				case EDraw::Shape:
					for (const FPt& Corner : Draw.Tris)
					{
						Corners.push_back(WarTableLook::FVert{ Corner, 1.0 });
					}
					Mesh(Corners, Paint.Fill, Paint.Fill, Paint.FillAt, Paint.FillInk);
					Corners.clear();
					WarTableLook::MeshLine(Draw.Points, Draw.EdgeW, Draw.Dash, Soft, Corners);
					Mesh(Corners, Paint.Edge.CopyWithNewOpacity(0.0f), Paint.Edge, Paint.RimAt, Paint.RimInk);
					break;
				case EDraw::Line:
					WarTableLook::MeshLine(Draw.Points, Draw.EdgeW, Draw.Dash, Soft, Corners);
					Mesh(Corners, Paint.Edge.CopyWithNewOpacity(0.0f), Paint.Edge, Paint.FillAt, Paint.FillInk);
					break;
				}
			}
		}

		// -----------------------------------------------------------------------------------------------------------
		// Painting

		const FSlateBrush* FlagBrushOf(const FString& Key)
		{
			FState& S = State();
			ACampaignPlayerController* Player = S.Player.Get();
			ACampaignMapActor* Map = Player ? Player->GetMap() : nullptr;
			if (!Map || Key.IsEmpty())
			{
				return nullptr;
			}
			if (S.FlagsMap.Get() != Map)
			{
				// (a new table: its flags are new pictures)
				S.Flags.Reset();
				S.FlagsMap = Map;
			}
			if (const TSharedPtr<FSlateBrush>* Found = S.Flags.Find(Key))
			{
				return Found->Get();
			}
			UTexture2D* Picture = Map->GetFlagTexture(Key);
			if (!Picture)
			{
				return nullptr; // (not ready: asked again next time)
			}
			TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
			Brush->SetResourceObject(Picture);
			Brush->ImageSize = FVector2D(96.0f, 64.0f);
			Brush->DrawAs = ESlateBrushDrawType::Image;
			S.Flags.Add(Key, Brush);
			return Brush.Get();
		}

		/** Triangles in ink, each corner its own. */
		void PaintMesh(FSlateWindowElementList& Out, int32 Layer, const FGeometry& On, const TArray<FVector2f>& At, const TArray<FColor>& Ink)
		{
			if (At.Num() < 3 || At.Num() != Ink.Num())
			{
				return;
			}
			const FSlateResourceHandle& White = FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox"))->GetRenderingResource();
			const FSlateShaderResourceProxy* Proxy = White.GetResourceProxy();
			const FVector2f Spot = Proxy ? FVector2f(Proxy->StartUV + Proxy->SizeUV * 0.5f) : FVector2f(0.5f, 0.5f);
			const FSlateRenderTransform& Turn = On.GetAccumulatedRenderTransform();
			TArray<FSlateVertex> Corners;
			TArray<SlateIndex> Order;
			Corners.Reserve(At.Num());
			Order.Reserve(At.Num());
			for (int32 Each = 0; Each < At.Num(); ++Each)
			{
				Corners.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Turn, At[Each], Spot, Ink[Each]));
				Order.Add(static_cast<SlateIndex>(Each));
			}
			FSlateDrawElement::MakeCustomVerts(Out, Layer, White, Corners, Order, nullptr, 0, 0);
		}

		/** Paints a list, its layers from Layer up; returns the next free one. */
		int32 PaintAll(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Table, const FPainting& Painting)
		{
			const FVector2D Room = Table.GetLocalSize();
			for (const FPaintDraw& Draw : Painting.Draws)
			{
				if (Draw.Size.X <= 0.0 && Draw.FillAt.Num() == 0 && Draw.RimAt.Num() == 0)
				{
					continue;
				}
				const int32 On = Layer + Draw.Layer;
				const bool bTurned = FMath::Abs(Draw.Turn) > 1e-6;
				const FGeometry Turned = bTurned
					? Table.MakeChild(Room, FSlateLayoutTransform(), FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(static_cast<float>(Draw.Turn)))), FVector2D(Draw.Mid.X / FMath::Max(1.0, Room.X), Draw.Mid.Y / FMath::Max(1.0, Room.Y)))
					: Table;
				const FPaintGeometry Place = Turned.ToPaintGeometry(Draw.Size, FSlateLayoutTransform(Draw.At));
				switch (Draw.Kind)
				{
				case EDraw::Box:
					if (Draw.EdgeW > 0.0f)
					{
						const FSlateRoundedBoxBrush Round(Draw.Fill, Draw.Radius, Draw.Edge, Draw.EdgeW);
						FSlateDrawElement::MakeBox(Out, On, Place, &Round, ESlateDrawEffect::None, Draw.Fill);
					}
					else if (Draw.Radius > 0.0f)
					{
						const FSlateRoundedBoxBrush Round(Draw.Fill, Draw.Radius);
						FSlateDrawElement::MakeBox(Out, On, Place, &Round, ESlateDrawEffect::None, Draw.Fill);
					}
					else
					{
						FSlateDrawElement::MakeBox(Out, On, Place, FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox")), ESlateDrawEffect::None, Draw.Fill);
					}
					break;
				case EDraw::Fade:
					// (Slate names the way its stops' lines stand: upright lines change from left to right)
					FSlateDrawElement::MakeGradient(Out, On, Place, Draw.Stops, Draw.bAcross ? Orient_Vertical : Orient_Horizontal, ESlateDrawEffect::None, FVector4f(Draw.Radius, Draw.Radius, Draw.Radius, Draw.Radius));
					break;
				case EDraw::Text:
					FSlateDrawElement::MakeText(Out, On, Place, Draw.Words, Draw.Font, ESlateDrawEffect::None, Draw.Fill);
					break;
				case EDraw::Flag:
					if (const FSlateBrush* Flag = FlagBrushOf(Draw.Words))
					{
						const FLinearColor Tint = FLinearColor::White.CopyWithNewOpacity(Draw.Fill.A);
						if (Draw.Radius > 0.0f)
						{
							// (only a band of it: as high as the room asks for at the flag's full width)
							const float High = FMath::Min(1.0f, static_cast<float>(Draw.Size.Y / FMath::Max(1.0, Draw.Size.X)) * 1.5f);
							const float Top = FMath::Min(Draw.Radius, 1.0f - High);
							FSlateBrush Band = *Flag;
							Band.SetUVRegion(FBox2f(FVector2f(0.0f, Top), FVector2f(1.0f, Top + High)));
							FSlateDrawElement::MakeBox(Out, On, Place, &Band, ESlateDrawEffect::None, Tint);
						}
						else
						{
							FSlateDrawElement::MakeBox(Out, On, Place, Flag, ESlateDrawEffect::None, Tint);
						}
					}
					break;
				case EDraw::Glow:
				case EDraw::Line:
				case EDraw::Shape:
					PaintMesh(Out, On, Turned, Draw.FillAt, Draw.FillInk);
					PaintMesh(Out, On + 1, Turned, Draw.RimAt, Draw.RimInk);
					break;
				}
			}
			return Layer + Painting.Layers;
		}

		// -----------------------------------------------------------------------------------------------------------
		// The map under it

		ACampaignCameraPawn* EyeOf(const ACampaignPlayerController* Player)
		{
			return Player ? Cast<ACampaignCameraPawn>(Player->GetPawn()) : nullptr;
		}

		/** The world's length of one of the table's units at a zoom, across the view; and how much longer up the view it is, seen aslant. */
		void ScaleAt(const ACampaignCameraPawn& Eye, float Zoom, double& OutPerUnit, double& OutSlant)
		{
			const double Distance = Eye.MinDistance * std::pow(static_cast<double>(Eye.MaxDistance) / FMath::Max(1.0f, Eye.MinDistance), static_cast<double>(Zoom));
			OutPerUnit = 2.0 * Distance * FMath::Tan(FMath::DegreesToRadians(static_cast<double>(Eye.GetHorizontalFov()) * 0.5)) / FMath::Max(1.0, State().W);
			// (the slant the eye takes at that height: ACampaignCameraPawn::GetPitch)
			const double Pitch = FMath::Clamp(FMath::Lerp(40.0, 74.0, std::pow(static_cast<double>(Zoom), 0.85)) - static_cast<double>(Eye.GetTilt()), 22.0, 88.0);
			OutSlant = 1.0 / FMath::Max(0.3, FMath::Sin(FMath::DegreesToRadians(Pitch)));
		}

		/** Takes the eye to a place, with where its attack starts, in the middle of the part of the map the panels leave free. */
		void LookAt(ACampaignPlayerController* Player, int32 Region)
		{
			const FState& S = State();
			const ACampaignMapActor* Map = Player ? Player->GetMap() : nullptr;
			ACampaignCameraPawn* Eye = EyeOf(Player);
			if (!Map || !Eye || !Map->GetData().Regions.IsValidIndex(Region))
			{
				return;
			}
			const WarTableLook::FRect Free = S.Picture.Free.W > 200.0 && S.Picture.Free.H > 160.0 ? S.Picture.Free : WarTableLook::FRect{ 0.0, 0.0, S.W, S.H };
			const FRotator Heading(0.0f, Eye->GetYaw(), 0.0f);
			const FVector Forward = Heading.Vector();
			const FVector Right = FRotationMatrix(Heading).GetUnitAxis(EAxis::Y);
			auto PlaceOf = [Map](int32 Each)
			{
				const FVector2D Center = Map->GetData().Regions[Each].Center;
				return Map->MapToWorld(Center.X, Center.Y);
			};
			const FVector Target = PlaceOf(Region);
			FVector Middle = Target;
			constexpr float Nearest = 0.42f, Farthest = 0.62f;
			float Zoom = FMath::Clamp(Eye->GetZoom(), Nearest, 0.55f);
			for (const WarTableLook::FPlan& Plan : S.View.Plans)
			{
				if (Plan.Region != Region || !Map->GetData().Regions.IsValidIndex(Plan.From))
				{
					continue;
				}
				// (both ends in sight where the eye need not climb too high for it; a start half the world away is left out)
				const FVector Way = PlaceOf(Plan.From) - Target;
				for (float Try = Zoom; Try <= Farthest + 0.001f; Try += 0.02f)
				{
					double PerUnit = 1.0, Slant = 1.0;
					ScaleAt(*Eye, Try, PerUnit, Slant);
					if (FMath::Abs(FVector::DotProduct(Way, Right)) <= 0.55 * Free.W * PerUnit && FMath::Abs(FVector::DotProduct(Way, Forward)) <= 0.5 * Free.H * PerUnit * Slant)
					{
						Zoom = Try;
						Middle = Target + Way * 0.5;
						break;
					}
				}
				break;
			}
			double PerUnit = 1.0, Slant = 1.0;
			ScaleAt(*Eye, Zoom, PerUnit, Slant);
			const double AsideX = Free.X + Free.W * 0.5 - S.W * 0.5, AsideY = Free.Y + Free.H * 0.5 - S.H * 0.5;
			Eye->GoTo(Middle - Right * AsideX * PerUnit + Forward * AsideY * PerUnit * Slant, Zoom, false);
		}

		/** The ground follows the hand (ACampaignPlayerController::SlideTable's rule). Units: how far the hand moved. */
		void Slide(ACampaignPlayerController* Player, const FVector2D& Units)
		{
			ACampaignCameraPawn* Eye = EyeOf(Player);
			if (!Eye)
			{
				return;
			}
			const double PerUnit = 2.0 * Eye->GetDistance() * FMath::Tan(FMath::DegreesToRadians(static_cast<double>(Eye->GetHorizontalFov()) * 0.5)) / FMath::Max(1.0, State().W);
			const FRotator Heading(0.0f, Eye->GetYaw(), 0.0f);
			const FVector Forward = Heading.Vector();
			const FVector Right = FRotationMatrix(Heading).GetUnitAxis(EAxis::Y);
			const double Slant = 1.0 / FMath::Max(0.3, FMath::Sin(FMath::DegreesToRadians(-static_cast<double>(Eye->GetPitch()))));
			Eye->PanWorld(-Right * Units.X * PerUnit + Forward * Units.Y * PerUnit * Slant);
		}

		/** True where a press on the map would mean something now: the debate's plan, or the place a message asks about. */
		bool PicksPlaces()
		{
			const WarTableLook::FView& View = State().View;
			return (View.Open == "meeting" && View.Step == 1) || (View.Open == "word" && !View.Where.empty());
		}

		int32 RegionUnderPointer(const ACampaignPlayerController* Player)
		{
			const ACampaignMapActor* Map = Player ? Player->GetMap() : nullptr;
			FVector World = FVector::ZeroVector;
			return Map && Player->PlaceUnderPointer(World) ? Map->RegionAtWorld(World) : INDEX_NONE;
		}

		// -----------------------------------------------------------------------------------------------------------
		// The pointer

		bool OnPanel(const FPt& At)
		{
			for (const WarTableLook::FRect& Each : State().Picture.Solid)
			{
				if (Each.Has(At))
				{
					return true;
				}
			}
			return false;
		}

		/** What lies under a point: the panels' own places first, the topmost of them, then the arrows and plates on the map. */
		const FHit* HitAt(const FPt& At)
		{
			const FState& S = State();
			for (size_t Each = S.Picture.Hits.size(); Each-- > 0;)
			{
				if (S.Picture.Hits[Each].At.Has(At))
				{
					return &S.Picture.Hits[Each];
				}
			}
			if (OnPanel(At))
			{
				return nullptr;
			}
			for (size_t Each = S.MarkHits.size(); Each-- > 0;)
			{
				if (S.MarkHits[Each].At.Has(At))
				{
					return &S.MarkHits[Each];
				}
			}
			return nullptr;
		}

		/** Reads again what the pointer is on, after it moved or the table changed under it. */
		void Feel(ACampaignPlayerController* Player)
		{
			FState& S = State();
			const FHit* Found = S.bPointer && !S.bSliding ? HitAt(S.Pointer) : nullptr;
			const bool bNew = Found && (!S.bHot || S.Hot.Act != Found->Act);
			if (bNew && Found->bOk && !Found->Act.empty())
			{
				CampaignSounds::Play(Player, TEXT("tick"), 0.6f);
			}
			S.bHot = Found != nullptr;
			if (Found)
			{
				S.Hot = *Found;
			}
			S.HotRegion = !Found && S.bPointer && !S.bSliding && !S.bGrab && PicksPlaces() && !OnPanel(S.Pointer) ? RegionUnderPointer(Player) : INDEX_NONE;
			S.bOverOwed = true;
		}

		// -----------------------------------------------------------------------------------------------------------
		// Laying it out

		void LayOver(ACampaignPlayerController* Player)
		{
			FState& S = State();
			std::vector<FDraw> Draws;
			if (S.bHot && S.Hot.bOk && !S.Hot.Act.empty())
			{
				// (the place under the pointer lights up; held down, it darkens)
				FDraw Lit;
				Lit.Kind = EDraw::Box;
				Lit.At = S.Hot.At;
				Lit.Radius = S.Hot.Radius;
				Lit.Fill = S.bPress ? WarTableLook::FInk{ 0x000000, 0.16 } : WarTableLook::FInk{ 0xFFE9B0, 0.10 };
				Lit.Edge = WarTableLook::FInk{ 0xF2D48A, 0.85 };
				Lit.EdgeW = 1.5;
				Draws.push_back(Lit);
			}
			if (S.bPointer && !S.bSliding && !S.bPress)
			{
				std::string Tip = S.bHot ? S.Hot.Tip : std::string();
				const ACampaignMapActor* Map = Player ? Player->GetMap() : nullptr;
				if (Map && Map->GetData().Regions.IsValidIndex(S.HotRegion))
				{
					Tip = ToUtf8(Map->GetData().Regions[S.HotRegion].Name);
				}
				WarTableLook::LayTip(Tip, S.Pointer, S.W, S.H, MeasureWords, Draws);
			}
			if (!S.Note.IsEmpty())
			{
				WarTableLook::LayNote(ToUtf8(S.Note), S.W, S.H, MeasureWords, Draws);
			}
			ToPaint(Draws, S.Over);
			S.bOverOwed = false;
		}

		void LayAll()
		{
			FState& S = State();
			WarTableLook::LayPanels(S.View, S.W, S.H, S.Rolled, MeasureWords, S.Picture);
			S.Rolled = S.Picture.Rolled; // (rolled no further than the list goes)
			ToPaint(S.Picture.Under, S.Under);
			ToPaint(S.Picture.Draws, S.Panels);
			S.bLaid = true;
			S.bMarked = false;
		}

		/** Where the plans' places stand on the screen now; the arrows are laid again only when one of them has moved. */
		void LayOnMap(const ACampaignPlayerController* Player, const FVector2D& ViewSize)
		{
			FState& S = State();
			const ACampaignMapActor* Map = Player->GetMap();
			if (!Map || ViewSize.X < 1.0 || ViewSize.Y < 1.0)
			{
				return;
			}
			auto Project = [&S, Map, Player, &ViewSize](int32 Region, FPt& Out)
			{
				if (!Map->GetData().Regions.IsValidIndex(Region))
				{
					return false;
				}
				const FVector2D Center = Map->GetData().Regions[Region].Center;
				FVector2D Pixel(0.0, 0.0);
				if (!Player->ProjectWorldLocationToScreen(Map->SurfacePointKept(Center.X, Center.Y, 0.0), Pixel))
				{
					return false; // (behind the eye)
				}
				Out = FPt{ Pixel.X / ViewSize.X * S.W, Pixel.Y / ViewSize.Y * S.H };
				return true;
			};
			std::vector<WarTableLook::FMark> Marks(S.View.Plans.size());
			bool bMoved = !S.bMarked || Marks.size() != S.Marks.size();
			for (size_t Each = 0; Each < Marks.size(); ++Each)
			{
				WarTableLook::FMark& Mark = Marks[Each];
				Mark.bAt = Project(S.View.Plans[Each].Region, Mark.At);
				Mark.bFrom = Project(S.View.Plans[Each].From, Mark.From);
				if (!bMoved)
				{
					const WarTableLook::FMark& Was = S.Marks[Each];
					bMoved = Was.bAt != Mark.bAt || Was.bFrom != Mark.bFrom || std::abs(Was.At.X - Mark.At.X) + std::abs(Was.At.Y - Mark.At.Y) + std::abs(Was.From.X - Mark.From.X) + std::abs(Was.From.Y - Mark.From.Y) > 0.1;
				}
			}
			if (!bMoved)
			{
				return;
			}
			S.Marks = std::move(Marks);
			S.bMarked = true;
			std::vector<FDraw> Draws;
			S.MarkHits.clear();
			WarTableLook::LayMarks(S.View, S.Marks, S.Picture, MeasureWords, Draws, S.MarkHits);
			ToPaint(Draws, S.Marked);
		}

		// -----------------------------------------------------------------------------------------------------------
		// The layer

		class SWarTable : public SLeafWidget
		{
		public:
			SLATE_BEGIN_ARGS(SWarTable) {}
			SLATE_END_ARGS()

			void Construct(const FArguments&, const TWeakObjectPtr<ACampaignPlayerController>& InPlayer)
			{
				Player = InPlayer;
				const TWeakObjectPtr<ACampaignPlayerController> Watched = InPlayer;
				SetVisibility(TAttribute<EVisibility>::CreateLambda([Watched]() { return WarTable::IsOpen(Watched.Get()) ? EVisibility::Visible : EVisibility::Collapsed; }));
			}

			virtual FVector2D ComputeDesiredSize(float) const override
			{
				return FVector2D::ZeroVector; // (its slot fills the screen)
			}

			virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
			{
				SLeafWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
				THEATER_SPEED_SCOPE(WarTable);
				FState& S = State();
				ACampaignPlayerController* Shown = Player.Get();
				if (!WarTable::IsOpen(Shown))
				{
					return;
				}
				if (GFrameCounter > S.SeenAt + 8)
				{
					// (a page or a paper lay over it, and an order given there may have changed what an ally will take)
					WarTable::Press(Shown, TEXT("table:see"));
					if (!S.View.IsOpen())
					{
						return;
					}
				}
				S.SeenAt = GFrameCounter;
				const FVector2D Local = AllottedGeometry.GetLocalSize();
				if (Local.X < 1.0 || Local.Y < 1.0)
				{
					return;
				}
				double W = 0.0, H = 0.0, PerUnit = 1.0;
				WarTableLook::UnitsOf(Local.X * AllottedGeometry.Scale, Local.Y * AllottedGeometry.Scale, W, H, PerUnit);
				if (FMath::Abs(W - S.W) > 0.01 || FMath::Abs(H - S.H) > 0.01 || FMath::Abs(PerUnit - S.PerUnit) > 1e-4)
				{
					S.W = W;
					S.H = H;
					S.PerUnit = PerUnit;
					S.bLaid = false;
				}
				S.Shrink = Local.X / W;
				const bool bFresh = !S.bLaid;
				if (bFresh)
				{
					LayAll();
				}
				if (S.LookOwed != INDEX_NONE)
				{
					const int32 Region = S.LookOwed;
					S.LookOwed = INDEX_NONE;
					LookAt(Shown, Region);
				}
				FVector2D ViewSize(0.0, 0.0);
				if (GEngine && GEngine->GameViewport)
				{
					GEngine->GameViewport->GetViewportSize(ViewSize);
				}
				LayOnMap(Shown, ViewSize);
				if (!S.Note.IsEmpty() && FPlatformTime::Seconds() > S.NoteUntil)
				{
					S.Note.Reset();
					S.bOverOwed = true;
				}
				if (bFresh)
				{
					Feel(Shown);
				}
				if (S.bOverOwed)
				{
					LayOver(Shown);
				}
			}

			virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const override
			{
				THEATER_SPEED_SCOPE(PaintWarTable);
				const FState& S = State();
				if (!S.bLaid)
				{
					return LayerId;
				}
				const FGeometry Table = Geometry.MakeChild(FVector2D(S.W, S.H), FSlateLayoutTransform(static_cast<float>(S.Shrink)));
				int32 Layer = PaintAll(OutDrawElements, LayerId, Table, S.Under);
				Layer = PaintAll(OutDrawElements, Layer, Table, S.Marked);
				Layer = PaintAll(OutDrawElements, Layer, Table, S.Panels);
				return PaintAll(OutDrawElements, Layer, Table, S.Over);
			}

			virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
			{
				// (the table has the whole screen: no press on it reaches the map's own hands)
				FState& S = State();
				if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
				{
					return FReply::Handled();
				}
				Point(MyGeometry, MouseEvent);
				Feel(Player.Get());
				S.bPress = S.bHot;
				S.Pressed = S.bHot ? FromUtf8(S.Hot.Act) : FString();
				S.bGrab = !S.bHot && !OnPanel(S.Pointer);
				S.bSliding = false;
				S.GrabFrom = S.GrabLast = FVector2D(S.Pointer.X, S.Pointer.Y);
				S.bOverOwed = true;
				return FReply::Handled().CaptureMouse(SharedThis(this));
			}

			virtual FReply OnMouseButtonDoubleClick(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
			{
				return OnMouseButtonDown(MyGeometry, MouseEvent); // (two presses, one after the other)
			}

			virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
			{
				FState& S = State();
				if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton || !(S.bPress || S.bGrab || HasMouseCapture()))
				{
					return FReply::Handled();
				}
				Point(MyGeometry, MouseEvent);
				const bool bPress = S.bPress, bPick = S.bGrab && !S.bSliding;
				const FString Act = S.Pressed;
				S.bPress = S.bGrab = S.bSliding = false;
				S.Pressed.Reset();
				ACampaignPlayerController* Shown = Player.Get();
				Feel(Shown);
				if (bPress && S.bHot && S.Hot.bOk && !Act.IsEmpty() && FromUtf8(S.Hot.Act) == Act)
				{
					CampaignSounds::Play(Shown, TEXT("click"), 0.6f);
					WarTable::Press(Shown, Act);
				}
				else if (bPick && S.HotRegion != INDEX_NONE)
				{
					CampaignSounds::Play(Shown, TEXT("click"), 0.6f);
					WarTable::Press(Shown, FString::Printf(TEXT("table:at:%d"), S.HotRegion));
				}
				return FReply::Handled().ReleaseMouseCapture();
			}

			virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
			{
				FState& S = State();
				Point(MyGeometry, MouseEvent);
				if (S.bGrab && HasMouseCapture())
				{
					const FVector2D Now(S.Pointer.X, S.Pointer.Y);
					if (!S.bSliding && FVector2D::Distance(Now, S.GrabFrom) > 6.0)
					{
						S.bSliding = true;
						S.GrabLast = Now;
					}
					if (S.bSliding)
					{
						Slide(Player.Get(), Now - S.GrabLast);
						S.GrabLast = Now;
					}
				}
				Feel(Player.Get());
				return FReply::Handled();
			}

			virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override
			{
				SLeafWidget::OnMouseLeave(MouseEvent);
				FState& S = State();
				S.bPointer = false;
				S.bHot = false;
				S.HotRegion = INDEX_NONE;
				S.bOverOwed = true;
			}

			virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override
			{
				SLeafWidget::OnMouseCaptureLost(CaptureLostEvent);
				FState& S = State();
				S.bPress = S.bGrab = S.bSliding = false;
				S.Pressed.Reset();
				S.bOverOwed = true;
			}

			virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
			{
				FState& S = State();
				Point(MyGeometry, MouseEvent);
				if (OnPanel(S.Pointer))
				{
					if (S.Picture.Below > 0 || S.Picture.Rolled > 0)
					{
						// (a trackpad sends parts of a notch: a card is rolled past for each whole one)
						S.Notch -= static_cast<double>(MouseEvent.GetWheelDelta());
						const int32 Whole = FMath::Clamp(static_cast<int32>(S.Notch), -3, 3);
						if (Whole != 0)
						{
							S.Notch = 0.0;
							S.Rolled = FMath::Clamp(S.Rolled + Whole, 0, S.Picture.Rolled + S.Picture.Below);
							S.bLaid = false;
						}
					}
				}
				else if (ACampaignCameraPawn* Eye = EyeOf(Player.Get()))
				{
					Eye->ZoomBy(-MouseEvent.GetWheelDelta());
				}
				return FReply::Handled();
			}

			virtual FCursorReply OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const override
			{
				const FState& S = State();
				if (S.bSliding)
				{
					return FCursorReply::Cursor(EMouseCursor::GrabHandClosed);
				}
				return FCursorReply::Cursor((S.bHot && S.Hot.bOk) || S.HotRegion != INDEX_NONE ? EMouseCursor::Hand : EMouseCursor::Default);
			}

		private:
			static void Point(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
			{
				FState& S = State();
				const FVector2D At = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
				const double Shrink = FMath::Max(1e-3, S.Shrink);
				S.Pointer = FPt{ At.X / Shrink, At.Y / Shrink };
				S.bPointer = true;
			}

			TWeakObjectPtr<ACampaignPlayerController> Player;
		};
	}

	TSharedRef<SWidget> MakeTable(const TWeakObjectPtr<ACampaignPlayerController>& Player)
	{
		return SNew(Impl::SWarTable, Player);
	}

	bool IsOpen(const ACampaignPlayerController* Player)
	{
		const Impl::FState& S = Impl::State();
		return S.View.IsOpen() && Player && S.Player.Get() == Player && Player->IsMapShown() && !Player->IsFrameHidden() && !Player->IsPaperUp();
	}

	bool HoldsPointer(const ACampaignPlayerController* Player)
	{
		const Impl::FState& S = Impl::State();
		return S.bPointer && IsOpen(Player) && Impl::OnPanel(S.Pointer);
	}

	void Press(ACampaignPlayerController* Player, const FString& Act)
	{
		Impl::FState& S = Impl::State();
		FCampaignSession* Session = Player ? Player->GetSession() : nullptr;
		if (!Session || Session->GetView().Human.IsEmpty())
		{
			return;
		}
		FString Json;
		WarTableLook::FView View;
		std::string Error;
		if (!Session->WarTable(Act, Json))
		{
			S.View = WarTableLook::FView(); // (rules without it: the screen goes back to the map)
			return;
		}
		if (!WarTableLook::ReadView(Impl::ToUtf8(Json), View, &Error))
		{
			UE_LOG(LogTheater, Error, TEXT("The war table's answer to %s does not read: %s"), *Act, *Impl::FromUtf8(Error));
			S.View = WarTableLook::FView();
			return;
		}
		if (View.Open != S.View.Open || View.Step != S.View.Step || S.Player.Get() != Player)
		{
			S.Rolled = 0; // (another screen: its list from the top)
			S.Notch = 0.0;
		}
		const bool bChanged = View.bDirty;
		S.Player = Player;
		S.View = MoveTemp(View);
		S.bLaid = false;
		S.SeenAt = GFrameCounter;
		if (S.View.Look >= 0)
		{
			S.LookOwed = S.View.Look;
		}
		if (bChanged)
		{
			CampaignSounds::Play(Player, TEXT("stamp"), 0.8f);
			Player->ShowWarAfterTable();
		}
		const FString Note = Impl::FromUtf8(S.View.Note);
		if (!Note.IsEmpty())
		{
			if (S.View.IsOpen())
			{
				S.Note = Note;
				S.NoteUntil = FPlatformTime::Seconds() + FMath::Clamp(2.5 + 0.05 * Note.Len(), 4.0, 10.0);
				S.bOverOwed = true;
			}
			else
			{
				Player->SayNote(Note); // (the frame is back, and its notice line with it)
			}
		}
	}

	bool PressWords(ACampaignPlayerController* Player, const FString& Words, FString& Why)
	{
		Impl::FState& S = Impl::State();
		if (!S.bLaid && S.W > 0.0)
		{
			Impl::LayAll(); // (pressed before its next frame: laid out as that frame would)
		}
		const WarTableLook::FHit* Hit = WarTableLook::HitSaying(S.Picture, Impl::ToUtf8(Words));
		if (!Hit)
		{
			Why = FString::Printf(TEXT("nothing on the war table carries the words \"%s\""), *Words);
			return false;
		}
		if (!Hit->bOk || Hit->Act.empty())
		{
			Why = Hit->Tip.empty() ? FString(TEXT("it is dim on the war table and says nothing")) : TEXT("it is dim on the war table, and says: ") + Impl::FromUtf8(Hit->Tip);
			return false;
		}
		Press(Player, Impl::FromUtf8(Hit->Act)); // (a copy of the act: the press lays the table anew)
		return true;
	}

	bool StepBack(ACampaignPlayerController* Player)
	{
		if (!IsOpen(Player))
		{
			return false;
		}
		const WarTableLook::FView& View = Impl::State().View;
		const FString Act = View.Open == "meeting" && View.Step > 1 ? FString::Printf(TEXT("table:step:%d"), View.Step - 1) : FString(TEXT("table:leave"));
		CampaignSounds::Play(Player, TEXT("click"), 0.6f);
		Press(Player, Act);
		return true;
	}

	void EnterWar()
	{
		Impl::State() = Impl::FState();
	}
}
