#pragma once

// More of Tools/straight_cloth's small stand-in for Unreal: files, paths and tasks, as Battle/LandSoldiers.cpp asks for them
// (soldiers_test.cpp). Names only, no engine code. Not for the game.

#include "../straight_cloth/stub.h"

#include <filesystem>
#include <fstream>
#include <future>
#include <sstream>

struct FTCHARToUTF8
{
	std::string Of;
	explicit FTCHARToUTF8(const TCHAR* Text) { for (; *Text; ++Text) Of += static_cast<char>(*Text); } // (names alone here: plain letters)
	const char* Get() const { return Of.c_str(); }
	int32 Length() const { return static_cast<int32>(Of.size()); }
};

struct FPaths
{
	static inline FString Content;
	static FString ProjectContentDir() { return Content; }
	static bool FileExists(const FString& Path) { return std::filesystem::is_regular_file(Path.S); }
};

enum { FILEREAD_Silent = 2 };
struct FFileHelper
{
	static bool LoadFileToArray(TArray<uint8>& Out, const TCHAR* Path, uint32 = 0)
	{
		std::ifstream In(std::filesystem::path(Path), std::ios::binary);
		if (!In) return false;
		std::ostringstream All;
		All << In.rdbuf();
		const std::string Text = All.str();
		Out.SetNumUninitialized(static_cast<int32>(Text.size()));
		if (!Text.empty()) std::memcpy(Out.GetData(), Text.data(), Text.size());
		return true;
	}
	static void BufferToString(FString&, const uint8*, int32) { check(!"no file here is in two-byte letters"); }
};

namespace UE::Tasks
{
	/** (a thread a task: more at once than the engine's workers would ever be) */
	template <class T> class TTask
	{
	public:
		std::shared_future<void> Of;
		void Wait() { if (Of.valid()) Of.wait(); }
	};
	template <class F> TTask<void> Launch(const TCHAR*, F&& Do) { return { std::async(std::launch::async, std::forward<F>(Do)).share() }; }
}
