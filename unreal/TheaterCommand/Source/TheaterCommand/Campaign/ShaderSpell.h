// Theater Command: an original WW2 strategy game. Personal, non-commercial.

#pragma once

/**
 * (Release 2, 25 December 2026, the speed log.) When the engine was at work on materials' shaders, frame by frame: the
 * counting alone, with nothing of Unreal's in it, so that it is tried in the cloud (Tools/speed/speed_rules_test.cpp).
 * TheaterSpeed.cpp asks the engine each frame how many shader jobs are under way and writes the two lines.
 *
 * Why. A game run from the editor's binary asks for a material's shaders as it is first drawn. Found in the engine's
 * cache store they are there in a few ms; compiled on this machine they take a tenth of a second each and more, and
 * the picture stands meanwhile. On 24 December a land fight's first fallen tree froze the Mac's picture for a second
 * in every launch; on 25 December the same first uses (the same count of shaders, pipelines and copies laid again, by
 * the engine's own bill) cost 23 ms. The Mac's disk had been under 2 GiB free on the 24th and the cache store refused
 * every write, but the logs could not say whether shaders were being compiled in the frozen frames or only handed to
 * the graphics chip. With these lines a log says it: a long frame inside a spell is the engine's compiling, a long
 * frame outside every spell is not.
 *
 * A spell is a run of frames with jobs under way; up to QuietFrames frames in a row without one are bridged, since the
 * engine asks for a material's shaders in several goes. The frames after a spell's last job are no part of it.
 */
struct FShaderSpell
{
	static constexpr int QuietFrames = 30;

	bool bOpen = false;
	int Most = 0; // (the most jobs under way in one of the spell's frames)
	int Frames = 0; // (its frames, the bridged ones too)
	int Slow = 0; // (of those, the frames over 33 ms)
	double Seconds = 0.0; // (from its first frame with a job to its last)
	double Worst = 0.0; // (its longest frame, ms)
	int Spells = 0; // (spells ended since the count began)

	enum class ESaid { Nothing, Began, Ended };

	/** One frame: the jobs under way in it and how long it took. Began: Most holds the jobs of the spell's first frame.
	 *  Ended: Most, Frames, Slow, Seconds and Worst hold the whole spell until the next one begins. */
	ESaid Frame(int Jobs, double FrameSeconds)
	{
		if (Jobs > 0)
		{
			const bool bNew = !bOpen;
			if (bNew)
			{
				bOpen = true;
				Most = Frames = Slow = 0;
				Seconds = Worst = 0.0;
			}
			// (the frames without a job that this one bridges are the spell's too)
			Frames += Quiet + 1;
			Slow += QuietSlow + (FrameSeconds > 0.0334 ? 1 : 0);
			Seconds += QuietSeconds + FrameSeconds;
			const double FrameMs = FrameSeconds * 1000.0;
			Worst = Worst > QuietWorst ? Worst : QuietWorst;
			Worst = Worst > FrameMs ? Worst : FrameMs;
			Most = Most > Jobs ? Most : Jobs;
			Quiet = QuietSlow = 0;
			QuietSeconds = QuietWorst = 0.0;
			return bNew ? ESaid::Began : ESaid::Nothing;
		}
		if (!bOpen)
		{
			return ESaid::Nothing;
		}
		++Quiet;
		QuietSlow += FrameSeconds > 0.0334 ? 1 : 0;
		QuietSeconds += FrameSeconds;
		QuietWorst = QuietWorst > FrameSeconds * 1000.0 ? QuietWorst : FrameSeconds * 1000.0;
		if (Quiet < QuietFrames)
		{
			return ESaid::Nothing;
		}
		bOpen = false;
		Quiet = QuietSlow = 0;
		QuietSeconds = QuietWorst = 0.0;
		++Spells;
		return ESaid::Ended;
	}

private:
	int Quiet = 0; // (frames in a row without a job, while a spell is open)
	int QuietSlow = 0;
	double QuietSeconds = 0.0;
	double QuietWorst = 0.0;
};
