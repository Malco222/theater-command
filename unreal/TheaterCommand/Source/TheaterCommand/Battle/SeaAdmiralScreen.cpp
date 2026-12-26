#include "Battle/SeaAdmiralScreen.h"

#include "Battle/SeaBattle.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Input/CursorReply.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

#include <string>

namespace SeaAdmiralScreenParts
{
	/** The layers of the desk's list (SeaAdmiral::Item::Layer): 0 to 40. */
	constexpr int32 Layers = 41;
	/** The buttons as Held keeps them. */
	constexpr uint32 LeftBit = 1u, RightBit = 2u, MiddleBit = 4u;

	static uint32 BitOf(const FKey& Which)
	{
		return Which == EKeys::LeftMouseButton ? LeftBit : Which == EKeys::RightMouseButton ? RightBit : Which == EKeys::MiddleMouseButton ? MiddleBit : 0u;
	}

	/** The desk's plain name for a key of its own (Desk::Key); null: none of them. */
	static const char* NameOf(const FKey& Key)
	{
		struct FNamed
		{
			FKey Key;
			const char* Name;
		};
		static const FNamed Names[] = { { EKeys::SpaceBar, "Space" }, { EKeys::Hyphen, "Minus" }, { EKeys::Subtract, "Minus" }, { EKeys::Equals, "Plus" }, { EKeys::Add, "Plus" },
			{ EKeys::Tab, "Tab" }, { EKeys::Escape, "Esc" }, { EKeys::Enter, "Enter" }, { EKeys::B, "B" }, { EKeys::C, "C" }, { EKeys::F, "F" }, { EKeys::G, "G" }, { EKeys::H, "H" }, { EKeys::I, "I" }, { EKeys::J, "J" },
			{ EKeys::K, "K" }, { EKeys::L, "L" }, { EKeys::M, "M" }, { EKeys::N, "N" }, { EKeys::O, "O" }, { EKeys::P, "P" }, { EKeys::R, "R" }, { EKeys::T, "T" }, { EKeys::V, "V" }, { EKeys::X, "X" }, { EKeys::Y, "Y" }, { EKeys::Z, "Z" }, { EKeys::One, "1" },
			{ EKeys::Two, "2" }, { EKeys::Three, "3" }, { EKeys::Four, "4" }, { EKeys::Five, "5" }, { EKeys::Six, "6" }, { EKeys::Seven, "7" }, { EKeys::Eight, "8" }, { EKeys::Nine, "9" }, { EKeys::Zero, "0" } };
		for (const FNamed& Named : Names)
		{
			if (Named.Key == Key)
			{
				return Named.Name;
			}
		}
		return nullptr;
	}

	/** The free eye's own name for a key (as SSeaBattleScreen::FreeKeyOf). */
	static SeaFreeEye::KeyName EyeKeyOf(const FKey& Key)
	{
		using SeaFreeEye::KeyName;
		return Key == EKeys::W ? KeyName::W : Key == EKeys::A ? KeyName::A : Key == EKeys::S ? KeyName::S : Key == EKeys::D ? KeyName::D
			: Key == EKeys::Up ? KeyName::Up : Key == EKeys::Down ? KeyName::Down : Key == EKeys::Left ? KeyName::Left : Key == EKeys::Right ? KeyName::Right
			: Key == EKeys::Q ? KeyName::Q : Key == EKeys::E ? KeyName::E : Key == EKeys::U ? KeyName::U : KeyName::Other;
	}

	/** The desk's colour (as it is seen, sRGB) as Slate's. */
	static FLinearColor Dye(const SeaAdmiral::Ink& Ink)
	{
		FLinearColor Out(FColor(static_cast<uint8>((Ink.Rgb >> 16) & 0xFFu), static_cast<uint8>((Ink.Rgb >> 8) & 0xFFu), static_cast<uint8>(Ink.Rgb & 0xFFu)));
		Out.A = FMath::Clamp(Ink.A, 0.0f, 1.0f);
		return Out;
	}

	/** (as SeaBattleScreen.cpp's: the brush made again only when the cloth changes) */
	static void Cloth(FSlateBrush& Brush, TWeakObjectPtr<UTexture2D>& Hung, UTexture2D* Texture)
	{
		if (Hung.Get() == Texture)
		{
			return;
		}
		Hung = Texture;
		Brush = FSlateBrush();
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2D(27.0, 18.0);
		Brush.DrawAs = ESlateBrushDrawType::Image;
	}
}

void SSeaAdmiralScreen::Construct(const FArguments& Args)
{
	Battle = Args._Battle;
	SetVisibility(EVisibility::Visible);
}

SeaAdmiral::Desk* SSeaAdmiralScreen::Desk() const
{
	return Battle.IsValid() ? Battle->Admiral() : nullptr;
}

// ---- His keys -------------------------------------------------------------------------------------------------------------------

FReply SSeaAdmiralScreen::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	SeaAdmiral::Desk* His = Desk();
	if (!His)
	{
		return FReply::Unhandled();
	}
	const FKey Key = Event.GetKey();
	const bool bChord = Event.IsControlDown() || Event.IsCommandDown() || Event.IsAltDown();
	const char* Name = SeaAdmiralScreenParts::NameOf(Key);
	if (Name && His->Key(Name, true, Event.IsShiftDown(), bChord, Event.IsRepeat()))
	{
		return FReply::Handled();
	}
	// (what the desk leaves is the camera's: W A S D, the arrows, Q, E, and U down under the sea and up)
	const SeaFreeEye::KeyName Eye = SeaAdmiralScreenParts::EyeKeyOf(Key);
	return Eye != SeaFreeEye::KeyName::Other && Battle->FreeKey(Eye, true, Event.IsShiftDown(), Event.IsRepeat(), bChord) ? FReply::Handled() : FReply::Unhandled();
}

FReply SSeaAdmiralScreen::OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event)
{
	SeaAdmiral::Desk* His = Desk();
	if (!His)
	{
		return FReply::Unhandled();
	}
	const FKey Key = Event.GetKey();
	const bool bChord = Event.IsControlDown() || Event.IsCommandDown() || Event.IsAltDown();
	const char* Name = SeaAdmiralScreenParts::NameOf(Key);
	if (Name && His->Key(Name, false, Event.IsShiftDown(), bChord, false))
	{
		return FReply::Handled();
	}
	const SeaFreeEye::KeyName Eye = SeaAdmiralScreenParts::EyeKeyOf(Key);
	return Eye != SeaFreeEye::KeyName::Other && Battle->FreeKey(Eye, false, Event.IsShiftDown(), false, bChord) ? FReply::Handled() : FReply::Unhandled();
}

void SSeaAdmiralScreen::OnFocusLost(const FFocusEvent& Event)
{
	SLeafWidget::OnFocusLost(Event);
	if (Battle.IsValid())
	{
		Battle->FreeLetGoKeys(); // (the keys went elsewhere: nothing stays held)
	}
}

// ---- His mouse and trackpad -----------------------------------------------------------------------------------------------------

FReply SSeaAdmiralScreen::Press(const FGeometry& Geometry, const FPointerEvent& Event, bool bDouble)
{
	SeaAdmiral::Desk* His = Desk();
	const uint32 Bit = SeaAdmiralScreenParts::BitOf(Event.GetEffectingButton());
	if (!His || Bit == 0u)
	{
		return FReply::Unhandled();
	}
	const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	if (Bit == SeaAdmiralScreenParts::MiddleBit)
	{
		SlidAt = Local;
	}
	else if (bDouble)
	{
		His->Double(Bit == SeaAdmiralScreenParts::LeftBit ? 0 : 1, Local.X, Local.Y);
	}
	else
	{
		His->Down(Bit == SeaAdmiralScreenParts::LeftBit ? 0 : 1, Local.X, Local.Y, Event.IsShiftDown(), Event.IsControlDown() || Event.IsCommandDown());
	}
	Held |= Bit;
	// (the keys are kept on the screen, as SSeaBattleScreen::FreeClickAt; the mouse is asked for once: asked again while it
	// is held, it would be let go first and the drag lost, SLandBattleScreen::OnMouseButtonDown)
	return HasMouseCapture() ? FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse)
		: FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
}

FReply SSeaAdmiralScreen::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return Press(Geometry, Event, false);
}

FReply SSeaAdmiralScreen::OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// (Slate sends this in place of the second press)
	return Press(Geometry, Event, true);
}

FReply SSeaAdmiralScreen::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const uint32 Bit = SeaAdmiralScreenParts::BitOf(Event.GetEffectingButton());
	if ((Held & Bit) == 0u)
	{
		return FReply::Unhandled();
	}
	// (first, so that the loss of the mouse this very reply brings is no loss of his drag: OnMouseCaptureLost)
	Held &= ~Bit;
	SeaAdmiral::Desk* His = Desk();
	if (His && Bit != SeaAdmiralScreenParts::MiddleBit)
	{
		const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		His->Up(Bit == SeaAdmiralScreenParts::LeftBit ? 0 : 1, Local.X, Local.Y);
	}
	return Held != 0u ? FReply::Handled() : FReply::Handled().ReleaseMouseCapture();
}

FReply SSeaAdmiralScreen::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	SeaAdmiral::Desk* His = Desk();
	if (!His)
	{
		return FReply::Unhandled();
	}
	const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	const FVector2D Size = Geometry.GetLocalSize();
	if ((Held & SeaAdmiralScreenParts::MiddleBit) != 0u && Size.X > 0.0 && Size.Y > 0.0)
	{
		// (the middle button drags the sea under it, as two fingers on the trackpad)
		Battle->FreeGesture((SlidAt.X - Local.X) / Size.X, (Local.Y - SlidAt.Y) / Size.Y, 0.0, 0.0);
		SlidAt = Local;
	}
	His->Move(Local.X, Local.Y);
	return FReply::Handled();
}

FReply SSeaAdmiralScreen::OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	SeaAdmiral::Desk* His = Desk();
	if (!His)
	{
		return FReply::Unhandled();
	}
	const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	if (!His->Wheel(Local.X, Local.Y, Event.GetWheelDelta()))
	{
		Battle->FreeWheel(Event.GetWheelDelta());
	}
	return FReply::Handled();
}

FReply SSeaAdmiralScreen::OnTouchGesture(const FGeometry& Geometry, const FPointerEvent& Event)
{
	SeaAdmiral::Desk* His = Desk();
	if (!His)
	{
		return FReply::Unhandled();
	}
	// (as SSeaBattleScreen::OnTouchGesture: a slide drags the sea, a pinch zooms, a twist turns; a pinch over the large plot
	// is the plot's)
	const FVector2D Size = Geometry.GetLocalSize();
	const FVector2D Delta = Event.GetGestureDelta();
	switch (Event.GetGestureType())
	{
	case EGestureEvent::Scroll:
		if (Size.X > 0.0 && Size.Y > 0.0)
		{
			Battle->FreeGesture(-Delta.X / Size.X, Delta.Y / Size.Y, 0.0, 0.0);
		}
		return FReply::Handled();
	case EGestureEvent::Magnify:
	{
		const FVector2D Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
		if (!His->Wheel(Local.X, Local.Y, Delta.X * 10.0))
		{
			Battle->FreeGesture(0.0, 0.0, Delta.X * 10.0, 0.0);
		}
		return FReply::Handled();
	}
	case EGestureEvent::Rotate:
		Battle->FreeGesture(0.0, 0.0, 0.0, Delta.X);
		return FReply::Handled();
	default:
		return FReply::Unhandled();
	}
}

FCursorReply SSeaAdmiralScreen::OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const
{
	return FCursorReply::Cursor(Pointer == 1 ? EMouseCursor::Hand : Pointer == 2 ? EMouseCursor::Crosshairs : Pointer == 3 ? EMouseCursor::None : EMouseCursor::Default);
}

void SSeaAdmiralScreen::OnMouseLeave(const FPointerEvent& Event)
{
	SLeafWidget::OnMouseLeave(Event);
	SeaAdmiral::Desk* His = Desk();
	if (His && Held == 0u)
	{
		His->Leave();
	}
}

void SSeaAdmiralScreen::OnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	// (the window lost the mouse in the middle of a drag: it is let go where it was, nothing ordered. His own letting go
	// comes here too, with nothing held any more)
	SeaAdmiral::Desk* His = Desk();
	if (His && Held != 0u)
	{
		His->Leave();
	}
	Held = 0u;
}

// ---- The picture ------------------------------------------------------------------------------------------------------------------

const FSlateFontInfo& SSeaAdmiralScreen::FaceOf(int32 Size, bool bBold) const
{
	const int32 Which = Size + (bBold ? 100 : 0);
	if (const FSlateFontInfo* Kept = Faces.Find(Which))
	{
		return *Kept;
	}
	return Faces.Add(Which, FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size));
}

const FString& SSeaAdmiralScreen::SaidOf(const SeaAdmiral::Sheet& Page, int32 Word) const
{
	static const FString None;
	if (Word < 0 || !Page.Book)
	{
		return None;
	}
	if (Said.Num() <= Word)
	{
		Said.SetNum(Word + 1);
	}
	FString& Line = Said[Word];
	if (Line.IsEmpty())
	{
		Line = UTF8_TO_TCHAR(Page.Book->Text(Word).c_str());
	}
	return Line;
}

int32 SSeaAdmiralScreen::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const
{
	using namespace SeaAdmiralScreenParts;
	SeaAdmiral::Desk* His = Desk();
	const FVector2D Size = Geometry.GetLocalSize();
	if (!His || Size.X <= 1.0 || Size.Y <= 1.0)
	{
		return LayerId;
	}
	static const FSlateColorBrush Solid(FLinearColor::White);
	const float TextScale = FMath::Max(Geometry.GetAccumulatedLayoutTransform().GetScale(), 0.01f);
	His->Room(Size.X, Size.Y, TextScale);
	if (His->NeedsMeasure())
	{
		His->SetMeasure([TextScale](const std::string& Line, int Points, bool bBold)
		{
			const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			return static_cast<double>(Measure->Measure(FString(UTF8_TO_TCHAR(Line.c_str())), FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Points), TextScale).X) / TextScale;
		});
	}
	const SeaAdmiral::Sheet& Page = His->Paint();
	Pointer = Page.Pointer;
	if (Page.Book && Page.Book->Turn() != SaidTurn)
	{
		Said.Reset();
		SaidTurn = Page.Book->Turn();
	}

	// (lines are drawn in a child geometry of the screen's own pixels, their points and thickness given in pixels: as thick
	// as asked, whichever of the two the engine reads a thickness in; EdgeNewsLayer.cpp's Loop)
	const double Px = FMath::Max(static_cast<double>(Geometry.Scale), 0.01);
	const FGeometry Pixels = Geometry.MakeChild(Size * Px, FSlateLayoutTransform(static_cast<float>(1.0 / Px), FVector2D::ZeroVector));
	auto Filled = [&](double X, double Y, double Wd, double Ht, const FLinearColor& Ink, int32 Layer)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, Geometry.ToPaintGeometry(FVector2D(Wd, Ht), FSlateLayoutTransform(FVector2D(X, Y))), &Solid, ESlateDrawEffect::None, Ink);
	};
	auto Lettered = [&](const FString& Line, double X, double Y, double Wd, const FSlateFontInfo& Face, const FLinearColor& Ink, int32 Layer)
	{
		FSlateDrawElement::MakeText(OutDrawElements, Layer, Geometry.ToPaintGeometry(FVector2D(Wd + 8.0, 40.0), FSlateLayoutTransform(FVector2D(X, Y))), Line, Face, ESlateDrawEffect::None, Ink);
	};
	/** Stroke, drawn: Thick in the screen's units. */
	auto Drawn = [&](double Thick, const FLinearColor& Ink, int32 Layer)
	{
		if (Stroke.Num() >= 2)
		{
			FSlateDrawElement::MakeLines(OutDrawElements, Layer, Pixels.ToPaintGeometry(), Stroke, ESlateDrawEffect::None, Ink, true, static_cast<float>(Thick * Px));
		}
	};
	/** One more point of it, in pixels; one that stands on the last is left out (it has no direction to draw). */
	auto Onto = [&](double X, double Y)
	{
		const FVector2D Next(X * Px, Y * Px);
		if (Stroke.Num() == 0 || FMath::Abs(Next.X - Stroke.Last().X) + FMath::Abs(Next.Y - Stroke.Last().Y) > 0.05)
		{
			Stroke.Add(Next);
		}
	};

	const int32 PointCount = static_cast<int32>(Page.Points.size());
	for (const SeaAdmiral::Item& Next : Page.Items)
	{
		const int32 Layer = LayerId + FMath::Min(static_cast<int32>(Next.Layer), Layers - 1);
		const FLinearColor Fill = Dye(Next.Fill);
		switch (Next.What)
		{
		case SeaAdmiral::Shape::Box:
			Filled(Next.X, Next.Y, Next.W, Next.H, Fill, Layer);
			break;
		case SeaAdmiral::Shape::Round:
		{
			const float Radius = FMath::Min3(Next.Radius, Next.W * 0.5f, Next.H * 0.5f);
			const FPaintGeometry Place = Geometry.ToPaintGeometry(FVector2D(Next.W, Next.H), FSlateLayoutTransform(FVector2D(Next.X, Next.Y)));
			if (Next.Thick > 0.0f && Next.Edge.A > 0.0f)
			{
				// (an empty frame still has a hair of a fill, or the engine leaves it out whole: EdgeNewsLayer.cpp's Ring)
				const FLinearColor Edge = Dye(Next.Edge);
				const FLinearColor Within = Fill.A < 1.0f / 255.0f ? Edge.CopyWithNewOpacity(1.0f / 255.0f) : Fill;
				const FSlateRoundedBoxBrush Plate(Within, Radius, Edge, Next.Thick);
				FSlateDrawElement::MakeBox(OutDrawElements, Layer, Place, &Plate, ESlateDrawEffect::None, Within);
			}
			else
			{
				const FSlateRoundedBoxBrush Plate(Fill, Radius);
				FSlateDrawElement::MakeBox(OutDrawElements, Layer, Place, &Plate, ESlateDrawEffect::None, Fill);
			}
			break;
		}
		case SeaAdmiral::Shape::Line:
			if (Next.First >= 0 && Next.Count >= 2 && Next.First + Next.Count <= PointCount)
			{
				Stroke.Reset();
				for (int32 K = 0; K < Next.Count; ++K)
				{
					const SeaAdmiral::Point& At = Page.Points[static_cast<size_t>(Next.First + K)];
					Onto(At.X, At.Y);
				}
				Drawn(Next.Thick, Fill, Layer);
			}
			break;
		case SeaAdmiral::Shape::Triangle:
			if (Next.First >= 0 && Next.First + 3 <= PointCount)
			{
				// Slate has no filled triangle: a line round it, as wide as the way from its sides to its middle, laid half of
				// that inside them, fills it whole but for its tips; a second, thin one along its sides brings the tips.
				const SeaAdmiral::Point* P = Page.Points.data() + Next.First;
				const double A = FMath::Sqrt(FMath::Square(static_cast<double>(P[1].X - P[2].X)) + FMath::Square(static_cast<double>(P[1].Y - P[2].Y)));
				const double B = FMath::Sqrt(FMath::Square(static_cast<double>(P[2].X - P[0].X)) + FMath::Square(static_cast<double>(P[2].Y - P[0].Y)));
				const double C = FMath::Sqrt(FMath::Square(static_cast<double>(P[0].X - P[1].X)) + FMath::Square(static_cast<double>(P[0].Y - P[1].Y)));
				const double Round = A + B + C;
				const double Area = 0.5 * FMath::Abs(static_cast<double>(P[1].X - P[0].X) * (P[2].Y - P[0].Y) - static_cast<double>(P[2].X - P[0].X) * (P[1].Y - P[0].Y));
				if (Round <= 0.0 || Area <= 0.01)
				{
					break;
				}
				const double Within = 2.0 * Area / Round;
				const double MidX = (A * P[0].X + B * P[1].X + C * P[2].X) / Round;
				const double MidY = (A * P[0].Y + B * P[1].Y + C * P[2].Y) / Round;
				auto Round3 = [&](double Thick)
				{
					// (each corner drawn in toward the middle, so that the line's outer edge lies on the triangle's sides)
					const double In = FMath::Clamp(Thick * 0.5 / Within, 0.0, 1.0);
					Stroke.Reset();
					for (int32 K = 0; K < 5; ++K)
					{
						const SeaAdmiral::Point& At = P[K % 3];
						Onto(At.X + (MidX - At.X) * In, At.Y + (MidY - At.Y) * In);
					}
					Drawn(Thick, Fill, Layer);
				};
				Round3(Within);
				if (Within * Px > 1.6 && Fill.A > 0.9f)
				{
					Round3(1.0 / Px);
				}
			}
			break;
		case SeaAdmiral::Shape::Flag:
		{
			const int32 Which = Next.Picture == 0 ? 0 : 1;
			if (UTexture2D* Colours = Battle->AdmiralFlag(Which))
			{
				Cloth(FlagBrush[Which], FlagCloth[Which], Colours);
				FSlateDrawElement::MakeBox(OutDrawElements, Layer, Geometry.ToPaintGeometry(FVector2D(Next.W, Next.H), FSlateLayoutTransform(FVector2D(Next.X, Next.Y))), &FlagBrush[Which], ESlateDrawEffect::None, Fill);
			}
			else
			{
				// (no cloth: the first letters of the country's word on a plate of the side's colour)
				Filled(Next.X, Next.Y, Next.W, Next.H, Dye(SeaAdmiral::Ink{ Which == 0 ? 0x6B5524u : 0x4A5766u, Next.Fill.A }), Layer);
				const FSlateFontInfo& Face = FaceOf(FMath::Clamp(static_cast<int32>(Next.H * 0.42f), 6, 10), true);
				const FString Short = SaidOf(Page, Next.Word).Left(3);
				const double Wide = static_cast<double>(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Short, Face, TextScale).X) / TextScale;
				Lettered(Short, Next.X + (Next.W - Wide) * 0.5, Next.Y + Next.H * 0.5 - Face.Size * 0.78, Wide, Face, Dye(SeaAdmiral::Ink{ 0xEDE6D6u, Next.Fill.A }), Layer + 1);
			}
			break;
		}
		case SeaAdmiral::Shape::Words:
			Lettered(SaidOf(Page, Next.Word), Next.X, Next.Y, Next.W, FaceOf(Next.Size, Next.bBold), Fill, Layer);
			break;
		}
	}
	return LayerId + Layers;
}
