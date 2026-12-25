#pragma once

// Hand-written stand-ins for the engine things a model's own read uses (Campaign/CampaignMiniatures.cpp, from FRaw to
// the end of ReadModelFile), so that those very lines build and run in the cloud. No engine text: each stand-in is
// the least that the lines ask of it. A TCHAR is a char here, so turning text wide and back is nothing.
//
// The tree is a strict JSON reader's, and each of its numbers is the double strtod makes of the number's letters,
// as the engine's own tree gives them (it keeps the letters and turns them when asked).
//
// What the engine's tree does with a field written twice, or asked for in other letters' case, is not relied on by
// the lines under trial. So the stand-in can be told to do it either way (Shim::bCaseBlind, Shim::bLastWins).

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Battle/AirGrit.h"
#include "Battle/ModelText.h"

using int32 = int;
using uint8 = unsigned char;
using uint32 = unsigned int;
using int64 = long long;
using uint64 = unsigned long long;
using TCHAR = char;
#define TEXT(X) X
#define TCHAR_TO_UTF8(X) (X)
#define UTF8_TO_TCHAR(X) (X)
#define MoveTemp(X) std::move(X)
enum { INDEX_NONE = -1 };
enum { ECVF_Default = 0 };
enum { FILEREAD_Silent = 1 };

namespace Shim
{
	inline bool bCaseBlind = true;
	inline bool bLastWins = true;
	/** How often a file was opened, and how many bytes were read, since last set to nought. */
	inline int Opened = 0;
	inline long long BytesRead = 0;
	inline std::string ContentDir;
	/** Every line the lines under trial wrote to the log, since last cleared: "Display: ..." and the like. */
	inline std::vector<std::string> Lines;
	/** Numbers a tree was asked for, since last set to nought (a list lifted out of the text is not asked of the tree). */
	inline long long TreeNumbers = 0;

	inline bool ReadAll(const char* Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In)
		{
			return false;
		}
		Out.assign(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
		++Opened;
		BytesRead += static_cast<long long>(Out.size());
		return true;
	}

	inline void Log(const char* Verbosity, const char* Format, ...)
	{
		char Line[2048];
		va_list Words;
		va_start(Words, Format);
		std::vsnprintf(Line, sizeof(Line), Format, Words);
		va_end(Words);
		Lines.push_back(std::string(Verbosity) + ": " + Line);
	}

	inline char Lower(char C)
	{
		return C >= 'A' && C <= 'Z' ? static_cast<char>(C - 'A' + 'a') : C;
	}
}

#define UE_LOG(Category, Verbosity, Format, ...) Shim::Log(#Verbosity, Format, ##__VA_ARGS__)

class FString
{
public:
	FString() = default;
	FString(const char* From) : Its(From ? From : "") {}
	const char* operator*() const { return Its.c_str(); }
	bool operator==(const FString& Other) const { return Its == Other.Its; }
	bool operator!=(const FString& Other) const { return Its != Other.Its; }
	bool operator==(const char* Other) const { return Its == Other; }
	bool operator!=(const char* Other) const { return Its != Other; }
	bool operator<(const FString& Other) const { return Its < Other.Its; }
	bool IsEmpty() const { return Its.empty(); }
	bool Split(const FString& By, FString* Left, FString* Right) const
	{
		const size_t At = Its.find(By.Its);
		if (At == std::string::npos)
		{
			return false;
		}
		if (Left) { Left->Its = Its.substr(0, At); }
		if (Right) { Right->Its = Its.substr(At + By.Its.size()); }
		return true;
	}
	friend FString operator+(const FString& A, const FString& B) { FString Out; Out.Its = A.Its + B.Its; return Out; }
	friend FString operator+(const char* A, const FString& B) { return FString(A) + B; }
	friend FString operator+(const FString& A, const char* B) { return A + FString(B); }
	friend FString operator/(const FString& A, const FString& B) { FString Out; Out.Its = A.Its + "/" + B.Its; return Out; }
	friend FString operator/(const FString& A, const char* B) { return A / FString(B); }
	std::string Its;
};

struct FCString
{
	static int32 Atoi(const TCHAR* Text) { return std::atoi(Text); }
};

struct FMath
{
	template <typename T> static T Clamp(T Value, T Low, T High) { return Value < Low ? Low : Value > High ? High : Value; }
	template <typename T> static T Max(T A, T B) { return A > B ? A : B; }
};

template <typename T>
class TArray
{
public:
	TArray() = default;
	TArray(std::initializer_list<T> From) : Its(From) {}
	int32 Num() const { return static_cast<int32>(Its.size()); }
	T* GetData() { return Its.data(); }
	const T* GetData() const { return Its.data(); }
	void Reset() { Its.clear(); }
	void Empty() { Its.clear(); Its.shrink_to_fit(); }
	void Reserve(int32 Count) { Its.reserve(static_cast<size_t>(Count)); }
	void Add(const T& Value) { Its.push_back(Value); }
	T& AddDefaulted_GetRef() { Its.emplace_back(); return Its.back(); }
	void Append(std::initializer_list<T> From) { Its.insert(Its.end(), From.begin(), From.end()); }
	const T& operator[](int32 At) const { return Its[static_cast<size_t>(At)]; }
	T& operator[](int32 At) { return Its[static_cast<size_t>(At)]; }
	const T& Last() const { return Its.back(); }
	bool IsValidIndex(int32 At) const { return At >= 0 && At < Num(); }
	int32 IndexOfByKey(const T& Key) const
	{
		for (size_t K = 0; K < Its.size(); ++K)
		{
			if (Its[K] == Key) { return static_cast<int32>(K); }
		}
		return INDEX_NONE;
	}
	void Sort() { std::sort(Its.begin(), Its.end()); }
	auto begin() const { return Its.begin(); }
	auto end() const { return Its.end(); }
	auto begin() { return Its.begin(); }
	auto end() { return Its.end(); }
	std::vector<T> Its;
};

template <typename T>
class TSet
{
public:
	TSet() = default;
	TSet(std::initializer_list<T> From) : Its(From) {}
	void Add(const T& Value) { Its.insert(Value); }
	bool Contains(const T& Value) const { return Its.count(Value) > 0; }
	int32 Num() const { return static_cast<int32>(Its.size()); }
	std::set<T> Its;
};

template <typename K, typename V>
struct TPair
{
	K Key;
	V Value;
};

template <typename K, typename V>
class TMap
{
public:
	void Add(const K& Key, const V& Value) { Its[Key] = Value; }
	const V& FindChecked(const K& Key) const { return Its.at(Key); }
	bool Contains(const K& Key) const { return Its.count(Key) > 0; }
	int32 Num() const { return static_cast<int32>(Its.size()); }
	void GetKeys(TArray<K>& Out) const
	{
		for (const auto& Each : Its) { Out.Add(Each.first); }
	}
	std::map<K, V> Its;
};

template <typename T>
class TSharedPtr : public std::shared_ptr<T>
{
public:
	using std::shared_ptr<T>::shared_ptr;
	TSharedPtr() = default;
	TSharedPtr(std::shared_ptr<T> From) : std::shared_ptr<T>(std::move(From)) {}
	bool IsValid() const { return this->get() != nullptr; }
};

template <typename T, typename... Args>
TSharedPtr<T> MakeShared(Args&&... With)
{
	return TSharedPtr<T>(std::make_shared<T>(std::forward<Args>(With)...));
}

struct FVector
{
	double X = 0.0, Y = 0.0, Z = 0.0;
	FVector() = default;
	FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
	FVector GetSafeNormal() const
	{
		const double SquareSum = X * X + Y * Y + Z * Z;
		if (SquareSum == 1.0) { return *this; }
		if (SquareSum < 1e-8) { return FVector(); }
		const double Scale = 1.0 / std::sqrt(SquareSum);
		return FVector(X * Scale, Y * Scale, Z * Scale);
	}
	static const FVector ZeroVector;
	static const FVector UpVector;
};
inline const FVector FVector::ZeroVector = FVector(0.0, 0.0, 0.0);
inline const FVector FVector::UpVector = FVector(0.0, 0.0, 1.0);

struct FVector2D
{
	double X = 0.0, Y = 0.0;
	FVector2D() = default;
	FVector2D(double InX, double InY) : X(InX), Y(InY) {}
};

struct FColor
{
	uint8 R = 0, G = 0, B = 0, A = 255;
	static FColor FromHex(const FString& Hex)
	{
		FColor Out;
		const std::string& H = Hex.Its;
		const size_t From = !H.empty() && H[0] == '#' ? 1 : 0;
		auto Pair = [&H, From](size_t K) { return static_cast<uint8>(std::strtoul(H.substr(From + K * 2, 2).c_str(), nullptr, 16)); };
		if (H.size() - From >= 6)
		{
			Out.R = Pair(0);
			Out.G = Pair(1);
			Out.B = Pair(2);
			Out.A = H.size() - From >= 8 ? Pair(3) : 255;
		}
		return Out;
	}
};

struct FLinearColor
{
	float R = 0.0f, G = 0.0f, B = 0.0f, A = 1.0f;
	FLinearColor() = default;
	FLinearColor(float InR, float InG, float InB, float InA = 1.0f) : R(InR), G(InG), B(InB), A(InA) {}
	explicit FLinearColor(const FColor& From) : R(From.R / 255.0f), G(From.G / 255.0f), B(From.B / 255.0f), A(From.A / 255.0f) {}
	static const FLinearColor Black;
	static const FLinearColor White;
};
inline const FLinearColor FLinearColor::Black = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);
inline const FLinearColor FLinearColor::White = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);

struct FCrc
{
	static uint32 MemCrc32(const void* Data, int32 Length, uint32 Running = 0)
	{
		const unsigned char* Bytes = static_cast<const unsigned char*>(Data);
		uint32 H = Running ^ 2166136261u;
		for (int32 K = 0; K < Length; ++K)
		{
			H = (H ^ Bytes[K]) * 16777619u;
		}
		return H;
	}
	static uint32 StrCrc32(const TCHAR* Text, uint32 Running = 0)
	{
		return MemCrc32(Text, static_cast<int32>(std::strlen(Text)), Running);
	}
};

struct FPaths
{
	static FString ProjectContentDir() { return FString(Shim::ContentDir.c_str()); }
	static bool FileExists(const FString& Path) { return static_cast<bool>(std::ifstream(*Path, std::ios::binary)); }
};

struct FCommandLine
{
	static const TCHAR* Get() { return ""; }
};

struct FParse
{
	static bool Param(const TCHAR*, const TCHAR*) { return false; }
};

struct FPlatformTime
{
	static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
};

struct FFileHelper
{
	static bool LoadFileToArray(TArray<uint8>& Out, const TCHAR* Path, int32 = 0)
	{
		std::string All;
		if (!Shim::ReadAll(Path, All))
		{
			return false;
		}
		Out.Its.assign(All.begin(), All.end());
		return true;
	}
	/** As the engine's does for a text with no wide-letter mark: a byte order mark of UTF-8 is not the text's. */
	static bool LoadFileToString(FString& Out, const TCHAR* Path)
	{
		std::string All;
		if (!Shim::ReadAll(Path, All))
		{
			return false;
		}
		const bool bMark = All.size() >= 3 && static_cast<uint8>(All[0]) == 0xEF && static_cast<uint8>(All[1]) == 0xBB && static_cast<uint8>(All[2]) == 0xBF;
		Out.Its = bMark ? All.substr(3) : All;
		return true;
	}
};

enum class EJson { None, Null, String, Number, Boolean, Array, Object };

class FJsonObject;

class FJsonValue
{
public:
	EJson Type = EJson::Null;
	bool Flag = false;
	double Number = 0.0;
	std::string Text;
	TArray<TSharedPtr<FJsonValue>> Items;
	TSharedPtr<FJsonObject> Object;

	double AsNumber() const
	{
		++Shim::TreeNumbers;
		return Type == EJson::Number ? Number : 0.0;
	}
	FString AsString() const { return Type == EJson::String ? FString(Text.c_str()) : FString(); }
	TSharedPtr<FJsonObject> AsObject() const { return Type == EJson::Object ? Object : TSharedPtr<FJsonObject>(); }
	bool TryGetObject(const TSharedPtr<FJsonObject>*& Out) const
	{
		if (Type != EJson::Object) { return false; }
		Out = &Object;
		return true;
	}
	bool TryGetArray(const TArray<TSharedPtr<FJsonValue>>*& Out) const
	{
		if (Type != EJson::Array) { return false; }
		Out = &Items;
		return true;
	}
	bool TryGetString(FString& Out) const
	{
		if (Type != EJson::String) { return false; }
		Out = FString(Text.c_str());
		return true;
	}
};

class FJsonObject
{
public:
	/** The object's fields in the order written (the engine's is a map: nothing under trial rests on its order). */
	TArray<TPair<FString, TSharedPtr<FJsonValue>>> Values;

	const FJsonValue* Find(const TCHAR* Name) const
	{
		const std::string Asked(Name);
		const FJsonValue* Out = nullptr;
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Each : Values)
		{
			const std::string& Key = Each.Key.Its;
			bool bSame = Key.size() == Asked.size();
			for (size_t C = 0; bSame && C < Key.size(); ++C)
			{
				bSame = Shim::bCaseBlind ? Shim::Lower(Key[C]) == Shim::Lower(Asked[C]) : Key[C] == Asked[C];
			}
			if (bSame && (Shim::bLastWins || !Out))
			{
				Out = Each.Value.get();
			}
		}
		return Out;
	}
	bool TryGetArrayField(const TCHAR* Name, const TArray<TSharedPtr<FJsonValue>>*& Out) const
	{
		const FJsonValue* Found = Find(Name);
		return Found != nullptr && Found->TryGetArray(Out);
	}
	bool TryGetObjectField(const TCHAR* Name, const TSharedPtr<FJsonObject>*& Out) const
	{
		const FJsonValue* Found = Find(Name);
		return Found != nullptr && Found->TryGetObject(Out);
	}
	bool TryGetStringField(const TCHAR* Name, FString& Out) const
	{
		const FJsonValue* Found = Find(Name);
		return Found != nullptr && Found->TryGetString(Out);
	}
	bool TryGetNumberField(const TCHAR* Name, double& Out) const
	{
		const FJsonValue* Found = Find(Name);
		if (Found == nullptr || Found->Type != EJson::Number) { return false; }
		Out = Found->Number;
		return true;
	}
	bool TryGetBoolField(const TCHAR* Name, bool& Out) const
	{
		const FJsonValue* Found = Find(Name);
		if (Found == nullptr || Found->Type != EJson::Boolean) { return false; }
		Out = Found->Flag;
		return true;
	}
	bool TryGetStringArrayField(const TCHAR* Name, TArray<FString>& Out) const
	{
		const FJsonValue* Found = Find(Name);
		if (Found == nullptr || Found->Type != EJson::Array) { return false; }
		for (const TSharedPtr<FJsonValue>& Each : Found->Items)
		{
			Out.Add(Each->AsString());
		}
		return true;
	}
};

namespace Shim
{
	/** A strict reader of JSON: false on anything JSON does not write. */
	struct Reader
	{
		const char* P = nullptr;
		const char* End = nullptr;

		void Space()
		{
			while (P < End && (*P == ' ' || *P == '\t' || *P == '\n' || *P == '\r')) { ++P; }
		}
		static bool Digit(char C) { return C >= '0' && C <= '9'; }
		bool Number(double& Out)
		{
			const char* Began = P;
			if (P < End && *P == '-') { ++P; }
			if (P >= End || !Digit(*P)) { return false; }
			if (*P == '0') { ++P; }
			else { while (P < End && Digit(*P)) { ++P; } }
			if (P < End && *P == '.')
			{
				++P;
				if (P >= End || !Digit(*P)) { return false; }
				while (P < End && Digit(*P)) { ++P; }
			}
			if (P < End && (*P == 'e' || *P == 'E'))
			{
				++P;
				if (P < End && (*P == '+' || *P == '-')) { ++P; }
				if (P >= End || !Digit(*P)) { return false; }
				while (P < End && Digit(*P)) { ++P; }
			}
			// (the letters kept and turned by strtod, as the engine's tree turns them)
			const std::string Letters(Began, P);
			Out = std::strtod(Letters.c_str(), nullptr);
			return true;
		}
		bool String(std::string& Out)
		{
			if (P >= End || *P != '"') { return false; }
			++P;
			Out.clear();
			while (P < End && *P != '"')
			{
				if (static_cast<unsigned char>(*P) < 0x20) { return false; }
				if (*P != '\\') { Out.push_back(*P++); continue; }
				++P;
				if (P >= End) { return false; }
				const char C = *P++;
				switch (C)
				{
				case '"': Out.push_back('"'); break;
				case '\\': Out.push_back('\\'); break;
				case '/': Out.push_back('/'); break;
				case 'b': Out.push_back('\b'); break;
				case 'f': Out.push_back('\f'); break;
				case 'n': Out.push_back('\n'); break;
				case 'r': Out.push_back('\r'); break;
				case 't': Out.push_back('\t'); break;
				case 'u':
				{
					if (End - P < 4) { return false; }
					unsigned Code = 0;
					for (int K = 0; K < 4; ++K)
					{
						const char H = *P++;
						Code <<= 4;
						if (H >= '0' && H <= '9') { Code |= static_cast<unsigned>(H - '0'); }
						else if (H >= 'a' && H <= 'f') { Code |= static_cast<unsigned>(H - 'a' + 10); }
						else if (H >= 'A' && H <= 'F') { Code |= static_cast<unsigned>(H - 'A' + 10); }
						else { return false; }
					}
					if (Code < 0x80) { Out.push_back(static_cast<char>(Code)); }
					else if (Code < 0x800)
					{
						Out.push_back(static_cast<char>(0xC0 | (Code >> 6)));
						Out.push_back(static_cast<char>(0x80 | (Code & 0x3F)));
					}
					else
					{
						Out.push_back(static_cast<char>(0xE0 | (Code >> 12)));
						Out.push_back(static_cast<char>(0x80 | ((Code >> 6) & 0x3F)));
						Out.push_back(static_cast<char>(0x80 | (Code & 0x3F)));
					}
					break;
				}
				default: return false;
				}
			}
			if (P >= End) { return false; }
			++P;
			return true;
		}
		bool Word(const char* Letters)
		{
			const size_t Length = std::strlen(Letters);
			if (static_cast<size_t>(End - P) < Length || std::strncmp(P, Letters, Length) != 0) { return false; }
			P += Length;
			return true;
		}
		bool Value(FJsonValue& Out, int Deep)
		{
			if (Deep > 200) { return false; }
			Space();
			if (P >= End) { return false; }
			if (*P == '{')
			{
				++P;
				Out.Type = EJson::Object;
				Out.Object = MakeShared<FJsonObject>();
				Space();
				if (P < End && *P == '}') { ++P; return true; }
				for (;;)
				{
					Space();
					TPair<FString, TSharedPtr<FJsonValue>> Field;
					if (!String(Field.Key.Its)) { return false; }
					Space();
					if (P >= End || *P != ':') { return false; }
					++P;
					Field.Value = MakeShared<FJsonValue>();
					if (!Value(*Field.Value, Deep + 1)) { return false; }
					Out.Object->Values.Add(Field);
					Space();
					if (P < End && *P == ',') { ++P; continue; }
					if (P < End && *P == '}') { ++P; return true; }
					return false;
				}
			}
			if (*P == '[')
			{
				++P;
				Out.Type = EJson::Array;
				Space();
				if (P < End && *P == ']') { ++P; return true; }
				for (;;)
				{
					TSharedPtr<FJsonValue> Item = MakeShared<FJsonValue>();
					if (!Value(*Item, Deep + 1)) { return false; }
					Out.Items.Add(Item);
					Space();
					if (P < End && *P == ',') { ++P; continue; }
					if (P < End && *P == ']') { ++P; return true; }
					return false;
				}
			}
			if (*P == '"')
			{
				Out.Type = EJson::String;
				return String(Out.Text);
			}
			if (*P == 't') { Out.Type = EJson::Boolean; Out.Flag = true; return Word("true"); }
			if (*P == 'f') { Out.Type = EJson::Boolean; Out.Flag = false; return Word("false"); }
			if (*P == 'n') { Out.Type = EJson::Null; return Word("null"); }
			Out.Type = EJson::Number;
			return Number(Out.Number);
		}
	};
}

struct FJsonTextReader
{
	std::string Text;
};

template <typename CharType = TCHAR>
struct TJsonReaderFactory
{
	/** (a wide string's text ends at its first nought, as the engine's reader takes it) */
	static FJsonTextReader Create(const FString& Text) { return FJsonTextReader{ std::string(*Text) }; }
};

struct FJsonSerializer
{
	/** A text that is one whole JSON object and nothing after it, read into a tree; false for anything else. */
	static bool Deserialize(const FJsonTextReader& From, TSharedPtr<FJsonObject>& Out)
	{
		Shim::Reader Read;
		Read.P = From.Text.data();
		Read.End = From.Text.data() + From.Text.size();
		FJsonValue Top;
		if (!Read.Value(Top, 0) || Top.Type != EJson::Object)
		{
			return false;
		}
		Read.Space();
		if (Read.P != Read.End)
		{
			return false;
		}
		Out = Top.Object;
		return true;
	}
};

template <typename T>
class TAutoConsoleVariable
{
public:
	TAutoConsoleVariable(const TCHAR*, T Default, const TCHAR*, int32 = 0) : Value(Default) {}
	T GetValueOnGameThread() const { return Value; }
	T Value;
};
