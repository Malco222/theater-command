#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/**
 * The battle's music, built up in layers as the battle goes (release 2, the row layeredscore). Plain C++ with no engine
 * in it: the same code mixes the music in the game and makes the samples Brian judges off the Mac (Tools/battle_score).
 *
 * Think of an orchestra sitting in the pit with a conductor who watches the battle. The whole piece is written out for
 * everybody, 64 bars at 120 beats a minute on The Final Salute (Brian's main theme), and everybody turns the pages
 * together; the conductor only says who plays:
 *   Breath   low held notes and a slow drum, while the armies close
 *   Contact  the low call, the basses and the snare, once the fighting has begun
 *   Fight    the brass on the tune, the timpani and the running strings, in a real fight
 *   Height   the full orchestra and choir, in the second half of the battle
 *   Loss     a lone cello, the men's voices and a far bell, when the player's side is giving way
 * When the battle turns the player's way, everything swells for one bar and Brian's own recording of The Final Salute
 * breaks in at its strongest place, for sixteen bars; the orchestra takes over from it on the beat. The orchestra's
 * bars 17 to 32 are written on the same harmony as those sixteen, which is why the change can be made on the bar.
 *
 * Every change falls on a bar line, so nothing is cut across a tune, and nothing here knows the time of day: the
 * fortunes the scene tells (how thick the fight is, how near each side is to breaking) are all the conductor sees.
 */
namespace BattleScore
{
	constexpr int Rate = 48000;
	constexpr int FramesABeat = Rate / 2;
	constexpr int FramesABar = FramesABeat * 4;
	constexpr int BarsAPiece = 64;

	enum Layer { Breath, Contact, Fight, Height, Loss, Layers };
	/** The layers' file names, in their order. */
	extern const char* const LayerName[Layers];

	enum class Result : uint8_t { Open, Won, Lost, Nobody };

	/** What the scene tells the conductor. */
	struct Fortunes
	{
		/** The fighting has begun. */
		bool bMet = false;
		/** How thick the fight is, 0 to 1 (the land mixer's meter, the air battle's intensity). */
		double Meter = 0.0;
		/** How far each side is on its way to breaking, 0 to 1. */
		double OwnBreak = 0.0, EnemyBreak = 0.0;
		Result Ended = Result::Open;
	};

	/** The conductor's numbers (Content/Data/Sound/score.json; these where the file says nothing). */
	struct Rules
	{
		/** Each layer's own level, dB. (They are packed far apart, as an orchestra is; under a battle the quiet ones need more.) */
		double LevelDb[Layers] = { 4.0, 3.0, 1.0, 0.0, 3.0 };
		/** Fight joins at this meter, once the nearer side is this far on its way to breaking and the call has had this many
		 * bars, on an even bar. */
		double FightMeter = 0.3, FightAt = 0.07;
		int FightBars = 8;
		/** Height joins once the nearer side is this far on its way, on a fourth bar. */
		double HeightAt = 0.45;
		/** The battle has turned: the enemy this much nearer to breaking than the player's side, the battle this far on, and
		 * this many bars played since the fighting began. Brian's recording plays once a battle, and again only where the
		 * lead was lost (under TurnAgainUnder) and won back, TurnAgainBars later. */
		double TurnLead = 0.1, TurnAt = 0.3, TurnAgainUnder = 0.0;
		int TurnBars = 16, TurnAgainBars = 96;
		/** Giving way: the player's side this much nearer to breaking, this far on; over once the gap is under LossOver, held
		 * LossBars at the least. */
		double LossLead = 0.1, LossAt = 0.35, LossOver = 0.04;
		int LossBars = 8;
		/** A lull: the meter under this for this many bars. */
		double LullMeter = 0.2;
		int LullBars = 6;
		/** What the contact layer goes down by in a lull and while the player's side gives way, dB. */
		double LullDb = -6.0, LossContactDb = -8.0;
		/** The level of Brian's recording, of the swell before it and of the closing piece, dB. */
		double SongDb = -0.5, SwellDb = 0.0, CloseDb = 0.0;
		/** Seconds a layer takes to fall silent. It joins in at once, on its bar. */
		double LeaveSeconds = 4.0;
		/** The ceiling the sum is held under, dB. */
		double CeilingDb = -1.0;

		/** Reads the numbers over these; a number the text does not name stays. False (and why) where it is no JSON. */
		bool Read(const std::string& JsonText, std::string& OutError);
	};

	/** What the conductor asks of the orchestra from a beat on. */
	struct Cue
	{
		/** Each layer's level, dB (Off: silent), and whether it comes in at once or fades. */
		double Db[Layers] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
		/** The bar to turn to (0 the first), -1 to go on. */
		int TurnTo = -1;
		bool bSwell = false, bSong = false, bSongEnds = false, bClose = false;
		static constexpr double Off = -200.0;
	};

	/** The conductor: asked once a beat, told where the piece stands and how the battle goes. */
	class Conductor
	{
	public:
		Rules R;
		/** Where the piece begins. */
		Cue Begin();
		/** Asked on beat Beat (0 to 3) of bar Bar (0 to 63). */
		Cue OnBeat(int Bar, int Beat, const Fortunes& F);

		/** What it is doing, for the log and the tests: before, call, fight, height, swell, song, loss, lull, end. */
		const char* Doing() const;
		int SongsPlayed() const { return Songs; }

	private:
		enum class Mood : uint8_t { Before, Going, Swell, Song, End };
		Mood Now = Mood::Before;
		bool bFight = false, bHeight = false, bLoss = false, bLull = false, bLeadLost = true;
		int BarsMet = 0, BarsLoss = 0, BarsQuiet = 0, BarsSinceSong = 0, BarsSong = 0, Songs = 0;
		Cue Say() const;
	};

	/** One recording in memory, read as it plays (Ogg Vorbis, 48,000 a second, one or two channels). */
	class Recording;

	/** The orchestra: mixes the layers as the conductor asks. Render may run on the game's sound thread; Tell and SetLevel
	 * may be called from another. */
	class Orchestra
	{
	public:
		Orchestra();
		~Orchestra();
		Orchestra(const Orchestra&) = delete;
		Orchestra& operator=(const Orchestra&) = delete;

		/** Before the first Render: the files' bytes, by layer, and the four that play once. The orchestra keeps them. */
		bool SetLayer(Layer Which, std::vector<uint8_t> Ogg, std::string& OutError);
		enum Once { Song, Swell, Won, Lost, Onces };
		bool SetOnce(Once Which, std::vector<uint8_t> Ogg, std::string& OutError);
		Conductor Lead;

		void Tell(const Fortunes& F);
		/** The whole music's level, 0 to 1 and over (the player's music setting, a dip under a blast), reached in Seconds. */
		void SetLevel(float Gain, float Seconds = 0.05f);

		/** Fills Frames stereo frames (left, right, left...). */
		void Render(float* Out, int Frames);
		/** The closing piece has played out (or there was none to play). */
		bool IsOver() const { return bOver.load(std::memory_order_relaxed); }
		/** For the log: what the conductor is doing, and where in the piece. */
		const char* Doing() const { return DoingNow.load(std::memory_order_relaxed); }
		int Bar() const { return BarNow.load(std::memory_order_relaxed); }

	private:
		struct State;
		std::unique_ptr<State> S;
		/** Makes the next 64 frames. */
		void Step(float* To);
		std::atomic<bool> bMet{ false }, bOver{ false };
		std::atomic<float> Meter{ 0.0f }, OwnBreak{ 0.0f }, EnemyBreak{ 0.0f }, WantLevel{ 1.0f }, LevelSeconds{ 0.05f };
		std::atomic<Result> Ended{ Result::Open };
		std::atomic<const char*> DoingNow{ "before" };
		std::atomic<int> BarNow{ 0 };
	};
}
