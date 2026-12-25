#pragma once
#include "CoreMinimal.h"
#include <fstream>
#include <iterator>
struct FFileHelper
{
	static bool LoadFileToString(FString& Out, const char* Name)
	{
		std::ifstream In(Name, std::ios::binary);
		Out = FString(std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>()));
		return static_cast<bool>(In);
	}
};
