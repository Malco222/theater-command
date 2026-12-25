#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/**
 * Endless loops mixed together, each at the level it is asked for: what the battles' background (BattleAtmosphere.h)
 * and the campaign map's (Campaign/MapAir.h) are played with. Plain C++ with no engine in it. Want and SetLevel from
 * the game, Render on its sound thread; a loop that nobody hears is not read. A loop with no file is left out.
 */
class LoopMixer
{
public:
	/** RideSeconds: how long a loop takes to come and to go. */
	LoopMixer(int Loops, float RideSeconds);
	~LoopMixer();
	LoopMixer(const LoopMixer&) = delete;
	LoopMixer& operator=(const LoopMixer&) = delete;

	/** Before the first Render. */
	bool SetLoop(int Which, std::vector<uint8_t> Ogg, std::string& OutError);
	/** A loop's level, as a gain (0: silent). */
	void Want(int Which, float Gain);
	/** The whole level, 0 to 1 and over, reached in Seconds. */
	void SetLevel(float Gain, float Seconds = 0.05f);
	/** Frames stereo frames at BattleScore::Rate. */
	void Render(float* Out, int Frames);
	/** A loop's level now, as a gain, for the log. */
	float LevelOf(int Which) const;

private:
	struct State;
	std::unique_ptr<State> S;
	void Step(float* To);
	std::atomic<float> WantLevel{ 1.0f }, LevelSeconds{ 0.05f };
};
