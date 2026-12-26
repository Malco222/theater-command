// The title card a battle opens behind (Battle/BattleCard), drawn in the cloud by its own code over the battle screens'
// stand-in for Slate (Tools/land_screen/shim, with the few words it lacks added by run.sh), written out for
// Tools/land_screen/picture.py.   card_look <widths.txt> <Content folder> <out.txt> <title> <date> <note> <left> [w h]
#include "Battle/BattleCard.cpp"

#include "cut_measure.inl" // (the letters' widths, as land_screen_look.cpp measures them)

#include <cstdio>
#include <cstdlib>
#include <fstream>

int main(int Argc, char** Argv)
{
	if (Argc < 8 || !FSlateFontMeasure::Load(Argv[1]))
	{
		return 2;
	}
	FPaths::Content = FString(UTF8_TO_TCHAR(Argv[2])).S;
	SBattleCard Card;
	SBattleCard::FArguments Given;
	Given.Title(FString(UTF8_TO_TCHAR(Argv[4]))).Date(FString(UTF8_TO_TCHAR(Argv[5])));
	Card.Construct(Given);
	Card.SetNote(FString(UTF8_TO_TCHAR(Argv[6])));
	const double Left = std::atof(Argv[7]);
	if (Left < 1.0)
	{
		Card.SetLeft(Left);
	}
	FGeometry Geometry;
	Geometry.Size = Argc > 9 ? FVector2D(std::atof(Argv[8]), std::atof(Argv[9])) : FVector2D(1441.0 / 1.25, 893.0 / 1.25);
	FSlateWindowElementList Drawn;
	Card.OnPaint(FPaintArgs(), Geometry, FSlateRect(), Drawn, 0, FWidgetStyle(), true);
	std::ofstream Out(Argv[3]);
	Out << "size " << Geometry.Size.X << ' ' << Geometry.Size.Y << "\neye 0 0 100 1 0 -1 1000\nfield 100 100 1 1\n";
	std::stable_sort(Drawn.All.begin(), Drawn.All.end(), [](const auto& A, const auto& B) { return A.Layer < B.Layer; });
	int Failed = 0;
	for (const FSlateWindowElementList::FOne& E : Drawn.All)
	{
		const FColor C = E.Ink.ToFColor(true);
		Out << E.Kind << ' ' << E.Layer << ' ' << int(C.R) << ' ' << int(C.G) << ' ' << int(C.B) << ' ' << E.Ink.A << ' ' << E.At.X << ' ' << E.At.Y << ' ' << E.At.W << ' ' << E.At.H;
		if (E.Kind == 't')
		{
			Out << ' ' << E.Font << ' ' << E.Size << ' ' << E.Spacing << '\t' << E.Words;
			std::printf("%s, %.0f points: %s\n", E.Font.c_str(), static_cast<double>(E.Size), E.Words.c_str());
			// (every line whole in the window, centred, and none of them another's)
			const double Before = E.At.X, After = Geometry.Size.X - E.At.X - (E.At.W - 8.0);
			Failed += Before < 24.0 || std::fabs(Before - After) > 1.0 ? 1 : 0;
		}
		Out << '\n';
	}
	// (a click gives the keys to the battle's screen and goes no further)
	Failed += Card.OnMouseButtonDown(Geometry, FPointerEvent()).IsEventHandled() && Card.OnMouseWheel(Geometry, FPointerEvent()).IsEventHandled() ? 0 : 1;
	if (Failed)
	{
		std::printf("FAILED: a line off its place, or a click let through\n");
	}
	return Failed ? 1 : 0;
}
