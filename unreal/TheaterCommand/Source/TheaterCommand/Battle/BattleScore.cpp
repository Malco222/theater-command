#include "Battle/BattleScore.h"

#include "Battle/BattleScoreOgg.h"
#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>

namespace BattleScore
{
	const char* const LayerName[Layers] = { "breath", "contact", "fight", "height", "loss" };

	bool Rules::Read(const std::string& JsonText, std::string& OutError)
	{
		LandJson::Json Told;
		if (!LandJson::Parse(JsonText, Told, OutError)) return false;
		const auto Take = [&Told](const char* Group, const char* Name, double& Into) { Into = Told[Group][Name].Num(Into); };
		const auto TakeBars = [&Told](const char* Group, const char* Name, int& Into) { Into = Told[Group][Name].Int(Into); };
		for (int L = 0; L < Layers; ++L) Take("levels", LayerName[L], LevelDb[L]);
		Take("fight", "meter", FightMeter);
		Take("fight", "at", FightAt);
		TakeBars("fight", "bars", FightBars);
		Take("height", "at", HeightAt);
		Take("turn", "lead", TurnLead);
		Take("turn", "at", TurnAt);
		Take("turn", "againUnder", TurnAgainUnder);
		TakeBars("turn", "bars", TurnBars);
		TakeBars("turn", "againBars", TurnAgainBars);
		Take("turn", "songDb", SongDb);
		Take("turn", "swellDb", SwellDb);
		Take("loss", "lead", LossLead);
		Take("loss", "at", LossAt);
		Take("loss", "over", LossOver);
		TakeBars("loss", "bars", LossBars);
		Take("loss", "contactDb", LossContactDb);
		Take("lull", "meter", LullMeter);
		TakeBars("lull", "bars", LullBars);
		Take("lull", "contactDb", LullDb);
		Take("close", "db", CloseDb);
		Take("leave", "seconds", LeaveSeconds);
		Take("ceiling", "db", CeilingDb);
		return true;
	}

	// The conductor

	namespace
	{
		constexpr int SongFromBar = 16, SongBars = 16;
	}

	Cue Conductor::Say() const
	{
		Cue C;
		for (double& Db : C.Db) Db = Cue::Off;
		if (Now == Mood::Song || Now == Mood::End) return C;
		C.Db[Breath] = R.LevelDb[Breath];
		if (Now == Mood::Before) return C;
		C.Db[Contact] = R.LevelDb[Contact] + (bLoss ? R.LossContactDb : bLull ? R.LullDb : 0.0);
		if (bLoss) C.Db[Loss] = R.LevelDb[Loss];
		else if (!bLull)
		{
			if (bFight) C.Db[Fight] = R.LevelDb[Fight];
			if (bHeight) C.Db[Height] = R.LevelDb[Height];
		}
		return C;
	}

	Cue Conductor::Begin()
	{
		const Rules Kept = R;
		*this = Conductor();
		R = Kept;
		Cue C = Say();
		C.TurnTo = 0;
		return C;
	}

	Cue Conductor::OnBeat(int Bar, int Beat, const Fortunes& F)
	{
		if (Now == Mood::End) return Say();
		if (F.Ended != Result::Open)
		{
			// (the end waits for no bar: the next beat is soon enough to be in time, and half a second is soon enough to be true)
			Now = Mood::End;
			Cue C = Say();
			C.bSongEnds = C.bClose = true;
			return C;
		}
		if (Now == Mood::Before)
		{
			if (!F.bMet) return Say();
			// (first contact: the piece begins again from its low call, on the beat)
			Now = Mood::Going;
			Cue C = Say();
			C.TurnTo = 0;
			return C;
		}
		if (Beat != 0) return Say();

		++BarsMet;
		++BarsSinceSong;
		BarsQuiet = F.Meter < R.LullMeter ? BarsQuiet + 1 : 0;
		const double Near = std::max(F.OwnBreak, F.EnemyBreak), Lead = F.EnemyBreak - F.OwnBreak;
		if (Lead < R.TurnAgainUnder) bLeadLost = true;

		if (Now == Mood::Swell)
		{
			Now = Mood::Song;
			BarsSong = 0;
			++Songs;
			BarsSinceSong = 0;
			bLeadLost = false;
			Cue C = Say();
			C.TurnTo = SongFromBar;
			C.bSong = true;
			return C;
		}
		if (Now == Mood::Song)
		{
			if (++BarsSong < SongBars) return Say();
			// (the orchestra takes over from the recording, all of it)
			Now = Mood::Going;
			bFight = bHeight = true;
			bLoss = bLull = false;
			BarsQuiet = 0;
			Cue C = Say();
			C.bSongEnds = true;
			return C;
		}

		const bool bTurned = Lead >= R.TurnLead && Near >= R.TurnAt && BarsMet >= R.TurnBars && bLeadLost && (Songs == 0 || BarsSinceSong >= R.TurnAgainBars);
		if (bTurned)
		{
			Now = Mood::Swell;
			Cue C = Say();
			C.bSwell = true;
			return C;
		}
		if (bLoss)
		{
			++BarsLoss;
			if (BarsLoss >= R.LossBars && -Lead < R.LossOver && Bar % 4 == 0) bLoss = false;
		}
		else if (-Lead >= R.LossLead && F.OwnBreak >= R.LossAt && Bar % 4 == 0)
		{
			bLoss = true;
			BarsLoss = 0;
		}
		bLull = BarsQuiet >= R.LullBars;
		if (!bFight && F.Meter >= R.FightMeter && Near >= R.FightAt && BarsMet >= R.FightBars && Bar % 2 == 0) bFight = true;
		if (!bHeight && bFight && Near >= R.HeightAt && Bar % 4 == 0) bHeight = true;
		return Say();
	}

	const char* Conductor::Doing() const
	{
		switch (Now)
		{
		case Mood::Before: return "before";
		case Mood::Swell: return "swell";
		case Mood::Song: return "song";
		case Mood::End: return "end";
		case Mood::Going: break;
		}
		return bLoss ? "loss" : bLull ? "lull" : bHeight ? "height" : bFight ? "fight" : "call";
	}

	// The orchestra

	namespace
	{
		constexpr double PieceFrames = static_cast<double>(FramesABar) * BarsAPiece;
		/** Levels move in steps of this many frames, drawn straight between them (a beat is 375 steps). */
		constexpr int StepFrames = 64;
		/** A layer that joins is there within this (the notes on the bar line begin a few thousandths after it). */
		constexpr double JoinSeconds = 0.004;
		/** A change of level that is neither a joining nor a leaving takes a bar. */
		constexpr double ChangeSeconds = 2.0;
		/** The page left behind at a turn, and the recording handed back, ring out over these. */
		constexpr double TurnSeconds = 0.3, SongEndSeconds = 0.6, EndSeconds = 1.6;
		constexpr float Silent = 0.0005f;

		float FromDb(double Db) { return Db <= Cue::Off ? 0.0f : static_cast<float>(std::pow(10.0, Db / 20.0)); }

		/** A level on its way to another. */
		struct Fader
		{
			float At = 0.0f, Want = 0.0f;
			/** By what the level is multiplied in a step (toward silence, or down or up to another level); 0: straight there. */
			float Times = 0.0f;

			void To(float Level, double Seconds)
			{
				Want = Level;
				const double Steps = std::max(1.0, Seconds * Rate / StepFrames);
				// (from or to silence the way is 66 dB long)
				const double Ratio = std::max(Level, Silent) / std::max(static_cast<double>(At), static_cast<double>(Silent));
				Times = At <= Silent || Seconds <= JoinSeconds ? 0.0f : static_cast<float>(std::pow(Ratio, 1.0 / Steps));
			}
			/** The level a step on. */
			float Next()
			{
				if (At == Want) return At;
				if (Times == 0.0f || Times == 1.0f) return At = Want;
				At *= Times;
				if (Times < 1.0f ? At <= std::max(Want, Silent) : At >= Want) At = Want;
				return At;
			}
			bool bSilent() const { return At == 0.0f && Want == 0.0f; }
		};

		/** Holds the sum under a ceiling by looking 2 ms ahead: the level is the least the next 2 ms need, smoothed over the
		 * same 2 ms, so a peak finds it already down and nothing is cut. */
		class Ceiling
		{
		public:
			void Hold(float* Io, int Frames, float Top)
			{
				for (int F = 0; F < Frames; ++F)
				{
					const float Peak = std::max(std::fabs(Io[F * 2]), std::fabs(Io[F * 2 + 1]));
					const float Need = Peak > Top ? Top / Peak : 1.0f;
					// (back up over a quarter of a second)
					Back = Need < Back ? Need : Back + (1.0f - Back) * Up;
					// (the least of the last Ahead needs, kept as a line of ever greater ones)
					while (Count > 0 && Line[(Head + Count - 1) % Ahead].Need >= Back) --Count;
					Line[(Head + Count) % Ahead] = { Back, Clock };
					++Count;
					while (Clock - Line[Head].When >= Ahead)
					{
						Head = (Head + 1) % Ahead;
						--Count;
					}
					const float Least = Line[Head].Need;
					Sum += Least - Means[Slot];
					Means[Slot] = Least;
					const float Level = static_cast<float>(Sum / Ahead);
					for (int C = 0; C < 2; ++C)
					{
						const float Late = Held[Slot * 2 + C];
						Held[Slot * 2 + C] = Io[F * 2 + C];
						Io[F * 2 + C] = std::clamp(Late * Level, -Top, Top);
					}
					Slot = (Slot + 1) % Ahead;
					++Clock;
				}
			}
			Ceiling() { std::fill(std::begin(Means), std::end(Means), 1.0f); }

		private:
			static constexpr int Ahead = 96;
			static constexpr float Up = 1.0f / (0.25f * Rate);
			struct Point { float Need = 1.0f; int64_t When = 0; };
			Point Line[Ahead];
			int Head = 0, Count = 0, Slot = 0;
			int64_t Clock = 0;
			float Back = 1.0f;
			double Sum = Ahead;
			float Means[Ahead];
			float Held[Ahead * 2] = {};
		};
	}

	struct Orchestra::State
	{
		/** The players' music, open at a page: every layer read at the same frame. Two, so that one rings out while the
		 * other begins elsewhere. */
		struct Desk
		{
			Recording Layer[Layers];
			Fader Level[Layers];
			int64_t At = 0;
			bool bPlaying = false;
		};
		struct Solo
		{
			Recording Take;
			Fader Level;
			int64_t At = -1;
		};
		Desk Desks[2];
		int Front = 0;
		Solo Solos[Onces];
		double LayerDb[Layers];
		bool bBegun = false;
		Fader Whole;
		float WholeWant = -1.0f;
		Ceiling Top;
		float TopLevel = 0.89f;
		float Piece[StepFrames * 2];
		/** The step last made, and how much of it is still to be handed out. */
		float Made[StepFrames * 2] = {};
		int Left = 0;

		void Add(float* Out, Recording& From, int64_t At, Fader& Level)
		{
			const float Was = Level.At, Is = Level.Next();
			if (Was == 0.0f && Is == 0.0f) return;
			From.Read(At, Piece, StepFrames);
			const float Slope = (Is - Was) / StepFrames;
			for (int F = 0; F < StepFrames; ++F)
			{
				const float G = Was + Slope * static_cast<float>(F + 1);
				Out[F * 2] += Piece[F * 2] * G;
				Out[F * 2 + 1] += Piece[F * 2 + 1] * G;
			}
		}

		void Play(Once Which, double Db)
		{
			Solo& One = Solos[Which];
			if (!One.Take.IsOpen()) return;
			One.At = 0;
			One.Level = Fader();
			One.Level.At = One.Level.Want = FromDb(Db);
		}

		void Do(const Cue& C, const Rules& R, Result How)
		{
			if (C.TurnTo >= 0)
			{
				for (Fader& F : Desks[Front].Level) F.To(0.0f, TurnSeconds);
				Front = 1 - Front;
				Desk& New = Desks[Front];
				New.At = static_cast<int64_t>(C.TurnTo) * FramesABar;
				New.bPlaying = true;
				for (int L = 0; L < Layers; ++L)
				{
					New.Level[L] = Fader();
					New.Level[L].At = New.Level[L].Want = FromDb(C.Db[L]);
					LayerDb[L] = C.Db[L];
				}
			}
			else
			{
				for (int L = 0; L < Layers; ++L)
				{
					if (C.Db[L] == LayerDb[L]) continue;
					const bool bJoins = LayerDb[L] <= Cue::Off, bLeaves = C.Db[L] <= Cue::Off;
					Desks[Front].Level[L].To(FromDb(C.Db[L]), bJoins ? JoinSeconds : bLeaves ? (C.bClose ? EndSeconds : R.LeaveSeconds) : ChangeSeconds);
					LayerDb[L] = C.Db[L];
				}
			}
			if (C.bSwell) Play(Swell, R.SwellDb);
			if (C.bSong) Play(Song, R.SongDb);
			if (C.bSongEnds && Solos[Song].At >= 0) Solos[Song].Level.To(0.0f, C.bClose ? EndSeconds : SongEndSeconds);
			if (C.bClose)
			{
				if (Solos[Swell].At >= 0) Solos[Swell].Level.To(0.0f, EndSeconds);
				if (How == Result::Won) Play(Won, R.CloseDb);
				if (How == Result::Lost) Play(Lost, R.CloseDb);
			}
		}

		bool bSounding() const
		{
			for (const Desk& D : Desks)
			{
				for (const Fader& F : D.Level)
				{
					if (!F.bSilent()) return true;
				}
			}
			for (const Solo& One : Solos)
			{
				if (One.At >= 0) return true;
			}
			return false;
		}
	};

	Orchestra::Orchestra() : S(std::make_unique<State>()) {}
	Orchestra::~Orchestra() = default;

	bool Orchestra::SetLayer(Layer Which, std::vector<uint8_t> Ogg, std::string& OutError)
	{
		const auto Bytes = std::make_shared<const std::vector<uint8_t>>(std::move(Ogg));
		for (State::Desk& D : S->Desks)
		{
			if (!D.Layer[Which].Open(Bytes, OutError)) return false;
			if (D.Layer[Which].Length() != static_cast<int64_t>(PieceFrames))
			{
				OutError = std::to_string(D.Layer[Which].Length()) + " frames long, not 64 bars";
				return false;
			}
		}
		return true;
	}

	bool Orchestra::SetOnce(Once Which, std::vector<uint8_t> Ogg, std::string& OutError)
	{
		return S->Solos[Which].Take.Open(std::make_shared<const std::vector<uint8_t>>(std::move(Ogg)), OutError);
	}

	void Orchestra::Tell(const Fortunes& F)
	{
		bMet.store(F.bMet, std::memory_order_relaxed);
		Meter.store(static_cast<float>(F.Meter), std::memory_order_relaxed);
		OwnBreak.store(static_cast<float>(F.OwnBreak), std::memory_order_relaxed);
		EnemyBreak.store(static_cast<float>(F.EnemyBreak), std::memory_order_relaxed);
		Ended.store(F.Ended, std::memory_order_relaxed);
	}

	void Orchestra::SetLevel(float Gain, float Seconds)
	{
		LevelSeconds.store(Seconds, std::memory_order_relaxed);
		WantLevel.store(std::max(0.0f, Gain), std::memory_order_relaxed);
	}

	void Orchestra::Render(float* Out, int Frames)
	{
		State& T = *S;
		if (!T.bBegun)
		{
			T.bBegun = true;
			T.Do(Lead.Begin(), Lead.R, Result::Open);
			T.TopLevel = FromDb(Lead.R.CeilingDb);
			T.Whole.At = T.Whole.Want = T.WholeWant = WantLevel.load(std::memory_order_relaxed);
		}
		if (const float Level = WantLevel.load(std::memory_order_relaxed); Level != T.WholeWant)
		{
			T.WholeWant = Level;
			T.Whole.To(Level, LevelSeconds.load(std::memory_order_relaxed));
		}
		// (made a whole step at a time and handed out in whatever bites are asked for, so that the bites change nothing)
		for (int Done = 0; Done < Frames;)
		{
			if (T.Left == 0)
			{
				Step(T.Made);
				T.Left = StepFrames;
			}
			const int Now = std::min(T.Left, Frames - Done);
			std::copy_n(T.Made + (StepFrames - T.Left) * 2, Now * 2, Out + Done * 2);
			T.Left -= Now;
			Done += Now;
		}
	}

	void Orchestra::Step(float* To)
	{
		State& T = *S;
		std::fill(To, To + StepFrames * 2, 0.0f);
		State::Desk* D = &T.Desks[T.Front];
		if (D->At % FramesABeat == 0)
		{
			Fortunes F;
			F.bMet = bMet.load(std::memory_order_relaxed);
			F.Meter = Meter.load(std::memory_order_relaxed);
			F.OwnBreak = OwnBreak.load(std::memory_order_relaxed);
			F.EnemyBreak = EnemyBreak.load(std::memory_order_relaxed);
			F.Ended = Ended.load(std::memory_order_relaxed);
			const int Beats = static_cast<int>(D->At / FramesABeat);
			T.Do(Lead.OnBeat(Beats / 4, Beats % 4, F), Lead.R, F.Ended);
			D = &T.Desks[T.Front];
			DoingNow.store(Lead.Doing(), std::memory_order_relaxed);
			BarNow.store(static_cast<int>(D->At / FramesABar), std::memory_order_relaxed);
			if (F.Ended != Result::Open && !T.bSounding()) bOver.store(true, std::memory_order_relaxed);
		}
		for (State::Desk& Each : T.Desks)
		{
			if (!Each.bPlaying) continue;
			for (int L = 0; L < Layers; ++L)
			{
				if (!Each.Level[L].bSilent()) T.Add(To, Each.Layer[L], Each.At, Each.Level[L]);
			}
			Each.At += StepFrames;
			if (Each.At >= static_cast<int64_t>(PieceFrames)) Each.At = 0;
		}
		for (State::Solo& One : T.Solos)
		{
			if (One.At < 0) continue;
			T.Add(To, One.Take, One.At, One.Level);
			One.At += StepFrames;
			if (One.At >= One.Take.Length() || One.Level.bSilent()) One.At = -1;
		}
		const float Was = T.Whole.At, Slope = (T.Whole.Next() - Was) / StepFrames;
		for (int F = 0; F < StepFrames; ++F)
		{
			const float G = Was + Slope * static_cast<float>(F + 1);
			To[F * 2] *= G;
			To[F * 2 + 1] *= G;
		}
		T.Top.Hold(To, StepFrames, T.TopLevel);
	}
}
