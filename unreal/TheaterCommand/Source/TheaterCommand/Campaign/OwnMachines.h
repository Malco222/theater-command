#pragma once

#include "Battle/NationKit.h"
#include "CoreMinimal.h"

/**
 * The country's own machines in the game (Battle/NationKit.h has the table and the why): the row "ownmachines",
 * tc.Look.OwnMachines or "-TheaterOwnMachines". With it on, a nation that the rules give an unnamed light tank, fighter or
 * bomber is drawn with a type it had, on the unit cards, on the map and in every battle; off, with the three invented stand-ins,
 * as before. Read where a thing is drawn, and by each battle once as it is built. The names in the rules never change.
 */
namespace OwnMachines
{
	bool On();
	/** The years the nations' designers have reached, as the campaign's map last heard them, and the year of the rest: a battle's
	 * own, or the campaign's (none given). */
	NationKit::Reach Reached(int32 Year = 0);
	/** The model for a name that the stand-ins would be drawn for ("Fighter:GRE" becomes "P24:GRE"); any other name, or any with
	 * the row off, comes back as it was given. Year as Reached has it. */
	FString Named(const FString& Name, int32 Year = 0);
	/** An air battle begins: its flight core and its scene go by the row as it stands now, to the battle's end. */
	void TellAirShow(int32 Year);
	/** A country's own mark in layers, as its aircraft and tanks wear it: the art director's table, else the ones drawn by hand. */
	NationKit::Emblem EmblemOf(const FString& Tag);
	/** Its vehicles' paint and its mark, for the battles' own painters. */
	NationKit::Coat CoatOf(const FString& Tag);
}
