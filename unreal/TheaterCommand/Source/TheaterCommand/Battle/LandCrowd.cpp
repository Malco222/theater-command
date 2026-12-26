#include "Battle/LandCrowd.h"

#include "Async/Async.h"
#include "Battle/FarShade.h"
#include "Battle/LandArmourSkin.h"
#include "Campaign/TheaterSpeed.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"
#include "Look/WholeLook.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "StaticMeshAttributes.h"
#include "TheaterCommand.h"
#include "UObject/UObjectGlobals.h"

#include <cmath>
#include <initializer_list>
#include <string>

namespace LandCrowdParts
{
	/**
	 * A far piece (LandKit::FarPiece::Merged: model axes, metres from its anchor's pivot; x forward, y right, z up, as
	 * Unreal's own) as a mesh of its own on Ink, for instancing: points and normals as LandBattle's FromBody gives the
	 * near meshes theirs, colours as the same sRGB bytes (see LandParts::ThingMesh: handed over linear, kept as these
	 * bytes), and each point's soot weight in the first texture coordinate's U (M_LandSteel reads it). With BurntWhole
	 * given (the burnt coat, release 2: her model's one burnt colour, for a point with none of its own), the colour each
	 * point burns to goes with it, in the same sRGB: its red in the first coordinate's V, its green and blue in a second
	 * coordinate (M_LandSteel reads them where its "BurntByPoint" is 1). Each triangle's
	 * last two corners swapped, as FromBody's: the model files wind their faces the other way round to the engine's
	 * front (LandBattle.cpp, LandParts::KitFront; drawn as they stood, every far vehicle was inside out). A triangle that
	 * repeats a corner is left out (it draws nothing). Null where there is nothing to draw.
	 * With Worn given (the row "farworn": the piece on M_LandFarArmour) the colours are Worn's, and its four pairs a point
	 * go in the third to the sixth coordinate.
	 */
	struct FWornPiece
	{
		LandArmour::Points Places;
		std::vector<uint8_t> Colours;
		/** Whether it tells of every point of the piece. */
		bool Fits(const LandKit::Mesh& M) const
		{
			bool bFits = Colours.size() == M.Colours.size();
			for (const std::vector<float>& Pair : Places.Pair)
			{
				bFits = bFits && Pair.size() == M.Count() * 2;
			}
			return bFits;
		}
	};
	static UStaticMesh* PieceMesh(UObject* Owner, const LandKit::Mesh& M, UMaterialInterface* Ink, double U, const uint8_t* BurntWhole = nullptr, const FWornPiece* Worn = nullptr)
	{
		const int32 Count = static_cast<int32>(M.Count());
		if (!Owner || !Ink || Count <= 0 || M.Triangles.empty() || M.Points.size() != static_cast<size_t>(Count) * 3
			|| M.Normals.size() != M.Points.size() || M.Colours.size() != static_cast<size_t>(Count) * 4 || (Worn && !Worn->Fits(M)))
		{
			return nullptr;
		}
		FMeshDescription D;
		FStaticMeshAttributes Attributes(D);
		Attributes.Register();
		auto Positions = Attributes.GetVertexPositions();
		auto Normals = Attributes.GetVertexInstanceNormals();
		auto Tangents = Attributes.GetVertexInstanceTangents();
		auto Signs = Attributes.GetVertexInstanceBinormalSigns();
		auto Colours = Attributes.GetVertexInstanceColors();
		auto Uvs = Attributes.GetVertexInstanceUVs();
		Uvs.SetNumChannels(Worn ? 6 : BurntWhole ? 2 : 1);
		const std::vector<uint8_t>& Paint = Worn ? Worn->Colours : M.Colours;
		const FPolygonGroupID Group = D.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Ink");
		D.ReserveNewVertices(Count);
		D.ReserveNewVertexInstances(Count);
		D.ReserveNewTriangles(static_cast<int32>(M.Triangles.size() / 3));
		TArray<FVertexInstanceID> Corners;
		Corners.SetNum(Count);
		for (int32 I = 0; I < Count; ++I)
		{
			const size_t K = static_cast<size_t>(I);
			const FVertexID Vertex = D.CreateVertex();
			Positions[Vertex] = FVector3f(static_cast<float>(M.Points[K * 3] * U), static_cast<float>(M.Points[K * 3 + 1] * U), static_cast<float>(M.Points[K * 3 + 2] * U));
			const FVertexInstanceID Corner = D.CreateVertexInstance(Vertex);
			const FVector3f Normal = FVector3f(M.Normals[K * 3], M.Normals[K * 3 + 1], M.Normals[K * 3 + 2]).GetSafeNormal(1e-6f, FVector3f::UpVector);
			Normals[Corner] = Normal;
			// (no normal map: any tangent across the normal will do)
			const FVector3f Across = FMath::Abs(Normal.Z) < 0.9f ? FVector3f::UpVector : FVector3f::ForwardVector;
			Tangents[Corner] = FVector3f::CrossProduct(Across, Normal).GetSafeNormal(1e-6f, FVector3f::ForwardVector);
			Signs[Corner] = 1.0f;
			Colours[Corner] = FVector4f(FLinearColor(FColor(Paint[K * 4], Paint[K * 4 + 1], Paint[K * 4 + 2], Paint[K * 4 + 3])));
			const float Soot = K < M.Soot.size() ? M.Soot[K] : 0.0f;
			if (BurntWhole)
			{
				const uint8_t* Own = M.BurntOf(K, BurntWhole);
				Uvs.Set(Corner, 0, FVector2f(Soot, Own[0] / 255.0f));
				Uvs.Set(Corner, 1, FVector2f(Own[1] / 255.0f, Own[2] / 255.0f));
			}
			else
			{
				Uvs.Set(Corner, 0, FVector2f(Soot, 0.0f));
			}
			for (int32 Pair = 0; Worn && Pair < 4; ++Pair)
			{
				const std::vector<float>& Two = Worn->Places.Pair[Pair];
				Uvs.Set(Corner, 2 + Pair, FVector2f(Two[K * 2], Two[K * 2 + 1]));
			}
			Corners[I] = Corner;
		}
		int32 Made = 0;
		for (size_t K = 0; K + 2 < M.Triangles.size(); K += 3)
		{
			const uint32_t A = M.Triangles[K], B = M.Triangles[K + 1], C = M.Triangles[K + 2];
			if (A >= static_cast<uint32_t>(Count) || B >= static_cast<uint32_t>(Count) || C >= static_cast<uint32_t>(Count))
			{
				return nullptr;
			}
			if (A == B || B == C || A == C)
			{
				continue;
			}
			const FVertexInstanceID Three[3] = { Corners[static_cast<int32>(A)], Corners[static_cast<int32>(C)], Corners[static_cast<int32>(B)] };
			D.CreateTriangle(Group, TArrayView<const FVertexInstanceID>(Three, 3));
			++Made;
		}
		if (Made == 0)
		{
			return nullptr;
		}
		// (by number: a model's name may hold what an object's name may not)
		UStaticMesh* Mesh = NewObject<UStaticMesh>(Owner, MakeUniqueObjectName(Owner, UStaticMesh::StaticClass(), FName(TEXT("LandCrowdMesh"))));
		Mesh->GetStaticMaterials().Add(FStaticMaterial(Ink, TEXT("Ink")));
		TArray<const FMeshDescription*> Levels;
		Levels.Add(&D);
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bMarkPackageDirty = false;
		Params.bBuildSimpleCollision = false;
		Params.bCommitMeshDescription = false;
		Params.bFastBuild = true;
		Mesh->BuildFromMeshDescriptions(Levels, Params);
		return Mesh;
	}

	/** Whether some of a vehicle is in the picture now (TK3): her middle, the four corners of her footprint and her nose
	 * and tail, a little high, with a margin (as the men's skins are; LandEye::InPicture); or she is close by. */
	static bool InSight(const LandKit::Vehicle& V, const LandEye::Pose& Pose, const LandPlay::Vec& EyeAt, double Aspect)
	{
		const LandKit::Model& M = V.Look();
		const LandPlay::Vec Middle(V.Root.At.X, V.Root.At.Y, V.Root.At.Z);
		// (close by, some of her is in the picture whichever way the lens looks, and a lens beside her sees her flank
		// though every one of these points is behind it)
		if ((Middle - EyeAt).Length() < 0.5 * FMath::Max(M.Long, M.Wide) + 6.0)
		{
			return true;
		}
		auto Seen = [&Pose, Aspect](const LandKit::V3& At, double Up)
		{
			return LandEye::InPicture(Pose, LandPlay::Vec(At.X, At.Y, At.Z + Up), 1.15, Aspect);
		};
		if (Seen(V.Root.At, 1.2))
		{
			return true;
		}
		for (const LandKit::V3& Corner : M.Foot)
		{
			if (Seen(V.Root.Point(Corner), 0.4))
			{
				return true;
			}
		}
		return Seen(V.Root.Point(LandKit::V3(0.5 * M.Long, 0.0, 0.0)), 0.8) || Seen(V.Root.Point(LandKit::V3(-0.5 * M.Long, 0.0, 0.0)), 0.8);
	}

	/**
	 * The general's view's stick (a box a metre each way about its middle, x along the barrel) as a far mesh: Colour its
	 * paint (sRGB bytes, not painted metal: no chips), every point burnt with her (soot weight 1). Each face is laid both
	 * ways round, so it shows whichever way the engine takes a triangle's front (a closed box: the far side's are hidden).
	 */
	static void StickBox(const uint8_t Colour[4], LandKit::Mesh& M)
	{
		M = LandKit::Mesh();
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				const uint32_t First = static_cast<uint32_t>(M.Soot.size());
				const int32 A = (Axis + 1) % 3, B = (Axis + 2) % 3;
				const float Corners[4][2] = { { -0.5f, -0.5f }, { 0.5f, -0.5f }, { 0.5f, 0.5f }, { -0.5f, 0.5f } };
				for (const float* Corner : Corners)
				{
					float Point[3] = { 0.0f, 0.0f, 0.0f }, Normal[3] = { 0.0f, 0.0f, 0.0f };
					Point[Axis] = 0.5f * static_cast<float>(Side);
					Point[A] = Corner[0];
					Point[B] = Corner[1];
					Normal[Axis] = static_cast<float>(Side);
					M.Points.insert(M.Points.end(), Point, Point + 3);
					M.Normals.insert(M.Normals.end(), Normal, Normal + 3);
					M.Colours.insert(M.Colours.end(), Colour, Colour + 4);
					M.Soot.push_back(1.0f);
				}
				const uint32_t Faces[12] = { First, First + 1, First + 2, First, First + 2, First + 3, First, First + 2, First + 1, First, First + 3, First + 2 };
				M.Triangles.insert(M.Triangles.end(), Faces, Faces + 12);
			}
		}
	}

	/** A command line's comma list of numbers ("-Name=a,b,c"): as many as it gives, into Into in order (the rest kept). */
	static void Numbers(const TCHAR* Name, std::initializer_list<double*> Into)
	{
		FString Text;
		if (!FParse::Value(FCommandLine::Get(), Name, Text, false))
		{
			return;
		}
		TArray<FString> Parts;
		Text.ParseIntoArray(Parts, TEXT(","), true);
		int32 K = 0;
		for (double* To : Into)
		{
			if (K < Parts.Num() && Parts[K].IsNumeric())
			{
				*To = FCString::Atod(*Parts[K]);
			}
			++K;
		}
	}

	/** The picture's shape (wide for 1 high), as DrawMen reads it. */
	static double PictureAspect()
	{
		double Aspect = 16.0 / 9.0;
		if (GEngine && GEngine->GameViewport)
		{
			FVector2D Size;
			GEngine->GameViewport->GetViewportSize(Size);
			Aspect = Size.Y > 0.0 ? Size.X / Size.Y : Aspect;
		}
		return Aspect;
	}
}

FLandCrowd::FLandCrowd(AActor* InOwner, USceneComponent* InParent, UMaterialInterface* InSteel, double InUnitsPerMetre, WorldFn InWorld,
	TArray<TObjectPtr<UObject>>& InKeep)
	: Owner(InOwner), Parent(InParent), Steel(InSteel), U(InUnitsPerMetre), World(MoveTemp(InWorld)), Keep(&InKeep)
{
	bOff = FParse::Param(FCommandLine::Get(), TEXT("TheaterLandNoCrowd"));
	bLinksAlways = FParse::Param(FCommandLine::Get(), TEXT("TheaterLandLinksAlways"));
	bPrev = !FParse::Param(FCommandLine::Get(), TEXT("TheaterLandCrowdNoPrev"));
	OneAt.SetNum(1);
	OneBefore.SetNum(1);
	// (the general's view: the floor, the barrel's least width, the pieces' ink while it is up)
	LandCrowdParts::Numbers(TEXT("TheaterLandGeneralTankPx="), { &FloorLong, &FloorWide, &FloorMost });
	FloorLong = FMath::Clamp(FloorLong, 0.0, 200.0);
	FloorWide = FMath::Clamp(FloorWide, 0.0, 200.0);
	FloorMost = FMath::Clamp(FloorMost, 1.0, 4.0);
	LandCrowdParts::Numbers(TEXT("TheaterLandGeneralBarrelPx="), { &BarrelPx });
	BarrelPx = FMath::Clamp(BarrelPx, 0.0, 10.0);
	{
		double Specular = HighSpecular, Roughness = HighRoughness, R = 1.0, G = 1.0, B = 1.0;
		LandCrowdParts::Numbers(TEXT("TheaterLandGeneralTankInk="), { &Specular, &Roughness, &R, &G, &B });
		HighSpecular = static_cast<float>(FMath::Clamp(Specular, 0.0, 1.0));
		HighRoughness = static_cast<float>(FMath::Clamp(Roughness, 0.0, 1.0));
		HighTint = FLinearColor(static_cast<float>(FMath::Clamp(R, 0.0, 2.0)), static_cast<float>(FMath::Clamp(G, 0.0, 2.0)), static_cast<float>(FMath::Clamp(B, 0.0, 2.0)), 1.0f);
	}
	UE_LOG(LogTheater, Display, TEXT("Land battle: far tanks, guns and lorries %s (TK1)%s; track links posed %s (TK3)."),
		bOff ? TEXT("each by its own meshes (-TheaterLandNoCrowd)") : TEXT("as instances of their models' far pieces past 140 m"),
		bOff ? TEXT("") : bPrev ? TEXT(", each with her place a frame before (her motion vector)") : TEXT(", drawn as still when they move (-TheaterLandCrowdNoPrev)"),
		bLinksAlways ? TEXT("on every near moving tank (-TheaterLandLinksAlways)") : TEXT("only while she is in the picture"));
	UE_LOG(LogTheater, Display, TEXT("Land battle: in the general's view a far vehicle stands no smaller than %.0f by %.0f lines (grown at most %.2f times), her barrel %s, her far ink specular %.2f, roughness %.2f, tint %.2f,%.2f,%.2f."),
		FloorLong, FloorWide, FloorMost, BarrelPx > 0.0 ? *FString::Printf(TEXT("at least %.1f lines wide"), BarrelPx) : TEXT("as it is (no stick)"),
		HighSpecular, HighRoughness, HighTint.R, HighTint.G, HighTint.B);
	// (tc.Speed.FarShade while the world is paused: see HeldTick)
	HeldClock = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FLandCrowd::HeldTick), 0.0f);
}

FLandCrowd::~FLandCrowd()
{
	FTSTicker::GetCoreTicker().RemoveTicker(HeldClock);
}

UMaterialInterface* FLandCrowd::InkFor(const LandKit::Model& Model, FKind& Kind)
{
	UMaterialInterface* Plain = Steel.Get();
	AActor* Scene = Owner.Get();
	if (!bSootLooked)
	{
		bSootLooked = true;
		SootParent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_LandSteel.M_LandSteel"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!SootParent.IsValid())
		{
			UE_LOG(LogTheater, Warning, TEXT("Land battle: /Game/Campaign/Materials/M_LandSteel is missing (run Tools/build_content.sh): far tanks, guns and lorries are drawn on the steel's own ink, and a far wreck shows her paint unburnt."));
		}
		else
		{
			Keep->AddUnique(SootParent.Get()); // (looked for once a battle, and kinds that come later are inked on it too)
		}
	}
	UMaterialInterface* Sooty = SootParent.Get();
	// (release 2, the whole picture's worn paint, tc.Look.Worn: while the battle wears its paint the far pieces are inked
	// on M_LandWorn, which has this soot too, so the paint does not change at the hand-over. Look/WholeLook.h)
	if (UMaterialInterface* Worn = WholeLook::FarParent())
	{
		Sooty = Worn;
	}
	if (!Sooty || !Scene)
	{
		return Plain;
	}
	// (the near meshes' settings, Roughness, Specular, Grain, Tooth, TopLight, as LoadInks gave them; and her model's
	// burnt colour, the bytes FromBody takes the near meshes' colours toward)
	UMaterialInstanceDynamic* Ink = UMaterialInstanceDynamic::Create(Sooty, Scene);
	if (!Ink)
	{
		return Plain;
	}
	if (UMaterialInstance* From = Cast<UMaterialInstance>(Plain))
	{
		Ink->CopyParameterOverrides(From);
	}
	Ink->SetVectorParameterValue(TEXT("BurntColour"), FLinearColor(Model.BurntColour[0] / 255.0f, Model.BurntColour[1] / 255.0f, Model.BurntColour[2] / 255.0f, 1.0f));
	WholeLook::WearFar(Ink, Kind.Name); // (release 2, tc.Look.Worn: nothing on M_LandSteel)
	// (the burnt coat, release 2: each point's own burnt colour, carried in her far meshes' texture coordinates; an
	// M_LandSteel built before it has no such number and keeps the one colour)
	Ink->SetScalarParameterValue(TEXT("BurntByPoint"), Model.bBurntCoat ? 1.0f : 0.0f);
	if (Model.bSkin)
	{
		// (release 2, "armourskin": the flat, dirty skin her near mesh wears, whose mean her far points carry)
		Ink->SetScalarParameterValue(TEXT("Roughness"), 0.86f);
		Ink->SetScalarParameterValue(TEXT("Specular"), 0.3f);
	}
	Keep->Add(Ink);
	// (its own settings, given back when the general's view is put away)
	Kind.Ink = Ink;
	Kind.Specular = Ink->K2_GetScalarParameterValue(TEXT("Specular"));
	Kind.Roughness = Ink->K2_GetScalarParameterValue(TEXT("Roughness"));
	Kind.Tint = Ink->K2_GetVectorParameterValue(TEXT("Tint"));
	return Ink;
}

void FLandCrowd::InkHigh(FKind& Kind, bool bOn) const
{
	if (UMaterialInstanceDynamic* Worn = Kind.Worn.Get())
	{
		// (the most her worn paint may shine, and the least it may be rough)
		Worn->SetScalarParameterValue(TEXT("Specular"), bOn ? HighSpecular : 1.0f);
		Worn->SetScalarParameterValue(TEXT("Roughness"), bOn ? HighRoughness : 0.0f);
		Worn->SetVectorParameterValue(TEXT("Tint"), bOn ? HighTint : FLinearColor::White);
	}
	UMaterialInstanceDynamic* Ink = Kind.Ink.Get();
	if (!Ink)
	{
		// (the steel's own ink, shared with the near meshes: never changed here)
		return;
	}
	Ink->SetScalarParameterValue(TEXT("Specular"), bOn ? HighSpecular : Kind.Specular);
	Ink->SetScalarParameterValue(TEXT("Roughness"), bOn ? HighRoughness : Kind.Roughness);
	Ink->SetVectorParameterValue(TEXT("Tint"), bOn ? HighTint * Kind.Tint : Kind.Tint);
}

void FLandCrowd::MakeStick(FKind& Kind, UMaterialInterface* Ink)
{
	const LandKit::Model& Model = *Kind.Model;
	AActor* Scene = Owner.Get();
	USceneComponent* On = Parent.Get();
	if (!Scene || !On || !Ink || BarrelPx <= 0.0 || Model.Gun < 0)
	{
		return;
	}
	// Her gun's body (the body drawn for her gun control's part), and her barrel's paint: the mean of that body's far
	// colours (its near ones where it has no far), a shade darker, as a barrel reads seen from above against the ground.
	int32 GunBody = -1;
	for (size_t B = 0; B < Model.Bodies.size() && GunBody < 0; ++B)
	{
		GunBody = Model.Bodies[B].Part == Model.Gun ? static_cast<int32>(B) : -1;
	}
	static const std::string Muzzle("muzzle");
	if (GunBody < 0 || Model.SocketIndex(Muzzle) < 0)
	{
		return;
	}
	const LandKit::Body& Gun = Model.Bodies[static_cast<size_t>(GunBody)];
	const LandKit::Mesh& Paint = Gun.Far.Count() > 0 ? Gun.Far : Gun.Near;
	double Sum[3] = { 0.0, 0.0, 0.0 };
	const size_t Count = Paint.Colours.size() / 4;
	for (size_t I = 0; I < Count; ++I)
	{
		for (int32 C = 0; C < 3; ++C)
		{
			Sum[C] += Paint.Colours[I * 4 + static_cast<size_t>(C)];
		}
	}
	uint8_t Colour[4] = { 70, 72, 60, 255 };
	for (int32 C = 0; C < 3 && Count > 0; ++C)
	{
		Colour[C] = static_cast<uint8_t>(FMath::Clamp(0.85 * Sum[C] / static_cast<double>(Count), 0.0, 255.0));
	}
	LandKit::Mesh Box;
	LandCrowdParts::StickBox(Colour, Box);
	UStaticMesh* Mesh = LandCrowdParts::PieceMesh(Scene, Box, Ink, U, Model.bBurntCoat ? Model.BurntColour : nullptr);
	if (!Mesh)
	{
		return;
	}
	Keep->Add(Mesh);
	UInstancedStaticMeshComponent* Copies = NewObject<UInstancedStaticMeshComponent>(Scene,
		MakeUniqueObjectName(Scene, UInstancedStaticMeshComponent::StaticClass(), FName(TEXT("LandCrowdStick"))));
	Copies->SetupAttachment(On);
	Copies->SetStaticMesh(Mesh);
	Copies->SetMaterial(0, Ink);
	Copies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copies->SetCanEverAffectNavigation(false);
	// (a line wide at most: its shadow would be a barrel's many times over)
	Copies->SetCastShadow(false);
	Copies->SetNumCustomDataFloats(1);
	Copies->SetRemoveSwap();
	if (bPrev)
	{
		Copies->SetMobility(EComponentMobility::Movable);
		Copies->SetHasPerInstancePrevTransforms(true);
	}
	Copies->SetVisibility(false);
	Copies->RegisterComponent();
	Keep->Add(Copies);
	Kind.Copies[Stick] = Copies;
	Kind.GunBody = GunBody;
}

int32 FLandCrowd::KindFor(const LandKit::Model& Model, UMaterialInstanceDynamic* Worn)
{
	const FString Name(UTF8_TO_TCHAR(Model.Name.c_str()));
	const FString Nation(UTF8_TO_TCHAR(Model.Dressed.Nation.c_str()));
	for (size_t K = 0; K < Kinds.size(); ++K)
	{
		if (Kinds[K].Model == &Model && Kinds[K].Name == Name && Kinds[K].Nation == Nation)
		{
			return Kinds[K].bMade ? static_cast<int32>(K) : -1;
		}
	}
	Kinds.emplace_back();
	const int32 Index = static_cast<int32>(Kinds.size()) - 1;
	FKind& Kind = Kinds.back();
	Kind.Model = &Model;
	Kind.Name = Name;
	Kind.Nation = Nation;
	// (a gun lays her barrel high and swings her trails for the tow, and is then drawn by her own far meshes: she keeps
	// them)
	Kind.bKeepsFar = Model.Kind == "gun";
	const double Took = FPlatformTime::Seconds();
	// (the scene's own rule for a body it hides while she stands, ALandBattle::MakeBodies' bWhileManned: a German roof
	// gun's cradle, drawn only while her commander mans it, is kept out of the pieces; the ground scene's merge)
	std::vector<uint8_t> KeepOut(Model.Bodies.size(), 0);
	for (size_t B = 0; B < Model.Bodies.size(); ++B)
	{
		KeepOut[B] = LandKit::ShownWhileManned(Model, Model.Bodies[B]);
	}
	LandKit::SplitFar(Model, Kind.Split, &KeepOut);
	AActor* Scene = Owner.Get();
	USceneComponent* On = Parent.Get();
	UMaterialInterface* Ink = InkFor(Model, Kind);
	if (!Scene || !On || !Ink || Kind.Split.Empty())
	{
		return -1;
	}
	// (the row "farworn": what the worn far ink is told a point; all of her pieces on it, or none)
	LandCrowdParts::FWornPiece WornPieces[Stick];
	for (int32 Piece = 0; Piece < Stick && Worn; ++Piece)
	{
		const LandKit::FarPiece& Of = SplitPiece(Kind.Split, Piece);
		if (Of.Empty())
		{
			continue;
		}
		// (the lid-up copy is its piece again, point for point: only where they stand differs)
		LandArmour::PointsOf(Model, Kind.Split, Piece == LidUp && Kind.Split.OpenOf >= 0 ? Kind.Split.Pieces[Kind.Split.OpenOf] : Of, WornPieces[Piece].Places, WornPieces[Piece].Colours);
		if (!WornPieces[Piece].Fits(Of.Merged))
		{
			UE_LOG(LogTheater, Warning, TEXT("Land battle: the worn far paint of %s (%s) does not fit her pieces: she is drawn plain past the hand-over."), *Name, *Nation);
			Worn = nullptr;
		}
	}
	Kind.Worn = Worn;
	UMaterialInterface* PieceInk = Worn ? Worn : Ink;
	for (int32 Piece = 0; Piece < Stick; ++Piece)
	{
		const LandKit::FarPiece& Of = SplitPiece(Kind.Split, Piece);
		if (Of.Empty())
		{
			continue;
		}
		UStaticMesh* Mesh = Of.Anchor >= 0 ? LandCrowdParts::PieceMesh(Scene, Of.Merged, PieceInk, U, Model.bBurntCoat ? Model.BurntColour : nullptr, Worn ? &WornPieces[Piece] : nullptr) : nullptr;
		if (!Mesh && Piece == LidUp)
		{
			// (the lid-up copy only shows the lid up: without it she shows it shut, as before)
			UE_LOG(LogTheater, Warning, TEXT("Land battle: the lid-up far piece of %s (%s) could not be made: her lid shows shut past the hand-over."), *Name, *Nation);
			continue;
		}
		if (!Mesh)
		{
			// (all or nothing: a piece missing would leave her bodies in it undrawn past the hand-over)
			UE_LOG(LogTheater, Warning, TEXT("Land battle: the far pieces of %s (%s) could not be made: drawn by their own meshes."), *Name, *Nation);
			return -1;
		}
		Keep->Add(Mesh);
		UInstancedStaticMeshComponent* Copies = NewObject<UInstancedStaticMeshComponent>(Scene,
			MakeUniqueObjectName(Scene, UInstancedStaticMeshComponent::StaticClass(), FName(TEXT("LandCrowd"))));
		Copies->SetupAttachment(On);
		Copies->SetStaticMesh(Mesh);
		Copies->SetMaterial(0, PieceInk);
		Copies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copies->SetCanEverAffectNavigation(false);
		Copies->SetCastShadow(true);
		Copies->SetNumCustomDataFloats(Worn ? 2 : 1);
		// (places removed off the end only, as LandVat's: swap-removal keeps its arrays from shrinking and growing again)
		Copies->SetRemoveSwap();
		if (bPrev)
		{
			// (each instance's place a frame before kept, for a far vehicle's motion vector: set before the component is
			// registered, as its draw is made then; never on a static component, which the engine forbids. LandVat's)
			Copies->SetMobility(EComponentMobility::Movable);
			Copies->SetHasPerInstancePrevTransforms(true);
		}
		// (hidden until one of its vehicles is far)
		Copies->SetVisibility(false);
		Copies->RegisterComponent();
		Keep->Add(Copies);
		Kind.Copies[Piece] = Copies;
	}
	// (the general's view's stick over her barrel: none where she has no gun or muzzle, or it could not be made)
	MakeStick(Kind, Ink);
	if (bInkHigh)
	{
		InkHigh(Kind, true);
	}
	Kind.bMade = true;
	UE_LOG(LogTheater, Display, TEXT("Land battle: %s (%s) far as %d instanced pieces (hull %d triangles, turret %d)%s%s, made in %.1f ms (TK1)."), *Name, *Nation,
		Kind.Split.Count(), static_cast<int32>(Kind.Split.Pieces[0].Merged.Triangles.size() / 3), static_cast<int32>(Kind.Split.Pieces[1].Merged.Triangles.size() / 3),
		Kind.Copies[LidUp].IsValid() ? (Kind.Split.OpenOf == LandKit::FarSplit::HullPiece ? TEXT(" and her hull with the commander's lid up") : TEXT(" and her turret with the commander's lid up")) : TEXT(""),
		Worn ? TEXT(", in her own worn paint (farworn)") : TEXT(""),
		(FPlatformTime::Seconds() - Took) * 1000.0);
	return Index;
}

void FLandCrowd::SetPlace(UInstancedStaticMeshComponent* Copies, int32 Slot, const FVector& At, const FQuat& Q, const FVector& S, const FVector& Before,
	const FQuat& BeforeQ, const FVector& BeforeS)
{
	if (!bPrev)
	{
		Copies->UpdateInstanceTransform(Slot, FTransform(Q, At, S), true, false, true);
		return;
	}
	// (the engine's batch update is the one that takes the place a frame before, by the instance's place in the
	// component; both put in the component's own frame here, from the world's this crowd keeps, so the place a frame
	// before is never left to the engine to turn; sent with the rest at the end of Draw. LandVat's SetPlace)
	const FTransform& Home = Copies->GetComponentTransform();
	OneAt[0] = FTransform(Q, At, S).GetRelativeTransform(Home);
	OneBefore[0] = FTransform(BeforeQ, Before, BeforeS).GetRelativeTransform(Home);
	Copies->BatchUpdateInstancesTransforms(Slot, OneAt, OneBefore, false, false, false);
}

void FLandCrowd::TellInstance(const FKind& Kind, UInstancedStaticMeshComponent* Copies, int32 Piece, int32 Slot, int32 Vehicle, float Soot)
{
	Copies->SetCustomDataValue(Slot, 0, FMath::Max(Soot, 0.0f), false);
	if (Piece != Stick && Kind.Worn.IsValid())
	{
		Copies->SetCustomDataValue(Slot, 1, static_cast<float>(Vehicle), false);
	}
}

void FLandCrowd::Put(int32 Vehicle, FOne& One, int32 Piece, const FVector& At, const FQuat& Q, const FVector& S, const FVector& Before, const FQuat& BeforeQ,
	const FVector& BeforeS)
{
	FKind& Kind = Kinds[static_cast<size_t>(One.Kind)];
	UInstancedStaticMeshComponent* Copies = Kind.Copies[Piece].Get();
	if (!Copies || One.Slot[Piece] >= 0)
	{
		return;
	}
	// (her place a frame before, where her anchor was drawn by her own meshes or the other piece: a move only if it is
	// one, as Draw counts a move)
	const bool bMoving = bPrev && (!Before.Equals(At, 0.5) || !BeforeQ.Equals(Q, 1e-5) || !BeforeS.Equals(S, 0.004));
	const FVector& From = bMoving ? Before : At;
	const FQuat& FromQ = bMoving ? BeforeQ : Q;
	const FVector& FromS = bMoving ? BeforeS : S;
	// (the place after the piece's last vehicle: one left over from a vehicle given back this frame, before Draw removes
	// it at its end, or one added)
	const int32 Slot = Kind.Holder[Piece].Add(Vehicle);
	if (Slot < Copies->GetInstanceCount())
	{
		// (its place a frame before was the given-back vehicle's: set here too, to hers)
		SetPlace(Copies, Slot, At, Q, S, From, FromQ, FromS);
	}
	else
	{
		// (a place added: the engine gives it its place now as its place a frame before; hers sent after, if she moved)
		const int32 Added = Copies->AddInstance(FTransform(Q, At, S), true);
		ensureMsgf(Added == Slot, TEXT("LandCrowd: a piece's instance %d added for its vehicle's place %d"), Added, Slot);
		if (bMoving)
		{
			SetPlace(Copies, Slot, At, Q, S, From, FromQ, FromS);
		}
	}
	TellInstance(Kind, Copies, Piece, Slot, Vehicle, One.Soot);
	One.Slot[Piece] = Slot;
	One.At[Piece] = At;
	One.Q[Piece] = Q;
	One.S[Piece] = S;
	One.Before[Piece] = From;
	One.BeforeQ[Piece] = FromQ;
	One.BeforeS[Piece] = FromS;
	One.Moved[Piece] = bMoving ? Frame : 0;
	SentMoving += bMoving ? 1 : 0;
	Kind.bDirty[Piece] = true;
	Kind.bTwinStale[Piece] = true;
}

void FLandCrowd::Drop(FOne& One, int32 Piece)
{
	const int32 Slot = One.Slot[Piece];
	One.Slot[Piece] = -1;
	One.Moved[Piece] = 0;
	if (Slot < 0 || One.Kind < 0 || static_cast<size_t>(One.Kind) >= Kinds.size())
	{
		return;
	}
	FKind& Kind = Kinds[static_cast<size_t>(One.Kind)];
	TArray<int32>& Holder = Kind.Holder[Piece];
	const int32 LastSlot = Holder.Num() - 1;
	if (Slot < LastSlot)
	{
		// (kept packed: the piece's last vehicle moved into her place, with her place, her own place a frame before (her
		// move as it was, no jump) and soot, so the places past the last hold nobody and Draw removes them; nothing
		// hidden is drawn)
		const int32 Moved = Holder[LastSlot];
		FOne& Other = Ones[static_cast<size_t>(Moved)];
		if (UInstancedStaticMeshComponent* Copies = Kind.Copies[Piece].Get())
		{
			SetPlace(Copies, Slot, Other.At[Piece], Other.Q[Piece], Other.S[Piece], Other.Before[Piece], Other.BeforeQ[Piece], Other.BeforeS[Piece]);
			TellInstance(Kind, Copies, Piece, Slot, Moved, Other.Soot);
		}
		Holder[Slot] = Moved;
		Other.Slot[Piece] = Slot;
	}
	if (LastSlot >= 0)
	{
		Holder.Pop(EAllowShrinking::No);
	}
	Kind.bDirty[Piece] = true;
	Kind.bTwinStale[Piece] = true;
}

void FLandCrowd::Release(FOne& One)
{
	for (int32 Piece = 0; Piece < PieceCount; ++Piece)
	{
		Drop(One, Piece);
	}
	One = FOne();
}

bool FLandCrowd::Enlist(int32 Vehicle, const LandKit::Model& Model, UMaterialInstanceDynamic* Worn)
{
	if (Vehicle < 0)
	{
		return false;
	}
	if (static_cast<size_t>(Vehicle) >= Ones.size())
	{
		Ones.resize(static_cast<size_t>(Vehicle) + 1);
	}
	Release(Ones[static_cast<size_t>(Vehicle)]);
	if (bOff)
	{
		return false;
	}
	const int32 Index = KindFor(Model, Worn);
	if (Index < 0)
	{
		return false;
	}
	// (her instances are taken in Draw, while she is drawn by her pieces)
	Ones[static_cast<size_t>(Vehicle)].Kind = Index;
	return true;
}

bool FLandCrowd::TakesFar(int32 Vehicle, int32 Body) const
{
	if (Vehicle < 0 || static_cast<size_t>(Vehicle) >= Ones.size() || Ones[static_cast<size_t>(Vehicle)].Kind < 0)
	{
		return false;
	}
	const FKind& Kind = Kinds[static_cast<size_t>(Ones[static_cast<size_t>(Vehicle)].Kind)];
	return !Kind.bKeepsFar && Body >= 0 && static_cast<size_t>(Body) < Kind.Split.PieceOf.size() && Kind.Split.PieceOf[static_cast<size_t>(Body)] >= 0;
}

bool FLandCrowd::Holds(int32 Vehicle, int32 Body) const
{
	if (Vehicle < 0 || static_cast<size_t>(Vehicle) >= Ones.size())
	{
		return false;
	}
	const FOne& One = Ones[static_cast<size_t>(Vehicle)];
	if (!One.bHeld || One.Kind < 0)
	{
		return false;
	}
	const LandKit::FarSplit& Split = Kinds[static_cast<size_t>(One.Kind)].Split;
	return Body >= 0 && static_cast<size_t>(Body) < Split.PieceOf.size() && Split.PieceOf[static_cast<size_t>(Body)] >= 0;
}

bool FLandCrowd::LinksDue(int32 Vehicle, bool bRendered)
{
	const bool bDue = bLinksAlways || bRendered || Vehicle < 0 || static_cast<size_t>(Vehicle) >= Ones.size() || Ones[static_cast<size_t>(Vehicle)].bSeen;
	if (bDue)
	{
		++LinksPosed;
	}
	else
	{
		++LinksHeld;
	}
	return bDue;
}

void FLandCrowd::SetHigh(bool bOn, double LinesPerMetre)
{
	bHigh = bOn && LinesPerMetre > 0.0;
	HighPerMetre = bHigh ? LinesPerMetre : 0.0;
	if (bHigh != bInkHigh)
	{
		bInkHigh = bHigh;
		for (FKind& Kind : Kinds)
		{
			InkHigh(Kind, bHigh);
		}
	}
}

double FLandCrowd::GrowOf(int32 Vehicle) const
{
	return Vehicle >= 0 && static_cast<size_t>(Vehicle) < Ones.size() ? Ones[static_cast<size_t>(Vehicle)].Grow : 1.0;
}

void FLandCrowd::Draw(const std::vector<LandKit::Vehicle>& All, const LandEye::Pose& Pose, const LandPlay::Vec& EyeAt, TFunctionRef<bool(int32)> Hidden)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(LandCrowd_Draw);
	// (a live battle's reset can leave fewer vehicles: those past the end give their instances back)
	while (Ones.size() > All.size())
	{
		Release(Ones.back());
		Ones.pop_back();
	}
	if (Ones.size() < All.size())
	{
		Ones.resize(All.size());
	}
	const double Aspect = LandCrowdParts::PictureAspect();
	int32 Shown = 0;
	for (size_t K = 0; K < All.size(); ++K)
	{
		const LandKit::Vehicle& V = All[K];
		FOne& One = Ones[K];
		One.bSeen = bLinksAlways || LandCrowdParts::InSight(V, Pose, EyeAt, Aspect);
		const bool bShown = V.Fade >= 0.5 && !Hidden(static_cast<int32>(K));
		const LandPlay::Vec Middle(V.Root.At.X, V.Root.At.Y, V.Root.At.Z);
		const double Far = (Middle - EyeAt).Length();
		if (bShown)
		{
			++Shown;
		}
		// The general's view: grown about the ground under her middle until she stands FloorLong by FloorWide lines (the
		// men's measure: HighPerMetre lines a metre at a metre off), at most FloorMost times; in steps of a 64th, so a
		// slow zoom does not send her every frame. Her own meshes and her shade take it too (GrowOf, the scene's).
		One.Grow = 1.0;
		const LandKit::Model& Look = V.Look();
		if (bHigh && bShown && Far >= FarFrom && Look.Long > 0.1 && Look.Wide > 0.1)
		{
			const double PerMetre = HighPerMetre / Far;
			const double Need = FMath::Max(FloorLong / (Look.Long * PerMetre), FloorWide / (Look.Wide * PerMetre));
			One.Grow = FMath::RoundToDouble(FMath::Clamp(Need, 1.0, FloorMost) * 64.0) / 64.0;
			if (One.Grow > 1.0)
			{
				++Grown;
				GrowSum += One.Grow;
			}
		}
		if (One.Kind < 0)
		{
			OwnFarFrames += (bShown && Far >= FarFrom) ? 1 : 0;
			continue;
		}
		FKind& Kind = Kinds[static_cast<size_t>(One.Kind)];
		if (Kind.Model != &V.Look())
		{
			// (her model changed under her without her bodies made again: drawn by her own meshes until they are)
			Release(One);
			continue;
		}
		// Far, shown, and her bodies near enough where her pieces draw them (their rest on her root and her turret): a
		// give of 0.25 m at the hand-over, 1.8 mm a metre beyond (about two pixels of the usual lens), taken in a fifth
		// tighter to come in than to stay, so she does not flicker between the two.
		bool bHold = false;
		if (bShown && Far >= FarFrom && V.Bodies().size() == Kind.Model->Bodies.size())
		{
			const double Off = LandKit::FarOff(*Kind.Model, Kind.Split, V.Bodies());
			const double Give = FMath::Max(0.25, 0.0018 * Far);
			bHold = Off <= (One.bHeld ? Give : 0.8 * Give);
		}
		One.bHeld = bHold;
		if (bHold)
		{
			++HeldFrames;
		}
		else if (bShown && Far >= FarFrom)
		{
			++OwnFarFrames;
		}
		// (her commander's lid half open or more: the lid-up copy drawn in the stead of the piece that holds it)
		const bool bLidUp = Kind.Copies[LidUp].IsValid() && Kind.Split.OpenOf >= 0 && V.HatchOpen >= LandKit::FarSplit::OpenFrom;
		const float Soot = static_cast<float>(FMath::Clamp(V.Soot, 0.0, 1.0));
		const bool bSootNew = bHold && FMath::Abs(Soot - One.Soot) > 0.002f;
		if (bSootNew)
		{
			One.Soot = Soot;
		}
		// Where each piece's anchor body is drawn now (as DrawArmour puts a body's own mesh), whether her pieces draw her
		// or not: kept for the frame after, as the place a frame before of a piece that then starts drawing her (at the
		// hand-over, or her lid's copy swapped in), where her own meshes or the other piece drew her.
		const bool bPlaced = bShown && V.Bodies().size() == Kind.Model->Bodies.size();
		const bool bWas = bPrev && One.WasFrame != 0 && One.WasFrame + 1 == Frame;
		FVector AtNow[PieceCount] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
		FQuat QNow[PieceCount] = { FQuat::Identity, FQuat::Identity, FQuat::Identity, FQuat::Identity };
		FVector SNow[PieceCount] = { FVector::OneVector, FVector::OneVector, FVector::OneVector, FVector::OneVector };
		// (grown, each piece about the one point, the ground under her middle: her turret stays on her hull)
		const FVector Foot = World(V.Root.At.X, V.Root.At.Y, V.Root.At.Z);
		for (int32 Piece = 0; Piece < Stick && bPlaced; ++Piece)
		{
			const int32 Anchor = AnchorOf(Kind, Piece);
			if (Anchor >= 0 && static_cast<size_t>(Anchor) < V.Bodies().size())
			{
				const LandKit::Place& Place = V.Bodies()[static_cast<size_t>(Anchor)];
				AtNow[Piece] = Foot + (World(Place.At.X, Place.At.Y, Place.At.Z) - Foot) * One.Grow;
				QNow[Piece] = FQuat(Place.Q.X, Place.Q.Y, Place.Q.Z, Place.Q.W);
				SNow[Piece] = FVector(One.Grow);
			}
		}
		// The stick over her barrel (the general's view, while her pieces draw her): from her gun's pivot to her muzzle,
		// grown with her, and as wide as her barrel grown or BarrelPx lines, whichever is wider. Its middle is its place.
		bool bStickNow = false;
		if (bHigh && bHold && bPlaced && Kind.GunBody >= 0 && static_cast<size_t>(Kind.GunBody) < V.Bodies().size())
		{
			static const std::string Muzzle("muzzle");
			LandKit::V3 MuzzleAt, MuzzleWay;
			if (V.SocketNow(Muzzle, MuzzleAt, MuzzleWay))
			{
				const LandKit::Place& Gun = V.Bodies()[static_cast<size_t>(Kind.GunBody)];
				const FVector From = Foot + (World(Gun.At.X, Gun.At.Y, Gun.At.Z) - Foot) * One.Grow;
				const FVector To = Foot + (World(MuzzleAt.X, MuzzleAt.Y, MuzzleAt.Z) - Foot) * One.Grow;
				const FVector Way = To - From;
				const double Long = Way.Size() / U;
				if (Long > 0.3)
				{
					const double Wide = FMath::Max(0.12 * One.Grow, BarrelPx * Far / HighPerMetre);
					AtNow[Stick] = 0.5 * (From + To);
					QNow[Stick] = FQuat::FindBetweenNormals(FVector::ForwardVector, Way.GetSafeNormal());
					// (in steps of a centimetre, as her growth steps)
					SNow[Stick] = FVector(FMath::RoundToDouble(Long * 100.0) / 100.0, FMath::RoundToDouble(Wide * 100.0) / 100.0, FMath::RoundToDouble(Wide * 100.0) / 100.0);
					bStickNow = true;
					++Sticks;
				}
			}
		}
		for (int32 Piece = 0; Piece < PieceCount; ++Piece)
		{
			UInstancedStaticMeshComponent* Copies = Kind.Copies[Piece].Get();
			const int32 Anchor = AnchorOf(Kind, Piece);
			const bool bThisOne = Piece == Stick ? bStickNow : Piece == LidUp ? bLidUp : !(bLidUp && Piece == Kind.Split.OpenOf);
			if (!Copies || Anchor < 0 || !bHold || !bThisOne)
			{
				Drop(One, Piece);
				continue;
			}
			// Her anchor's place (grown in the general's view), and her soot.
			const FVector& At = AtNow[Piece];
			const FQuat& Q = QNow[Piece];
			const FVector& S = SNow[Piece];
			if (One.Slot[Piece] < 0)
			{
				// (the stick comes as she is first drawn by her pieces in the view, or as the view comes up: no place a
				// frame before of its own, so none)
				const bool bFrom = bWas && Piece != Stick;
				Put(static_cast<int32>(K), One, Piece, At, Q, S, bFrom ? One.Was[Piece] : At, bFrom ? One.WasQ[Piece] : Q, bFrom ? One.WasS[Piece] : S);
				continue;
			}
			if (!At.Equals(One.At[Piece], 0.5) || !Q.Equals(One.Q[Piece], 1e-5) || !S.Equals(One.S[Piece], 0.004))
			{
				// (a move: sent with where her instance was drawn the frame before, her motion vector's other end)
				SetPlace(Copies, One.Slot[Piece], At, Q, S, One.At[Piece], One.Q[Piece], One.S[Piece]);
				One.Before[Piece] = One.At[Piece];
				One.BeforeQ[Piece] = One.Q[Piece];
				One.BeforeS[Piece] = One.S[Piece];
				One.At[Piece] = At;
				One.Q[Piece] = Q;
				One.S[Piece] = S;
				if (bPrev)
				{
					One.Moved[Piece] = Frame;
					++SentMoving;
				}
				Kind.bDirty[Piece] = true;
				Kind.bTwinStale[Piece] = true;
			}
			else if (One.Moved[Piece] != 0 && One.Moved[Piece] != Frame)
			{
				// (sent moving the frame before and not this frame: she stopped, or crept less than the threshold. Her
				// place a frame before made her place now, once, or she would be drawn smeared along her last step for
				// as long as she stands)
				SetPlace(Copies, One.Slot[Piece], At, Q, S, At, Q, S);
				One.At[Piece] = One.Before[Piece] = At;
				One.Q[Piece] = One.BeforeQ[Piece] = Q;
				One.S[Piece] = One.BeforeS[Piece] = S;
				One.Moved[Piece] = 0;
				++MadeStill;
				Kind.bDirty[Piece] = true;
			}
			if (bSootNew)
			{
				Copies->SetCustomDataValue(One.Slot[Piece], 0, Soot, false);
				Kind.bDirty[Piece] = true;
			}
		}
		if (bPlaced)
		{
			for (int32 Piece = 0; Piece < PieceCount; ++Piece)
			{
				One.Was[Piece] = AtNow[Piece];
				One.WasQ[Piece] = QNow[Piece];
				One.WasS[Piece] = SNow[Piece];
			}
			One.WasFrame = Frame;
		}
	}
	// Each piece's mesh shown while it holds a vehicle, and sent once for all its changes.
	for (FKind& Kind : Kinds)
	{
		for (int32 Piece = 0; Piece < PieceCount; ++Piece)
		{
			UInstancedStaticMeshComponent* Copies = Kind.Copies[Piece].Get();
			if (!Copies)
			{
				continue;
			}
			if (Kind.bDirty[Piece])
			{
				// (the places past the last vehicle, given back this frame, removed off the end, last first)
				Kind.bDirty[Piece] = false;
				const int32 Count = Copies->GetInstanceCount();
				const int32 Holding = Kind.Holder[Piece].Num();
				if (Count > Holding)
				{
					TArray<int32> Gone;
					Gone.Reserve(Count - Holding);
					for (int32 Slot = Count - 1; Slot >= Holding; --Slot)
					{
						Gone.Add(Slot);
					}
					Copies->RemoveInstances(Gone, true);
				}
				Copies->MarkRenderInstancesDirty();
			}
			const bool bWanted = Kind.Holder[Piece].Num() > 0;
			if (bWanted != Kind.bShownNow[Piece])
			{
				Kind.bShownNow[Piece] = bWanted;
				Copies->SetVisibility(bWanted);
			}
		}
	}
	ShadeTwins(true);
	++Frames;
	HighFrames += bHigh ? 1 : 0;
	++Frame;
	if (Frame == 0)
	{
		Frame = 1;
	}
	Tell(Shown);
}

void FLandCrowd::TakeTwin(FKind& Kind, int32 Piece, const FShading& Made)
{
	AActor* Scene = Owner.Get();
	USceneComponent* On = Parent.Get();
	UInstancedStaticMeshComponent* Copies = Kind.Copies[Piece].Get();
	UMaterialInterface* Ink = Copies ? Copies->GetMaterial(0) : nullptr;
	const TCHAR* Which = Piece == 0 ? TEXT("hull") : Piece == 1 ? TEXT("turret") : TEXT("lid-up piece");
	const int32 OwnTriangles = static_cast<int32>(Made.Triangles.size() / 3);
	UStaticMesh* Mesh = nullptr;
	if (Made.bMade && Scene && On && Ink)
	{
		// (the shape as a far mesh of no paint: nobody sees it. Its triangles are wound as the piece's own, and
		// PieceMesh turns them as it turns the piece's)
		LandKit::Mesh Plain;
		Plain.Points = Made.Coarse;
		Plain.Triangles = Made.CoarseTriangles;
		const size_t Count = Plain.Points.size() / 3;
		Plain.Normals.assign(Count * 3, 0.0f);
		for (size_t K = 2; K < Plain.Normals.size(); K += 3)
		{
			Plain.Normals[K] = 1.0f;
		}
		Plain.Colours.assign(Count * 4, static_cast<uint8_t>(0));
		Plain.Soot.assign(Count, 0.0f);
		Mesh = LandCrowdParts::PieceMesh(Scene, Plain, Ink, U);
	}
	if (!Mesh)
	{
		// (a small piece, or one whose shape saved too little: she throws her own shadow at this level, asked once)
		UE_LOG(LogTheater, Display, TEXT("Land battle: the %s of %s (%s) keeps its own far shadow at level %d (%d triangles, %.1f ms on a worker; tc.Speed.FarShade)."), Which, *Kind.Name,
			*Kind.Nation, Made.Level, OwnTriangles, Made.Took * 1000.0);
		return;
	}
	Keep->Add(Mesh);
	if (UInstancedStaticMeshComponent* Old = Kind.Twin[Piece].Get())
	{
		// (another level's)
		Old->DestroyComponent();
	}
	// (not named as the pieces are: the speed log's census and tc.Speed.ProbeHide tell the two apart by their names)
	UInstancedStaticMeshComponent* Thrower = NewObject<UInstancedStaticMeshComponent>(Scene,
		MakeUniqueObjectName(Scene, UInstancedStaticMeshComponent::StaticClass(), FName(TEXT("LandFarShade"))));
	Thrower->SetupAttachment(On);
	Thrower->SetStaticMesh(Mesh);
	Thrower->SetMaterial(0, Ink);
	Thrower->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Thrower->SetCanEverAffectNavigation(false);
	Thrower->SetMobility(EComponentMobility::Movable);
	Thrower->SetRemoveSwap();
	// (never drawn, and throwing a shadow all the same: the engine keeps a hidden part in the scene for its shadow
	// alone where it is told to. From both sides of each face: nothing here hangs on which way a triangle fronts)
	Thrower->SetHiddenInGame(true);
	Thrower->bCastHiddenShadow = true;
	Thrower->bCastShadowAsTwoSided = true;
	// (no shadow until ShadeTwins hands the piece's over, with its places)
	Thrower->SetCastShadow(false);
	Thrower->RegisterComponent();
	Keep->Add(Thrower);
	Kind.Twin[Piece] = Thrower;
	Kind.TwinLevel[Piece] = Made.Level;
	Kind.bTwinBy[Piece] = false;
	Kind.bTwinStale[Piece] = true;
	UE_LOG(LogTheater, Display, TEXT("Land battle: the %s of %s (%s) throws its far shadow by a coarse copy at level %d: %d triangles for %d, made in %.1f ms on a worker (tc.Speed.FarShade)."), Which,
		*Kind.Name, *Kind.Nation, Made.Level, static_cast<int32>(Made.CoarseTriangles.size() / 3), OwnTriangles, Made.Took * 1000.0);
}

bool FLandCrowd::HeldTick(float /*DeltaSeconds*/)
{
	// A paused world ticks no actor, so the scene draws nothing and Draw is not run; the engine's ticker still turns.
	// Nothing moves then, and every place is where Draw last put it: the twins are kept to the switch from here, so a
	// held view of a measurement shows each level's shadows. Not paused: Draw does it, and this is one question a frame.
	const AActor* Scene = Owner.Get();
	const UWorld* Around = Scene ? Scene->GetWorld() : nullptr;
	if (Around && Around->IsPaused())
	{
		ShadeTwins(false);
	}
	return true;
}

void FLandCrowd::ShadeTwins(bool bFrame)
{
	// (one read of the switch a frame; off, and never on in this battle: nothing more)
	const int32 Level = TheaterSpeed::FarShade();
	if (Level == 0 && !bTwinsEver)
	{
		return;
	}
	TRACE_CPUPROFILER_EVENT_SCOPE(LandCrowd_ShadeTwins);
	if (Level != TwinsLevel)
	{
		UE_LOG(LogTheater, Display, TEXT("Land battle: far vehicles' shadows %s (tc.Speed.FarShade %d)."),
			Level == 0 ? TEXT("thrown by their far pieces again, as before")
			: Level == FarShade::BoxLevel ? TEXT("thrown by their pieces' boxes: a measuring level, not a look of the game's")
			: TEXT("thrown by coarse copies of their far pieces, each as its copy is ready"),
			Level);
		TwinsLevel = Level;
	}
	bTwinsEver = true;
	bool bThrown = false;
	// (tc.Speed.FarShadeTurns: the copies that throw take turns at their new places, one in so many each frame, so that the
	// pages under a half of them, or a third, are drawn again in a frame, the same share every frame; 1: all, every frame)
	const int32 Turns = bFrame ? TheaterSpeed::FarShadeTurns() : 1;
	TwinTurn += bFrame ? 1 : 0;
	int32 Order = 0;
	for (FKind& Kind : Kinds)
	{
		if (!Kind.bMade)
		{
			continue;
		}
		for (int32 Piece = 0; Piece < Stick; ++Piece)
		{
			UInstancedStaticMeshComponent* Copies = Kind.Copies[Piece].Get();
			if (!Copies)
			{
				continue;
			}
			// A shape asked of a worker and done: the piece's twin made of it, if its level is still the one wanted.
			if (Kind.Shading[Piece].IsValid() && Kind.Shading[Piece]->Done.IsReady())
			{
				const TSharedPtr<FShading, ESPMode::ThreadSafe> Made = Kind.Shading[Piece];
				Kind.Shading[Piece].Reset();
				if (Made->Level == Level)
				{
					TakeTwin(Kind, Piece, *Made);
				}
			}
			// No twin of the level wanted, none asked at it and none in the making: a shape asked of a worker.
			if (Level != 0 && Kind.TwinLevel[Piece] != Level && Kind.TwinAsked[Piece] != Level && !Kind.Shading[Piece].IsValid())
			{
				const LandKit::FarPiece& Of = SplitPiece(Kind.Split, Piece);
				Kind.TwinAsked[Piece] = Level;
				TSharedPtr<FShading, ESPMode::ThreadSafe> Asked = MakeShared<FShading, ESPMode::ThreadSafe>();
				Asked->Points = Of.Merged.Points;
				Asked->Triangles = Of.Merged.Triangles;
				Asked->Level = Level;
				// (the worker holds what it reads and what it fills: a battle that ends before it is done leaves it to
				// finish; AirHull's pattern)
				Asked->Done = Async(EAsyncExecution::ThreadPool, [Filled = Asked]()
				{
					const double Began = FPlatformTime::Seconds();
					Filled->bMade = FarShade::Shape(Filled->Points, Filled->Triangles, Filled->Level, Filled->Coarse, Filled->CoarseTriangles);
					Filled->Took = FPlatformTime::Seconds() - Began;
				});
				Kind.Shading[Piece] = Asked;
			}
			// Which of the two throws the piece's shadows: the twin while it is of the level wanted, else the piece.
			UInstancedStaticMeshComponent* Thrower = Kind.Twin[Piece].Get();
			const bool bBy = Level != 0 && Thrower && Kind.TwinLevel[Piece] == Level;
			const bool bHanded = bBy != Kind.bTwinBy[Piece];
			if (bHanded)
			{
				Kind.bTwinBy[Piece] = bBy;
				Copies->SetCastShadow(!bBy);
				if (Thrower)
				{
					Thrower->SetCastShadow(bBy);
				}
				Kind.bTwinStale[Piece] = true;
			}
			if (!bBy)
			{
				continue;
			}
			bThrown = bThrown || Kind.Holder[Piece].Num() > 0;
			const bool bHerTurn = bHanded || Turns <= 1 || (TwinTurn + Order) % Turns == 0;
			++Order;
			if (!Kind.bTwinStale[Piece])
			{
				continue;
			}
			if (!bHerTurn)
			{
				++TwinWaits; // (still owed: her shadows stand where they were for a frame or two, a hand's breadth behind)
				continue;
			}
			// A place of the piece's changed: the twin given them all anew, in the piece's own order (instance I is
			// Holder[I]'s, where she was last put), the places past the last removed off the end.
			Kind.bTwinStale[Piece] = false;
			const TArray<int32>& Holder = Kind.Holder[Piece];
			const int32 Holding = Holder.Num();
			const int32 Had = Thrower->GetInstanceCount();
			if (Had > Holding)
			{
				TArray<int32> Gone;
				Gone.Reserve(Had - Holding);
				for (int32 Slot = Had - 1; Slot >= Holding; --Slot)
				{
					Gone.Add(Slot);
				}
				Thrower->RemoveInstances(Gone, true);
			}
			for (int32 Slot = 0; Slot < Holding; ++Slot)
			{
				const FOne& One = Ones[static_cast<size_t>(Holder[Slot])];
				const FTransform Place(One.Q[Piece], One.At[Piece], One.S[Piece]);
				if (Slot < Had)
				{
					Thrower->UpdateInstanceTransform(Slot, Place, true, false, true);
				}
				else
				{
					Thrower->AddInstance(Place, true);
				}
			}
			Thrower->MarkRenderInstancesDirty();
			TwinPlaces += bFrame ? Holding : 0;
		}
	}
	TwinFrames += bFrame && bThrown ? 1 : 0;
}

void FLandCrowd::Tell(int32 Shown)
{
	const double Now = FPlatformTime::Seconds();
	if (TellAt < 0.0)
	{
		TellAt = Now;
		return;
	}
	if (Now - TellAt < 10.0 || Frames == 0)
	{
		return;
	}
	int32 Instances = 0, Meshes = 0;
	for (const FKind& Kind : Kinds)
	{
		for (int32 Piece = 0; Piece < PieceCount; ++Piece)
		{
			Instances += Kind.Holder[Piece].Num();
			Meshes += Kind.bShownNow[Piece] ? 1 : 0;
		}
	}
	const double PerFrame = 1.0 / static_cast<double>(Frames);
	UE_LOG(LogTheater, Display, TEXT("Land battle crowd: of %d vehicles shown, a frame %.1f far drawn as instances (TK1; %d instances on %d meshes now; places sent moving %.1f a frame, made still again %.1f%s) and %.1f far by their own meshes; track links posed %.1f a frame, held out of the picture %.1f (TK3)"),
		Shown, HeldFrames * PerFrame, Instances, Meshes, SentMoving * PerFrame, MadeStill * PerFrame, bPrev ? TEXT("") : TEXT(", no places a frame before"),
		OwnFarFrames * PerFrame, LinksPosed * PerFrame, LinksHeld * PerFrame);
	if (HighFrames > 0)
	{
		const double PerHigh = 1.0 / static_cast<double>(HighFrames);
		UE_LOG(LogTheater, Display, TEXT("Land battle crowd, the general's view (%.0f%% of the frames): %.1f far vehicles a frame grown to the floor (%.2f times on average), %.1f barrels drawn as sticks"),
			100.0 * HighFrames * PerFrame, Grown * PerHigh, Grown > 0 ? GrowSum / static_cast<double>(Grown) : 1.0, Sticks * PerHigh);
	}
	if (bTwinsEver)
	{
		int32 Copied = 0, ByCopies = 0, ByPieces = 0;
		for (const FKind& Kind : Kinds)
		{
			for (int32 Piece = 0; Piece < Stick; ++Piece)
			{
				Copied += Kind.bTwinBy[Piece] ? 1 : 0;
				(Kind.bTwinBy[Piece] ? ByCopies : ByPieces) += Kind.Holder[Piece].Num();
			}
		}
		UE_LOG(LogTheater, Display, TEXT("Land battle crowd, far shadows (tc.Speed.FarShade %d): %d instances' shadows thrown by the coarse copies of %d meshes now, %d by their own pieces; a copy threw one in %.0f%% of the frames, %.1f places given to the copies a frame, %.1f meshes a frame waiting their turn (tc.Speed.FarShadeTurns %d)"),
			TwinsLevel, ByCopies, Copied, ByPieces, 100.0 * TwinFrames * PerFrame, TwinPlaces * PerFrame, TwinWaits * PerFrame, TheaterSpeed::FarShadeTurns());
	}
	TellAt = Now;
	Frames = HeldFrames = OwnFarFrames = LinksPosed = LinksHeld = SentMoving = MadeStill = 0;
	HighFrames = Grown = Sticks = 0;
	GrowSum = 0.0;
	TwinPlaces = TwinFrames = TwinWaits = 0;
}
