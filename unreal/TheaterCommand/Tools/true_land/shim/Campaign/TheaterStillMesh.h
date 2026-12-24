#pragma once
#include "../engine.h"

struct UTheaterStillMesh
{
	static UProceduralMeshComponent* Make(void*, const char*) { return new UProceduralMeshComponent; }
};
