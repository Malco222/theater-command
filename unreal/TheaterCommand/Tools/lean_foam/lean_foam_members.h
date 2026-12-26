// (inside Tools/fleet_sea/scene_test.cpp's ASeaBattle, where lean_foam_test.cpp builds it: what DrawMarks and the foam's lean way
// use beside what that file's own functions do. The lean way's members are the game's own words, cut out by lean_cut.py.)
	TObjectPtr<UProceduralMeshComponent> Marks = nullptr;
	TObjectPtr<UMaterialInstanceDynamic> MarkInk = nullptr;
	TObjectPtr<UMaterialInstanceDynamic> FoamInk = nullptr;
	double WakeBright = 0.85;
	bool bMarksPool = false;
	SeaMarksPool::Shape FoamShape, MarksShape;
	bool bMarksPutAway = false;
	bool bTornFoam = true;
	void DrawMarks();
	/** (step 1(a)'s kept meshes: Tools/sea_waves/marks_pool_test.cpp plays them) */
	void DrawMarksPooled(const TArray<FVector>&, const TArray<FVector>&, const TArray<FVector2D>&, const TArray<FColor>&, const TArray<int32>&, TArray<FVector>&, TArray<FVector>&, TArray<FColor>&, TArray<int32>&, bool) {}
#include "lean_members.inc"
