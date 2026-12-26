// Clocks, files, switches, threads and the log.
#pragma once
inline FString FString_Hex(uint32 A, uint32 B, uint32 C, uint32 D) { return FString::Printf(TEXT("%02X%02X%02X%02X"), A, B, C, D); }
struct FMemory
{
	static void* Memcpy(void* A, const void* B, size_t N) { return memcpy(A, B, N); }
	static int32 Memcmp(const void* A, const void* B, size_t N) { return memcmp(A, B, N); }
	static void* Memmove(void* A, const void* B, size_t N) { return memmove(A, B, N); }
	static void* Malloc(size_t N, uint32 = 0) { return malloc(N); }
	static void Free(void* P) { free(P); }
	static void Memzero(void* P, size_t N) { memset(P, 0, N); }
	template <class T> static void Memzero(T& P) { memset(&P, 0, sizeof(T)); }
	static void Memset(void* P, uint8 V, size_t N) { memset(P, V, N); }
};
/** The game's clock here: it steps with the frames (GStep a frame), so a run comes out alike however long it takes. */
extern double GClock, GStep;
struct FPlatformTime
{
	static double Seconds() { return GClock + 1000.0; }
	static uint64 Cycles64() { return (uint64)(Seconds() * 1e7); }
	static uint32 Cycles() { return (uint32)Cycles64(); }
	static float ToMilliseconds(uint32 C) { return C / 1e4f; }
	static double ToMilliseconds64(uint64 C) { return C / 1e4; }
	static double ToSeconds64(uint64 C) { return C / 1e7; }
};
inline bool IsRunningCommandlet() { return false; }
struct FApp
{
	static double GetDeltaTime() { return GStep; }
	static bool CanEverRenderAudio() { return false; }
	static double GetIdleTime() { return 0; }
	static double GetIdleTimeOvershoot() { return 0; }
	static double GetCurrentTime() { return FPlatformTime::Seconds(); }
	static bool IsBenchmarking() { return false; }
	static bool HasFocus() { return true; }
	static bool CanEverRender() { return true; }
	static const TCHAR* GetProjectName() { return TEXT("TheaterCommand"); }
};
extern FString GCommandLine, GContentDir, GProjectDir, GSavedDir;
struct FCommandLine
{
	static const TCHAR* Get() { return *GCommandLine; }
	static const TCHAR* GetOriginal() { return *GCommandLine; }
	static bool Set(const TCHAR* L);
	static void Append(const TCHAR* L);
};
struct FParse
{
	static bool Param(const TCHAR* L, const TCHAR* W);
	static bool Value(const TCHAR* L, const TCHAR* M, FString& Out, bool bStop = true);
	static bool Value(const TCHAR* L, const TCHAR* M, float& Out);
	static bool Value(const TCHAR* L, const TCHAR* M, double& Out);
	static bool Value(const TCHAR* L, const TCHAR* M, int32& Out);
	static bool Value(const TCHAR* L, const TCHAR* M, uint32& Out);
};
struct FPaths
{
	static FString ProjectContentDir() { return GContentDir; }
	static FString ProjectDir() { return GProjectDir; }
	static FString ProjectSavedDir() { return GSavedDir; }
	static FString EngineContentDir() { return TEXT("/nowhere/Engine/Content/"); }
	static FString EngineDir() { return TEXT("/nowhere/Engine/"); }
	static bool FileExists(const FString& P);
	static bool DirectoryExists(const FString& P);
	static FString ConvertRelativePathToFull(const FString& P) { return P; }
	static bool IsRelative(const FString& P) { return !P.StartsWith(TEXT("/")); }
	static void NormalizeFilename(FString&) {}
	static FString GetPath(const FString& P)
	{
		int32 A;
		return P.FindLastChar('/', A) ? P.Left(A) : FString();
	}
	static FString GetCleanFilename(const FString& P)
	{
		int32 A;
		return P.FindLastChar('/', A) ? P.Mid(A + 1) : P;
	}
	static FString GetBaseFilename(const FString& P, bool bCut = true)
	{
		FString N = bCut ? GetCleanFilename(P) : P;
		int32 A;
		return N.FindLastChar('.', A) ? N.Left(A) : N;
	}
	static FString GetExtension(const FString& P)
	{
		int32 A;
		return P.FindLastChar('.', A) ? P.Mid(A + 1) : FString();
	}
	template <class... X> static FString Combine(const FString& A, const X&... V)
	{
		FString O = A;
		((O = O / FString(V)), ...);
		return O;
	}
};
struct FFileHelper
{
	enum class EEncodingOptions
	{
		AutoDetect,
		ForceAnsi,
		ForceUTF8,
		ForceUTF8WithoutBOM
	};
	static bool LoadFileToString(FString& Out, const TCHAR* P, uint32 = 0);
	static bool LoadFileToStringArray(TArray<FString>& Out, const TCHAR* P);
	static bool LoadFileToArray(TArray<uint8>& Out, const TCHAR* P, uint32 = 0);
	static bool SaveStringToFile(const FString& T, const TCHAR* P, EEncodingOptions = {}, void* = nullptr, uint32 = 0);
	static bool SaveArrayToFile(const TArray<uint8>& T, const TCHAR* P);
};
enum
{
	FILEREAD_Silent = 1,
	FILEWRITE_Append = 8,
	FILEWRITE_EvenIfReadOnly = 4
};
struct FTimespan
{
	int64 T = 0;
	double GetTotalSeconds() const { return T / 1e7; }
	double GetTotalMinutes() const { return T / 6e8; }
	double GetTotalHours() const { return T / 3.6e10; }
	double GetTotalDays() const { return T / 8.64e11; }
	static FTimespan FromMilliseconds(double M) { return {(int64)(M * 10000)}; }
	static FTimespan FromSeconds(double S) { return {(int64)(S * 1e7)}; }
};
class FEvent
{
public:
	void Trigger() {}
	void Reset() {}
	bool Wait(FTimespan = {}) { return true; }
	bool Wait(uint32) { return true; }
};
namespace ETimespan
{
constexpr int64 TicksPerSecond = 10000000, TicksPerMillisecond = 10000, TicksPerDay = 864000000000;
}
struct FDateTime
{
	int64 T = 0;
	FDateTime() {}
	explicit FDateTime(int64 A) : T(A) {}
	static FDateTime Now();
	static FDateTime UtcNow() { return Now(); }
	static FDateTime MinValue() { return FDateTime(0); }
	FDateTime(int32 Year, int32 Month, int32 Day, int32 Hour = 0, int32 Minute = 0, int32 Second = 0, int32 Milli = 0)
	{
		// (days since 1 March of year 0, as calendars are reckoned)
		const int64 Y = Year - (Month <= 2), Era = Y / 400, Of = Y - Era * 400, Doy = (153 * (Month + (Month > 2 ? -3 : 9)) + 2) / 5 + Day - 1;
		const int64 Days = Era * 146097 + Of * 365 + Of / 4 - Of / 100 + Doy - 719468;
		T = (Days * 86400 + Hour * 3600 + Minute * 60 + Second + 62135596800ll) * 10000000 + Milli * 10000ll;
	}
	static int32 DaysInMonth(int32 Y, int32 M) { return M == 2 ? (Y % 4 == 0 && (Y % 100 != 0 || Y % 400 == 0) ? 29 : 28) : M == 4 || M == 6 || M == 9 || M == 11 ? 30 : 31; }
	static bool Validate(int32 Y, int32 M, int32 D, int32 H, int32 N, int32 S, int32 K)
	{
		return Y >= 1 && Y <= 9999 && M >= 1 && M <= 12 && D >= 1 && D <= DaysInMonth(Y, M) && H >= 0 && H <= 23 && N >= 0 && N <= 59 && S >= 0 && S <= 59 && K >= 0 && K <= 999;
	}
	int64 GetTicks() const { return T; }
	int64 ToUnixTimestamp() const { return T / 10000000 - 62135596800ll; }
	static FDateTime FromUnixTimestamp(int64 U) { return FDateTime((U + 62135596800ll) * 10000000); }
	int32 Part(int K) const;
	int32 GetYear() const { return Part(0); }
	int32 GetMonth() const { return Part(1); }
	int32 GetDay() const { return Part(2); }
	int32 GetHour() const { return Part(3); }
	int32 GetMinute() const { return Part(4); }
	int32 GetSecond() const { return Part(5); }
	FString ToString(const TCHAR* F = TEXT("%Y.%m.%d-%H.%M.%S")) const;
	FString ToIso8601() const { return ToString(TEXT("%Y-%m-%dT%H:%M:%S.000Z")); }
	static bool ParseIso8601(const TCHAR* S, FDateTime& O);
	FTimespan operator-(const FDateTime& O) const { return {T - O.T}; }
	bool operator<(const FDateTime& O) const { return T < O.T; }
	bool operator>(const FDateTime& O) const { return T > O.T; }
	bool operator==(const FDateTime& O) const { return T == O.T; }
};
struct IFileManager
{
	static IFileManager& Get();
	void FindFiles(TArray<FString>& O, const TCHAR* Pattern, bool bFiles, bool bFolders);
	void FindFiles(TArray<FString>& O, const TCHAR* Folder, const TCHAR* Ext = nullptr);
	bool FileExists(const TCHAR* P) { return FPaths::FileExists(P); }
	bool DirectoryExists(const TCHAR* P) { return FPaths::DirectoryExists(P); }
	bool MakeDirectory(const TCHAR* P, bool bTree = false);
	bool Delete(const TCHAR* P, bool = false, bool = false, bool = false);
	bool Move(const TCHAR* To, const TCHAR* From, bool = true, bool = false, bool = false, bool = false);
	uint32 Copy(const TCHAR* To, const TCHAR* From, bool = true, bool = false);
	int64 FileSize(const TCHAR* P);
	FDateTime GetTimeStamp(const TCHAR* P);
};
struct FProcHandle
{
	bool IsValid() const { return false; }
	void Reset() {}
};
struct FPlatformProcess
{
	static void Sleep(float S) { std::this_thread::sleep_for(std::chrono::duration<double>(S)); }
	template <class... A> static FProcHandle CreateProc(A&&...) { return {}; }
	static bool IsProcRunning(FProcHandle&) { return false; }
	static void TerminateProc(FProcHandle&, bool = false) {}
	static void CloseProc(FProcHandle&) {}
	template <class... A> static bool ExecProcess(A&&...) { return false; }
	template <class... A> static bool LaunchURL(A&&...) { return false; }
	static uint32 GetCurrentProcessId() { return (uint32)getpid(); }
	static class FEvent* GetSynchEventFromPool(bool = false);
	static void ReturnSynchEventToPool(class FEvent*);
};
struct FPlatformMisc
{
	static int32 NumberOfCores() { return 4; }
	static int32 NumberOfCoresIncludingHyperthreads() { return 4; }
	static int32 NumberOfWorkerThreadsToSpawn() { return 4; }
	static bool GetDiskTotalAndFreeSpace(const FString&, uint64& A, uint64& B)
	{
		A = 494384795648ull;
		B = 52000000000ull;
		return true;
	}
	static FString GetEnvironmentVariable(const TCHAR*) { return FString(); }
	static void RequestExit(bool) {}
	static void MemoryBarrier() {}
};
struct FCrc
{
	static uint32 MemCrc32(const void* A, int64 N, uint32 C = 0)
	{
		const uint8* B = (const uint8*)A;
		uint32 H = C ^ 2166136261u;
		for (int64 I = 0; I < N; ++I) H = (H ^ B[I]) * 16777619u;
		return H;
	}
	static uint32 StrCrc32(const TCHAR* A, uint32 C = 0) { return MemCrc32(A, (int64)wcslen(A) * sizeof(TCHAR), C); }
};
// ---- threads ----
struct FCriticalSection
{
	std::recursive_mutex M;
	void Lock() { M.lock(); }
	void Unlock() { M.unlock(); }
	bool TryLock() { return M.try_lock(); }
};
struct FScopeLock
{
	FCriticalSection* G;
	FScopeLock(FCriticalSection* g) : G(g) { G->Lock(); }
	~FScopeLock() { G->Unlock(); }
};
struct FThreadSafeBool : std::atomic<bool>
{
	using std::atomic<bool>::atomic;
	using std::atomic<bool>::operator=;
};
struct FTimeWait
{
	double Seconds;
	static FTimeWait FromSeconds(double S) { return {S}; }
	static FTimeWait FromMilliseconds(double S) { return {S / 1000}; }
};
template <class T> struct TFuture
{
	std::shared_future<T> F;
	bool IsValid() const { return F.valid(); }
	bool IsReady() const { return F.valid() && F.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }
	void Wait() const
	{
		if (F.valid()) F.wait();
	}
	template <class D> bool WaitFor(const D& W) const { return F.wait_for(std::chrono::duration<double>(W.GetTotalSeconds())) == std::future_status::ready; }
	T Get() const { return F.get(); }
	T Consume()
	{
		auto G = std::move(F);
		F = {};
		return G.get();
	}
	void Reset() { F = {}; }
};
template <class T> struct TPromise
{
	std::shared_ptr<std::promise<T>> P = std::make_shared<std::promise<T>>();
	TFuture<T> GetFuture() { return TFuture<T>{P->get_future().share()}; }
	void SetValue() { P->set_value(); }
	template <class U> void SetValue(U&& V) { P->set_value(std::forward<U>(V)); }
	template <class U> void EmplaceValue(U&& V) { P->set_value(std::forward<U>(V)); }
};
enum class EAsyncExecution
{
	Thread,
	ThreadPool,
	TaskGraph,
	TaskGraphMainThread,
	LargeThreadPool
};
/** (each runs on a thread of its own, and nobody waits for one that is let go) */
template <class F> auto Async(EAsyncExecution, F&& Fn)
{
	using T = decltype(Fn());
	auto P = std::make_shared<std::promise<T>>();
	TFuture<T> O{P->get_future().share()};
	std::thread(
		[P, G = std::decay_t<F>(std::forward<F>(Fn))]() mutable
		{
			if constexpr (std::is_void_v<T>)
			{
				G();
				P->set_value();
			}
			else P->set_value(G());
		})
		.detach();
	return O;
}
enum EThreadPriority
{
	TPri_Normal,
	TPri_AboveNormal,
	TPri_BelowNormal,
	TPri_Lowest
};
template <class F> auto AsyncThread(F&& Fn, uint32 = 0, EThreadPriority = TPri_Normal) { return Async(EAsyncExecution::Thread, std::forward<F>(Fn)); }
namespace ENamedThreads
{
enum Type
{
	GameThread,
	AnyThread,
	AnyBackgroundThreadNormalTask
};
}
void OnGameThread(TFunction<void()> F);
template <class F> void AsyncTask(ENamedThreads::Type W, F&& Fn)
{
	if (W == ENamedThreads::GameThread) OnGameThread(Fn);
	else Async(EAsyncExecution::ThreadPool, std::forward<F>(Fn));
}
inline bool IsInGameThread() { return true; }
enum class EParallelForFlags
{
	None = 0,
	BackgroundPriority = 1,
	Unbalanced = 2,
	ForceSingleThread = 4
};
inline EParallelForFlags operator|(EParallelForFlags A, EParallelForFlags B) { return EParallelForFlags((int)A | (int)B); }
template <class F, class... X> void ParallelFor(int32 N, F&& Fn, X...)
{
	for (int32 K = 0; K < N; ++K) Fn(K);
}
namespace UE::Tasks
{
enum class ETaskPriority
{
	Normal,
	BackgroundNormal,
	BackgroundHigh,
	BackgroundLow
};
template <class T> struct TTask
{
	TFuture<T> F;
	bool IsCompleted() const { return !F.IsValid() || F.IsReady(); }
	bool IsValid() const { return F.IsValid(); }
	void Wait() const { F.Wait(); }
	T GetResult() { return F.Get(); }
};
using FTask = TTask<void>;
template <class F, class... X> auto Launch(const TCHAR*, F&& Fn, X...)
{
	using T = decltype(Fn());
	return TTask<T>{Async(EAsyncExecution::ThreadPool, std::forward<F>(Fn))};
}
}
#define UE_SOURCE_LOCATION TEXT("")
class FRunnable
{
public:
	virtual ~FRunnable() {}
	virtual bool Init() { return true; }
	virtual uint32 Run() = 0;
	virtual void Stop() {}
	virtual void Exit() {}
};
struct FRunnableThread
{
	std::thread T;
	static FRunnableThread* Create(FRunnable* R, const TCHAR*, uint32 = 0, EThreadPriority = TPri_Normal)
	{
		auto* O = new FRunnableThread;
		O->T = std::thread([R] { if (R->Init()) R->Run(); R->Exit(); });
		return O;
	}
	void WaitForCompletion()
	{
		if (T.joinable()) T.join();
	}
	void Kill(bool = true) { WaitForCompletion(); }
};
template <class T> struct TGuardValue
{
	T& R;
	T O;
	template <class U> TGuardValue(T& A, const U& V) : R(A), O(A) { A = V; }
	~TGuardValue() { R = O; }
};
template <class F> struct TOnExit
{
	F Fn;
	~TOnExit() { Fn(); }
};
struct FOnExitMaker
{
	template <class F> TOnExit<F> operator+(F&& Fn) { return TOnExit<F>{std::forward<F>(Fn)}; }
};
#define OE_CAT2(A, B) A##B
#define OE_CAT(A, B) OE_CAT2(A, B)
#define ON_SCOPE_EXIT const auto OE_CAT(OnExit_, __LINE__) = FOnExitMaker() + [&]()
// ---- the log ----
namespace ELogVerbosity
{
enum Type
{
	Fatal,
	Error,
	Warning,
	Display,
	Log,
	Verbose,
	VeryVerbose
};
}
void SayLog(const char* Cat, ELogVerbosity::Type V, const FString& W);
#define DECLARE_LOG_CATEGORY_EXTERN(...)
#define DEFINE_LOG_CATEGORY(...)
#define DEFINE_LOG_CATEGORY_STATIC(...)
#define DECLARE_LOG_CATEGORY_CLASS(...)
#define UE_LOG(Cat, Level, Fmt, ...) SayLog(#Cat, ELogVerbosity::Level, FString::Printf(Fmt, ##__VA_ARGS__))
#define UE_CLOG(If, Cat, Level, Fmt, ...)                                                                                                                      \
	do {                                                                                                                                                       \
		if (If) UE_LOG(Cat, Level, Fmt, ##__VA_ARGS__);                                                                                                        \
	} while (0)
// ---- the console's variables: a value by name, set on the command line by -TheaterSet=name=value,name=value ----
enum EConsoleVariableFlags
{
	ECVF_Default = 0,
	ECVF_RenderThreadSafe = 1,
	ECVF_Scalability = 2,
	ECVF_SetByCode = 4,
	ECVF_SetByConsole = 8,
	ECVF_SetByCommandline = 16,
	ECVF_Cheat = 32
};
struct IConsoleVariable
{
	double V = 0;
	FString S;
	int32 GetInt() const { return (int32)V; }
	float GetFloat() const { return (float)V; }
	bool GetBool() const { return V != 0; }
	FString GetString() const { return S.IsEmpty() ? FString::SanitizeFloat(V, 0) : S; }
	void Set(int32 A, uint32 = 0) { V = A; Tell(); }
	void Set(float A, uint32 = 0) { V = A; Tell(); }
	void Set(bool A, uint32 = 0) { V = A; Tell(); }
	void Set(const TCHAR* A, uint32 = 0)
	{
		S = A;
		V = FCString::Atod(A);
		Tell();
	}
	void SetWithCurrentPriority(int32 A) { Set(A); }
	std::function<void()> Changed;
	void Tell()
	{
		if (Changed) Changed();
	}
	template <class D> void SetOnChangedCallback(const D& F) { Changed = [this, F] { F.ExecuteIfBound(this); }; }
	uint32 GetFlags() const { return 0; }
};
typedef TDelegate<void(IConsoleVariable*)> FConsoleVariableDelegate;
typedef IConsoleVariable IConsoleObject;
typedef TDelegate<void()> FConsoleCommandDelegate;
typedef TDelegate<void(const TArray<FString>&)> FConsoleCommandWithArgsDelegate;
struct IConsoleManager
{
	static IConsoleManager& Get();
	IConsoleVariable* FindConsoleVariable(const TCHAR* N, bool = true);
	IConsoleVariable* Made(const TCHAR* N, double V, const FString& S = FString());
	template <class T> IConsoleVariable* RegisterConsoleVariable(const TCHAR* N, T V, const TCHAR*, uint32 = 0)
	{
		if constexpr (std::is_arithmetic_v<T>) return Made(N, (double)V);
		else return Made(N, FCString::Atod(V), V);
	}
	void UnregisterConsoleObject(IConsoleVariable*, bool = true) {}
	void UnregisterConsoleObject(const TCHAR*, bool = true) {}
	std::map<std::wstring, std::unique_ptr<IConsoleVariable>> All;
};
template <class T> struct TAutoConsoleVariable
{
	IConsoleVariable* I;
	TAutoConsoleVariable(const TCHAR* N, const T& V, const TCHAR*, uint32 = 0) { I = IConsoleManager::Get().RegisterConsoleVariable(N, Give(V), TEXT("")); }
	template <class U> static U Give(const U& V) { return V; }
	static const TCHAR* Give(const FString& V) { return *V; }
	T Value() const
	{
		if constexpr (std::is_same_v<T, FString>) return I->GetString();
		else return (T)I->V;
	}
	T GetValueOnAnyThread(bool = false) const { return Value(); }
	T GetValueOnGameThread(bool = false) const { return Value(); }
	T GetValueOnRenderThread() const { return Value(); }
	IConsoleVariable* AsVariable() { return I; }
	const IConsoleVariable* AsVariable() const { return I; }
	IConsoleVariable* operator->() { return I; }
	const IConsoleVariable* operator->() const { return I; }
};
struct FAutoConsoleVariableRef
{
	template <class T> FAutoConsoleVariableRef(const TCHAR* N, T& V, const TCHAR*, uint32 = 0)
	{
		IConsoleVariable* I = IConsoleManager::Get().Made(N, (double)V);
		V = (T)I->V;
		I->Changed = [I, &V] { V = (T)I->V; };
	}
};
struct FAutoConsoleCommand
{
	template <class... X> FAutoConsoleCommand(X&&...) {}
};
typedef FAutoConsoleCommand FAutoConsoleCommandWithWorldAndArgs;
typedef FAutoConsoleCommand FAutoConsoleCommandWithWorld;
typedef FAutoConsoleCommand FAutoConsoleCommandWithArgs;
struct FConfigCacheIni
{
	std::map<std::wstring, FString> All;
	void SetString(const TCHAR* S, const TCHAR* K, const TCHAR* V, const FString&) { All[std::wstring(S) + L"|" + K] = V; }
	void SetBool(const TCHAR* S, const TCHAR* K, bool V, const FString& F) { SetString(S, K, V ? TEXT("True") : TEXT("False"), F); }
	bool GetBool(const TCHAR* S, const TCHAR* K, bool& O, const FString& F)
	{
		FString V;
		if (!GetString(S, K, V, F)) return false;
		O = V.ToBool();
		return true;
	}
	bool GetString(const TCHAR* S, const TCHAR* K, FString& O, const FString&)
	{
		auto I = All.find(std::wstring(S) + L"|" + K);
		if (I == All.end()) return false;
		O = I->second;
		return true;
	}
	void Flush(bool, const FString&) {}
};
extern FConfigCacheIni* GConfig;
extern FString GGameUserSettingsIni, GGameIni, GEngineIni;
extern uint64 GFrameCounter;
extern bool GIsRequestingExit;
inline bool IsEngineExitRequested() { return GIsRequestingExit; }
struct FMD5
{
	static FString HashAnsiString(const TCHAR* A) { return FString::Printf(TEXT("%08x%08x"), FCrc::StrCrc32(A), FCrc::StrCrc32(A, 77)); }
};
namespace Algo
{
template <class T> void Reverse(T& L) { std::reverse(L.begin(), L.end()); }
template <class T, class P> void Sort(T& L, P Q) { std::stable_sort(L.begin(), L.end(), Q); }
template <class T> void Sort(T& L) { std::stable_sort(L.begin(), L.end()); }
}
/** What the engine calls each frame beside the game. */
struct FTSTicker
{
	typedef FDelegateHandle FDelegateHandle;
	struct FOne
	{
		uint64 Id;
		FTickerDelegate Do;
	};
	std::vector<FOne> All;
	uint64 Given = 0;
	static FTSTicker& GetCoreTicker()
	{
		static FTSTicker T;
		return T;
	}
	FDelegateHandle AddTicker(const FTickerDelegate& Do, float = 0)
	{
		All.push_back({++Given, Do});
		FDelegateHandle H;
		H.Id = Given;
		return H;
	}
	void RemoveTicker(const FDelegateHandle& H)
	{
		std::erase_if(All, [&](const FOne& One) { return One.Id == H.Id; });
	}
	void Tick(float Step)
	{
		for (size_t I = 0; I < All.size(); ++I)
			if (!All[I].Do.Execute(Step)) All.erase(All.begin() + (long)I--);
	}
};
