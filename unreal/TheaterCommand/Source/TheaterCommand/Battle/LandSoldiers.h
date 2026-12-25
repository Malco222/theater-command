#pragma once

#include "CoreMinimal.h"
#include "Battle/LandFeed.h"
#include "Battle/LandMen.h"

#include <memory>
#include <string>

/**
 * A land battle's soldier files (Content/Models/Soldiers): which of them a battle asks for, and each one read, his poses
 * made, his cloth put on him and his gore twin after him. Until 25 December 2026 all of it stood in ALandBattle::MakeMen,
 * which still tells the log of it and hands the men to the crowd.
 *
 * (Speed, tc.Speed.QuickField, its 1.) A file is 7 to 11 MB of numbers, 90 ms of the game thread's time each, and its twin
 * 55 to 70 more: at Normandy ten files and eight twins, 1.35 of the 7.4 seconds that the campaign's map stood still on the
 * Mac before the battlefield came (24 December 2026). None of it asks anything of the engine but the bytes of a file, so
 * FAhead reads them on the other cores while the game thread shapes the ground.
 */
namespace LandSoldiers
{
	/** How a battle reads its files: MakeMen's switches, the same for all of them. */
	struct FHow
	{
		bool bWorn = false;        // with their wear and weather (WholeLook::WornOn)
		bool bCloth = false;       // dressed in cloth where a dressed file is there (-TheaterLandClothMen, with its two inks)
		bool bWinterCloth = false; // and the winter dress too (-TheaterLandWinterCloth)
		bool bDetail = false;      // the detailed man in his army's place (-TheaterLandDetailMen)
		bool bCrouch = false;      // men under fire on a knee or flat (LandMenCrouch.h)
		bool bTrench = false;      // men up at a trench's wall (LandMenTrench.h)
		bool bGore = false;        // each file's gore twin (-TheaterLandGore)
		bool bTorn = false;        // dressed in cloth that tears
		bool operator==(const FHow&) const = default;
	};

	/** One of the files read. The words are said by MakeMen, on the game thread. */
	struct FMan
	{
		/** The man himself; none where there is no such file, or it could not be read (bWrong, and Wrong says why). */
		std::shared_ptr<LandMen::Soldier> File;
		bool bWrong = false;
		std::string Wrong;
		/** He is the detailed one; or that one is there and could not be read, and he is the usual one. */
		bool bDetail = false, bDetailWrong = false;
		std::string DetailWrong;
		/** The poses made of his own clips. */
		bool bCrouch = false, bTrench = false;
		/** A dressed file is his to wear; and it could not be put on him. */
		bool bDress = false, bDressWrong = false;
		std::string DressWrong;
	};

	/** A man's gore twin (soldier_<ARMY>_gore.json). */
	struct FTwin
	{
		/** No such file: none. bRead: it could be read (else Wrong). */
		std::shared_ptr<LandMen::Soldier> File;
		bool bRead = false;
		std::string Wrong;
		/** Dressed as his file's men are; or he should be and could not. */
		bool bTorn = false, bTornWrong = false;
		std::string TornWrong;
	};

	/** The files a battle asks for, by the name between "soldier_" and ".json": its sides' armies, their stand-ins, their
	 * dress for the front and the season, and each army's other men. Many of them have no file, and are passed over. Rows:
	 * a crowd that has read armies.json. bSectionGunners: the sections' machine gunners too (the trial "gunners"). */
	TSet<FString> FilesOf(const LandFeed::Recording& Rec, const LandMen::Crowd& Rows, bool bSectionGunners);

	/** A file's text as its bytes stand (these are plain UTF-8: to read 10 MB of numbers into Unreal's two-byte letters and
	 * back again was a sixth of a soldier's file; one in two-byte letters still goes that way round). On any thread. The
	 * tanks' files are read so too under tc.Speed.QuickField. */
	bool TextOf(const FString& Path, std::string& Out);
	/** One file read. On any thread. */
	FMan Read(const FString& Army, const FHow& How);
	/** The twin of a man read so, dressed as he is. On any thread; Own is only read. bDetail: Own is the detailed one. */
	FTwin ReadTwin(const FString& Army, const FHow& How, const LandMen::Soldier& Own, bool bDetail);

	/** All of a battle's files read by the engine's workers, a task a file, his twin after him. Begun on the game thread and
	 * asked there; it waits for its tasks before it goes, however it goes. */
	class FAhead
	{
	public:
		FAhead(const TSet<FString>& Armies, const FHow& InHow);
		~FAhead();
		FAhead(const FAhead&) = delete;
		FAhead& operator=(const FAhead&) = delete;

		/** Waits until every one of them is read: from here on no other thread touches what it gives. */
		void Wait();
		/** That file, if it was asked for (after Wait; it may be taken once). None: read it here. */
		TUniquePtr<FMan> Man(const FString& Army);
		TUniquePtr<FTwin> Twin(const FString& Army);
		/** They were read as How says. */
		bool Fits(const FHow& Now) const { return How == Now; }
		/** For the log, asked before any is taken: how many files there were, the seconds their reading took one with another,
		 * and how long the game thread waited for them. */
		int32 Files() const;
		double Seconds() const;
		double Waited() const { return WaitedSeconds; }

	private:
		struct FOne;
		const FHow How;
		TArray<TUniquePtr<FOne>> All; // (each stays where it is: its task writes to it)
		TMap<FString, FOne*> ByArmy;
		double WaitedSeconds = 0.0;
	};
}
