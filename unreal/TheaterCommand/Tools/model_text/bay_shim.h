#pragma once

// Hand-written stand-ins for the few engine things the air battle's file readers use (Battle/AirBattle.cpp, from
// CVarAirFileOnce to the end of BayOf), so that those very lines build and run in the cloud. No engine text: each
// stand-in is the least that the lines ask of it. A TCHAR is a char here, so turning text wide and back is nothing.
//
// What the engine's tree does with a field written twice, or asked for in other letters' case, is not relied on by
// the lines under trial. So the stand-in can be told to do it either way (Shim::bCaseBlind, Shim::bLastWins), and the
// trial runs under all four.

#include <cstddef>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Battle/LandJson.h"
#include "Battle/ModelText.h"

using int32 = int;
using uint8 = unsigned char;
using TCHAR = char;
#define TEXT(X) X
#define TCHAR_TO_UTF8(X) (X)
#define UTF8_TO_TCHAR(X) (X)
#define MoveTemp(X) std::move(X)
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
}

class FString
{
public:
	FString() = default;
	FString(const char* From) : Its(From ? From : "") {}
	const char* operator*() const { return Its.c_str(); }
	bool operator==(const FString& Other) const { return Its == Other.Its; }
	void Empty() { Its.clear(); }
	friend FString operator+(const FString& A, const FString& B) { FString Out; Out.Its = A.Its + B.Its; return Out; }
	friend FString operator+(const char* A, const FString& B) { return FString(A) + B; }
	friend FString operator+(const FString& A, const char* B) { return A + FString(B); }
	friend FString operator/(const FString& A, const FString& B) { FString Out; Out.Its = A.Its + "/" + B.Its; return Out; }
	friend FString operator/(const FString& A, const char* B) { return A / FString(B); }
	/** (the stand-in's own: a text with a nought in it keeps it, as the engine's string does) */
	std::string Its;
};

template <typename T>
class TArray
{
public:
	int32 Num() const { return static_cast<int32>(Its.size()); }
	T* GetData() { return Its.data(); }
	const T* GetData() const { return Its.data(); }
	void Reset() { Its.clear(); }
	void Reserve(int32 Count) { Its.reserve(static_cast<size_t>(Count)); }
	void Add(const T& Value) { Its.push_back(Value); }
	void Append(const T* From, int32 Count) { Its.insert(Its.end(), From, From + Count); }
	const T& operator[](int32 At) const { return Its[static_cast<size_t>(At)]; }
	auto begin() const { return Its.begin(); }
	auto end() const { return Its.end(); }
	std::vector<T> Its;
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

struct FPaths
{
	static FString ProjectContentDir() { return FString(Shim::ContentDir.c_str()); }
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

class FJsonObject;

class FJsonValue
{
public:
	FJsonValue(std::shared_ptr<const LandJson::Json> InRoot, const LandJson::Json* InNode) : Root(std::move(InRoot)), Node(InNode) {}
	double AsNumber() const { return Node->Num(0.0); }
	std::shared_ptr<const LandJson::Json> Root;
	const LandJson::Json* Node;
};

class FJsonObject
{
public:
	FJsonObject(std::shared_ptr<const LandJson::Json> InRoot, const LandJson::Json* InNode) : Root(std::move(InRoot)), Node(InNode) {}
	bool TryGetArrayField(const TCHAR* Name, const TArray<TSharedPtr<FJsonValue>>*& Out) const
	{
		const LandJson::Json* Found = Find(Name);
		if (!Found || !Found->IsArray())
		{
			return false;
		}
		TArray<TSharedPtr<FJsonValue>>& List = Arrays[Found];
		if (List.Num() == 0)
		{
			for (const LandJson::Json& Each : Found->Items)
			{
				List.Add(TSharedPtr<FJsonValue>(std::make_shared<FJsonValue>(Root, &Each)));
			}
		}
		Out = &List;
		return true;
	}
	bool TryGetObjectField(const TCHAR* Name, const TSharedPtr<FJsonObject>*& Out) const
	{
		const LandJson::Json* Found = Find(Name);
		if (!Found || !Found->IsObject())
		{
			return false;
		}
		TSharedPtr<FJsonObject>& Child = Objects[Found];
		if (!Child)
		{
			Child = TSharedPtr<FJsonObject>(std::make_shared<FJsonObject>(Root, Found));
		}
		Out = &Child;
		return true;
	}
	std::shared_ptr<const LandJson::Json> Root;
	const LandJson::Json* Node;

private:
	static char Lower(char C) { return C >= 'A' && C <= 'Z' ? static_cast<char>(C - 'A' + 'a') : C; }
	const LandJson::Json* Find(const char* Name) const
	{
		const std::string Asked(Name);
		const LandJson::Json* Out = nullptr;
		for (size_t K = 0; K < Node->Keys.size(); ++K)
		{
			const std::string& Key = Node->Keys[K];
			bool bSame = Key.size() == Asked.size();
			for (size_t C = 0; bSame && C < Key.size(); ++C)
			{
				bSame = Shim::bCaseBlind ? Lower(Key[C]) == Lower(Asked[C]) : Key[C] == Asked[C];
			}
			if (bSame && (Shim::bLastWins || !Out))
			{
				Out = &Node->Values[K];
			}
		}
		return Out;
	}
	mutable std::map<const LandJson::Json*, TArray<TSharedPtr<FJsonValue>>> Arrays;
	mutable std::map<const LandJson::Json*, TSharedPtr<FJsonObject>> Objects;
};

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
	/** A text that is one whole JSON object, read into a tree; false for anything else. The reader is the project's
	 * own strict one (Battle/LandJson). */
	static bool Deserialize(const FJsonTextReader& Reader, TSharedPtr<FJsonObject>& Out)
	{
		const std::shared_ptr<LandJson::Json> Tree = std::make_shared<LandJson::Json>();
		std::string Why;
		if (!LandJson::Parse(Reader.Text, *Tree, Why) || !Tree->IsObject())
		{
			return false;
		}
		Out = TSharedPtr<FJsonObject>(std::make_shared<FJsonObject>(Tree, Tree.get()));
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
