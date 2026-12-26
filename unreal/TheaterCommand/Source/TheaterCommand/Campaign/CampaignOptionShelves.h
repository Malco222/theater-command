#pragma once

#include "CoreMinimal.h"

/**
 * (Release 2, tc.UI.OptionShelves; Brian, 16 December 2026, of the campaign: "its still very big and cluttered", "easy,
 * intuitive, and fun"; the Mac's pictures of 22 December 2026: OPTIONS inside a war showed 8 rows and a plate that read
 * "158 MORE", one list with no headings, so a switch his cards promise "you can turn it off in Options" stood
 * dozens of presses down.) The OPTIONS page's rows, sorted onto shelves by subject. The page shows the shelves as
 * low bars under its opening line, five to a line, one of them open, and under them that shelf's rows alone. A bar's
 * words are kept to eighteen letters, which is what a fifth of the page's width holds.
 *
 * Which shelf a row stands on is decided here and nowhere else, by the row's id, so that the list of rows itself
 * (ACampaignPlayerController::GetOptions and the release 2 ship list) is not touched by it:
 *   1. a row named in Places stands where that says;
 *   2. a row of the ship list says its subject before the colon of its name ("Map: ...", "Battle looks: ...");
 *   3. a row neither knows is guessed from a word in its id;
 *   4. and what is left stands on the last shelf, OTHER RULES. No row is ever left off the page.
 * A new row therefore needs no line here to be shown; a line in Places puts it where it belongs.
 */
namespace OptionShelves
{
	struct FShelf
	{
		const TCHAR* Key;  // what the page remembers as the open shelf
		const TCHAR* Name; // the bar's words (each unlike any other button's, so that a picture step can press it)
		const TCHAR* Tip;
	};

	struct FPlace
	{
		const TCHAR* Id;
		const TCHAR* Shelf;
	};

	inline const FShelf* Shelves(int32& OutCount)
	{
		static const FShelf List[] = {
			{ TEXT("war"), TEXT("THIS WAR"), TEXT("Choices that belong to the war you are playing and are saved with it: the cabinet, your office, how much of the war is on your own desk.") },
			{ TEXT("screen"), TEXT("THE SCREEN"), TEXT("How big the screen's parts stand, the small map and the compass, how the map slides, its bars and boards, the adviser, and the notes a battle gives a general.") },
			{ TEXT("map"), TEXT("THE CAMPAIGN MAP"), TEXT("How the map of the war looks and what stands on it: its light and colors, ships under way, and the map's own pieces of release 2.") },
			{ TEXT("month"), TEXT("THE MONTH'S END"), TEXT("What you are shown and asked as a month ends: the other nations' moves, the month's report, the stops near you.") },
			{ TEXT("sound"), TEXT("SOUND AND FILM"), TEXT("Music, sounds, a battle's own sound, the narrator, the newsreels, the short flights over the map and a battle's film shots.") },
			{ TEXT("armies"), TEXT("ARMIES AND SUPPLY"), TEXT("The rules of the armies in a grand war: corps and their names, tanks and guns, the line and its rearguards; and how they are fed, by columns, trucks, dumps and ships.") },
			{ TEXT("towns"), TEXT("TOWNS AND TRADE"), TEXT("Towns and what they build, occupied land, and trade between countries at war and at peace.") },
			{ TEXT("sea"), TEXT("THE SEA"), TEXT("The rules of fleets in a grand war, and how a battle at sea looks.") },
			{ TEXT("air"), TEXT("THE AIR"), TEXT("Air units and their crews, raids and what meets them over a town, and the weather they fly in.") },
			{ TEXT("spies"), TEXT("THE SECRET WAR"), TEXT("Your secret service and what it can do: agents, dummy armies, prisoners, patrols and intercepts.") },
			{ TEXT("rivals"), TEXT("COMPUTER COUNTRIES"), TEXT("How the countries the computer plays think and what they may know: their preparations, their spies, their fog, their chances taken.") },
			{ TEXT("battle"), TEXT("BATTLE LOOKS"), TEXT("How a battle on land looks: the soldiers, the tanks and trucks, the villages and the cities.") },
			{ TEXT("fields"), TEXT("FIELDS AND TREES"), TEXT("The country a battle on land is fought in: fields, crops and grass, woods and hedges, hills, rivers and roads.") },
			{ TEXT("effects"), TEXT("BATTLE EFFECTS"), TEXT("Wind, sun and cloud, rain and snow, smoke, fire and wreckage in a battle.") },
			{ TEXT("speed"), TEXT("SPEED"), TEXT("Choices that trade a little of the picture for a smoother game.") },
			{ TEXT("other"), TEXT("OTHER RULES"), TEXT("Rows that stand on no other shelf yet.") },
		};
		OutCount = UE_ARRAY_COUNT(List);
		return List;
	}

	inline const FPlace* Places(int32& OutCount)
	{
		static const FPlace List[] = {
			// ---- SOUND AND FILM (the film camera of a battle at sea; THE SEA was full, with 40 rows, in the version after 26 December 2026)
			{ TEXT("r2:seagrand"), TEXT("sound") }, { TEXT("r2:seaaboard"), TEXT("sound") }, { TEXT("r2:seaepic"), TEXT("sound") }, { TEXT("r2:seaopening"), TEXT("sound") },
			{ TEXT("r2:seadrench"), TEXT("sound") }, { TEXT("r2:seaunder"), TEXT("sound") },
			// ---- THIS WAR
			{ TEXT("cabinet"), TEXT("war") }, { TEXT("office"), TEXT("war") }, { TEXT("depth"), TEXT("war") }, { TEXT("wholeworld"), TEXT("war") },
			{ TEXT("parleyrule"), TEXT("war") }, { TEXT("cederule"), TEXT("war") }, { TEXT("afterwarrule"), TEXT("war") }, { TEXT("anywarrule"), TEXT("war") }, { TEXT("warmeetingrule"), TEXT("war") }, { TEXT("joinwarrule"), TEXT("war") }, { TEXT("goodnamerule"), TEXT("war") }, { TEXT("exilerule"), TEXT("war") },
			{ TEXT("cabinetalarmrule"), TEXT("war") }, { TEXT("nextaimrule"), TEXT("war") }, { TEXT("annexasksrule"), TEXT("war") }, { TEXT("staffspendsrule"), TEXT("war") }, { TEXT("labgoalsrule"), TEXT("war") },
			// ---- THE SCREEN
			{ TEXT("screensize"), TEXT("screen") }, { TEXT("smallmap"), TEXT("screen") }, { TEXT("compass"), TEXT("screen") }, { TEXT("edge"), TEXT("screen") },
			{ TEXT("trackpadslide"), TEXT("screen") }, { TEXT("adviser"), TEXT("screen") }, { TEXT("r2:shortpages"), TEXT("screen") },
			// (THE CAMPAIGN MAP had grown to 42 rows on 26 December 2026, with the sailing ships: its bars, boards and gestures stand here)
			{ TEXT("r2:trackpad"), TEXT("screen") }, { TEXT("r2:onepanel"), TEXT("screen") }, { TEXT("r2:slimbar"), TEXT("screen") },
			{ TEXT("r2:boards"), TEXT("screen") }, { TEXT("r2:builddoor"), TEXT("screen") },
			// ---- THE CAMPAIGN MAP
			{ TEXT("colour"), TEXT("map") }, { TEXT("day"), TEXT("map") }, { TEXT("lamp"), TEXT("map") }, { TEXT("sail"), TEXT("map") }, { TEXT("wakes"), TEXT("map") },
			{ TEXT("marked"), TEXT("map") },
			// ---- THE MONTH'S END
			{ TEXT("watch"), TEXT("month") }, { TEXT("enemymoves"), TEXT("month") }, { TEXT("alliesnear"), TEXT("month") }, { TEXT("takeme"), TEXT("month") },
			{ TEXT("cornerpings"), TEXT("month") }, { TEXT("showsfirst"), TEXT("month") }, { TEXT("cardself"), TEXT("month") }, { TEXT("askend"), TEXT("month") },
			{ TEXT("readynotice"), TEXT("month") }, { TEXT("scramble"), TEXT("month") }, { TEXT("subscene"), TEXT("month") }, { TEXT("diaryrule"), TEXT("month") },
			// (THE CAMPAIGN MAP had grown to 41 rows on 24 December 2026: what a month's end shows and how it goes by stands here)
			{ TEXT("r2:monthcard"), TEXT("month") }, { TEXT("r2:smoothmonth"), TEXT("month") }, { TEXT("r2:monthaside"), TEXT("month") }, { TEXT("r2:quietmonths"), TEXT("month") },
			// ---- SOUND AND FILM
			{ TEXT("music"), TEXT("sound") }, { TEXT("loud"), TEXT("sound") }, { TEXT("sounds"), TEXT("sound") }, { TEXT("newsreels"), TEXT("sound") },
			{ TEXT("narrator"), TEXT("sound") }, { TEXT("briefing"), TEXT("sound") }, { TEXT("moments"), TEXT("sound") },
			{ TEXT("r2:shipanswers"), TEXT("sound") }, { TEXT("r2:mapair"), TEXT("sound") }, { TEXT("r2:armyanswers"), TEXT("sound") },
			// ---- ARMIES
			{ TEXT("nicknames"), TEXT("armies") }, { TEXT("breakuprule"), TEXT("armies") }, { TEXT("teamsrule"), TEXT("armies") }, { TEXT("quickbuildrule"), TEXT("towns") }, { TEXT("wishrule"), TEXT("armies") }, { TEXT("forcesrule"), TEXT("armies") }, { TEXT("rearguardrule"), TEXT("armies") },
			{ TEXT("rearbridgesrule"), TEXT("armies") }, { TEXT("heldlinerule"), TEXT("armies") }, { TEXT("armisticearmyrule"), TEXT("armies") }, { TEXT("wornoutrule"), TEXT("armies") },
			{ TEXT("hospitalsrule"), TEXT("armies") }, { TEXT("vetcadresrule"), TEXT("armies") }, { TEXT("rushrule"), TEXT("armies") }, { TEXT("refillrule"), TEXT("armies") },
			{ TEXT("retrainrule"), TEXT("armies") }, { TEXT("owncorpsrule"), TEXT("armies") }, { TEXT("traitsrule"), TEXT("armies") }, { TEXT("habitsrule"), TEXT("armies") },
			{ TEXT("handdownrule"), TEXT("armies") }, { TEXT("groupsrule"), TEXT("armies") }, { TEXT("gunsbyresearchrule"), TEXT("armies") }, { TEXT("realluckrule"), TEXT("armies") },
			{ TEXT("tankstandrule"), TEXT("armies") }, { TEXT("tankworthrule"), TEXT("armies") }, { TEXT("pressedtanksrule"), TEXT("armies") },
			{ TEXT("fromwaitrule"), TEXT("armies") }, { TEXT("takenheldrule"), TEXT("armies") }, { TEXT("postroomrule"), TEXT("armies") }, { TEXT("widerrule"), TEXT("armies") },
			// (and their supply, a heading of its own until 25 December 2026)
			{ TEXT("columns"), TEXT("armies") }, { TEXT("logistics:lorryShift"), TEXT("armies") }, { TEXT("logistics:wagons"), TEXT("armies") }, { TEXT("logistics:dumps"), TEXT("armies") },
			{ TEXT("dumpfiresrule"), TEXT("armies") }, { TEXT("truereachrule"), TEXT("armies") },
			// ---- TOWNS AND TRADE
			{ TEXT("settledtownsrule"), TEXT("towns") }, { TEXT("secondyardrule"), TEXT("towns") }, { TEXT("towntitlesrule"), TEXT("towns") }, { TEXT("townsgrowrule"), TEXT("towns") },
			{ TEXT("governorsrule"), TEXT("towns") }, { TEXT("railtownsrule"), TEXT("towns") }, { TEXT("evacworksrule"), TEXT("towns") }, { TEXT("builderssoldiersrule"), TEXT("towns") },
			{ TEXT("townqueuerule"), TEXT("towns") }, { TEXT("squeezerule"), TEXT("towns") }, { TEXT("breadrule"), TEXT("towns") }, { TEXT("atomrule"), TEXT("towns") }, { TEXT("bargainsrule"), TEXT("towns") },
			{ TEXT("splitsalerule"), TEXT("towns") }, { TEXT("borderwatchrule"), TEXT("towns") }, { TEXT("surplusrule"), TEXT("towns") },
			// ---- THE SEA
			{ TEXT("fleetattackrule"), TEXT("sea") }, { TEXT("taskforcerule"), TEXT("sea") }, { TEXT("shadowrule"), TEXT("sea") }, { TEXT("voyagelogrule"), TEXT("sea") },
			{ TEXT("sailorsrule"), TEXT("sea") }, { TEXT("ownwaterrule"), TEXT("sea") }, { TEXT("seaordersrule"), TEXT("sea") }, { TEXT("seanightsrule"), TEXT("sea") }, { TEXT("seagunsrule"), TEXT("sea") }, { TEXT("seaminesrule"), TEXT("sea") }, { TEXT("heavyseasrule"), TEXT("sea") },
			{ TEXT("shadowrelayrule"), TEXT("sea") }, { TEXT("seekoncerule"), TEXT("sea") }, { TEXT("beatreachrule"), TEXT("sea") }, { TEXT("carrierstrikerule"), TEXT("sea") },
			{ TEXT("wingbydaterule"), TEXT("sea") }, { TEXT("fleetwhyrule"), TEXT("month") }, { TEXT("shorefreerule"), TEXT("sea") }, { TEXT("berthsrule"), TEXT("sea") }, { TEXT("neutralportsrule"), TEXT("sea") },
			{ TEXT("secondwaverule"), TEXT("armies") }, { TEXT("cityshorerule"), TEXT("armies") }, { TEXT("wayoverrule"), TEXT("armies") }, { TEXT("rifleworksrule"), TEXT("towns") }, { TEXT("deckswaitrule"), TEXT("sea") }, { TEXT("truewatchrule"), TEXT("month") },
			// ---- THE AIR
			{ TEXT("airnames"), TEXT("air") }, { TEXT("crewrollrule"), TEXT("air") }, { TEXT("raidfogrule"), TEXT("air") }, { TEXT("citydefencesrule"), TEXT("air") },
			{ TEXT("sheltersrule"), TEXT("air") }, { TEXT("bombedbuildingsrule"), TEXT("air") }, { TEXT("weatherrule"), TEXT("air") }, { TEXT("stormwaitrule"), TEXT("air") }, { TEXT("wxstationsrule"), TEXT("air") }, { TEXT("cratedairrule"), TEXT("air") }, { TEXT("groundedrule"), TEXT("air") },
			// ---- THE SECRET WAR
			{ TEXT("secretwar"), TEXT("spies") }, { TEXT("spydroprule"), TEXT("spies") }, { TEXT("spycoverrule"), TEXT("spies") }, { TEXT("spyradiorule"), TEXT("spies") },
			{ TEXT("dummyrule"), TEXT("spies") }, { TEXT("armsrule"), TEXT("spies") }, { TEXT("swaprule"), TEXT("spies") }, { TEXT("liesrule"), TEXT("spies") },
			{ TEXT("prisonersrule"), TEXT("spies") }, { TEXT("patrolsrule"), TEXT("spies") }, { TEXT("papersrule"), TEXT("spies") }, { TEXT("interceptsrule"), TEXT("spies") },
			{ TEXT("silencerule"), TEXT("spies") }, { TEXT("escaperule"), TEXT("spies") },
			// ---- COMPUTER COUNTRIES
			{ TEXT("preparesrule"), TEXT("rivals") }, { TEXT("spystaffrule"), TEXT("rivals") }, { TEXT("enemydummyrule"), TEXT("rivals") }, { TEXT("dummycheckrule"), TEXT("rivals") },
			{ TEXT("retoolsrule"), TEXT("rivals") }, { TEXT("stafffogrule"), TEXT("rivals") }, { TEXT("openingsrule"), TEXT("rivals") }, { TEXT("rousedrule"), TEXT("rivals") }, { TEXT("armclockrule"), TEXT("rivals") }, { TEXT("noscriptrule"), TEXT("rivals") }, { TEXT("rivalrule"), TEXT("rivals") },
			{ TEXT("capturedrule"), TEXT("rivals") }, { TEXT("foreseenrule"), TEXT("rivals") }, { TEXT("roadsrule"), TEXT("rivals") },
			{ TEXT("postsrule"), TEXT("rivals") }, { TEXT("coastheldrule"), TEXT("rivals") }, { TEXT("twooceansrule"), TEXT("rivals") }, { TEXT("secondfrontrule"), TEXT("rivals") }, { TEXT("ownarmyrule"), TEXT("rivals") }, { TEXT("hitbackrule"), TEXT("rivals") }, { TEXT("colonyhelprule"), TEXT("rivals") }, { TEXT("sidewarrule"), TEXT("rivals") }, { TEXT("shipsoutrule"), TEXT("rivals") },
			{ TEXT("isleguardrule"), TEXT("rivals") }, { TEXT("nextwarrule"), TEXT("rivals") }, { TEXT("fleetfrontrule"), TEXT("rivals") }, { TEXT("islekeeprule"), TEXT("rivals") }, { TEXT("farquayrule"), TEXT("rivals") }, { TEXT("farsailrule"), TEXT("rivals") }, { TEXT("farrailrule"), TEXT("rivals") }, { TEXT("farshipsrule"), TEXT("rivals") }, { TEXT("escortsjoinrule"), TEXT("rivals") }, { TEXT("openfrontrule"), TEXT("rivals") }, { TEXT("quietfrontsrule"), TEXT("rivals") },
			// (how the units look, on their cards and in battle)
			{ TEXT("r2:ownmachines"), TEXT("armies") }, { TEXT("r2:cardpaint"), TEXT("armies") },
			// ---- THE AIR (THE CAMPAIGN MAP would have grown to 41 rows on 26 December 2026, with the real warships: how a raid looks on the map stands with the raids)
			{ TEXT("r2:trueraid"), TEXT("air") }, { TEXT("r2:nightraid"), TEXT("air") }, { TEXT("r2:flakring"), TEXT("air") },
			// ---- THE SEA (how the ships themselves look)
			{ TEXT("r2:shipplates"), TEXT("sea") },
			// ---- SOUND AND FILM (a battle's own sounds, which stood with its effects until that heading had 28 rows, 25 December 2026)
			{ TEXT("r2:soundtravel"), TEXT("sound") }, { TEXT("r2:soundtails"), TEXT("sound") }, { TEXT("r2:soundecho"), TEXT("sound") }, { TEXT("r2:soundsnow"), TEXT("sound") },
			{ TEXT("r2:battleair"), TEXT("sound") }, { TEXT("r2:deepsound"), TEXT("sound") }, { TEXT("r2:shipalarm"), TEXT("sound") }, { TEXT("r2:undersound"), TEXT("sound") },
			// ---- FIELDS AND TREES (the country of BATTLE LOOKS, which had grown to 42 rows, and to 58 with the looks that still wait for
			// their yes, 25 December 2026; "Battle fields:" rows stand here by their subject)
			{ TEXT("r2:spruce"), TEXT("fields") }, { TEXT("r2:sprucedepth"), TEXT("fields") }, { TEXT("r2:edge"), TEXT("fields") }, { TEXT("r2:plain"), TEXT("fields") }, { TEXT("r2:america"), TEXT("fields") },
			{ TEXT("r2:leaftrees"), TEXT("fields") }, { TEXT("r2:filmtrees"), TEXT("fields") }, { TEXT("r2:gritty"), TEXT("fields") }, { TEXT("r2:rollingground"), TEXT("fields") }, { TEXT("r2:farhills"), TEXT("fields") },
			{ TEXT("r2:bankfaces"), TEXT("fields") }, { TEXT("r2:worndown"), TEXT("fields") }, { TEXT("r2:openroads"), TEXT("fields") }, { TEXT("r2:farcrowns"), TEXT("fields") }, { TEXT("r2:climate"), TEXT("fields") },
			{ TEXT("r2:rivers"), TEXT("fields") }, { TEXT("r2:riverwater"), TEXT("fields") }, { TEXT("r2:thickgrass"), TEXT("fields") }, { TEXT("r2:snowmud"), TEXT("fields") }, { TEXT("r2:fieldrows"), TEXT("fields") }, { TEXT("r2:rice"), TEXT("fields") },
			{ TEXT("r2:outskirts"), TEXT("fields") }, { TEXT("r2:yards"), TEXT("fields") }, { TEXT("r2:desertland"), TEXT("fields") }, { TEXT("r2:trigh"), TEXT("fields") },
			{ TEXT("r2:daysmoke"), TEXT("battle") }, { TEXT("r2:filmdust"), TEXT("battle") }, // (smoke in the day's own light; BATTLE EFFECTS is full since the update after 26 December's)
			// ---- BATTLE EFFECTS (the weather over a battle; BATTLE LOOKS had grown to 42 rows on 24 December 2026)
			{ TEXT("r2:wind"), TEXT("effects") }, { TEXT("r2:cloudshadows"), TEXT("effects") }, { TEXT("r2:sunshafts"), TEXT("effects") },
			{ TEXT("r2:screenfilm"), TEXT("effects") }, // (the sun's, the fire's and the smoke screens')
			{ TEXT("r2:openhatches"), TEXT("battle") }, { TEXT("r2:whitewash"), TEXT("battle") }, { TEXT("r2:anyyear"), TEXT("battle") }, { TEXT("r2:allmarks"), TEXT("battle") }, { TEXT("r2:realmarks"), TEXT("battle") }, // (a tank's own, close up; back on BATTLE LOOKS, which has room again, 26 December 2026)
			{ TEXT("r2:loosesoil"), TEXT("fields") }, { TEXT("r2:medwall"), TEXT("fields") }, { TEXT("r2:lowsunshade"), TEXT("battle") }, { TEXT("r2:ruinash"), TEXT("fields") }, // (the ground itself; they made room on BATTLE LOOKS for the three rows of the tanks' coats and marks)
			{ TEXT("r2:hotscraps"), TEXT("effects") }, { TEXT("r2:launchers"), TEXT("effects") }, { TEXT("r2:tanksmoke"), TEXT("effects") }, // (what a shell leaves in the ground, and what it throws)
			{ TEXT("r2:filmsky"), TEXT("effects") }, { TEXT("r2:hours"), TEXT("effects") }, { TEXT("r2:falling"), TEXT("effects") }, { TEXT("r2:fallingsnow"), TEXT("effects") }, { TEXT("r2:longshadows"), TEXT("effects") }, // (the sky's)
			// (and the smoke, fire and wreckage of a battle at sea: THE SEA had grown to 41 with the living crews, 25 December 2026)
			{ TEXT("r2:seafire"), TEXT("effects") }, { TEXT("r2:seastruck"), TEXT("effects") }, { TEXT("r2:seagunsmoke"), TEXT("effects") }, { TEXT("r2:seafunnels"), TEXT("effects") }, { TEXT("r2:seawreckage"), TEXT("effects") }, { TEXT("r2:seamagazine"), TEXT("effects") }, { TEXT("r2:seafling"), TEXT("effects") }, { TEXT("r2:seaspray"), TEXT("effects") }, { TEXT("r2:hullsea"), TEXT("effects") }, { TEXT("r2:sinkfoam"), TEXT("effects") }, { TEXT("r2:seasplashes"), TEXT("effects") }, { TEXT("r2:splashfilm"), TEXT("effects") }, { TEXT("r2:seatorpedo"), TEXT("effects") },
		};
		OutCount = UE_ARRAY_COUNT(List);
		return List;
	}

	inline int32 Count()
	{
		int32 Num = 0;
		Shelves(Num);
		return Num;
	}

	inline const FShelf& At(int32 Index)
	{
		int32 Num = 0;
		const FShelf* List = Shelves(Num);
		return List[FMath::Clamp(Index, 0, Num - 1)];
	}

	/**
	 * (Release 2, tc.UI.OptionBrief; the Mac's pictures of 23 December 2026: under a heading the page showed four switch
	 * cards, each a wall of ten to thirteen lines of small type, and a plate "8 MORE" for a shelf of twelve.) What a
	 * switch's card says of it at a glance: the beginning of its words, kept to the lines the page gives it (Room letters
	 * at most). Its first sentence whole where that has the room; else the words that fit, and three full
	 * stops. The words in full are the card's tip, read by resting the pointer on it.
	 */
	inline FString Brief(const FString& Blurb, int32 Room)
	{
		const int32 Whole = Blurb.Len();
		int32 Ends = Whole; // (the first sentence: to its full stop, where a space or the end follows)
		for (int32 Spot = 0; Spot < Whole; ++Spot)
		{
			if (Blurb[Spot] == TEXT('.') && (Spot + 1 == Whole || Blurb[Spot + 1] == TEXT(' ')))
			{
				Ends = Spot + 1;
				break;
			}
		}
		if (Ends <= Room || Room < 8)
		{
			return Blurb.Left(Ends);
		}
		// Too long: cut after the last whole word that leaves room for the three full stops.
		int32 Cut = Room - 3;
		for (int32 Spot = Cut; Spot > 0; --Spot)
		{
			if (Blurb[Spot] == TEXT(' '))
			{
				Cut = Spot;
				break;
			}
		}
		while (Cut > 1 && (Blurb[Cut - 1] == TEXT(' ') || Blurb[Cut - 1] == TEXT(',') || Blurb[Cut - 1] == TEXT(';') || Blurb[Cut - 1] == TEXT(':')))
		{
			--Cut;
		}
		return Blurb.Left(Cut) + TEXT("...");
	}

	/** The shelf of that key, or INDEX_NONE. */
	inline int32 Find(const FString& Key)
	{
		int32 Num = 0;
		const FShelf* List = Shelves(Num);
		for (int32 Index = 0; Index < Num; ++Index)
		{
			if (FCString::Strcmp(*Key, List[Index].Key) == 0)
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	/** The shelf a row stands on, by its id and its name as the page shows it. Always a shelf: see the four steps above. */
	inline int32 Of(const FString& Id, const FString& Name)
	{
		int32 PlaceNum = 0;
		const FPlace* Placed = Places(PlaceNum);
		for (int32 Index = 0; Index < PlaceNum; ++Index)
		{
			if (FCString::Strcmp(*Id, Placed[Index].Id) == 0)
			{
				const int32 Named = Find(Placed[Index].Shelf);
				if (Named != INDEX_NONE)
				{
					return Named;
				}
			}
		}
		// (The longer beginnings first: "Battle sound:" before "Battle". "Battle:" is a note or a map a general is handed.)
		static const TCHAR* const Subjects[][2] = {
			{ TEXT("Map:"), TEXT("map") }, { TEXT("Front door:"), TEXT("screen") }, { TEXT("Speed:"), TEXT("speed") },
			{ TEXT("Sea looks:"), TEXT("sea") }, { TEXT("Sea battle"), TEXT("sea") }, { TEXT("Air looks:"), TEXT("air") }, { TEXT("Air battle"), TEXT("air") },
			{ TEXT("Battle sound:"), TEXT("effects") }, { TEXT("Battle effects:"), TEXT("effects") }, { TEXT("Battle camera:"), TEXT("sound") },
			{ TEXT("Battle screen:"), TEXT("screen") }, { TEXT("Battle:"), TEXT("screen") }, { TEXT("Battle fields:"), TEXT("fields") }, { TEXT("Battle"), TEXT("battle") },
		};
		for (const auto& Subject : Subjects)
		{
			if (Name.StartsWith(Subject[0], ESearchCase::CaseSensitive))
			{
				return Find(Subject[1]);
			}
		}
		static const TCHAR* const Hints[][2] = {
			{ TEXT("spy"), TEXT("spies") }, { TEXT("fleet"), TEXT("sea") }, { TEXT("sea"), TEXT("sea") }, { TEXT("ship"), TEXT("sea") },
			{ TEXT("air"), TEXT("air") }, { TEXT("raid"), TEXT("air") }, { TEXT("town"), TEXT("towns") }, { TEXT("supply"), TEXT("armies") },
			{ TEXT("staff"), TEXT("rivals") }, { TEXT("enemy"), TEXT("rivals") }, { TEXT("corps"), TEXT("armies") }, { TEXT("tank"), TEXT("armies") },
		};
		for (const auto& Hint : Hints)
		{
			if (Id.Contains(Hint[0], ESearchCase::IgnoreCase))
			{
				return Find(Hint[1]);
			}
		}
		return Find(TEXT("other"));
	}

	/**
	 * A row's name as its card shows it under an open shelf (26 December 2026): "Battle looks: tank markings" stood under
	 * the heading BATTLE LOOKS, thirty times on one shelf, and many a name took a second line for it. The subject before
	 * the colon goes where the heading already says it, and what is left begins with a capital. Everything else that reads
	 * a row's name (Of, the log, the notices) reads it whole.
	 */
	inline FString Plain(const FString& ShelfKey, const FString& Name)
	{
		static const TCHAR* const Said[][2] = {
			{ TEXT("map"), TEXT("Map: ") }, { TEXT("month"), TEXT("Map: ") }, { TEXT("speed"), TEXT("Speed: ") },
			{ TEXT("sea"), TEXT("Sea looks: ") }, { TEXT("sea"), TEXT("Sea battles: ") }, { TEXT("sea"), TEXT("Battle looks: ") },
			{ TEXT("air"), TEXT("Air looks: ") }, { TEXT("air"), TEXT("Air battles: ") },
			{ TEXT("battle"), TEXT("Battle looks: ") }, { TEXT("fields"), TEXT("Battle looks: ") }, { TEXT("fields"), TEXT("Battle fields: ") },
			{ TEXT("effects"), TEXT("Battle looks: ") }, { TEXT("effects"), TEXT("Battle effects: ") },
		};
		for (const auto& Each : Said)
		{
			if (ShelfKey == Each[0] && Name.StartsWith(Each[1], ESearchCase::CaseSensitive))
			{
				const FString Rest = Name.Mid(FCString::Strlen(Each[1]));
				return Rest.Left(1).ToUpper() + Rest.Mid(1);
			}
		}
		return Name;
	}
}
