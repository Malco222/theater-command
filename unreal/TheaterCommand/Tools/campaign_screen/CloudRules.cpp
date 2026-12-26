// The rules' host where there is no JavaScriptCore: the same rules run in a node process beside the drawing tool, asked one
// question at a time through a pipe (rules-child.mjs). Everything the game does with its helper thread answers "none here".
#include "Rules/RulesHost.h"
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>

namespace
{
	std::string Quoted(const std::string& S)
	{
		std::string O = "\"";
		for (const char C : S)
		{
			if (C == '"' || C == '\\') (O += '\\') += C;
			else if (C == '\n') O += "\\n";
			else if (C == '\r') O += "\\r";
			else if (C == '\t') O += "\\t";
			else if ((unsigned char)C < 32)
			{
				char B[8];
				std::snprintf(B, sizeof B, "\\u%04x", C);
				O += B;
			}
			else O += C;
		}
		return O + '"';
	}
	std::string Plain(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
}

struct FRulesHost::FImpl
{
	FILE* To = nullptr;
	FILE* From = nullptr;
	pid_t Child = 0;
	bool Ask(const std::string& Line, FString& Out, FString& Error)
	{
		if (!To || std::fwrite(Line.data(), 1, Line.size(), To) != Line.size() || std::fputc('\n', To) == EOF || std::fflush(To) != 0)
		{
			Error = TEXT("the rules' process is gone");
			return false;
		}
		char* Got = nullptr;
		size_t Room = 0;
		const ssize_t N = getline(&Got, &Room, From);
		if (N <= 0)
		{
			free(Got);
			Error = TEXT("the rules' process said nothing");
			return false;
		}
		Got[N - 1] = 0;
		(Got[0] == '1' ? Out : Error) = FString(UTF8_TO_TCHAR(Got + 1));
		const bool bGood = Got[0] == '1';
		free(Got);
		return bGood;
	}
};

FRulesHost::FRulesHost() : Impl(MakeUnique<FImpl>())
{
	int In[2], Out[2];
	if (pipe(In) != 0 || pipe(Out) != 0) return;
	std::signal(SIGPIPE, SIG_IGN);
	const char* Script = std::getenv("CAMPAIGN_SCREEN_RULES");
	if ((Impl->Child = fork()) == 0)
	{
		dup2(In[0], 0);
		dup2(Out[1], 1);
		for (const int F : {In[0], In[1], Out[0], Out[1]}) close(F);
		execlp("node", "node", "--max-old-space-size=3000", Script ? Script : "Tools/campaign_screen/rules-child.mjs", (char*)nullptr);
		_exit(127);
	}
	close(In[0]);
	close(Out[1]);
	Impl->To = fdopen(In[1], "w");
	Impl->From = fdopen(Out[0], "r");
}
FRulesHost::~FRulesHost()
{
	if (Impl->To) std::fclose(Impl->To); // (its lines end, and with them the process)
	if (Impl->From) std::fclose(Impl->From);
	if (Impl->Child > 0) waitpid(Impl->Child, nullptr, 0);
}
bool FRulesHost::IsAvailable() const { return Impl->To != nullptr; }
bool FRulesHost::TellAhead() { return false; }
void FRulesHost::AskAgain() {}
bool FRulesHost::AllTaken() const { return true; }
int32 FRulesHost::ToldAheadCount() const { return 0; }
FString FRulesHost::AheadFault() const { return FString(); }
double FRulesHost::WaitedForAhead() const { return 0.0; }
bool FRulesHost::HelperGone() const { return false; }
bool FRulesHost::GetMonthProgress(int32&, int32&, float&) { return false; }
void FRulesHost::ForgetMonthProgress() {}
bool FRulesHost::Evaluate(const FString& Source, const FString& Name, FString& OutError)
{
	FString None;
	return Impl->Ask("{\"op\":\"run\",\"text\":" + Quoted(Plain(Source)) + ",\"name\":" + Quoted(Plain(Name)) + "}", None, OutError);
}
bool FRulesHost::LoadScript(const FString& Path, FString& OutError)
{
	FString None;
	return Impl->Ask("{\"op\":\"load\",\"file\":" + Quoted(Plain(Path)) + "}", None, OutError);
}
bool FRulesHost::Call(const FString& Function, const FString& Arguments, FString& OutResult, FString& OutError)
{
	FScopeLock Hold(&Gate);
	ToldCount.fetch_add(1);
	return Impl->Ask("{\"op\":\"call\",\"fn\":" + Quoted(Plain(Function)) + ",\"args\":" + Quoted(Plain(Arguments)) + "}", OutResult, OutError);
}
