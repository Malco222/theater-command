// What stands behind the stand-in headers of Tools/rules_ahead/shim, for Tools/rules_ahead/run.sh. Nothing of Epic's.
#include "CoreMinimal.h"
#include "Campaign/TheaterSpeed.h"
#include "Misc/CoreDelegates.h"
#include <JavaScriptCore/JavaScript.h>
#include <dirent.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/stat.h>
#include <unistd.h>

std::string GCommandLine, GProjectDir;
bool GRunningGame = true, GRunningCommandlet = false;
std::vector<int32> GHelpersRunning, GHelpersEver;
FShimDelegate FCoreDelegates::OnFEngineLoopInitComplete;
int GShimLogLines = 0;

void ShimLog(const char* Format, ...)
{
	va_list Args;
	va_start(Args, Format);
	std::vfprintf(stderr, Format, Args);
	va_end(Args);
	std::fputc('\n', stderr);
	++GShimLogLines;
}

void TheaterSpeed::NoteRulesHelper(int32 ProcessId, bool bBegun)
{
	if (bBegun)
	{
		GHelpersRunning.push_back(ProcessId);
		GHelpersEver.push_back(ProcessId);
	}
	else
	{
		GHelpersRunning.erase(std::remove(GHelpersRunning.begin(), GHelpersRunning.end(), ProcessId), GHelpersRunning.end());
	}
}

namespace
{
	const char* const MacShell = "/System/Library/Frameworks/JavaScriptCore.framework/";
	bool Exists(const std::string& Path)
	{
		struct stat Found;
		return ::stat(Path.c_str(), &Found) == 0 && S_ISREG(Found.st_mode);
	}
}

bool FPaths::FileExists(const FString& Path) { return Exists(Path.S); }
FString FPaths::ConvertRelativePathToFull(const FString& Path)
{
	if (!Path.S.empty() && Path.S[0] == '/') { return Path; }
	char Here[4096];
	return FString(std::string(::getcwd(Here, sizeof(Here)) ? Here : ".") + "/" + Path.S);
}
bool IFileManager::FileExists(const TCHAR* Path) const
{
	// (The Mac's own JavaScript shell: there where the proof has named its stand-in.)
	if (std::strncmp(Path, MacShell, std::strlen(MacShell)) == 0)
	{
		const char* StandIn = std::getenv("RULES_PROOF_JSC");
		return StandIn && *StandIn && Exists(StandIn);
	}
	return Exists(Path);
}
bool FFileHelper::LoadFileToString(FString& Out, const TCHAR* Path)
{
	std::FILE* File = std::fopen(Path, "rb");
	if (!File) { return false; }
	Out.S.clear();
	char Buffer[65536];
	for (size_t Got; (Got = std::fread(Buffer, 1, sizeof(Buffer), File)) > 0;) { Out.S.append(Buffer, Got); }
	std::fclose(File);
	return true;
}
bool FFileHelper::SaveStringToFile(const FString& Text, const TCHAR* Path, EEncodingOptions)
{
	const std::string Whole(Path);
	for (size_t At = Whole.find('/', 1); At != std::string::npos; At = Whole.find('/', At + 1)) { ::mkdir(Whole.substr(0, At).c_str(), 0777); }
	std::FILE* File = std::fopen(Path, "wb");
	if (!File) { return false; }
	const bool bAll = std::fwrite(Text.S.data(), 1, Text.S.size(), File) == Text.S.size();
	return std::fclose(File) == 0 && bAll;
}

#undef posix_spawn
int RulesProofSpawn(pid_t* Child, const char* Path, const posix_spawn_file_actions_t* Actions, const posix_spawnattr_t* Attributes, char* const Arguments[], char* const Environment[])
{
	// (As POSIX_SPAWN_CLOEXEC_DEFAULT on the Mac: whatever the parent has open is closed in the child, but what the
	// file actions lay on its three own lines.)
	if (DIR* Open = ::opendir("/proc/self/fd"))
	{
		while (const dirent* Each = ::readdir(Open))
		{
			const int Fd = std::atoi(Each->d_name);
			if (Fd > 2 && Fd != ::dirfd(Open))
			{
				::fcntl(Fd, F_SETFD, ::fcntl(Fd, F_GETFD) | FD_CLOEXEC);
			}
		}
		::closedir(Open);
	}
	std::string Shell(Path);
	if (std::strncmp(Path, MacShell, std::strlen(MacShell)) == 0)
	{
		const char* StandIn = std::getenv("RULES_PROOF_JSC");
		Shell = StandIn ? StandIn : "";
	}
	std::vector<char*> Words;
	Words.push_back(const_cast<char*>(Shell.c_str()));
	for (int I = 1; Arguments[I]; ++I) { Words.push_back(Arguments[I]); }
	Words.push_back(nullptr);
	return ::posix_spawn(Child, Shell.c_str(), Actions, Attributes, Words.data(), Environment);
}

// No engine inside the game here: a context is never made, and nothing else is ever reached with one.
JSGlobalContextRef JSGlobalContextCreate(JSClassRef) { return nullptr; }
void JSGlobalContextRelease(JSGlobalContextRef) {}
JSObjectRef JSContextGetGlobalObject(JSContextRef) { return nullptr; }
JSStringRef JSStringCreateWithUTF8CString(const char*) { return nullptr; }
JSStringRef JSStringCreateWithCharacters(const JSChar*, size_t) { return nullptr; }
size_t JSStringGetLength(JSStringRef) { return 0; }
const JSChar* JSStringGetCharactersPtr(JSStringRef) { return nullptr; }
void JSStringRelease(JSStringRef) {}
void JSObjectSetProperty(JSContextRef, JSObjectRef, JSStringRef, JSValueRef, JSPropertyAttributes, JSValueRef*) {}
JSValueRef JSObjectGetProperty(JSContextRef, JSObjectRef, JSStringRef, JSValueRef*) { return nullptr; }
JSObjectRef JSObjectMakeFunctionWithCallback(JSContextRef, JSStringRef, JSObjectCallAsFunctionCallback) { return nullptr; }
JSValueRef JSObjectCallAsFunction(JSContextRef, JSObjectRef, JSObjectRef, size_t, const JSValueRef[], JSValueRef*) { return nullptr; }
JSValueRef JSEvaluateScript(JSContextRef, JSStringRef, JSObjectRef, JSStringRef, int, JSValueRef*) { return nullptr; }
bool JSValueIsObject(JSContextRef, JSValueRef) { return false; }
bool JSValueIsUndefined(JSContextRef, JSValueRef) { return true; }
JSObjectRef JSValueToObject(JSContextRef, JSValueRef, JSValueRef*) { return nullptr; }
double JSValueToNumber(JSContextRef, JSValueRef, JSValueRef*) { return 0.0; }
JSStringRef JSValueToStringCopy(JSContextRef, JSValueRef, JSValueRef*) { return nullptr; }
JSValueRef JSValueMakeString(JSContextRef, JSStringRef) { return nullptr; }
JSValueRef JSValueMakeUndefined(JSContextRef) { return nullptr; }
void JSValueProtect(JSContextRef, JSValueRef) {}
void JSValueUnprotect(JSContextRef, JSValueRef) {}
