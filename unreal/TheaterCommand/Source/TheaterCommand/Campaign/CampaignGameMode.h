#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Templates/Function.h"
#include "Async/Future.h"
#include "Campaign/CampaignView.h"
#include "Battle/BattleSoundtrack.h" // (the battles' layered music, row "layeredscore")
#include "CampaignGameMode.generated.h"

class FCampaignSession;
class ACampaignMapActor;
class UAudioComponent;

/**
 * Sets the campaign up when the game starts: lays the table, lights it, and
 * gives the player a view of it. The level itself is empty; everything on the
 * table is built from the campaign data.
 */
UCLASS()
class THEATERCOMMAND_API ACampaignGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACampaignGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	/** (Release 2, tc.Speed.SaveAside) A save still being written is finished before the game lets the campaign go. */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Turns the music off, or on again. Returns true if it is now playing. */
	bool ToggleMusic();
	bool HasMusic() const { return Music != nullptr || Orchestra.IsValid(); }
	bool IsMusicOn() const { return bMusicOn; }
	/** How loud the music plays: 0 soft, 1 as it was written, 2 full. */
	int32 GetMusicLevel() const { return MusicLevel; }
	void SetMusicLevel(int32 Level);
	/**
	 * The music follows the war: "theme" on the opening screen, "quiet" for a country at peace, "war" for one at war,
	 * "battle" while there is fighting to watch. One piece fades out as the next fades in. Where the score has been
	 * brought in (Brian's songs and the three written to go with them), each mood has two or three pieces that take
	 * turns; without it the three made pieces play as they did, the theme standing for the war as well.
	 */
	void SetMusicMood(const FString& Mood);
	/** Plays the music softly under a voice (the newsreel's), and brings it back up afterwards. */
	void DuckMusic(bool bDown);
	/** (D1) The same, under the month's sea scene, held whatever the newsreel's duck is (the controller sets that one each
	 * frame). */
	void DuckForScene(bool bDown);
	/**
	 * (Brian's score.) One of the player's wars has ended: The Long Walk Home is played once, now. When it has ended
	 * the pieces of the mood take their turns again. Nothing happens where the score has not been brought in.
	 */
	void PlayHomecoming();
	/**
	 * A battle scene's own score (the sound director's mix.json music; Brian marked Zero Hour, The Field Is Ours and The
	 * Line Gives Way Good on 19 November 2026). While it runs, the map's moods wait. Zero Hour loops until first contact;
	 * then the battle's piece (The Advance or Trench Line At Twilight, in turn) at the level the scene asks for, under the
	 * music setting, as the fight thickens and thins; at the end The Field Is Ours or The Line Gives Way, after which the
	 * moods take over again. Without Zero Hour the battle's piece plays from the start; without the score the battle
	 * mood plays as it did.
	 */
	void BeginBattleScore();
	/** First contact: Zero Hour crossfades into the battle's piece over CrossfadeSeconds, at Db. */
	void BattleScoreContact(float Db, float CrossfadeSeconds);
	/** The battle's music at Db under the music setting (0: as the setting plays it), reached over FadeSeconds. */
	void SetBattleScoreLevel(float Db, float FadeSeconds);
	/** The battle is over: Outcome 1 won, 0 lost, -1 neither. The battle's piece goes, the stinger plays once through,
	 * and when it has ended the moods take over again. */
	void EndBattleScore(int32 Outcome);
	/** The battle scene is closing: the moods take over at once (a stinger still playing is heard out). */
	void StopBattleScore();
	bool IsBattleScoreOn() const { return bBattleScore; }
	/**
	 * (Release 2, the row "layeredscore", -TheaterLayeredScore; Battle/BattleSoundtrack.h.) The battle's music in layers
	 * that join as the fight grows, Brian's own recording of The Final Salute breaking in when the battle turns the
	 * player's way. While it is up the map's moods wait and the pieces above are not played. Begin is false, and nothing
	 * changes, with the row off or a file missing: the caller then does as it did before. The scene tells how things
	 * stand each frame, with how far a near blast has the music dipped now, and closes it by StopBattleScore: a closing
	 * piece already playing is heard out.
	 */
	bool BeginLayeredScore(BattleAtmosphere::Scene Where);
	void TellLayeredScore(const BattleScore::Fortunes& Fortunes, double DipDb);
	bool IsLayeredScoreUp() const { return Orchestra.IsValid(); }
	/** How far the battle's own sounds are to stand back under it now, dB (0 or under). */
	double LayeredScoreBackDb() const;

	/** The campaign being played: the rules, and the latest picture of the war. */
	FCampaignSession* GetSession() const { return Session.Get(); }

	/**
	 * Starts a new campaign and lays its armies on the table. Human is empty to watch. Seed sets the dice:
	 * the same seed gives the same war as long as the same orders are given.
	 */
	bool StartCampaign(const FString& Human, int32 From, const FString& ViewMode, int32 Seed = 1939, const FString& Level = FString(), const FString& Depth = FString(), int32 History = 0, bool bFirstCommand = false);

	/**
	 * Picks up the campaign saved on this computer. (The front door, 25 November 2026: where it cannot, Why is the
	 * sentence that says why, for the opening screen: it is another map's war, or it could not be read.)
	 */
	bool ContinueCampaign(FString& Why);
	/**
	 * (Loading, 25 December 2026: tc.Speed.ContinueAhead, 0 as it comes.) What CONTINUE will ask of the rules, asked
	 * while the opening screen is looked at: the controller calls this each frame that screen stands with a saved
	 * campaign on offer and no war being begun. bRunOfSteps: a run of steps or of pictures, where it is done only with
	 * the switch at 2. See FCampaignSession::BeginSaveAhead for what is kept and when it is taken.
	 */
	void ContinueAhead(bool bRunOfSteps);
	/** (The playtester's click-through.) The campaign as it stood when this text was saved, laid on the table again. */
	bool RestoreCampaign(const FString& SaveText);

	/**
	 * Writes the campaign to this computer, so it can be continued another day. bAside (release 2, the month's own
	 * save, tc.Speed.SaveAside): the war is written out on the rules' own thread and onto the disk on a worker thread,
	 * a frame or a few later, and nothing of it is done in this frame. Otherwise at once, as before.
	 */
	void SaveCampaign(bool bAside = false);

	/** A line about the campaign saved on this computer, or empty if there is none. (Where the save cannot be read, about the one kept before it.) */
	FString DescribeSavedCampaign();

	/** True once for each save that could not be written, with the sentence that says so, for the map's news line. Asked each frame. */
	bool TakeSaveTrouble(FString& Out);

	/** (Release 2, tc.Speed.WarSpread) The next LayOutWar lays the war a step a frame (LayNextStep), not all at once. */
	void LayNextWarInSteps(bool bSteps) { bLayInSteps = bSteps; }
	/** Lays one step of a war being laid; false where none was left (the war is laid). */
	bool LayNextStep();

	/**
	 * (Release 1.5.1; Brian, 24 November 2026: "yes add save button so i can save multiple games".) The wars the
	 * player keeps with SAVE, beside the campaign kept by itself (which CONTINUE picks up, and which is written over
	 * every month as before). SaveWarAs keeps a copy of the war under way; KeepAutosaveAsWar keeps the campaign kept by
	 * itself as one (before another war is loaded over it); SavedWars lists them, the newest first; LoadSavedWar lays
	 * one on the table as CONTINUE does (Why says what stopped it); DeleteSavedWar throws one away; IsAutosaveKept says
	 * whether the campaign kept by itself is kept as a saved war too, word for word, so that loading another loses nothing.
	 */
	bool SaveWarAs(FSavedWar& Out);
	bool KeepAutosaveAsWar(FSavedWar& Out);
	TArray<FSavedWar> SavedWars() const;
	bool LoadSavedWar(const FString& Id, FString& Why);
	bool DeleteSavedWar(const FString& Id);
	bool IsAutosaveKept(); // (release 2: waits for a save still being written, tc.Speed.SaveAside, before it reads)
	/**
	 * (Release 2; the 1.5.1 pre-check of 24 November 2026: each SAVE is a whole copy, with no cap.) What the saved wars
	 * take on the disk, and the room left on it where the computer says (below nothing where it does not), for the line
	 * on the page of saved wars.
	 */
	int64 SavedWarsBytes() const;
	int64 FreeDiskBytes() const;
	/**
	 * (The front door, 25 November 2026.) Each map keeps its own wars. Marks, in a list from SavedWars, the wars saved
	 * on another map than the one on the table (bOther, with Why, the sentence that says so), so that the page greys
	 * their LOAD. A war that does not say its map (one saved before the door) is asked about once a run, and so is the
	 * sentence for each map: the page does not read every saved war each time it opens.
	 */
	void FitSavedWars(TArray<FSavedWar>& Wars);
	/**
	 * (The front door.) Where the OTHER map has a war the game keeps by itself, the line that says so and how to go on
	 * with it, for the opening screen beside CONTINUE; empty where it has none. Which war it is was found once, at
	 * start-up (SettleAutosaves); what to do about it follows the choice kept under OPTIONS, which the player can
	 * change while the screen is open.
	 */
	FString OtherMapNote() const;

private:
	void LayOutWar();
	bool bLayInSteps = false;
	TArray<TFunction<void()>> LaySteps;
	/**
	 * Where the game keeps the campaign by itself. (The front door: each map has its own. campaign.json for Europe and
	 * for Europe with the Americas, as ever; campaign-whole.json where the whole world is laid. A run that takes
	 * pictures keeps its own of each.)
	 */
	static FString SaveFile();
	/** The file of the whole world's map (bWhole), or of the smaller map. SaveFile is the one of the map on the table. */
	static FString SaveFileOf(bool bWhole);
	/**
	 * (The front door.) Done once, when the rules are ready and before any war can be begun or saved. A whole-world war
	 * found in the smaller map's file (campaign.json, where the game kept every war before each map had its own) is
	 * moved to the whole world's file; where that file already holds a war, it is kept as a saved war instead. Nothing
	 * is deleted. It also finds whether the other map has a war kept (OtherMapNote).
	 */
	void SettleAutosaves();
	/** Whether a saved war's text can be laid on this table. Where it cannot, Why says why. OutChart, where asked for, is given the map it was saved on. */
	bool FitsTable(const FString& Text, FString& Why, FString* OutChart = nullptr);
	/** FitsTable's judging of what the rules answered about the war's map (FCampaignSession::PeekChart): FitsTable asks and hands it here. */
	bool FitsPeeked(const FSaveChart& Peeked, const FString& Text, FString& Why, FString* OutChart = nullptr) const;
	/** ContinueCampaign's first half: the saved campaign read from its file and by the rules, before it is laid on the table. */
	bool ReadSavedCampaign(FString& Why);
	/** (tc.Speed.ContinueAhead) 0: nothing asked ahead yet; 1: the rules are asked which map; 2: done with, for this start of the game. */
	int32 ContinueAheadStep = 0;
	/** Whether the war in this file is kept as a saved war too, word for word. */
	bool IsFileKeptAsWar(const FString& Path) const;
	/** (OtherMapNote) What war the other map has kept, in one sentence; empty where it has none. */
	FString OtherMapWar;
	/** Whether that war's file is the whole world's (so the row is switched ON to reach it), and whether switching lays the ground it was fought on. */
	bool bOtherMapWhole = false;
	bool bOtherMapReachable = false;
	/** That war's file is the whole world's and this build has no chart of the whole world: said in its own words, whatever war it is. */
	bool bOtherMapNoChart = false;
	/** That war was itself saved on the whole-world map (its file may hold a war of Europe alone, a historical scenario). */
	bool bOtherWarWhole = false;
	/**
	 * (SettleAutosaves) A whole-world war is still kept in the smaller map's file, because it could neither be moved to
	 * the whole world's file nor kept as a saved war. While this stands the campaign is not kept by itself in that file,
	 * so that nothing of the player's is written over, and the opening screen says so beside CONTINUE (OtherMapNote).
	 * Each time the campaign would be kept, the game tries again to keep that war as a saved war (SaveCampaign); once
	 * it is, this is over and the campaign is kept as ever.
	 */
	bool bWholeWarStranded = false;
	/** (FitSavedWars) By a saved war's id: the map of a war that does not say it, as the rules answered (empty: they could not tell). */
	TMap<FString, FString> WarCharts;
	/** (FitSavedWars) By a map's word: why a war of that map cannot be loaded on this table. */
	TMap<FString, FString> ChartWhys;
	/** (tc.Speed.SaveAside) The text onto the disk on a worker thread, after any written before it: SaveWork's work. */
	void WriteSave(FString&& Text);
	/** Putting this text onto the disk as the war kept by itself (SaveKeeping.h): the work itself, to be done on any thread; true where it was written. */
	TFunction<bool()> SaveWork(FString&& Text);
	/** What came of a save: where it failed, SaveTrouble is the sentence that says so. */
	void NoteSave(bool bWritten);
	/** Where CONTINUE reads the war from: the save itself, or the one kept before it where the save would not open (DescribeSavedCampaign finds which). */
	FString KeptFile() const;
	int32 KeptFrom = 0; // (which of SaveKeeping's tries that is)
	bool bSaveDamaged = false; // the save itself would not open: the next save puts it aside and leaves the one before it be
	FString SaveMark, SavedMark; // the war and month of the save asked for last, and of the last one written
	FString SaveTrouble, KeptNote; // (OtherMapNote) that a save failed; that CONTINUE opens an older one
	bool bTellSaveTrouble = false;
	/** Waits for a save still being written, where there is one: before the save is read, or one is written at once. */
	void WaitForSave();
	TFuture<bool> SaveWriting;
	/** Each save asked for, counted: a save given aside is written only where none was asked after it. */
	int32 SavesAsked = 0;
	static FString SavedWarsFolder();
	static bool IsSavedWarId(const FString& Id);
	bool WriteSavedWar(const FString& Text, FSavedWar& Out);

	TSharedPtr<FCampaignSession> Session;

	UPROPERTY(Transient)
	TObjectPtr<ACampaignMapActor> Table;

	/** The campaign's music, playing on a loop. */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Music;
	bool bMusicOn = true;
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UAudioComponent>> Pieces; // every piece that has been made, by its mood
	FString MusicMood = TEXT("theme");
	bool bMusicDucked = false;
	bool bSceneDucked = false;
	// The score (Music/Score in the game's folder): its pieces, which of them each mood plays in turn, and whose turn it is.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> ScorePlayers;
	TMap<FString, TArray<int32>> ScoreOf;
	TMap<FString, int32> ScoreTurn;
	int32 HomePiece = INDEX_NONE; // The Long Walk Home
	bool bHomePlaying = false;
	double PieceEndsAt = 0.0; // when the piece now playing will have run its length (a piece of the score is played once through)
	/** Starts the piece now in hand, fading it in, and notes when it will end. */
	void StartPiece(float FadeSeconds);
	/** The piece a mood plays now: the score's, in its turn, or the made piece. Nothing where there is neither. */
	UAudioComponent* PieceFor(const FString& Mood) const;
	/** How loud the music is to be now: the player's setting, the opening screen's theme clearly heard, and the newsreel's voice over it. */
	float NowVolume() const;
	float MusicVolume = 0.55f;
	int32 MusicLevel = 1;
	// A battle scene's score (BeginBattleScore): its three pieces of the score, where it stands, and its level.
	int32 ZeroHourPiece = INDEX_NONE, WonPiece = INDEX_NONE, LostPiece = INDEX_NONE, AdvancePiece = INDEX_NONE;
	bool bBattleScore = false, bBattleContact = false, bBattleEnding = false;
	bool bBattleSceneUp = false; // a battle scene is on the screen (from BeginBattleScore to StopBattleScore), score or none
	bool bStingerUp = false;     // the battle's ending is its stinger (not a fade with none)
	float BattleScoreDb = 0.0f;
	double BattleScoreEndsAt = 0.0; // the stinger's end, and a moment after: the moods take over then
	double FadeInUntil = 0.0;       // when the piece last begun has faded all the way in
	/** How long a change of level should take: at least FadeSeconds, and never cutting short a piece's fade-in. */
	float FadeLeft(float FadeSeconds) const;
	// The layered music (BeginLayeredScore): nothing but while it plays.
	TSharedPtr<FBattleOrchestra> Orchestra;
	double LayeredDipDb = 0.0;
	void SetLayeredLevel(float FadeSeconds);
	/** It goes, over FadeSeconds, and the mood asked for next begins its piece. */
	void LayeredScoreGone(float FadeSeconds);
};
