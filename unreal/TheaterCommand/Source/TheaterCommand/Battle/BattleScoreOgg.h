#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/**
 * One Ogg Vorbis recording held in memory and read as it plays, for the battle's layered music (BattleScore.h). The
 * reader itself is Sean Barrett's stb_vorbis (public domain), kept inside BattleScoreOgg.cpp. Kept packed because the
 * layers are two minutes long and five play at once: unpacked they would hold 120 MB, packed about 10.
 */
namespace BattleScore
{
	class Recording
	{
	public:
		Recording();
		~Recording();
		Recording(const Recording&) = delete;
		Recording& operator=(const Recording&) = delete;

		/** Opens Bytes, which must be kept as they are for as long as this reads them. False (and why) where they are no
		 * Ogg Vorbis, not 48,000 a second, or have more than two channels. */
		bool Open(std::shared_ptr<const std::vector<uint8_t>> Bytes, std::string& OutError);
		bool IsOpen() const;
		/** Its length, frames. */
		int64_t Length() const { return Long; }
		/** Reads Frames stereo frames from frame From on into Out (one channel goes to both sides), silence past the end.
		 * Reading on from where the last read stopped is cheap; from elsewhere it seeks first. */
		void Read(int64_t From, float* Out, int Frames);

	private:
		struct Reader;
		std::unique_ptr<Reader> R;
		int64_t Long = 0, At = 0;
	};
}
