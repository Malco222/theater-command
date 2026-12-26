#pragma once

#include "Battle/BattleAtmosphere.h"
#include "Battle/BattleScore.h"
#include "CoreMinimal.h"
#include "Async/Future.h"
#include "HAL/PlatformTime.h"
#include "Sound/SoundEffectSubmix.h" // (whole, for the strong pointer below: a file that only names the class does not compile)
#include "UObject/StrongObjectPtr.h"

#include <atomic>
#include <vector>

class ACampaignGameMode;
class UAudioComponent;

/**
 * The battles' layered music and their background, played through the engine (release 2, the rows layeredscore,
 * -TheaterLayeredScore, and battleair, -TheaterBattleAir; both off, and nothing of this is made, until asked for).
 * What is played is worked out in the two plain cores (BattleScore.h, BattleAtmosphere.h); here are only the engine's
 * ends of them: the files read on another thread as a battle opens, the frames handed to the sound engine as it asks for
 * them, and the battle's own sounds standing back while Brian's recording plays.
 *
 * The files are the .ogg ones in Content/Data/Score (kept out of the repository, as the map's music is; CREDITS.md beside them is
 * not) and their numbers Content/Data/Sound/score.json. A file missing: the battle's music, or that one loop, goes as if
 * the row were off, and the log says which.
 */
namespace BattleSoundtrack
{
	/** The numbers of the engine's side (score.json, "play"; these where it says nothing). */
	struct FNumbers
	{
		/** The music's level under the recordings' own, dB, at the player's middle music setting; what "soft" and "full" add. */
		double MusicDb = -2.0, SoftDb = -5.5, FullDb = 2.0;
		/** The background's level, dB. */
		double AirDb = 0.0;
		/** How far the battle's own sounds stand back while Brian's recording plays, while the lament does and under the
		 * closing piece, dB; the seconds they take to go down and to come back. */
		double SongBackDb = -6.0, LossBackDb = -5.0, EndBackDb = -10.0, BackSeconds = 1.5, ReturnSeconds = 3.0;
		/** How much of the beds' dip under a near blast the music takes with them. */
		double DipShare = 0.85;
		/** The ceiling the whole of a sea battle's sound is held under while this is up, dB: land and air battles hold their
		 * own under one (mix.json buses.master), a sea battle had none and gets louder with the music in it. */
		double SeaCeilingDb = -1.5;
	};
	/** score.json's text (empty where it is missing) and the engine's numbers out of it; read once a battle. */
	FNumbers Read(FString& OutText);

	/** A recording's file, Content/Data/Score/<Name>.ogg, whole. On any thread. */
	bool ReadBytes(const FString& Name, std::vector<uint8_t>& Out);

	inline float FromDb(double Db) { return static_cast<float>(FMath::Pow(10.0, Db / 20.0)); }

	/** What making the frames costs the sound threads, for the log. */
	struct FCost
	{
		std::atomic<int64> Bites{ 0 }, Frames{ 0 }, Cycles{ 0 }, Longest{ 0 };

		void Add(uint64 From, int32 InFrames)
		{
			const int64 Took = static_cast<int64>(FPlatformTime::Cycles64() - From);
			Bites.fetch_add(1, std::memory_order_relaxed);
			Frames.fetch_add(InFrames, std::memory_order_relaxed);
			Cycles.fetch_add(Took, std::memory_order_relaxed);
			if (Took > Longest.load(std::memory_order_relaxed))
			{
				Longest.store(Took, std::memory_order_relaxed);
			}
		}

		FString Say() const
		{
			const double Seconds = static_cast<double>(Frames.load(std::memory_order_relaxed)) / BattleScore::Rate;
			const double Ms = FPlatformTime::ToMilliseconds64(static_cast<uint64>(Cycles.load(std::memory_order_relaxed)));
			return FString::Printf(TEXT("%.0f s made in %lld bites, %.2f ms of work a second of sound, the longest bite %.2f ms"), Seconds, Bites.load(std::memory_order_relaxed),
				Seconds > 0.0 ? Ms / Seconds : 0.0, FPlatformTime::ToMilliseconds64(static_cast<uint64>(Longest.load(std::memory_order_relaxed))));
		}
	};

	/** How far a near blast has the battle's beds dipped at Now (real seconds), dB: the deep battle sounds' own dip (row
	 * "deepsound": the land mixer's DeepDip, the sea kit's Deep.Dip) in a version of the game that has them, else 0. */
	template <class THeard>
	double BlastDipDb(const THeard& Heard, double Now)
	{
		if constexpr (requires { Heard.DeepDip.DbAt(Now); })
		{
			return Heard.DeepDip.DbAt(Now);
		}
		else if constexpr (requires { Heard.Deep.Dip.DbAt(Now); })
		{
			return Heard.Deep.Dip.DbAt(Now);
		}
		else
		{
			return 0.0;
		}
	}
}

/** One endless sound whose frames are made as the engine asks for them. */
class FBattleStream
{
public:
	/** Fills Frames stereo frames at BattleScore::Rate. Called on the engine's sound threads, never by two at once. */
	using FFill = TFunction<void(float* Out, int32 Frames)>;

	~FBattleStream() { Stop(0.0f); }
	/** Begins it, heard the same in both ears wherever the camera is. bThroughPause: it plays on while the game is paused.
	 * False where the world has no sound. */
	bool Play(UObject* WorldContext, FFill Fill, bool bThroughPause);
	void Stop(float FadeSeconds);
	bool IsUp() const { return Player.IsValid(); }

private:
	TStrongObjectPtr<UAudioComponent> Player;
};

/** A battle's layered music in the game (ACampaignGameMode holds it: BeginLayeredScore). */
class FBattleOrchestra
{
public:
	/** The row is on and every file of this kind of battle's music is there (a missing one is said once in the log). */
	static bool IsReady(BattleAtmosphere::Scene Where);

	/** Sends for the files; the music begins as soon as they are read (Tick), at the level then asked for. */
	void Begin(UObject* WorldContext, BattleAtmosphere::Scene Where);
	void Tick();
	void Tell(const BattleScore::Fortunes& F);
	/** The player's setting (0 to 2) and what else holds the music down, as one gain; 0 for silence. */
	void SetLevel(int32 Setting, float Gain, float Seconds);
	void Stop(float FadeSeconds);

	/** The battle has ended and the closing piece has been heard out (or could not be read). */
	bool IsOver() const;
	/** The battle has ended (its closing piece may still be playing). */
	bool HasEnded() const { return EndedAt >= 0.0; }
	/** How far the battle's own sounds are to stand back now, dB (0 or under). */
	double BackDb() const;

private:
	struct FMade;
	TWeakObjectPtr<UObject> World;
	BattleAtmosphere::Scene Scene = BattleAtmosphere::Scene::Land;
	BattleSoundtrack::FNumbers Numbers;
	TFuture<TSharedPtr<FMade, ESPMode::ThreadSafe>> Reading;
	TSharedPtr<FMade, ESPMode::ThreadSafe> Made;
	FBattleStream Stream;
	BattleScore::Fortunes Told;
	float Gain = 1.0f;
	bool bFailed = false;
	double EndedAt = -1.0;
	const char* DoingWas = nullptr;
};

/** A battle's music and background as its scene drives them: told once a frame how things stand. */
class FBattleSoundtrack
{
public:
	/** What the scene tells. */
	struct FTold
	{
		BattleAtmosphere::Around Around;
		/** How far the player's side and the enemy are on their way to breaking, 0 to 1, and how it ended. */
		double OwnBreak = 0.0, EnemyBreak = 0.0;
		BattleScore::Result Ended = BattleScore::Result::Open;
		/** How far the battle's beds are dipped under a near blast now, dB (0 or under). */
		double DipDb = 0.0;
		/** The ear under water, or otherwise shut: the background's share. */
		float Ear = 1.0f;
		/** This scene has the music too (the month's short scenes keep the map's). */
		bool bMusic = true;
	};

	~FBattleSoundtrack();
	/** Either row is on. */
	static bool IsWanted();
	/** Once a frame of the scene, Real the seconds since the last. */
	void Tick(UObject* WorldContext, const FTold& Told, double Real);
	/** The scene closes. */
	void Close();

	/** How far the battle's own sounds stand back now, dB, and as a gain. */
	double BackDb() const { return Back; }
	float BackShare() const;
	/** The layered music plays in this battle: the scene leaves its older music alone. */
	bool HasMusic() const { return bMusic; }

private:
	struct FAir;
	void OpenAir();
	void HoldSea(UObject* WorldContext);
	bool bOpened = false, bMusic = false;
	TWeakObjectPtr<ACampaignGameMode> Mode;
	BattleSoundtrack::FNumbers Numbers;
	TFuture<TSharedPtr<FAir, ESPMode::ThreadSafe>> ReadingAir;
	TSharedPtr<FAir, ESPMode::ThreadSafe> Air;
	FBattleStream AirStream;
	TStrongObjectPtr<USoundEffectSubmixPreset> SeaCeiling;
	TWeakObjectPtr<UObject> SeaWorld;
	double Back = 0.0, BackWant = 0.0, BackRate = 4.0, LogAt = 20.0, Lived = 0.0;
};
