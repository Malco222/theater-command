// tc.Speed.QuickField's 4: a land battle's ground and things laid with their meshes worked out over the cores
// (ALandBattle::LayField and LayThings, Battle/LandBattle.cpp, cut as they stand by laid_cut.py) against the same laid one
// after another on the game thread through the engine's editing format, as before, over a small stand-in for Unreal
// (laid_stub.h). Of everything made, in its order: the same names, and of each mesh the same points, facings, colours,
// coordinates, triangles, sections, levels and bounds to the bit; of each component the same mesh, paints and settings and
// the same copies in the same places; and the same words kept for the clutter laid later. The one difference is the count of
// nought pairs of coordinates after a point's own (none for seven).
//   laid_test <Content> <trial words> [what=look,lat,lon,snow,month,terrain,weather ...]
#include "laid_stub.h"

#include "Battle/LandBattle.h"
#include "Battle/LandBladesNear.h"
#include "Battle/LandCarpet.h"
#include "Battle/LandCrater.h"
#include "Battle/LandFeed.h"
#include "Battle/LandField.h"
#include "Battle/LandGrass.h"
#include "Battle/LandGrassFire.h"
#include "Battle/LandHulk.h"
#include "Battle/LandLeavesNear.h"
#include "Battle/LandScape.h"
#include "Battle/LandSight.h"
#include "Battle/LandTopple.h"
#include "Battle/LandTree.h"
#include "Battle/StraightMesh.cpp"

#include <fstream>
#include <sstream>

// What LayField and LayThings read of the battle's own state (Battle/LandBattleState.h has the rest).
struct FLandBattleState
{
	LandFeed::Recording Rec;
	std::unique_ptr<LandField::Ground> Field;
	LandCrater::Field Holes;
	LandCrater::Ruts Ruts;
	LandHulk::Yard OldWrecks;
	std::unique_ptr<LandGrassFire::Fires> Fires; // (burning fields: none while a field is laid)
};

// The two switches whose own files read the game's settings: 0, as they come.
namespace LandBladesNear { int Asked() { return 0; } }
namespace LandLeavesNear { int Asked() { return 0; } }

namespace
{
	std::string Trial;
	std::string Kept; // (what was told to the parts that are not here: the knock-down's list, the wind's)
	template <typename T> void Put(std::string& Out, const T& One) { Out.append(reinterpret_cast<const char*>(&One), sizeof(T)); }
}

namespace LandParts
{
#include "cut_parts.inl"
	// (the shell holes' own way to a mesh with a plain far level: cut along with the others, asked by nothing here)
	[[maybe_unused]] static const auto HolesMeshes = &GroundMeshFar;

	static bool OnTrial(const char* Word)
	{
		LandField::Field F;
		F.Trial = Trial;
		return !F.Trial.empty() && F.Tried(Word);
	}
}

#include "cut_lay.inl"

ALandBattle::ALandBattle() = default;
void ALandBattle::LayWires() {}
void ALandBattle::LayStretchers() {}
void ALandBattle::BeginKnockDown() { bKnockDown = true; }
void ALandBattle::NoteStanding(int32 Kind, int32 Index, UInstancedStaticMeshComponent* Copies, int32 Slot)
{
	Put(Kept, Kind);
	Put(Kept, Index);
	Put(Kept, Copies != nullptr);
	Put(Kept, Slot);
}
bool ALandBattle::TellWindMotion(UStaticMeshComponent*, bool bWrites)
{
	Put(Kept, bWrites);
	return true;
}
void ALandBattle::TurnStillLeaves() {}

namespace
{
	int Faults = 0;
	void Check(bool bTrue, const std::string& What)
	{
		if (!bTrue && ++Faults <= 20) std::printf("  FAULT  %s\n", What.c_str());
	}
	std::string Thin(const std::wstring& Of) { return std::string(Of.begin(), Of.end()); }

	template <class T> bool Same(const std::vector<T>& A, const std::vector<T>& B) { return A.size() == B.size() && (A.empty() || std::memcmp(A.data(), B.data(), A.size() * sizeof(T)) == 0); }
	template <class T> bool SameBytes(const T& A, const T& B) { return std::memcmp(&A, &B, sizeof(T)) == 0; }

	/** One field laid: everything made for it, in its order. */
	struct FLaid
	{
		std::vector<std::pair<std::wstring, UObject*>> Made;
		std::map<const UObject*, size_t> Number;
		ALandBattle* Battle = nullptr;
		std::string Kept;
		double Ms = 0.0;
		int Meshes = 0, Copies = 0;
		size_t Points = 0;
	};

	uint64_t Print = 0;
	int OldWay = 0;
	void AddPrint(const void* Of, size_t Bytes)
	{
		for (size_t K = 0; K < Bytes; ++K) Print = (Print ^ static_cast<const unsigned char*>(Of)[K]) * 1099511628211ull;
	}
	/** (of a mesh as it is drawn, however many nought pairs it keeps: to hold one version of the files against another) */
	void PrintMesh(const UStaticMesh& M)
	{
		const FStaticMeshRenderData& D = *M.GetRenderData();
		for (int32 L = 0; L < D.LODResources.Num(); ++L)
		{
			const FStaticMeshLODResources& R = D.LODResources[L];
			const FStaticMeshVertexBuffer& V = R.VertexBuffers.StaticMeshVertexBuffer;
			AddPrint(R.VertexBuffers.PositionVertexBuffer.V.data(), R.VertexBuffers.PositionVertexBuffer.V.size() * sizeof(FVector3f));
			AddPrint(R.VertexBuffers.ColorVertexBuffer.V.data(), R.VertexBuffers.ColorVertexBuffer.V.size() * sizeof(FColor));
			for (const std::vector<FVector3f>* W : { &V.X, &V.Y, &V.Z }) AddPrint(W->data(), W->size() * sizeof(FVector3f));
			for (size_t I = 0; I < V.Uv.size(); I += V.Pairs) AddPrint(&V.Uv[I], sizeof(FVector2f));
			for (int32 K = 0; K < R.IndexBuffer.V.Num(); ++K) AddPrint(&R.IndexBuffer.V[K], sizeof(uint32));
			for (int32 K = 0; K < R.Sections.Num(); ++K) AddPrint(&R.Sections[K].FirstIndex, 4 * sizeof(uint32)), AddPrint(&R.Sections[K].bCastShadow, 1), AddPrint(&R.Sections[K].MaterialIndex, 4);
			AddPrint(&D.ScreenSize[L].Default, sizeof(float));
		}
		AddPrint(&D.Bounds.SphereRadius, sizeof(double));
	}

	void CompareMesh(const UStaticMesh& Old, const UStaticMesh& New, const std::string& Name)
	{
		const FStaticMeshRenderData& A = *Old.GetRenderData();
		const FStaticMeshRenderData& B = *New.GetRenderData();
		Check(A.LODResources.Num() == B.LODResources.Num(), Name + ": as many levels");
		for (int32 L = 0; L < std::min(A.LODResources.Num(), B.LODResources.Num()); ++L)
		{
			const std::string At = Name + ", level " + std::to_string(L);
			const FStaticMeshLODResources& P = A.LODResources[L];
			const FStaticMeshLODResources& Q = B.LODResources[L];
			Check(Same(P.VertexBuffers.PositionVertexBuffer.V, Q.VertexBuffers.PositionVertexBuffer.V), At + ": the points");
			Check(Same(P.VertexBuffers.ColorVertexBuffer.V, Q.VertexBuffers.ColorVertexBuffer.V) && P.bHasColorVertexData == Q.bHasColorVertexData, At + ": the colours");
			const FStaticMeshVertexBuffer& V = P.VertexBuffers.StaticMeshVertexBuffer;
			const FStaticMeshVertexBuffer& W = Q.VertexBuffers.StaticMeshVertexBuffer;
			Check(Same(V.X, W.X) && Same(V.Y, W.Y) && Same(V.Z, W.Z), At + ": the facings");
			Check(V.bFullUvs == W.bFullUvs && V.bHighTangents == W.bHighTangents, At + ": the precision");
			bool bCorners = P.IndexBuffer.V.Num() == Q.IndexBuffer.V.Num() && P.IndexBuffer.Stride == Q.IndexBuffer.Stride && P.IndexBuffer.bCpu == Q.IndexBuffer.bCpu;
			for (int32 K = 0; bCorners && K < P.IndexBuffer.V.Num(); ++K) bCorners = P.IndexBuffer.V[K] == Q.IndexBuffer.V[K];
			Check(bCorners, At + ": the triangles");
			Check(P.Sections.Num() == Q.Sections.Num(), At + ": as many sections");
			for (int32 K = 0; K < std::min(P.Sections.Num(), Q.Sections.Num()); ++K)
			{
				const FStaticMeshSection& S = P.Sections[K];
				const FStaticMeshSection& T = Q.Sections[K];
				Check(S.MaterialIndex == T.MaterialIndex && S.FirstIndex == T.FirstIndex && S.NumTriangles == T.NumTriangles && S.MinVertexIndex == T.MinVertexIndex
						&& S.MaxVertexIndex == T.MaxVertexIndex && S.bEnableCollision == T.bEnableCollision && S.bCastShadow == T.bCastShadow, At + ": section " + std::to_string(K));
			}
			Check(A.ScreenSize[L].Default == B.ScreenSize[L].Default, At + ": from where it is drawn");
			// (its own pair, and seven of nought for none; the plate of roots a felled tree stands on is made the old way still)
			if (W.Pairs == V.Pairs)
			{
				++OldWay;
				Check(Same(V.Uv, W.Uv), At + ": the coordinates");
				continue;
			}
			const size_t Count = P.VertexBuffers.PositionVertexBuffer.V.size();
			bool bPairs = V.Uv.size() == Count * V.Pairs && W.Uv.size() == Count * W.Pairs && W.Pairs == 1;
			for (size_t I = 0; bPairs && I < Count; ++I)
			{
				bPairs = SameBytes(V.Uv[I * V.Pairs], W.Uv[I]);
				for (uint32 K = 1; K < V.Pairs; ++K) bPairs = bPairs && V.Uv[I * V.Pairs + K].X == 0.0f && V.Uv[I * V.Pairs + K].Y == 0.0f;
			}
			Check(bPairs, At + ": the coordinates");
		}
		Check(A.bRays == B.bRays && SameBytes(A.Bounds.Origin, B.Bounds.Origin) && SameBytes(A.Bounds.BoxExtent, B.Bounds.BoxExtent) && A.Bounds.SphereRadius == B.Bounds.SphereRadius, Name + ": the bounds");
		bool bInfos = Old.Infos.M.size() == New.Infos.M.size();
		for (const auto& One : Old.Infos.M)
		{
			const auto Other = New.Infos.M.find(One.first);
			bInfos = bInfos && Other != New.Infos.M.end() && Other->second.MaterialIndex == One.second.MaterialIndex && Other->second.bCastShadow == One.second.bCastShadow && Other->second.bEnableCollision == One.second.bEnableCollision;
		}
		Check(bInfos && Old.NeverStream == New.NeverStream && Old.bDoFastBuild == New.bDoFastBuild && Old.bInited && New.bInited && Old.bExtended && New.bExtended && Old.Materials.Num() == New.Materials.Num(), Name + ": the settings");
	}

	void Compare(const FLaid& Old, const FLaid& New, const std::string& Name)
	{
		Check(Old.Made.size() == New.Made.size(), Name + ": as many things made");
		Check(Old.Kept == New.Kept, Name + ": the knock-down's list and the wind's");
		const auto As = [](const FLaid& Of, const UObject* One) { const auto It = Of.Number.find(One); return It == Of.Number.end() ? std::pair<size_t, const UObject*>(0, One) : std::pair<size_t, const UObject*>(It->second, nullptr); };
		for (size_t K = 0; K < std::min(Old.Made.size(), New.Made.size()); ++K)
		{
			const std::string At = Name + ", " + Thin(Old.Made[K].first);
			Check(Old.Made[K].first == New.Made[K].first, At + ": its name");
			const UObject* A = Old.Made[K].second;
			const UObject* B = New.Made[K].second;
			Check(typeid(*A) == typeid(*B), At + ": its kind");
			if (const UStaticMesh* Mesh = dynamic_cast<const UStaticMesh*>(A)) CompareMesh(*Mesh, *dynamic_cast<const UStaticMesh*>(B), At);
			if (const UStaticMeshComponent* Was = dynamic_cast<const UStaticMeshComponent*>(A))
			{
				const UStaticMeshComponent* Is = dynamic_cast<const UStaticMeshComponent*>(B);
				bool bPaints = Was->Paints.size() == Is->Paints.size();
				for (const auto& One : Was->Paints) bPaints = bPaints && Is->Paints.count(One.first) && Is->Paints.at(One.first) == One.second;
				Check(As(Old, Was->Mesh) == As(New, Is->Mesh) && bPaints && Was->bShadow == Is->bShadow && Was->bVisible == Is->bVisible && Was->bRegistered == Is->bRegistered
						&& Was->ShadowCacheInvalidationBehavior == Is->ShadowCacheInvalidationBehavior && Was->WorldPositionOffsetDisableDistance == Is->WorldPositionOffsetDisableDistance && Was->bBends == Is->bBends, At + ": its settings");
			}
			if (const UInstancedStaticMeshComponent* Was = dynamic_cast<const UInstancedStaticMeshComponent*>(A))
			{
				const UInstancedStaticMeshComponent* Is = dynamic_cast<const UInstancedStaticMeshComponent*>(B);
				Check(Was->CulledFrom == Is->CulledFrom && Was->CulledTo == Is->CulledTo && Was->bSwaps == Is->bSwaps && Same(Was->Places, Is->Places), At + ": its copies");
			}
		}
		const ALandBattle& P = *Old.Battle;
		const ALandBattle& Q = *New.Battle;
		const auto Alike = [](const auto& X, const auto& Y) { bool bAll = X.Num() == Y.Num(); for (int32 K = 0; bAll && K < X.Num(); ++K) bAll = std::memcmp(&X[K], &Y[K], sizeof(X[K])) == 0; return bAll; };
		Check(Alike(P.ShadeEdges, Q.ShadeEdges) && Alike(P.WarmEdges, Q.WarmEdges) && Alike(P.ClutterReach, Q.ClutterReach) && Alike(P.ClutterCopyOf, Q.ClutterCopyOf) && Alike(P.ClutterTwin, Q.ClutterTwin)
				&& P.ClutterCopies.Num() == Q.ClutterCopies.Num() && P.ThingCopies.Num() == Q.ThingCopies.Num() && P.ThingMeshes.Num() == Q.ThingMeshes.Num() && P.GroundKept.Num() == Q.GroundKept.Num()
				&& P.SwayingClutter.Num() == Q.SwayingClutter.Num() && P.SwayingThings.Num() == Q.SwayingThings.Num() && P.FarCrownCopies.Num() == Q.FarCrownCopies.Num() && P.CutShrubs.Num() == Q.CutShrubs.Num()
				&& P.bStalksMade == Q.bStalksMade && P.Tiles.Num() == Q.Tiles.Num(), Name + ": what the clutter and the camera ask of it later");
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		std::ostringstream All;
		All << In.rdbuf();
		Out = All.str();
		return static_cast<bool>(In);
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4) return 2;
	Stub::Game = std::this_thread::get_id();
	Stub::bTell = std::getenv("TELL") != nullptr;
	const std::string Content = Argv[1];
	Trial = Argv[2];
	// (the paints: which is which is all that is asked of them)
	std::map<std::string, UMaterialInstanceDynamic*> Inks;
	const auto Ink = [&Inks](const char* Name) { UMaterialInstanceDynamic*& One = Inks[Name]; return One ? One : One = StubNew<UMaterialInstanceDynamic>(); };
	for (int A = 3; A < Argc; ++A)
	{
		const std::string Arg = Argv[A];
		std::vector<std::string> Words;
		std::stringstream Rest(Arg.find('=') == std::string::npos ? "" : Arg.substr(Arg.find('=') + 1));
		for (std::string W; std::getline(Rest, W, ',');) Words.push_back(W);
		Words.resize(7);
		std::string Text, Error;
		LandFeed::Recording Rec;
		if (!ReadText(Content + "/Data/LandBattles/" + Arg.substr(0, Arg.find('=')) + ".json", Text) || !LandFeed::ReadRecording(Text, Rec, Error))
		{
			std::printf("%s: not read: %s\n", Argv[A], Error.c_str());
			return 1;
		}
		LandField::Field F = LandSight::FieldOf(Rec);
		F.Trial = Trial;
		if (!Words[0].empty())
		{
			F.Look = Words[0];
			F.Steppe = LandField::SteppeLay();
			Rec.Ground.Steppe.bOn = false;
		}
		if (!Words[1].empty()) F.Lat = std::atof(Words[1].c_str());
		if (!Words[2].empty()) F.Lon = std::atof(Words[2].c_str());
		if (!Words[3].empty()) F.Snow = std::atof(Words[3].c_str());
		if (!Words[4].empty()) F.Month = std::atoi(Words[4].c_str());
		if (!Words[5].empty()) F.Terrain = Words[5];
		if (!Words[6].empty()) F.Weather = Words[6];
		if (F.Steppe.bOn)
		{
			for (const char* Kit : { "Khata", "BurntChimney", "TelegraphPole", "WattleFence", "WellSweep", "Haystack", "Birch" }) ReadText(Content + "/Models/East/" + Kit + ".json", F.Steppe.Kit[Kit]);
		}
		else
		{
			std::string Folder;
			std::vector<std::string> Names;
			if (LandScape::KitWanted(F, Folder, Names))
				for (const std::string& Kit : Names) ReadText(Content + "/Models/" + Folder + "/" + Kit + ".json", F.Kit[Kit]);
		}
		F.Share = [](int Pieces, const std::function<void(int)>& Make) { ParallelFor(Pieces, [&Make](int32 Piece) { Make(Piece); }); };
		TSharedPtr<FLandBattleState> State = MakeShared<FLandBattleState>();
		State->Rec = Rec;
		State->Field = std::make_unique<LandField::Ground>(F);
		const auto LayIt = [&State, &Ink](int32 Quick, bool bStraight, int Cores)
		{
			FLaid Out;
			Stub::Cores = Cores;
			TheaterSpeed::Quick = Quick;
			TheaterSpeed::bStraightMesh = bStraight;
			StubNamed::All.clear();
			Kept.clear();
			ALandBattle* B = new ALandBattle(); // (never let go: its header names types that are not here)
			B->State = State;
			B->bWindOn = true;
			B->GroundInk = Ink("ground");
			B->ThingInk = Ink("thing");
			B->WallInk = Ink("wall");
			B->WoodInk = Ink("wood");
			B->BarkInk = Ink("bark");
			B->LivelyInk = Ink("lively");
			B->LivelyBarkInk = Ink("livelybark");
			B->LivelyLeafInk = Ink("livelyleaf");
			B->LivelyBoughInk = Ink("livelybough");
			B->PalmInk = Ink("palm");
			B->PalmBarkInk = Ink("palmbark");
			B->PalmLeafInk = Ink("palmleaf");
			B->PalmBoughInk = Ink("palmbough");
			B->LeafInk = Ink("leaf");
			B->BoughInk = Ink("bough");
			B->BladeInk = Ink("blade");
			B->BushInk = Ink("bush");
			B->GrainInk = Ink("grain");
			B->StalkInk = Ink("stalk");
			B->SlabInk = Ink("slab");
			B->SlabCornInk = Ink("slabcorn");
			if (LandParts::OnTrial("fieldrows")) B->FieldRowsMap = StubNew<UTexture2D>();
			const double Began = FPlatformTime::Seconds();
			B->LayField();
			Out.Ms = (FPlatformTime::Seconds() - Began) * 1000.0;
			Out.Battle = B;
			Out.Made = StubNamed::All;
			Out.Kept = Kept;
			for (size_t K = 0; K < Out.Made.size(); ++K)
			{
				Out.Number[Out.Made[K].second] = K + 1;
				if (const UStaticMesh* Mesh = dynamic_cast<const UStaticMesh*>(Out.Made[K].second))
				{
					++Out.Meshes;
					for (int32 L = 0; L < Mesh->GetRenderData()->LODResources.Num(); ++L) Out.Points += Mesh->GetRenderData()->LODResources[L].VertexBuffers.PositionVertexBuffer.V.size();
				}
				if (const UInstancedStaticMeshComponent* Some = dynamic_cast<const UInstancedStaticMeshComponent*>(Out.Made[K].second)) Out.Copies += static_cast<int>(Some->Places.size());
			}
			return Out;
		};
		const int Before = Faults, Most = static_cast<int>(std::max(1u, std::min(4u, std::thread::hardware_concurrency())));
		FLaid Old = LayIt(0, false, Most);
		Print = 1469598103934665603ull;
		for (const auto& One : Old.Made)
		{
			AddPrint(One.first.data(), One.first.size() * sizeof(wchar_t));
			if (const UStaticMesh* Mesh = dynamic_cast<const UStaticMesh*>(One.second)) PrintMesh(*Mesh);
			if (const UInstancedStaticMeshComponent* Some = dynamic_cast<const UInstancedStaticMeshComponent*>(One.second)) AddPrint(Some->Places.data(), Some->Places.size() * sizeof(FTransform)), AddPrint(&Some->CulledTo, 4), AddPrint(&Some->bShadow, 1);
		}
		AddPrint(Old.Kept.data(), Old.Kept.size());
		OldWay = 0;
		FLaid New = LayIt(4, false, Most);
		Compare(Old, New, Arg);
		Check(OldWay <= 1, Arg + ": every mesh but the plate of roots worked out ahead");
		FLaid Alone = LayIt(4, false, 1);
		Compare(Old, Alone, Arg + ", on one core");
		std::printf("%-46s %-10s %4zu made: %d meshes, %zu points, %d copies, print %016llx; %s; in %.0f ms as before, %.0f worked out ahead on one core, %.0f on %d\n", Argv[A], State->Field->LookWord(), Old.Made.size(), Old.Meshes, Old.Points,
			Old.Copies, static_cast<unsigned long long>(Print), Faults == Before ? "all the same" : "NOT THE SAME", Old.Ms, Alone.Ms, New.Ms, Most);
		StubKept::All.clear();
		Inks.clear();
	}
	std::printf("%s\n", Faults ? "NOT THE SAME LAYING" : "the same laying, worked out ahead or not");
	return Faults ? 1 : 0;
}
