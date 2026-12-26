#include "Battle/SeaNight.h"

#include "Battle/SeaShow.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Effects/TheaterFxCore.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

#include <cmath>

namespace SeaNightParts
{
	/** [P] A high-intensity carbon arc's light is a bluish white (NAVPERS 10548, chapter 15: the 24- and 36-inch
	 * searchlights' "bluish white" beam); the art director's searchlight ink on the campaign map, kept the same here so
	 * the two reads as one lamp: (200, 222, 255), its heart all but white. */
	static const FLinearColor BeamInk(200.0f / 255.0f, 222.0f / 255.0f, 1.0f), HeartInk(1.0f, 0.99f, 0.96f);
	/** [CL] A fleet star shell's lamp, the convoy's own (ConvoyLooks: a few hundred thousand candelas, reaching 3 km,
	 * white with a little yellow), so that the rules' starshells and these look like the one shell. */
	static constexpr double StarCandela = 400000.0, StarReach = 3000.0;
	static const FLinearColor StarInk(1.0f, 0.93f, 0.78f);
	/** [EST] The flares' glow and the beams' hearts and pools (M_Glow's and M_Beam's Strength): the convoy looks' own
	 * flare strength, so a star shell burning over a fleet action reads as one over a convoy. */
	static constexpr float StarGlow = 6.0f, ShaftGlow = 1.0f;
	/** The shaft: rings along its axis and points across it, with the art director's fall-off (the campaign map's beams:
	 * 0.80 of its strength at the lamp, 0.36 at the ship it is on, out to nothing past her with no hard end). */
	static constexpr int32 Rings = SeaNight::ShaftRings;
	static constexpr double Across[7] = { -1.9, -1.5, -0.5, 0.0, 0.5, 1.5, 1.9 };
	static constexpr float Share[7] = { 0.0f, 0.125f, 0.34f, 1.0f, 0.34f, 0.125f, 0.0f };
	static constexpr double AtLamp = 0.80, AtShip = 0.36;
	/** [EST] How far past the ship a beam's shaft is drawn (a share of the way to her), and the least a shaft is drawn
	 * across at its far end (metres), so that a beam a few kilometres off still reads at the battle camera. */
	static constexpr double PastHer = 1.25, LeastWide = 6.0;
	/** [EST] Seen from beside the lamp a shaft runs away to the point it is laid on and would stop there with a hard end, as
	 * wide as its own spread: it goes out before, between these two shares of the spread off its axis as the eye sees it. */
	static constexpr double EndsAt = 1.5, EndsFrom = 9.0;
	/** [EST] The eye inside a shaft (a beam laid on the ship it stands aboard) has no shaft to look at, only the lamp, and one
	 * that sweeps past close by is a wall of haze across half the picture, cut where it meets a hull: nothing at the first
	 * of these many half widths off its axis, all of it at the second. */
	static constexpr double InsideAt = 3.0, OutsideFrom = 14.0;
	/** [EST] The same light spread over a wider shaft is thinner: from this half width on (metres) it falls with the square
	 * root of it (in truth with the width itself, which would leave nothing to see at the ship). */
	static constexpr double FullTo = 4.0;
	/** [EST] The haze is asked for on the shaft's axis, and from this half width on (metres) on both its sides too, so many
	 * half widths out; and how long a patch is at least to the eye, half of it, in half widths. */
	static constexpr double HazeSidesFrom = 5.0, HazeSide = 1.5, HazeSeen = 2.0;
	/** [EST] The eye inside the beam, or near it (shares of the spread): the lamp dazzles. Its halo grows (Dazzle), but is
	 * never larger to the eye than MostHalo (radians from the middle to the rim), and two wide, faint glows lie round it: a
	 * small burning middle that thins out quickly, as a lens takes it, never a white disc like a moon. And the least a
	 * lamp's halo is across, as the eye sees it (radians): far off it is still a point of light. */
	static constexpr double DazzleFrom = 2.0, DazzleTo = 12.0, Dazzle = 3.0, MostHalo = 0.014, LeastHalo = 0.0022;
	/** One glow round a lamp that dazzles: metres from the middle to the rim, no larger to the eye than this (radians), and
	 * its share of the heart's light. */
	struct FGlare
	{
		double Wide = 0.0, Most = 0.0, Share = 0.0;
	};
	static constexpr FGlare Glares[] = { { 20.0, 0.055, 0.07 }, { 45.0, 0.22, 0.020 } };
	/** [EST] That light is in the eye, not on her deck: it lies in front of the ship that carries the lamp (metres: half the
	 * longest hull), and never nearer the eye than half the way, or her masts and guns stand black in the middle of it. */
	static constexpr double BeforeHer = 140.0;
	/** [EST] A lamp's heart and its halo (metres from the middle to the rim) with the halo's share of the heart's light, and
	 * the pool laid on the water where a beam's axis ends on the sea (a sweep, or a target lost): the beam's own width there,
	 * a little over. */
	static constexpr double Heart = 0.9, Halo = 2.6, HaloShare = 0.3, PoolOver = 1.6;

	/** [EST] A round light's sides (its fall-off is the core's, HaloOut and HaloLight). */
	static constexpr int32 DiscSides = 18;

	/** From nothing at the one to all of it at the other, with no corner. */
	static double Smooth(double At, double Nothing, double All)
	{
		const double X = FMath::Clamp((At - Nothing) / FMath::Max(All - Nothing, 1e-9), 0.0, 1.0);
		return X * X * (3.0 - 2.0 * X);
	}

	/** A vertex of added light: the paint's own colour, its strength in the alpha (M_Beam and M_Glow both read the
	 * emissive as colour times alpha times Strength, as the campaign map's beams do). */
	static FColor Ink(const FLinearColor& Colour, double Strength)
	{
		FLinearColor Out = Colour;
		Out.A = static_cast<float>(FMath::Clamp(Strength, 0.0, 1.0));
		return Out.ToFColor(false);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The mesh's arrays

void FSeaNight::FLaid::Reset()
{
	Points.Reset();
	Triangles.Reset();
	Normals.Reset();
	Colours.Reset();
}

int32 FSeaNight::FLaid::Add(const FVector& At, const FColor& Paint)
{
	const int32 Which = Points.Num();
	Points.Add(At);
	Normals.Add(FVector::UpVector);
	Colours.Add(Paint);
	return Which;
}

void FSeaNight::FLaid::Disc(const FVector& Mid, const FVector& AcrossBy, const FVector& AlongBy, const FColor& Paint)
{
	using namespace SeaNightParts;
	// (M_Glow has no picture of its own: four corners in one paint were a bright square, so the light falls off by its points)
	constexpr int32 Steps = SeaNight::HaloSteps;
	FColor Paints[Steps];
	for (int32 K = 0; K < Steps; ++K)
	{
		Paints[K] = Paint;
		Paints[K].A = static_cast<uint8>(FMath::RoundToInt32(SeaNight::HaloLight[K] * Paint.A));
	}
	const int32 Middle = Add(Mid, Paint), First = Middle + 1;
	for (int32 I = 0; I < DiscSides; ++I)
	{
		const double Round = 2.0 * UE_DOUBLE_PI * I / DiscSides;
		const FVector Out = AcrossBy * FMath::Cos(Round) + AlongBy * FMath::Sin(Round);
		for (int32 K = 0; K < Steps; ++K)
		{
			Add(Mid + Out * SeaNight::HaloOut[K], Paints[K]);
		}
	}
	for (int32 I = 0; I < DiscSides; ++I)
	{
		const int32 In = First + Steps * I, NextIn = First + Steps * ((I + 1) % DiscSides);
		Triangles.Append({ Middle, In, NextIn });
		for (int32 K = 0; K + 1 < Steps; ++K)
		{
			Triangles.Append({ In + K, In + K + 1, NextIn + K + 1, In + K, NextIn + K + 1, NextIn + K });
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The battle

void FSeaNight::Begin(const FRoom& InRoom, const SeaShow::Show& Show, bool bInOn, uint64 Seed)
{
	Room = InRoom;
	bOn = bInOn;
	if (!bOn)
	{
		return; // (off: nothing made, nothing read, nothing said)
	}
	SeaNight::Light Sky;
	const SeaShow::Field& Board = Show.Board();
	Sky.bGiven = Board.bLight;
	Sky.SunUp = Board.SunUp;
	Sky.MoonUp = Board.MoonUp;
	Sky.MoonLit = Board.MoonLit;
	Sky.MoonFrom = Board.MoonFrom;
	Sky.Seeing = Board.Seeing;
	Reckoned.Begin(Seed, Sky);
	// ("-TheaterSeaNightBeam=lamp,shaft": the spot lights' share of a real searchlight's candelas, and the shafts')
	FString Asked;
	TArray<FString> Bits;
	if (FParse::Value(FCommandLine::Get(), TEXT("TheaterSeaNightBeam="), Asked, false) && Asked.ParseIntoArray(Bits, TEXT(","), false) >= 1)
	{
		LampShare = FMath::Max(0.0, FCString::Atod(*Bits[0]));
		ShaftShare = Bits.Num() > 1 ? FMath::Max(0.0, FCString::Atod(*Bits[1])) : ShaftShare;
	}
	UE_LOG(LogTheater, Log, TEXT("Sea night fighting: on (-TheaterSeaNightFight=1): %s, the night share %.2f; the lamps at %.2f of their own candelas, the shafts at %.2f."),
		Reckoned.IsOn() ? TEXT("a night") : TEXT("no night in this recording, so nothing is lit"), Reckoned.Share(), LampShare, ShaftShare);
}

void FSeaNight::SetShare(double Share)
{
	if (bOn)
	{
		Reckoned.SetShare(Share);
	}
}

void FSeaNight::Tick(const SeaShow::Show& Show, double Now, bool bSkip, const FVector& EyeAt, double EyeLens, const TheaterFx::Battle* Smoke)
{
	if (!bOn)
	{
		return;
	}
	if (bSkip)
	{
		// (a picture run skipping ahead: every beam out at once, nothing drawn along the jump)
		Reckoned.Reset();
		Dark();
		return;
	}
	SeaNight::FrameOf(Show, Read);
	Read.T = Now;
	if (Room.Lamp)
	{
		const double U = Room.UnitsPerMetre;
		for (SeaNight::ShipIn& Ship : Read.Ships)
		{
			FVector Port, Starboard;
			if (Reckoned.Burns(Ship.Key) && Room.Lamp(Ship.Key, false, Port) && Room.Lamp(Ship.Key, true, Starboard))
			{
				Ship.bOwnLamps = true;
				Ship.OwnLamps[0] = SeaNight::P3(Port.Y / U, Port.X / U, Port.Z / U);
				Ship.OwnLamps[1] = SeaNight::P3(Starboard.Y / U, Starboard.X / U, Starboard.Z / U);
			}
		}
	}
	Reckoned.Step(Read);
	if (!Reckoned.IsOn() || (Reckoned.Beams().empty() && Reckoned.Stars().empty()))
	{
		Dark();
		return;
	}
	bDark = false;
	for (FLaid& Part : Parts)
	{
		Part.Reset();
	}
	Before.Clear();
	if (Smoke)
	{
		Before.Take(Smoke->Points(), Smoke->Colours(), Smoke->PuffsDrawn(), Smoke->PerPuff(), Kitted(EyeAt));
	}
	LayBeams(Now, EyeAt, EyeLens);
	LightStars(Now);
	UProceduralMeshComponent* M = Mesh();
	if (!M)
	{
		return;
	}
	for (int32 I = 0; I < Sections; ++I)
	{
		const FLaid& L = Parts[I];
		if (!L.IsEmpty())
		{
			// (made afresh only when its shape changed: a beam that only swung is sent again in place, as the convoy
			// looks' flares and the scene's wrecks are)
			if ((SectionsLaid & (1 << I)) && Shapes[I].Holds(L.Points.Num(), L.Triangles.GetData(), L.Triangles.Num()))
			{
				M->UpdateMeshSection(I, L.Points, L.Normals, TArray<FVector2D>(), L.Colours, TArray<FProcMeshTangent>());
			}
			else
			{
				M->CreateMeshSection(I, L.Points, L.Triangles, L.Normals, TArray<FVector2D>(), L.Colours, TArray<FProcMeshTangent>(), false);
				Shapes[I].Keep(L.Points.Num(), L.Triangles.GetData(), L.Triangles.Num());
			}
			SectionsLaid |= 1 << I;
		}
		else if (SectionsLaid & (1 << I))
		{
			M->ClearMeshSection(I);
			Shapes[I].Forget();
			SectionsLaid &= ~(1 << I);
		}
	}
}

void FSeaNight::Dark()
{
	if (bDark)
	{
		return;
	}
	bDark = true;
	for (TWeakObjectPtr<USpotLightComponent>& Lamp : BeamLamps)
	{
		if (USpotLightComponent* L = Lamp.Get())
		{
			L->SetVisibility(false);
		}
	}
	for (TWeakObjectPtr<UPointLightComponent>& Lamp : StarLamps)
	{
		if (UPointLightComponent* L = Lamp.Get())
		{
			L->SetVisibility(false);
		}
	}
	if (UProceduralMeshComponent* M = Laid.Get())
	{
		M->ClearAllMeshSections();
	}
	for (ConvoyLook::MeshShape& Shape : Shapes)
	{
		Shape.Forget();
	}
	SectionsLaid = 0;
}

void FSeaNight::End()
{
	Dark();
	Reckoned.Reset();
	bOn = false;
}

// ---------------------------------------------------------------------------------------------------------------------
// The beams

void FSeaNight::LayBeams(double Now, const FVector& EyeAt, double EyeLens)
{
	using namespace SeaNightParts;
	const double U = Room.UnitsPerMetre, Night = Reckoned.Glow(), HalfAcross = FMath::Tan(FMath::DegreesToRadians(0.5 * FMath::Clamp(EyeLens, 2.0, 150.0)));
	const std::vector<SeaNight::Beam>& Beams = Reckoned.Beams();
	const int Under = SeaNight::Aboard(Read, SeaNight::P3(EyeAt.Y / U, EyeAt.X / U, EyeAt.Z / U));
	int32 Lit = 0;
	for (const SeaNight::Beam& B : Beams)
	{
		if (Lit >= MostBeamLamps || B.Light <= 0.0 || B.Long <= 1.0)
		{
			continue;
		}
		const FVector From = World(B.From), To = World(B.To);
		const FVector Way = (To - From).GetSafeNormal();
		if (Way.IsNearlyZero())
		{
			continue;
		}
		// The lamp: one shadowless spot light down the axis, its cone the real pencil's spread (a little wider, so the
		// water about her hull is lit too), by the real lamp's candelas at LampShare, as much of it as a ship can bear.
		if (USpotLightComponent* Lamp = BeamLamp(Lit))
		{
			const float Pencil = static_cast<float>(FMath::RadiansToDegrees(B.Spread));
			Lamp->SetWorldLocationAndRotation(From, Way.Rotation().Quaternion());
			Lamp->SetInnerConeAngle(FMath::Max(0.35f, Pencil));
			Lamp->SetOuterConeAngle(FMath::Max(0.8f, 2.2f * Pencil));
			Lamp->SetLightColor(BeamInk);
			Lamp->SetAttenuationRadius(static_cast<float>(PastHer * B.Long * U));
			// (candelas as the kit's lamps are said, at 100 units a metre)
			Lamp->SetIntensity(static_cast<float>(B.Candela * LampShare * SeaNight::LampLeft(B, Beams, LampShare, Under) * LensShare * B.Light * FMath::Square(U / 100.0)));
			Lamp->SetVisibility(true);
		}
		// The shaft: as much of it as the night's haze and smoke carry (the core's Shaft), facing the eye, narrow at the
		// lamp (its own mirror) and widening on the pencil's spread, strongest at the lamp and out to nothing past her.
		const double Full = B.Long * PastHer;
		const auto HalfWide = [&B, Full, U](double Along)
		{
			return FMath::Max(0.5 * B.MirrorM + Along * std::tan(B.Spread), 0.5 * LeastWide * Along / FMath::Max(Full, 1.0)) * U;
		};
		const double Abreast = FMath::Clamp(((EyeAt - From) | Way) / U, 0.0, Full);
		const double Outside = Smooth(FVector::Dist(EyeAt, From + Way * (Abreast * U)) / FMath::Max(HalfWide(Abreast), 1e-6), InsideAt, OutsideFrom);
		const double Shaft = B.Shaft * ShaftShare * B.Light * Night * Outside;
		// (what of it comes through the smoke that stands nearer to the eye: asked for at every few of its rings)
		Before.Between(Kitted(From), Kitted(From + Way * (Full * U)));
		const double LampComes = Before.Left(Kitted(From));
		if (Shaft > 0.01)
		{
			constexpr int32 Asked = Rings / SeaNight::VeilStep + 2;
			double Comes[Asked];
			for (int32 Each = 0; Each < Asked; ++Each)
			{
				Comes[Each] = Before.Left(Kitted(From + Way * (Full * SeaNight::RingAt(FMath::Min(Each * SeaNight::VeilStep, Rings)) * U)));
			}
			int32 Last[7] = { 0, 0, 0, 0, 0, 0, 0 };
			for (int32 Ring = 0; Ring <= Rings; ++Ring)
			{
				const double Along = Full * SeaNight::RingAt(Ring), Step = Full * (SeaNight::RingAt(FMath::Min(Ring + 1, Rings)) - SeaNight::RingAt(FMath::Max(Ring - 1, 0))) / (Ring > 0 && Ring < Rings ? 2.0 : 1.0);
				const FVector At = From + Way * (Along * U);
				const double Wide = HalfWide(Along);
				const FVector OffHer = FVector::CrossProduct(Way, (At - EyeAt).GetSafeNormal());
				const double Thin = FMath::Sqrt(FMath::Min(1.0, FullTo * U / FMath::Max(Wide, 1e-6)));
				const double Fades = (Along <= B.Long ? FMath::Lerp(AtLamp, AtShip, Along / FMath::Max(B.Long, 1.0))
													: FMath::Lerp(AtShip, 0.0, (Along - B.Long) / FMath::Max(Full - B.Long, 1.0)))
					* Smooth(OffHer.Size(), EndsAt * B.Spread, EndsFrom * B.Spread) * Thin * LensShare
					* SeaNight::ShaftLeft(Wide / U, FVector::Dist(At, EyeAt) / U, HalfAcross)
					* FMath::Lerp(Comes[Ring / SeaNight::VeilStep], Comes[Ring / SeaNight::VeilStep + 1], static_cast<double>(Ring % SeaNight::VeilStep) / SeaNight::VeilStep);
				const FVector Side = OffHer.GetSafeNormal();
				// (the haze it shines through: where it is wide, by its two sides too, or a patch ends in an upright line)
				// (nor a patch shorter, as the eye sees it, than the shaft is wide: along a beam that comes nearly at the eye
				// they stood close together as upright bars)
				const double Least = FMath::Max(Step, HazeSeen * Wide / U / FMath::Max(OffHer.Size(), 1e-3));
				const auto HazeOff = [&At, &Side, Wide, U, Now, Least](double Off)
				{
					const FVector There = At + Side * (Off * Wide);
					return SeaNight::HazeAt(SeaNight::P3(There.Y / U, There.X / U, There.Z / U), Now, Least);
				};
				const double Mid = Fades > 0.004 ? HazeOff(0.0) : 1.0;
				const bool bByItsSides = Fades > 0.004 && Wide > HazeSidesFrom * U;
				const double Hazes[2] = { bByItsSides ? HazeOff(-HazeSide) : Mid, bByItsSides ? HazeOff(HazeSide) : Mid };
				int32 Here[7];
				for (int32 A = 0; A < 7; ++A)
				{
					const double Haze = FMath::Lerp(Mid, Hazes[Across[A] < 0.0 ? 0 : 1], FMath::Min(1.0, FMath::Abs(Across[A]) / HazeSide));
					Here[A] = Parts[ShaftSection].Add(At + Side * (Across[A] * Wide), Ink(BeamInk, Shaft * Fades * Haze * Share[A]));
				}
				if (Ring > 0)
				{
					for (int32 A = 0; A + 1 < 7; ++A)
					{
						Parts[ShaftSection].Triangles.Append({ Last[A], Here[A], Here[A + 1], Last[A], Here[A + 1], Last[A + 1] });
					}
				}
				FMemory::Memcpy(Last, Here, sizeof(Here));
			}
		}
		// Its lamp as it is seen from off her beam: a white heart in a halo of its own light.
		const double Away = FVector::Dist(EyeAt, From);
		const FVector Toward = (EyeAt - From).GetSafeNormal();
		const FVector Right = FVector::CrossProduct(Toward, FVector::UpVector).GetSafeNormal(), Up = FVector::CrossProduct(Right, Toward).GetSafeNormal();
		const double Burns = B.Light * Night * LampComes; // (behind smoke it is as faint as its shaft)
		// (off the axis by its sine: behind the lamp there is no beam to look into)
		double Into = (Way | Toward) > 0.0 ? 1.0 - Smooth(FVector::CrossProduct(Way, Toward).Size(), DazzleFrom * B.Spread, DazzleTo * B.Spread) : 0.0;
		if (Into > 0.0)
		{
			Into *= Reckoned.InSight(B, SeaNight::P3(EyeAt.Y / U, EyeAt.X / U, EyeAt.Z / U)); // (a ship in between: no glare)
		}
		const double Nearer = Into * FMath::Min(BeforeHer * U, 0.5 * Away); // (as large to the eye as at the lamp)
		const double AsLarge = 1.0 - Nearer / FMath::Max(Away, 1.0);
		const double HaloWide = FMath::Max(FMath::Min(Halo * (1.0 + Dazzle * Into) * U, FMath::Max(Halo * (1.0 - Into) * U, MostHalo * Away)), LeastHalo * Away) * AsLarge;
		Parts[GlowSection].Disc(From + Toward * Nearer, Right * HaloWide, Up * HaloWide, Ink(BeamInk, HaloShare * Burns * FMath::Lerp(LensShare, 1.0, Into)));
		if (Into > 0.0)
		{
			for (const FGlare& G : Glares)
			{
				// (so faint that part of it is said in the ink: an alpha of 5 in 255 would step as it comes and goes)
				const double GlowWide = FMath::Min(G.Wide * U, G.Most * Away) * AsLarge;
				Parts[GlowSection].Disc(From + Toward * Nearer, Right * GlowWide, Up * GlowWide, Ink(BeamInk * 0.1f, 10.0 * G.Share * Burns * Into));
			}
		}
		Parts[GlowSection].Disc(From, Right * (Heart * U), Up * (Heart * U), Ink(HeartInk, Burns * LensShare));
		// Where its axis ends on the sea (a sweep, or a target lost): a pool on the water, the beam's own width there.
		if (B.Target < 0 && To.Z < 2.0 * U)
		{
			const double Pool = (0.5 * B.MirrorM + B.Long * std::tan(B.Spread)) * PoolOver * U;
			Parts[GlowSection].Disc(FVector(To.X, To.Y, 0.15 * U), FVector(Pool, 0.0, 0.0), FVector(0.0, Pool, 0.0), Ink(BeamInk, 0.45 * B.Light * Night * Before.Left(Kitted(To)) * LensShare));
		}
		++Lit;
	}
	for (int32 I = Lit; I < BeamLamps.Num(); ++I)
	{
		if (USpotLightComponent* L = BeamLamps[I].Get())
		{
			L->SetVisibility(false);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The star shells

void FSeaNight::LightStars(double Now)
{
	using namespace SeaNightParts;
	const double U = Room.UnitsPerMetre, Night = Reckoned.Glow();
	struct FBurning
	{
		FVector At;
		double Light = 0.0, T0 = 0.0;
	};
	TArray<FBurning> Burning;
	for (const SeaNight::Star& S : Reckoned.Stars())
	{
		const ConvoyLook::StarOut O = ConvoyLook::StarAt(S.In, Now);
		if (!O.bBurning || O.Light <= 0.0)
		{
			continue;
		}
		Burning.Add(FBurning{ World(O.Flare), O.Light, S.In.T0 });
	}
	// The flares: each as a glow at its own light (the convoy looks' own flare), and the newest few given a lamp.
	for (const FBurning& Each : Burning)
	{
		Before.Between(Kitted(Each.At), Kitted(Each.At));
		const double Wide = 1.4 * U; // [EST] (the flare and its parachute, drawn as the convoy's own are)
		Parts[GlowSection].Disc(Each.At, FVector(Wide, 0.0, 0.0), FVector(0.0, Wide, 0.0), Ink(StarInk, Each.Light * Night * Before.Left(Kitted(Each.At))));
	}
	Burning.Sort([](const FBurning& A, const FBurning& B) { return A.T0 > B.T0; });
	const int32 Lamps = FMath::Min(Burning.Num(), MostStarLamps);
	for (int32 I = 0; I < Lamps; ++I)
	{
		if (UPointLightComponent* Lamp = StarLamp(I))
		{
			Lamp->SetWorldLocation(Burning[I].At);
			Lamp->SetLightColor(StarInk);
			Lamp->SetAttenuationRadius(static_cast<float>(StarReach * U));
			Lamp->SetIntensity(static_cast<float>(Burning[I].Light * StarCandela * LensShare * FMath::Square(U / 100.0)));
			Lamp->SetVisibility(true);
		}
	}
	for (int32 I = Lamps; I < StarLamps.Num(); ++I)
	{
		if (UPointLightComponent* L = StarLamps[I].Get())
		{
			L->SetVisibility(false);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// What is made, and only once there is something to draw

UProceduralMeshComponent* FSeaNight::Mesh()
{
	if (UProceduralMeshComponent* Made = Laid.Get())
	{
		return Made;
	}
	USceneComponent* Parent = Room.Root;
	AActor* Owner = Room.Owner;
	if (!Owner || !Parent || bBegun)
	{
		return nullptr;
	}
	bBegun = true;
	// One mesh in world places (it takes no turn or scale from its parent), never in shadow or collision, as the convoy
	// looks' is.
	UProceduralMeshComponent* Made = NewObject<UProceduralMeshComponent>(Owner, MakeUniqueObjectName(Owner, UProceduralMeshComponent::StaticClass(), TEXT("SeaNight")));
	Made->bUseAsyncCooking = false;
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCastShadow(false);
	Made->SetupAttachment(Parent);
	Made->SetUsingAbsoluteLocation(true);
	Made->SetUsingAbsoluteRotation(true);
	Made->SetUsingAbsoluteScale(true);
	Made->RegisterComponent();
	Made->SetWorldTransform(FTransform::Identity);
	Made->SetTranslucentSortPriority(3); // (over the sea, the hulls and their smoke, as the campaign map's beams are)
	Laid = Made;
	// The shafts: the campaign map's own searchlight paint (M_Beam: added light, unlit, two-sided, drawn after the lens's
	// blur, so a beam from close by is not smeared with the ground). The hearts, pools and flares: M_Glow, in the
	// ordinary translucent pass, as the convoy's flares are.
	if (UMaterialInterface* Beam = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Beam.M_Beam")))
	{
		UMaterialInstanceDynamic* Shaft = UMaterialInstanceDynamic::Create(Beam, Made);
		Shaft->SetScalarParameterValue(TEXT("Strength"), SeaNightParts::ShaftGlow);
		Made->SetMaterial(ShaftSection, Shaft);
	}
	else
	{
		UE_LOG(LogTheater, Warning, TEXT("Sea night fighting: M_Beam is missing (run Tools/build_content.sh): a searchlight lights its target, with no shaft shown."));
	}
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_Glow.M_Glow")))
	{
		UMaterialInstanceDynamic* Lit = UMaterialInstanceDynamic::Create(Glow, Made);
		Lit->SetScalarParameterValue(TEXT("Strength"), SeaNightParts::StarGlow);
		Made->SetMaterial(GlowSection, Lit);
	}
	else
	{
		UE_LOG(LogTheater, Warning, TEXT("Sea night fighting: M_Glow is missing (run Tools/build_content.sh): a star shell shows its lamp, no flare."));
	}
	return Made;
}

USpotLightComponent* FSeaNight::BeamLamp(int32 Which)
{
	if (Which < BeamLamps.Num())
	{
		return BeamLamps[Which].Get();
	}
	USceneComponent* Parent = Room.Root;
	AActor* Owner = Room.Owner;
	if (!Owner || !Parent || Which >= MostBeamLamps)
	{
		return nullptr;
	}
	// (made as the kit makes its flashes' lamps: shadowless, by candelas, falling off as the square)
	USpotLightComponent* Lamp = NewObject<USpotLightComponent>(Owner);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetupAttachment(Parent);
	Lamp->SetUsingAbsoluteLocation(true);
	Lamp->SetUsingAbsoluteRotation(true);
	Lamp->SetCastShadows(false);
	Lamp->IntensityUnits = ELightUnits::Candelas;
	Lamp->bUseInverseSquaredFalloff = true;
	Lamp->SetSpecularScale(0.5f);
	Lamp->SetIntensity(0.0f);
	Lamp->RegisterComponent();
	BeamLamps.Add(Lamp);
	return Lamp;
}

UPointLightComponent* FSeaNight::StarLamp(int32 Which)
{
	if (Which < StarLamps.Num())
	{
		return StarLamps[Which].Get();
	}
	USceneComponent* Parent = Room.Root;
	AActor* Owner = Room.Owner;
	if (!Owner || !Parent || Which >= MostStarLamps)
	{
		return nullptr;
	}
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(Owner);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetupAttachment(Parent);
	Lamp->SetUsingAbsoluteLocation(true);
	Lamp->SetCastShadows(false);
	Lamp->IntensityUnits = ELightUnits::Candelas;
	Lamp->bUseInverseSquaredFalloff = true;
	Lamp->SetSpecularScale(0.5f);
	Lamp->SetIntensity(0.0f);
	Lamp->RegisterComponent();
	StarLamps.Add(Lamp);
	return Lamp;
}
