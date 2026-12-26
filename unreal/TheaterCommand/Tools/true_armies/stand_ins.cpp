// What the files under test call and the test does not need: the drawn side of the still meshes, the materials, the battles'
// effects, and the map's trees. (tc.Map.FlagsHome is on, as it comes.)
#include "Battle/AirScrew.h"
#include "Battle/AirShow.h"
#include "Campaign/ArmyPiece.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/TheaterStillMesh.h"
#include "Effects/BattleEffects.h"

UTheaterStillMesh::UTheaterStillMesh(const FObjectInitializer&) {}
FPrimitiveSceneProxy* UTheaterStillMesh::CreateSceneProxy() { return nullptr; }
void UTheaterStillMesh::CreateRenderState_Concurrent(FRegisterComponentContext*) {}
void UTheaterStillMesh::OnComponentDestroyed(bool) {}
void UTheaterStillMesh::BeginDestroy() {}
UTheaterStillMesh* UTheaterStillMesh::Make(UObject* Outer, const TCHAR* Kind) { return NewObject<UTheaterStillMesh>(Outer, FName(Kind)); }
int32 UTheaterStillMesh::PointsOf(UProceduralMeshComponent* Mesh, int32 Section)
{
	const FProcMeshSection* Its = Mesh ? Mesh->GetProcMeshSection(Section) : nullptr;
	return Its ? Its->ProcVertexBuffer.Num() : 0; // (the editing copy stays here: nothing leans in this test)
}

ACampaignMapActor::ACampaignMapActor() {}
void ACampaignMapActor::EndPlay(const EEndPlayReason::Type) {}
bool ACampaignMapActor::FlagsHomeWanted() { return true; }
void ACampaignMapActor::BuildTrees(const TSet<FIntPoint>*) {}
void ACampaignMapActor::SeamLaidAgain(const UProceduralMeshComponent*) {}
UMaterialInstanceDynamic* ACampaignMapActor::GetSolidMaterial(const FLinearColor&, float, float, float)
{
	static UMaterialInstanceDynamic Ink;
	return &Ink;
}
UMaterialInterface* ACampaignMapActor::GetFlagMaterial(const FString&, int32, bool)
{
	static UMaterialInstanceDynamic Cloth;
	return &Cloth;
}

void AirShow::SetOwnMachines(bool, const NationKit::Reach&) {}
AirScrew::DiscMade AirScrew::MakeDisc(double, int, bool) { return {}; }
AirScrew::DiscMade AirScrew::MakeBlurDisc(double, int) { return {}; }
FBattleEffects::~FBattleEffects() {}
bool FBattleFxRecipe::Find(const char*, double&) const { return false; }
bool FBattleFxRecipe::FindWord(const char*, std::string&) const { return false; }
