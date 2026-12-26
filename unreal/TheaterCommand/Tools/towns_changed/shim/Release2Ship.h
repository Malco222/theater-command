#pragma once
#include "CoreMinimal.h"
namespace Release2Ship { enum class EKind { Launch, Option }; inline bool Ships(EKind, const char*) { return false; } }
