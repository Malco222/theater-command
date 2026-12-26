#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;

/**
 * (Release 2, tc.Map.TrueSea; Brian, 23 December 2026: "remember i love the realistic view and i want this to look like a 3d
 * movie production", and 24 December of all the game's graphics: "Make this the new go forward standard on all graphics".)
 * THE CAMPAIGN MAP'S SEA AS IT LOOKS FROM A BOMBER. Beside the new land the old sea was the weakest thing on the table: pale
 * blots on even blue, and a chalk line ruled round every coast. With the look on the sea is dark water with a real wind on
 * it: a long swell, the sea raised over it and the chop, gusts that darken it and slicks between them, whitecaps, water that
 * goes pale over the shallows, and surf that breaks on the coasts the wind blows in on and leaves the lee sides quiet.
 *
 * It is a material of its own, M_SeaTrue (Tools/build_content.py, build_sea_true; Tools/build_content.sh makes it, with its
 * two pictures out of Tools/true_sea), which takes the numbers M_Sea takes, so the map drives both alike. What differs is
 * here. Without that asset the sea is M_Sea as before, and the log says so.
 *
 * The switch is taken once a run: "-TheaterTrueSea" puts the look on, "-TheaterTrueSea=0" takes it off, and
 * "-TheaterTrueSeaLook=Foam:0.8,SurfHigh:0.3" tries other numbers without a build (the members below).
 */
namespace TrueSea
{
	struct FNumbers
	{
		// The eye's heights between which the waves lie down (the table's units). Lower than M_Sea's own 13,000 to 20,000: its
		// waves are finer, and from the top they would crawl like static.
		float SwellFrom = 9000.0f, SwellTo = 17000.0f;
		// The surf, from the height he plays at to the top: how much of it is left up there, or it draws the coast in white again.
		float SurfHigh = 0.45f, SurfFrom = 6000.0f, SurfTo = 13000.0f;
		// By moonlight, against the day's: the sky in the waves, the light that comes back out of deep water, and the foam. The
		// water's own colour is lifted by so much more than M_Sea's, since this sea keeps about half of the chart's.
		float SkyNight = 0.38f, DeepNight = 0.35f, FoamNight = 0.6f, LiftNight = 1.5f;
		// And by day, to try other seas on the Mac
		float Sky = 1.0f, Deep = 1.0f, Foam = 1.0f;
		float Rough = 0.42f, Shine = 0.35f; // how the lamp lies on it
	};

	/** Its colours by day, as the material has them (build_sea_true): the sky in a wave that leans away, what comes back out of deep water, foam, and the milky water under it. */
	inline const FLinearColor SkyByDay(0.265f, 0.35f, 0.435f), DeepByDay(0.0012f, 0.0045f, 0.0105f), FoamByDay(0.56f, 0.61f, 0.62f), MilkByDay(0.17f, 0.24f, 0.25f);

	/** A ship's wake over it (M_Wake's "Foam" and "Band"): the churned water under the foam was matched to the pale sea, and lay on dark water like a beam of light. */
	inline const FLinearColor WakeFoam(0.54f, 0.6f, 0.62f), WakeBand(0.13f, 0.3f, 0.31f);
	/** And how that foam breaks up (M_Wake's "Centre", "Contrast" and "Sharp", 0.23, 2.4 and 3 as it comes): by those it is whole for half a length astern of her, which on dark water is a white road. With these the water shows through it from the stern on. Only with tc.Map.ShipRide, which Brian is asked about apart. */
	inline constexpr float WakeCentre = 0.305f, WakeContrast = 3.9f, WakeSharp = 2.3f;

	/** Whether the map asks for it: the switch, or the launch word. Asked once, the same from then on. */
	bool On();
	const FNumbers& Numbers();
	/** The material, or nothing where it has not been made (said in the log). */
	UMaterialInterface* Material();

	/** The names of its six reads of a picture: red and green the heading over one turn's length, blue its pace over that length. */
	inline const TCHAR* const Reads[] = { TEXT("ReadSwell"), TEXT("ReadSeas"), TEXT("ReadChop"), TEXT("ReadGusts"), TEXT("ReadLace"), TEXT("ReadShores") };
	/** A read's heading turned and stretched to the nearest that repeats a whole number of times round a world `Round` units wide, so that the pattern meets itself there. */
	FLinearColor RoundTheWorld(const FLinearColor& Read, double Round);
	/** How much of the surf is drawn from this height. */
	float SurfAt(float CameraDistance);
	/** How much of the swell. */
	float SwellAt(float CameraDistance);
}
