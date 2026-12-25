#include "Battle/FieldPaint.h"

#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "TheaterCommand.h"

namespace
{
	TAutoConsoleVariable<int32> CVarFieldPaint(
		TEXT("tc.Speed.FieldPaint"), 0,
		TEXT("1 draws a battle's houses, gear, stage ground and ships on the painted surface without the campaign map's own parts, which a battle never uses; 0 (as it comes, until the Mac has timed it) on the map's surface, as before. Read as a battle opens. The same picture either way."));

	UMaterialInterface* Form(const TCHAR* Name, UMaterialInterface* Map, bool& bTold)
	{
		if (CVarFieldPaint.GetValueOnGameThread() == 0)
		{
			return Map;
		}
		UMaterialInterface* Field = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Materials/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Field && !bTold)
		{
			bTold = true;
			UE_LOG(LogTheater, Warning, TEXT("Battle paint: /Game/Campaign/Materials/%s is missing (run Tools/build_content.sh): M_MapSurface stands in, the same to see and slower."), Name);
		}
		return Field ? Field : Map;
	}
}

namespace FieldPaint
{
	UMaterialInterface* Surface(UMaterialInterface* Map)
	{
		static bool bTold = false;
		return Form(TEXT("M_FieldSurface"), Map, bTold);
	}

	UMaterialInterface* Steel(UMaterialInterface* Map)
	{
		static bool bTold = false;
		return Form(TEXT("M_FieldSteel"), Map, bTold);
	}
}
