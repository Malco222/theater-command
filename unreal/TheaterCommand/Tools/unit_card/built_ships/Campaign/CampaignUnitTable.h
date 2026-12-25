#pragma once

#include "CoreMinimal.h"

/** The art director's table, as far as the ships ask it: a great navy has her own layouts, any other the plain ones. */
namespace UnitTable
{
	inline bool IsLoaded() { return true; }
	inline bool Hull(const FString&, FLinearColor&) { return false; }
	inline FString Own(const FString& Tag)
	{
		for (const char* const Great : { "UK", "USA", "GER", "JAP", "JPN", "ITA", "FRA" })
		{
			if (Tag == Great) return Tag;
		}
		return "none";
	}
	inline FString BattleshipOf(const FString& Tag) { return Own(Tag); }
	inline FString CruiserOf(const FString& Tag) { return Own(Tag); }
}
