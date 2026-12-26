// The bodies behind the stand-in's core headers: words, files, the command line, the clock, the log, JSON.
#include "CoreMinimal.h"
#include "Json.h"
#include <cstdarg>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <deque>
double GClock = 0, GStep = 1.0 / 60;
FString GCommandLine, GContentDir, GProjectDir, GSavedDir;
bool FCommandLine::Set(const TCHAR* S)
{
	GCommandLine = S;
	return true;
}
void FCommandLine::Append(const TCHAR* S) { GCommandLine += S; }
static FConfigCacheIni TheConfig;
FConfigCacheIni* GConfig = &TheConfig;
FString GGameUserSettingsIni = TEXT("GameUserSettings"), GGameIni = TEXT("Game"), GEngineIni = TEXT("Engine");
uint64 GFrameCounter = 1;
bool GIsRequestingExit = false;
// ---- words ----
std::wstring WideOf(const char* A, size_t N)
{
	std::wstring O;
	O.reserve(N);
	for (size_t I = 0; I < N;)
	{
		const unsigned char C = A[I];
		int L = C < 0x80 ? 0 : C < 0xE0 ? 1 : C < 0xF0 ? 2 : 3;
		wchar_t V = L == 0 ? C : L == 1 ? C & 31 : L == 2 ? C & 15 : C & 7;
		++I;
		for (; L > 0 && I < N; --L, ++I) V = (V << 6) | (A[I] & 63);
		O.push_back(V);
	}
	return O;
}
std::string NarrowOf(const wchar_t* A, size_t N)
{
	std::string O;
	O.reserve(N);
	for (size_t I = 0; I < N; ++I)
	{
		uint32 C = (uint32)A[I];
		if (C >= 0xD800 && C < 0xDC00 && I + 1 < N) C = 0x10000 + ((C - 0xD800) << 10) + ((uint32)A[++I] - 0xDC00); // (a pair, as JSON writes it)
		if (C < 0x80) O.push_back((char)C);
		else if (C < 0x800) { O.push_back((char)(0xC0 | C >> 6)); O.push_back((char)(0x80 | (C & 63))); }
		else if (C < 0x10000) { O.push_back((char)(0xE0 | C >> 12)); O.push_back((char)(0x80 | (C >> 6 & 63))); O.push_back((char)(0x80 | (C & 63))); }
		else { O.push_back((char)(0xF0 | C >> 18)); O.push_back((char)(0x80 | (C >> 12 & 63))); O.push_back((char)(0x80 | (C >> 6 & 63))); O.push_back((char)(0x80 | (C & 63))); }
	}
	return O;
}
std::string NarrowOf(const FString& A) { return NarrowOf(A.S); }
std::wstring PrintWords(const wchar_t* F, const FPrintArg* A, size_t N)
{
	std::wstring O;
	size_t K = 0;
	auto Number = [&]() -> int { return K < N ? (int)A[K++].I : 0; };
	while (*F)
	{
		if (*F != L'%')
		{
			O.push_back(*F++);
			continue;
		}
		++F;
		if (*F == L'%')
		{
			O.push_back(*F++);
			continue;
		}
		std::string Spec = "%";
		int Wide = -1, Near = -1;
		bool bLeft = false;
		while (*F && wcschr(L"-+ #0", *F))
		{
			if (*F == L'-') bLeft = true;
			Spec += (char)*F++;
		}
		if (*F == L'*')
		{
			Wide = Number();
			if (Wide < 0) { bLeft = true; Spec += '-'; Wide = -Wide; }
			++F;
		}
		else while (*F >= L'0' && *F <= L'9') Wide = std::max(0, Wide) * 10 + (*F++ - L'0');
		if (*F == L'.')
		{
			++F;
			Near = 0;
			if (*F == L'*') { Near = Number(); ++F; }
			else while (*F >= L'0' && *F <= L'9') Near = Near * 10 + (*F++ - L'0');
		}
		while (*F && wcschr(L"hlzjtLI", *F))
		{
			if (*F == L'I') while (F[1] >= L'0' && F[1] <= L'9') ++F;
			++F;
		}
		const wchar_t C = *F ? *F++ : 0;
		if (K >= N) { O += L"(?)"; continue; }
		const FPrintArg& V = A[K++];
		if (C == L's' || C == L'S')
		{
			std::wstring T = V.Kind == FPrintArg::Wide ? std::wstring(V.W ? V.W : L"(null)") : V.Kind == FPrintArg::Narrow ? WideOf(V.N, strlen(V.N)) : std::wstring(L"(not a string)");
			if (Near >= 0 && (int)T.size() > Near) T.resize(Near);
			const int Pad = Wide - (int)T.size();
			if (Pad > 0 && !bLeft) O.append(Pad, L' ');
			O += T;
			if (Pad > 0 && bLeft) O.append(Pad, L' ');
			continue;
		}
		if (C == L'c') { O.push_back((wchar_t)V.I); continue; }
		if (Wide >= 0) Spec += std::to_string(Wide);
		if (Near >= 0) Spec += "." + std::to_string(Near);
		char B[512];
		if (wcschr(L"fFeEgGaA", C)) snprintf(B, sizeof B, (Spec + (char)C).c_str(), V.Kind == FPrintArg::Real ? V.D : (double)V.I);
		else if (wcschr(L"duxXoip", C))
		{
			const long long I = V.Kind == FPrintArg::Real ? (long long)V.D : V.I;
			snprintf(B, sizeof B, (Spec + "ll" + (C == L'p' ? 'x' : (char)C)).c_str(), I);
		}
		else snprintf(B, sizeof B, "(%%%c?)", (char)C);
		O += WideOf(B, strlen(B));
	}
	return O;
}
// ---- the command line ----
static const TCHAR* Match(const TCHAR* L, const TCHAR* M)
{
	const size_t N = wcslen(M);
	for (const TCHAR* P = L; *P; ++P)
		if (!wcsncasecmp(P, M, N) && (P == L || !iswalnum(P[-1]))) return P + N;
	return nullptr;
}
bool FParse::Param(const TCHAR* L, const TCHAR* W)
{
	const size_t N = wcslen(W);
	for (const TCHAR* P = L; *P; ++P)
		if ((*P == '-' || *P == '/') && (P == L || iswspace(P[-1])) && !wcsncasecmp(P + 1, W, N) && (!P[1 + N] || iswspace(P[1 + N]))) return true;
	return false;
}
bool FParse::Value(const TCHAR* L, const TCHAR* M, FString& Out, bool bStop)
{
	const TCHAR* P = Match(L, M);
	if (!P) return false;
	std::wstring T;
	if (*P == '"')
		for (++P; *P && *P != '"'; ++P) T.push_back(*P);
	else
		for (; *P && !iswspace(*P) && !(bStop && (*P == ',' || *P == ')')); ++P) T.push_back(*P);
	Out = FString(T.c_str());
	return true;
}
template <class T, class F> static bool NumberAfter(const TCHAR* L, const TCHAR* M, T& Out, F f)
{
	FString S;
	if (!FParse::Value(L, M, S)) return false;
	Out = (T)f(*S);
	return true;
}
bool FParse::Value(const TCHAR* L, const TCHAR* M, float& O) { return NumberAfter(L, M, O, [](const TCHAR* S) { return wcstod(S, nullptr); }); }
bool FParse::Value(const TCHAR* L, const TCHAR* M, double& O) { return NumberAfter(L, M, O, [](const TCHAR* S) { return wcstod(S, nullptr); }); }
bool FParse::Value(const TCHAR* L, const TCHAR* M, int32& O) { return NumberAfter(L, M, O, [](const TCHAR* S) { return wcstol(S, nullptr, 10); }); }
bool FParse::Value(const TCHAR* L, const TCHAR* M, uint32& O) { return NumberAfter(L, M, O, [](const TCHAR* S) { return wcstoul(S, nullptr, 10); }); }
// ---- files ----
static bool Stat(const FString& P, struct stat& S) { return !stat(NarrowOf(P).c_str(), &S); }
bool FPaths::FileExists(const FString& P) { struct stat S; return Stat(P, S) && S_ISREG(S.st_mode); }
bool FPaths::DirectoryExists(const FString& P) { struct stat S; return Stat(P, S) && S_ISDIR(S.st_mode); }
static bool Slurp(const TCHAR* P, std::string& O)
{
	FILE* F = fopen(NarrowOf(P, wcslen(P)).c_str(), "rb");
	if (!F) return false;
	char B[65536];
	size_t N;
	while ((N = fread(B, 1, sizeof B, F)) > 0) O.append(B, N);
	fclose(F);
	return true;
}
bool FFileHelper::LoadFileToString(FString& Out, const TCHAR* P, uint32)
{
	std::string B;
	if (!Slurp(P, B)) return false;
	if (B.size() > 2 && !memcmp(B.data(), "\xEF\xBB\xBF", 3)) B.erase(0, 3);
	Out = FString(B);
	return true;
}
bool FFileHelper::LoadFileToStringArray(TArray<FString>& Out, const TCHAR* P)
{
	FString S;
	Out.Reset();
	if (!LoadFileToString(S, P)) return false;
	std::wstring L;
	for (const wchar_t C : S.S)
	{
		if (C == '\n')
		{
			Out.Add(FString(L.c_str()));
			L.clear();
		}
		else if (C != '\r') L.push_back(C);
	}
	if (!L.empty()) Out.Add(FString(L.c_str()));
	return true;
}
bool FFileHelper::LoadFileToArray(TArray<uint8>& Out, const TCHAR* P, uint32)
{
	std::string B;
	if (!Slurp(P, B)) return false;
	Out.Reset();
	Out.D.assign(B.begin(), B.end());
	return true;
}
static bool Spill(const void* D, size_t N, const TCHAR* P)
{
	const std::string Name = NarrowOf(P, wcslen(P));
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(FString(P)), true);
	FILE* F = fopen(Name.c_str(), "wb");
	if (!F) return false;
	const bool b = fwrite(D, 1, N, F) == N;
	fclose(F);
	return b;
}
bool FFileHelper::SaveStringToFile(const FString& T, const TCHAR* P, EEncodingOptions, void*, uint32)
{
	const std::string S = NarrowOf(T);
	return Spill(S.data(), S.size(), P);
}
bool FFileHelper::SaveArrayToFile(const TArray<uint8>& T, const TCHAR* P) { return Spill(T.D.data(), T.D.size(), P); }
void IFileManager::FindFiles(TArray<FString>& O, const TCHAR* Pattern, bool bFiles, bool bFolders)
{
	const FString P(Pattern), Dir = FPaths::GetPath(P), Want = FPaths::GetCleanFilename(P);
	DIR* D = opendir(NarrowOf(Dir).c_str());
	if (!D) return;
	std::vector<std::string> L;
	while (dirent* E = readdir(D)) L.push_back(E->d_name);
	closedir(D);
	std::sort(L.begin(), L.end());
	std::function<bool(const wchar_t*, const wchar_t*)> Like = [&](const wchar_t* A, const wchar_t* B) -> bool {
		if (!*A) return !*B;
		if (*A == '*') return Like(A + 1, B) || (*B && Like(A, B + 1));
		return *B && (*A == '?' || towlower(*A) == towlower(*B)) && Like(A + 1, B + 1);
	};
	for (const std::string& N : L)
	{
		if (N == "." || N == "..") continue;
		const FString W(N), Full = Dir / W;
		const bool bDir = FPaths::DirectoryExists(Full);
		if ((bDir ? bFolders : bFiles) && Like(*Want, *W)) O.Add(W);
	}
}
void IFileManager::FindFiles(TArray<FString>& O, const TCHAR* Folder, const TCHAR* Ext)
{
	FString E(Ext ? Ext : TEXT("*"));
	if (E.StartsWith(TEXT("."))) E = TEXT("*") + E;
	else if (!E.Contains(TEXT("*"))) E = TEXT("*.") + E;
	FindFiles(O, *(FString(Folder) / E), true, false);
}
bool IFileManager::MakeDirectory(const TCHAR* P, bool bTree)
{
	const std::string S = NarrowOf(P, wcslen(P));
	if (bTree)
		for (size_t I = 1; I < S.size(); ++I)
			if (S[I] == '/') mkdir(S.substr(0, I).c_str(), 0777);
	mkdir(S.c_str(), 0777);
	return FPaths::DirectoryExists(P);
}
bool IFileManager::Delete(const TCHAR* P, bool, bool, bool) { return !unlink(NarrowOf(P, wcslen(P)).c_str()); }
bool IFileManager::Move(const TCHAR* To, const TCHAR* From, bool, bool, bool, bool) { return !rename(NarrowOf(From, wcslen(From)).c_str(), NarrowOf(To, wcslen(To)).c_str()); }
uint32 IFileManager::Copy(const TCHAR* To, const TCHAR* From, bool, bool)
{
	std::string B;
	return Slurp(From, B) && Spill(B.data(), B.size(), To) ? 0 : 1;
}
int64 IFileManager::FileSize(const TCHAR* P) { struct stat S; return Stat(P, S) ? (int64)S.st_size : -1; }
FDateTime IFileManager::GetTimeStamp(const TCHAR* P) { struct stat S; return Stat(P, S) ? FDateTime::FromUnixTimestamp(S.st_mtime) : FDateTime::MinValue(); }
IFileManager& IFileManager::Get()
{
	static IFileManager M;
	return M;
}
// (the picture's clock, not the machine's: the same run draws the same words)
FDateTime FDateTime::Now() { return FromUnixTimestamp(1766750400 + (int64)GClock); }
int32 FDateTime::Part(int K) const
{
	time_t U = ToUnixTimestamp();
	struct tm M;
	gmtime_r(&U, &M);
	const int32 V[] = {M.tm_year + 1900, M.tm_mon + 1, M.tm_mday, M.tm_hour, M.tm_min, M.tm_sec};
	return V[K];
}
FString FDateTime::ToString(const TCHAR* F) const
{
	FString O;
	for (const TCHAR* P = F; *P; ++P)
	{
		if (*P != '%' || !P[1])
		{
			O += *P;
			continue;
		}
		switch (*++P)
		{
		case 'Y': O += FString::Printf(TEXT("%04d"), Part(0)); break;
		case 'y': O += FString::Printf(TEXT("%02d"), Part(0) % 100); break;
		case 'm': O += FString::Printf(TEXT("%02d"), Part(1)); break;
		case 'd': O += FString::Printf(TEXT("%02d"), Part(2)); break;
		case 'H': O += FString::Printf(TEXT("%02d"), Part(3)); break;
		case 'M': O += FString::Printf(TEXT("%02d"), Part(4)); break;
		case 'S': O += FString::Printf(TEXT("%02d"), Part(5)); break;
		default: O += *P;
		}
	}
	return O;
}
bool FDateTime::ParseIso8601(const TCHAR* S, FDateTime& O)
{
	struct tm M = {};
	if (swscanf(S, L"%d-%d-%dT%d:%d:%d", &M.tm_year, &M.tm_mon, &M.tm_mday, &M.tm_hour, &M.tm_min, &M.tm_sec) < 3) return false;
	M.tm_year -= 1900;
	--M.tm_mon;
	O = FromUnixTimestamp(timegm(&M));
	return true;
}
// ---- the console's variables ----
IConsoleManager& IConsoleManager::Get()
{
	static IConsoleManager* M = new IConsoleManager;
	return *M;
}
static std::wstring Lower(const TCHAR* N)
{
	std::wstring S(N);
	for (wchar_t& C : S) C = towlower(C);
	return S;
}
IConsoleVariable* IConsoleManager::FindConsoleVariable(const TCHAR* N, bool)
{
	auto I = All.find(Lower(N));
	return I == All.end() ? nullptr : I->second.get();
}
IConsoleVariable* IConsoleManager::Made(const TCHAR* N, double V, const FString& S)
{
	std::unique_ptr<IConsoleVariable>& P = All[Lower(N)];
	if (!P)
	{
		P = std::make_unique<IConsoleVariable>();
		P->V = V;
		P->S = S;
	}
	return P.get();
}
// ---- the log, and what other threads hand to the game's own ----
int GLoudest = ELogVerbosity::Warning; // (what is louder than this goes to the terminal too)
FILE* GLogFile = nullptr;
void SayLog(const char* Cat, ELogVerbosity::Type V, const FString& W)
{
	static std::mutex M;
	std::lock_guard<std::mutex> L(M);
	static const char* Names[] = {"Fatal", "Error", "Warning", "Display", "Log", "Verbose", "VeryVerbose"};
	const std::string T = NarrowOf(W);
	if (GLogFile) fprintf(GLogFile, "[%9.3f] %s: %s: %s\n", GClock, Cat, Names[V], T.c_str());
	if (V <= GLoudest) fprintf(stderr, "[%8.2f] %s: %s: %s\n", GClock, Cat, Names[V], T.c_str());
	if (V == ELogVerbosity::Fatal) abort();
}
static std::mutex OwedLock;
static std::deque<TFunction<void()>> Owed;
void OnGameThread(TFunction<void()> F)
{
	std::lock_guard<std::mutex> L(OwedLock);
	Owed.push_back(std::move(F));
}
void RunOwed()
{
	std::deque<TFunction<void()>> Now;
	{
		std::lock_guard<std::mutex> L(OwedLock);
		Now.swap(Owed);
	}
	for (auto& F : Now) F();
}
// ---- numbers and colors ----
static float LinearOf(uint8 B)
{
	const float S = B / 255.0f;
	return S <= 0.04045f ? S / 12.92f : std::pow((S + 0.055f) / 1.055f, 2.4f);
}
static uint8 ByteOf(float L, bool bSRGB)
{
	L = std::min(std::max(L, 0.0f), 1.0f);
	if (bSRGB) L = L <= 0.0031308f ? L * 12.92f : 1.055f * std::pow(L, 1 / 2.4f) - 0.055f;
	return (uint8)std::floor(L * 255.999f);
}
FLinearColor::FLinearColor(const FColor& C) : R(LinearOf(C.R)), G(LinearOf(C.G)), B(LinearOf(C.B)), A(C.A / 255.0f) {}
FColor FLinearColor::ToFColor(bool bSRGB) const { return FColor(ByteOf(R, bSRGB), ByteOf(G, bSRGB), ByteOf(B, bSRGB), ByteOf(A, false)); }
static float Fade(float T) { return T * T * T * (T * (T * 6 - 15) + 10); }
static float Grad(int H, float X, float Y, float Z)
{
	H &= 15;
	const float U = H < 8 ? X : Y, V = H < 4 ? Y : H == 12 || H == 14 ? X : Z;
	return ((H & 1) ? -U : U) + ((H & 2) ? -V : V);
}
static int Perm(int I)
{
	static int P[256], bMade = 0;
	if (!bMade)
	{
		uint32 S = 12345;
		for (int K = 0; K < 256; ++K) P[K] = K;
		for (int K = 255; K > 0; --K)
		{
			S = S * 1664525u + 1013904223u;
			std::swap(P[K], P[(S >> 8) % (K + 1)]);
		}
		bMade = 1;
	}
	return P[I & 255];
}
float FMath::PerlinNoise3D(const FVector& Q)
{
	const float X0 = std::floor(Q.X), Y0 = std::floor(Q.Y), Z0 = std::floor(Q.Z);
	const float X = Q.X - X0, Y = Q.Y - Y0, Z = Q.Z - Z0, U = Fade(X), V = Fade(Y), W = Fade(Z);
	float C[8];
	for (int K = 0; K < 8; ++K)
	{
		const int A = K & 1, B = K >> 1 & 1, D = K >> 2 & 1;
		C[K] = Grad(Perm(Perm(Perm((int)X0 + A) + (int)Y0 + B) + (int)Z0 + D), X - A, Y - B, Z - D);
	}
	auto L = [](float A, float B, float T) { return A + (B - A) * T; };
	return L(L(L(C[0], C[1], U), L(C[2], C[3], U), V), L(L(C[4], C[5], U), L(C[6], C[7], U), V), W);
}
float FMath::PerlinNoise2D(const FVector2D& P) { return PerlinNoise3D(FVector(P.X, P.Y, 0)); }
float FMath::PerlinNoise1D(float X) { return PerlinNoise3D(FVector(X, 0, 0)); }
const FColor FColor::White(255, 255, 255, 255), FColor::Black(0, 0, 0, 255);
const FLinearColor FLinearColor::White(1, 1, 1, 1), FLinearColor::Black(0, 0, 0, 1), FLinearColor::Transparent(0, 0, 0, 0), FLinearColor::Red(1, 0, 0, 1), FLinearColor::Gray(0.5f, 0.5f, 0.5f, 1);
// ---- JSON ----
namespace
{
	struct FJsonEye
	{
		const wchar_t *P, *E;
		std::wstring Bad;
		void Skip()
		{
			while (P < E && (*P == ' ' || *P == '\n' || *P == '\r' || *P == '\t')) ++P;
		}
		bool Words(FString& O)
		{
			++P;
			std::wstring S;
			while (P < E && *P != '"')
			{
				if (*P != '\\')
				{
					const wchar_t* Q = P;
					while (Q < E && *Q != '"' && *Q != '\\') ++Q;
					S.append(P, Q);
					P = Q;
					continue;
				}
				if (++P >= E) return false;
				switch (*P)
				{
				case 'n': S += L'\n'; break;
				case 't': S += L'\t'; break;
				case 'r': S += L'\r'; break;
				case 'b': S += L'\b'; break;
				case 'f': S += L'\f'; break;
				case 'u':
				{
					wchar_t V = 0;
					for (int K = 0; K < 4 && P + 1 < E; ++K)
					{
						const wchar_t C = *++P;
						V = V * 16 + (C <= '9' ? C - '0' : (C | 32) - 'a' + 10);
					}
					S += V;
					break;
				}
				default: S += *P;
				}
				++P;
			}
			if (P >= E) return false;
			++P;
			O.S = std::move(S);
			return true;
		}
		TSharedPtr<FJsonValue> Value()
		{
			Skip();
			if (P >= E) return nullptr;
			const wchar_t C = *P;
			TSharedPtr<FJsonValue> V = MakeShared<FJsonValue>();
			if (C == '"')
			{
				V->Type = EJson::String;
				return Words(V->S) ? V : nullptr;
			}
			if (C == '{')
			{
				V->Type = EJson::Object;
				V->O = MakeShared<FJsonObject>();
				++P;
				Skip();
				if (P < E && *P == '}') { ++P; return V; }
				while (P < E)
				{
					Skip();
					FString K;
					if (P >= E || *P != '"' || !Words(K)) return nullptr;
					Skip();
					if (P >= E || *P++ != ':') return nullptr;
					TSharedPtr<FJsonValue> In = Value();
					if (!In.IsValid()) return nullptr;
					V->O->Values.Add(K, In);
					Skip();
					if (P < E && *P == ',') { ++P; continue; }
					if (P < E && *P == '}') { ++P; return V; }
					return nullptr;
				}
				return nullptr;
			}
			if (C == '[')
			{
				V->Type = EJson::Array;
				++P;
				Skip();
				if (P < E && *P == ']') { ++P; return V; }
				while (P < E)
				{
					TSharedPtr<FJsonValue> In = Value();
					if (!In.IsValid()) return nullptr;
					V->A.Add(In);
					Skip();
					if (P < E && *P == ',') { ++P; continue; }
					if (P < E && *P == ']') { ++P; return V; }
					return nullptr;
				}
				return nullptr;
			}
			auto Is = [&](const wchar_t* W) {
				const size_t N = wcslen(W);
				if ((size_t)(E - P) < N || wcsncmp(P, W, N)) return false;
				P += N;
				return true;
			};
			if (Is(L"true")) { V->Type = EJson::Boolean; V->B = true; return V; }
			if (Is(L"false")) { V->Type = EJson::Boolean; return V; }
			if (Is(L"null")) return V;
			wchar_t* Q = nullptr;
			V->N = wcstod(P, &Q);
			if (Q == P) return nullptr;
			P = Q;
			V->Type = EJson::Number;
			return V;
		}
	};
}
TSharedPtr<FJsonValue> FJsonSerializer::Read(const FString& S, FString& Error)
{
	FJsonEye I{S.S.data(), S.S.data() + S.S.size(), {}};
	TSharedPtr<FJsonValue> V = I.Value();
	if (!V.IsValid()) Error = FString::Printf(TEXT("no JSON at letter %d"), (int32)(I.P - S.S.data()));
	return V;
}
void FJsonSerializer::Write(const FJsonValue& V, std::wstring& O)
{
	auto Quote = [&O](const FString& S) {
		O += L'"';
		for (const wchar_t C : S.S)
		{
			if (C == '"' || C == '\\') { O += L'\\'; O += C; }
			else if (C == '\n') O += L"\\n";
			else if (C == '\r') O += L"\\r";
			else if (C == '\t') O += L"\\t";
			else if (C < 32) { wchar_t B[8]; swprintf(B, 8, L"\\u%04x", (int)C); O += B; }
			else O += C;
		}
		O += L'"';
	};
	switch (V.Type)
	{
	case EJson::String: Quote(V.S); break;
	case EJson::Boolean: O += V.B ? L"true" : L"false"; break;
	case EJson::Number:
	{
		wchar_t B[64];
		if (V.N == std::floor(V.N) && std::fabs(V.N) < 1e15) swprintf(B, 64, L"%lld", (long long)V.N);
		else swprintf(B, 64, L"%.17g", V.N);
		O += B;
		break;
	}
	case EJson::Array:
	{
		O += L'[';
		bool b = false;
		for (const auto& E : V.A)
		{
			if (b) O += L',';
			b = true;
			Write(*E, O);
		}
		O += L']';
		break;
	}
	case EJson::Object:
	{
		O += L'{';
		bool b = false;
		for (const auto& E : V.O->Values)
		{
			if (b) O += L',';
			b = true;
			Quote(E.Key);
			O += L':';
			Write(*E.Value, O);
		}
		O += L'}';
		break;
	}
	default: O += L"null";
	}
}
