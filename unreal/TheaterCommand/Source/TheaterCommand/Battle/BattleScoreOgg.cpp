#include "Battle/BattleScoreOgg.h"

#include <algorithm>

// (what stb_vorbis includes, taken in first and in the open, so that nothing of theirs lands in the nameless namespace)
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__APPLE__) || defined(__linux__)
#include <alloca.h>
#include <sys/types.h>
#else
#include <malloc.h>
#endif

// stb_vorbis as it came, but for its name (.inl, so that the build does not compile it by itself), in a nameless namespace: Unreal links a Vorbis reader of its own, and none of
// these names may meet one of its.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
namespace
{
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "ThirdParty/stb/stb_vorbis.inl"
// (its short names, so that no file after this one in a joined build meets them)
#undef L
#undef C
#undef R
}
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace BattleScore
{
	struct Recording::Reader
	{
		std::shared_ptr<const std::vector<uint8_t>> Bytes;
		stb_vorbis* Ogg = nullptr;
		int Channels = 0;
		~Reader()
		{
			if (Ogg) stb_vorbis_close(Ogg);
		}
	};

	Recording::Recording() = default;
	Recording::~Recording() = default;

	bool Recording::IsOpen() const { return R != nullptr; }

	bool Recording::Open(std::shared_ptr<const std::vector<uint8_t>> Bytes, std::string& OutError)
	{
		R.reset();
		Long = At = 0;
		if (!Bytes || Bytes->empty())
		{
			OutError = "no bytes";
			return false;
		}
		auto New = std::make_unique<Reader>();
		New->Bytes = std::move(Bytes);
		int Why = 0;
		New->Ogg = stb_vorbis_open_memory(New->Bytes->data(), static_cast<int>(New->Bytes->size()), &Why, nullptr);
		if (!New->Ogg)
		{
			OutError = "not Ogg Vorbis (fault " + std::to_string(Why) + ")";
			return false;
		}
		const stb_vorbis_info Info = stb_vorbis_get_info(New->Ogg);
		if (Info.sample_rate != 48000 || Info.channels < 1 || Info.channels > 2)
		{
			OutError = std::to_string(Info.sample_rate) + " a second and " + std::to_string(Info.channels) + " channels, not 48000 and one or two";
			return false;
		}
		New->Channels = Info.channels;
		Long = stb_vorbis_stream_length_in_samples(New->Ogg);
		R = std::move(New);
		return true;
	}

	void Recording::Read(int64_t From, float* Out, int Frames)
	{
		int Done = 0;
		if (R && From >= 0 && From < Long)
		{
			if (From != At)
			{
				// (the first frame through seek_start: the reader's seek looks for the page before the one asked for)
				const int Found = From == 0 ? stb_vorbis_seek_start(R->Ogg) : stb_vorbis_seek(R->Ogg, static_cast<unsigned int>(From));
				At = Found ? From : -1;
			}
			const int Want = static_cast<int>(std::min<int64_t>(Frames, Long - From));
			while (At >= 0 && Done < Want)
			{
				const int Got = stb_vorbis_get_samples_float_interleaved(R->Ogg, R->Channels, Out + Done * 2, (Want - Done) * R->Channels);
				if (Got <= 0) break;
				if (R->Channels == 1)
				{
					// (one channel to both sides, from the back so that nothing is written over before it is read)
					for (int K = Got - 1; K >= 0; --K) Out[(Done + K) * 2] = Out[(Done + K) * 2 + 1] = Out[Done * 2 + K];
				}
				Done += Got;
			}
			if (At >= 0) At = From + Done;
		}
		std::fill(Out + Done * 2, Out + Frames * 2, 0.0f);
	}
}
