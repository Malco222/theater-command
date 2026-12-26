#pragma once

#include "CoreMinimal.h"

class FCampaignGround;
class FCampaignMapData;
class FCampaignTerrain;
class UTexture2D;

/**
 * (Speed, 25 December 2026: tc.Speed.GroundAhead, 0 as it comes.) THE TABLE'S GROUND, BEGUN AS THE GAME STARTS.
 *
 * In all 176 launches in the Mac's logs of 24 December the engine takes 1.6 to 1.9 seconds from the start of the game's
 * module to the first line of ACampaignMapActor::BuildMap. The game's own thread loads libraries then and the other cores
 * have next to nothing to do; after it they are all wanted at once, for the map's ground and its paint. All of that is
 * worked out from files that are the same at both moments. With the switch on it is begun on threads of its own as the
 * module starts, and BuildMap takes what is done, waits for what is not, and makes for itself whatever was not begun or
 * no longer fits what it asks for:
 *   - the map's data (FCampaignMapData::Load), then Europe's shape and paint, and the smaller copies of its colour pictures;
 *   - the world's coarse sheet, its shape, its paint, its seam and its sea's edge (WorldJoin), and the copies of its pictures;
 *   - the six small patterns that repeat over the ground and the sea (CampaignTextures::MakeGroundDetail and the others);
 *   - the painted sheets of the land as it lies (TrueLand::Begin, which BuildMap would call).
 *
 * The same functions with the same numbers either way, so the table that stands is the same to the byte
 * (Tools/ground_ahead). At 0 nothing here runs and BuildMap makes everything itself, as before. Only in the game (-game or
 * a packaged one), never in the editor. Everything here is called from the game's own thread.
 *
 * The switch is read once, as the module starts, after the release 2 ship list has set its rows (Release2Ship.h).
 * "-TheaterSet=tc.Speed.GroundAhead=1" turns it on for a run; the game's own variables (tc.) that such a word names are
 * then set as the module starts and not only as the table is laid, since the painter's looks are read by the first who asks.
 */
namespace GroundAhead
{
	/** What the ground is made with: the map actor's height scale and the three switches it hands to the makers. What was begun with others is not taken. */
	struct FAsked
	{
		float VerticalScale = 1.0f;
		int32 HeightsOnce = 0;
		int32 RiversNear = 0;
		int32 SunMarch = 0;
	};

	/** The module's start: begins, if the switch is on. */
	void Begin();
	/** The module's end: waits for whatever is still at work. */
	void GoHome();

	/** The table is about to be built with these: what was begun with others is let go. Then the parts in the order the table is built in, each false where the table must make it itself. */
	void Open(const FAsked& Asked);
	bool TakeData(FCampaignMapData& Out);
	bool TakeTerrain(FCampaignTerrain& Out);
	bool TakePaint(FCampaignGround& Out);
	/** The world's coarse sheet, its last touches on it (WorldJoin::Finish). */
	bool TakeWorld(FCampaignTerrain& OutTerrain, FCampaignGround& OutPaint);
	/** One of the patterns: the one made ahead by the same maker, or made here. */
	void Pattern(void (*Make)(TArray<FColor>&), TArray<FColor>& Out);
	/** CampaignTextures::Create, with the picture's smaller copies as they were made ahead where these are the same pixels. */
	UTexture2D* Picture(int32 Width, int32 Height, const TArray<FColor>& Pixels, bool bColour, bool bTile, const FName& Name, bool bSharp = false);
	/** The table stands: what is left is let go, and the log says how long it waited. */
	void Close();
}
