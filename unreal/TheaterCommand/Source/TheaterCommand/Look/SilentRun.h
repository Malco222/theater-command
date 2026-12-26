#pragma once

/**
 * A test run whose sound is worked out whole and never heard ("-TheaterSilent"; 26 December 2026).
 *
 * The night's flights that weigh a new sound need the game to load, mix and time every recording as it does for the
 * player: "-nosound" leaves all of that out, and turning the Mac's own volume down is the owner's business, not a
 * test's. With this word every device plays at a thousandth of its loudness (60 dB down), laid again at the head of
 * each frame because the engine puts it back to whole whenever a world is loaded. The sound that leaves the mixer is
 * measured, and the loudest moment goes to the log every ten seconds: that is the proof that nothing was heard. Should
 * something louder come through after all, the device is muted outright and the log says so as an error.
 *
 * Nothing in the game hands this word out, and without it nothing here runs.
 */
namespace SilentRun
{
	void Start();
	void Stop();
}
