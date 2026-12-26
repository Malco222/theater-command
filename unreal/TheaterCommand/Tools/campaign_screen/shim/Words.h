// Text as Unreal keeps it, over the standard library's wide strings. (TCHAR is wide here, as in the engine, so that a
// sign outside plain ASCII is one character: the screens count and compare them.)
#pragma once
struct FStringView;
struct FPrintArg
{
	enum EKind
	{
		Whole,
		Unsigned,
		Real,
		Wide,
		Narrow
	} Kind;
	long long I = 0;
	double D = 0;
	const wchar_t* W = nullptr;
	const char* N = nullptr;
	template <class T> static FPrintArg Of(const T& V)
	{
		FPrintArg A;
		using D0 = std::decay_t<T>;
		if constexpr (std::is_enum_v<D0>) { A.Kind = Whole; A.I = (long long)V; }
		else if constexpr (std::is_floating_point_v<D0>) { A.Kind = Real; A.D = V; }
		else if constexpr (std::is_integral_v<D0>) { A.Kind = std::is_unsigned_v<D0> ? Unsigned : Whole; A.I = (long long)V; }
		else if constexpr (std::is_convertible_v<T, const wchar_t*>) { A.Kind = Wide; A.W = V; }
		else if constexpr (std::is_convertible_v<T, const char*>) { A.Kind = Narrow; A.N = V; }
		else if constexpr (std::is_pointer_v<D0>) { A.Kind = Unsigned; A.I = (long long)(size_t)V; }
		else static_assert(!sizeof(T), "an argument Printf does not take (a string wants its *)");
		return A;
	}
};
std::wstring PrintWords(const wchar_t* F, const FPrintArg* A, size_t N);
std::wstring WideOf(const char* A, size_t N);
std::string NarrowOf(const wchar_t* A, size_t N);
inline std::wstring WideOf(const std::string& A) { return WideOf(A.data(), A.size()); }
inline std::string NarrowOf(const std::wstring& A) { return NarrowOf(A.data(), A.size()); }
struct FString;
std::string NarrowOf(const FString& A);
namespace ESearchCase
{
enum Type
{
	CaseSensitive,
	IgnoreCase
};
}
namespace ESearchDir
{
enum Type
{
	FromStart,
	FromEnd
};
}
struct FChar
{
	static bool IsUpper(TCHAR C) { return C < 128 ? C >= 'A' && C <= 'Z' : iswupper(C) != 0; }
	static bool IsLower(TCHAR C) { return C < 128 ? C >= 'a' && C <= 'z' : iswlower(C) != 0; }
	static bool IsAlpha(TCHAR C) { return C < 128 ? IsUpper(C) || IsLower(C) : iswalpha(C) != 0; }
	static bool IsDigit(TCHAR C) { return C >= '0' && C <= '9'; }
	static bool IsAlnum(TCHAR C) { return IsAlpha(C) || IsDigit(C); }
	static bool IsWhitespace(TCHAR C) { return C == ' ' || (C >= 9 && C <= 13) || C == 0x85 || C == 0xA0 || (C >= 0x2000 && C <= 0x200A) || C == 0x2028 || C == 0x3000; }
	static bool IsPunct(TCHAR C) { return iswpunct(C) != 0; }
	static TCHAR ToUpper(TCHAR C) { return C < 128 ? (IsLower(C) ? C - 32 : C) : towupper(C); }
	static TCHAR ToLower(TCHAR C) { return C < 128 ? (IsUpper(C) ? C + 32 : C) : towlower(C); }
};
struct FString
{
	using ElementType = TCHAR;
	std::wstring S;
	FString() {}
	FString(const TCHAR* C) : S(C ? C : L"") {}
	FString(int32 N, const TCHAR* C) : S(C, N) {}
	FString(const std::wstring& C) : S(C) {}
	FString(std::wstring&& C) : S(std::move(C)) {}
	explicit FString(const char* C) : S(WideOf(C, strlen(C))) {}
	explicit FString(const std::string& C) : S(WideOf(C)) {}
	explicit FString(const struct FName& N);
	inline explicit FString(const FStringView& V);
	const TCHAR* operator*() const { return S.c_str(); }
	int32 Len() const { return (int32)S.size(); }
	bool IsEmpty() const { return S.empty(); }
	bool IsValidIndex(int32 I) const { return I >= 0 && I < Len(); }
	void Reserve(int32 N) { S.reserve(N); }
	TCHAR operator[](int32 K) const { return S[K]; }
	TCHAR& operator[](int32 K) { return S[K]; }
	auto begin() const { return S.begin(); }
	auto end() const { return S.end(); }
	auto begin() { return S.begin(); }
	auto end() { return S.end(); }
	TArray<TCHAR> GetCharArray() const
	{
		TArray<TCHAR> O;
		for (TCHAR C : S) O.Add(C);
		O.Add(0);
		return O;
	}

	template <class... A> static FString Printf(const TCHAR* F, const A&... V)
	{
		const FPrintArg L[sizeof...(A) + 1] = {FPrintArg::Of(V)...};
		return FString(PrintWords(F, L, sizeof...(A)));
	}
	template <class... A> FString& Appendf(const TCHAR* F, const A&... V) { return *this += Printf(F, V...); }
	static FString FromInt(int64 V) { return FString(std::to_wstring(V)); }
	static FString SanitizeFloat(double V, int32 Least = 1)
	{
		std::wstring T = std::to_wstring(V);
		while (!T.empty() && T.back() == '0') T.pop_back();
		if (!T.empty() && T.back() == '.') T.pop_back();
		if (Least > 0 && T.find('.') == std::wstring::npos) T += L"." + std::wstring(Least, '0');
		return FString(T);
	}
	static FString FormatAsNumber(int64 V)
	{
		std::wstring T = std::to_wstring(V < 0 ? -V : V);
		for (int32 K = (int32)T.size() - 3; K > 0; K -= 3) T.insert(K, L",");
		return FString((V < 0 ? L"-" : L"") + T);
	}
	static FString Chr(TCHAR C) { return FString(std::wstring(1, C)); }
	static FString ChrN(int32 N, TCHAR C) { return FString(std::wstring(std::max(0, N), C)); }
	template <class R> static FString Join(const R& L, const TCHAR* Between)
	{
		FString O;
		bool bFirst = true;
		for (const auto& E : L)
		{
			if (!bFirst) O.S += Between;
			bFirst = false;
			O += FString(E);
		}
		return O;
	}
	template <class R, class P> static FString JoinBy(const R& L, const TCHAR* Between, P Fn)
	{
		FString O;
		bool bFirst = true;
		for (const auto& E : L)
		{
			if (!bFirst) O.S += Between;
			bFirst = false;
			O += FString(std::invoke(Fn, E));
		}
		return O;
	}

	static std::wstring Low(const std::wstring& A)
	{
		std::wstring O = A;
		for (TCHAR& C : O) C = FChar::ToLower(C);
		return O;
	}
	static int Compare(const TCHAR* A, const TCHAR* B, bool bCase = false)
	{
		for (;; ++A, ++B)
		{
			const TCHAR X = bCase ? *A : FChar::ToLower(*A), Y = bCase ? *B : FChar::ToLower(*B);
			if (X != Y) return X < Y ? -1 : 1;
			if (!X) return 0;
		}
	}
	int32 Compare(const FString& O, ESearchCase::Type C = ESearchCase::CaseSensitive) const { return Compare(*(*this), *O, C == ESearchCase::CaseSensitive); }
	bool Equals(const FString& O, ESearchCase::Type C = ESearchCase::CaseSensitive) const { return C == ESearchCase::CaseSensitive ? S == O.S : *this == O; }
	friend bool operator==(const FString& A, const FString& B) { return A.S.size() == B.S.size() && Compare(*A, *B) == 0; }
	friend bool operator==(const FString& A, const TCHAR* B) { return Compare(*A, B) == 0; }
	friend bool operator==(const TCHAR* B, const FString& A) { return Compare(*A, B) == 0; }
	friend bool operator!=(const FString& A, const FString& B) { return !(A == B); }
	friend bool operator!=(const FString& A, const TCHAR* B) { return !(A == B); }
	friend bool operator!=(const TCHAR* B, const FString& A) { return !(A == B); }
	friend bool operator<(const FString& A, const FString& B) { return Compare(*A, *B) < 0; }
	friend bool operator>(const FString& A, const FString& B) { return Compare(*A, *B) > 0; }
	friend bool operator<=(const FString& A, const FString& B) { return Compare(*A, *B) <= 0; }

	FString& operator+=(const FString& O) { S += O.S; return *this; }
	FString& operator+=(const TCHAR* O) { S += O; return *this; }
	FString& operator+=(TCHAR C) { S += C; return *this; }
	FString& Append(const FString& O)
	{
		S += O.S;
		return *this;
	}
	FString& Append(const TCHAR* O)
	{
		S += O;
		return *this;
	}
	void Append(const TCHAR* O, int32 N) { S.append(O, N); }
	void AppendChar(TCHAR C) { S += C; }
	void AppendInt(int32 V) { S += std::to_wstring(V); }
	friend FString operator+(const FString& A, const FString& B) { return FString(A.S + B.S); }
	friend FString operator+(const FString& A, const TCHAR* B) { return FString(A.S + B); }
	friend FString operator+(const TCHAR* A, const FString& B) { return FString(A + B.S); }
	friend FString operator+(const FString& A, TCHAR B) { return FString(A.S + B); }
	FString operator/(const FString& O) const { return FString(S + (S.empty() || S.back() == '/' ? L"" : L"/") + O.S); }
	FString operator/(const TCHAR* O) const { return *this / FString(O); }

	void Reset(int32 = 0) { S.clear(); }
	void Empty(int32 = 0) { S.clear(); }
	FString Left(int32 N) const { return FString(S.substr(0, std::max(0, N))); }
	FString LeftChop(int32 N) const { return FString(S.substr(0, S.size() - std::min<size_t>(S.size(), std::max(0, N)))); }
	FString Right(int32 N) const { return N >= Len() ? *this : FString(S.substr(S.size() - std::max(0, N))); }
	FString RightChop(int32 N) const { return N >= Len() ? FString() : FString(S.substr(std::max(0, N))); }
	FString Mid(int32 A, int32 N = 1 << 30) const { return A >= Len() || N <= 0 ? FString() : FString(S.substr(std::max(0, A), N)); }
	void LeftInline(int32 N, EAllowShrinking = EAllowShrinking::No) { *this = Left(N); }
	void LeftChopInline(int32 N, EAllowShrinking = EAllowShrinking::No) { *this = LeftChop(N); }
	void RightChopInline(int32 N, EAllowShrinking = EAllowShrinking::No) { *this = RightChop(N); }
	void MidInline(int32 A, int32 N = 1 << 30, EAllowShrinking = EAllowShrinking::No) { *this = Mid(A, N); }
	void RemoveAt(int32 A, int32 N = 1, EAllowShrinking = EAllowShrinking::No) { S.erase(A, N); }
	void InsertAt(int32 A, TCHAR C) { S.insert(S.begin() + A, C); }
	void InsertAt(int32 A, const FString& O) { S.insert(A, O.S); }
	bool FindChar(TCHAR C, int32& O) const
	{
		const size_t P = S.find(C);
		O = P == std::wstring::npos ? -1 : (int32)P;
		return P != std::wstring::npos;
	}
	bool FindLastChar(TCHAR C, int32& O) const
	{
		const size_t P = S.rfind(C);
		O = P == std::wstring::npos ? -1 : (int32)P;
		return P != std::wstring::npos;
	}
	int32 Find(const FString& W, ESearchCase::Type C = ESearchCase::IgnoreCase, ESearchDir::Type Dir = ESearchDir::FromStart, int32 From = INDEX_NONE) const
	{
		const std::wstring A = C == ESearchCase::CaseSensitive ? S : Low(S), B = C == ESearchCase::CaseSensitive ? W.S : Low(W.S);
		size_t P;
		if (Dir == ESearchDir::FromStart) P = A.find(B, From < 0 ? 0 : From);
		else if (From == INDEX_NONE) P = A.rfind(B);
		else P = From - (int32)B.size() < 0 ? std::wstring::npos : A.rfind(B, From - B.size());
		return P == std::wstring::npos ? INDEX_NONE : (int32)P;
	}
	bool Contains(const FString& W, ESearchCase::Type C = ESearchCase::IgnoreCase, ESearchDir::Type D = ESearchDir::FromStart) const { return Find(W, C, D) != INDEX_NONE; }
	bool StartsWith(const FString& P, ESearchCase::Type C = ESearchCase::IgnoreCase) const { return S.size() >= P.S.size() && FString(S.substr(0, P.S.size())).Equals(P, C); }
	bool EndsWith(const FString& P, ESearchCase::Type C = ESearchCase::IgnoreCase) const { return S.size() >= P.S.size() && FString(S.substr(S.size() - P.S.size())).Equals(P, C); }
	bool RemoveFromStart(const FString& P, ESearchCase::Type C = ESearchCase::IgnoreCase)
	{
		if (P.IsEmpty() || !StartsWith(P, C)) return false;
		S.erase(0, P.S.size());
		return true;
	}
	bool RemoveFromEnd(const FString& P, ESearchCase::Type C = ESearchCase::IgnoreCase)
	{
		if (P.IsEmpty() || !EndsWith(P, C)) return false;
		S.resize(S.size() - P.S.size());
		return true;
	}
	bool ToBool() const;
	bool IsNumeric() const
	{
		size_t K = 0;
		if (K < S.size() && (S[K] == '-' || S[K] == '+')) ++K;
		if (K == S.size()) return false;
		bool bDot = false;
		for (; K < S.size(); ++K)
		{
			if (S[K] == '.' && !bDot) bDot = true;
			else if (!FChar::IsDigit(S[K])) return false;
		}
		return true;
	}
	FString Replace(const TCHAR* A, const TCHAR* B, ESearchCase::Type C = ESearchCase::IgnoreCase) const
	{
		FString O = *this;
		O.ReplaceInline(A, B, C);
		return O;
	}
	int32 ReplaceInline(const TCHAR* A, const TCHAR* B, ESearchCase::Type C = ESearchCase::IgnoreCase)
	{
		const std::wstring From = C == ESearchCase::CaseSensitive ? A : Low(A), To = B;
		if (From.empty()) return 0;
		const std::wstring In = C == ESearchCase::CaseSensitive ? S : Low(S);
		std::wstring O;
		int32 N = 0;
		size_t P = 0;
		for (size_t Q; (Q = In.find(From, P)) != std::wstring::npos; P = Q + From.size(), ++N) O.append(S, P, Q - P).append(To);
		O.append(S, P);
		S.swap(O);
		return N;
	}
	void ReplaceCharInline(TCHAR A, TCHAR B, ESearchCase::Type = ESearchCase::IgnoreCase)
	{
		for (TCHAR& C : S)
			if (C == A) C = B;
	}
	bool Split(const FString& Mark, FString* L, FString* R, ESearchCase::Type C = ESearchCase::IgnoreCase, ESearchDir::Type D = ESearchDir::FromStart) const
	{
		const int32 A = Find(Mark, C, D);
		if (A < 0) return false;
		const FString X = Left(A), Y = Mid(A + Mark.Len());
		if (L) *L = X;
		if (R) *R = Y;
		return true;
	}
	int32 ParseIntoArray(TArray<FString>& Out, const TCHAR* Mark, bool bCull = true) const
	{
		Out.Reset();
		const size_t M = wcslen(Mark);
		for (size_t A = 0;;)
		{
			const size_t B = S.find(Mark, A);
			std::wstring P = S.substr(A, B == std::wstring::npos ? B : B - A);
			if (!bCull || !P.empty()) Out.Add(FString(P));
			if (B == std::wstring::npos) break;
			A = B + M;
		}
		return Out.Num();
	}
	int32 ParseIntoArrayLines(TArray<FString>& Out, bool bCull = true) const
	{
		Replace(TEXT("\r\n"), TEXT("\n")).ParseIntoArray(Out, TEXT("\n"), bCull);
		return Out.Num();
	}
	int32 ParseIntoArrayWS(TArray<FString>& Out, const TCHAR* = nullptr, bool = true) const
	{
		Out.Reset();
		FString Now;
		for (TCHAR C : S)
			if (!FChar::IsWhitespace(C)) Now += C;
			else if (!Now.IsEmpty())
			{
				Out.Add(Now);
				Now.Reset();
			}
		if (!Now.IsEmpty()) Out.Add(Now);
		return Out.Num();
	}
	FString ToUpper() const
	{
		FString O = *this;
		for (TCHAR& C : O.S) C = FChar::ToUpper(C);
		return O;
	}
	FString ToLower() const { return FString(Low(S)); }
	void ToUpperInline() { *this = ToUpper(); }
	void ToLowerInline() { *this = ToLower(); }
	FString TrimStart() const
	{
		size_t A = 0;
		while (A < S.size() && FChar::IsWhitespace(S[A])) ++A;
		return FString(S.substr(A));
	}
	FString TrimEnd() const
	{
		size_t A = S.size();
		while (A > 0 && FChar::IsWhitespace(S[A - 1])) --A;
		return FString(S.substr(0, A));
	}
	FString TrimStartAndEnd() const { return TrimStart().TrimEnd(); }
	void TrimStartAndEndInline() { *this = TrimStartAndEnd(); }
	void TrimStartInline() { *this = TrimStart(); }
	void TrimEndInline() { *this = TrimEnd(); }
	FString TrimChar(TCHAR C) const
	{
		size_t A = 0, B = S.size();
		if (A < B && S[A] == C) ++A;
		if (B > A && S[B - 1] == C) --B;
		return FString(S.substr(A, B - A));
	}
	inline FStringView ToView() const;
	std::string Utf8() const { return NarrowOf(S); }
};
struct FStringView
{
	const TCHAR* P = nullptr;
	int32 N = 0;
	FStringView() {}
	FStringView(const TCHAR* A) : P(A), N(A ? (int32)wcslen(A) : 0) {}
	FStringView(const TCHAR* A, int32 B) : P(A), N(B) {}
	FStringView(const FString& A) : P(*A), N(A.Len()) {}
	int32 Len() const { return N; }
	bool IsEmpty() const { return N == 0; }
	const TCHAR* GetData() const { return P; }
	TCHAR operator[](int32 K) const { return P[K]; }
	const TCHAR* begin() const { return P; }
	const TCHAR* end() const { return P + N; }
	FStringView Left(int32 K) const { return {P, std::min(K, N)}; }
	FStringView Mid(int32 A, int32 K = 1 << 30) const { return A >= N ? FStringView() : FStringView{P + A, std::min(K, N - A)}; }
	FStringView RightChop(int32 K) const { return Mid(K); }
	bool Equals(const FStringView& O, ESearchCase::Type C = ESearchCase::CaseSensitive) const { return FString(*this).Equals(FString(O), C); }
	bool operator==(const FStringView& O) const { return FString(*this) == FString(O); }
	bool StartsWith(const FStringView& O, ESearchCase::Type C = ESearchCase::IgnoreCase) const { return FString(*this).StartsWith(FString(O), C); }
	bool FindChar(TCHAR C, int32& O) const { return FString(*this).FindChar(C, O); }
};
inline FString::FString(const FStringView& V) : S(V.P ? std::wstring(V.P, V.N) : std::wstring()) {}
inline FStringView FString::ToView() const { return FStringView(*this); }
inline uint32 GetTypeHash(const FString& S)
{
	uint32 H = 2166136261u;
	for (TCHAR C : S.S) H = (H ^ (uint32)FChar::ToLower(C)) * 16777619u;
	return H;
}
struct FName
{
	FString S;
	FName() {}
	FName(const TCHAR* C) : S(FString(C) == TEXT("None") ? FString() : FString(C)) {}
	FName(const char* C) : FName(*FString(C)) {}
	explicit FName(const FString& C) : FName(*C) {}
	FName(int) {}
	FString ToString() const { return S.IsEmpty() ? FString(TEXT("None")) : S; }
	bool IsNone() const { return S.IsEmpty(); }
	bool operator==(const FName& O) const { return S == O.S; }
	bool operator!=(const FName& O) const { return !(S == O.S); }
	bool operator<(const FName& O) const { return S < O.S; }
};
inline uint32 GetTypeHash(const FName& N) { return GetTypeHash(N.S); }
inline FString::FString(const FName& N) : S(N.ToString().S) {}
enum
{
	NAME_None
};
struct FFormatNamedArguments;
struct FNumberFormattingOptions
{
	bool bGroup = true, bSign = false;
	int32 Least = 0, Most = 3;
	FNumberFormattingOptions& SetUseGrouping(bool b) { bGroup = b; return *this; }
	FNumberFormattingOptions& SetAlwaysSign(bool b) { bSign = b; return *this; }
	FNumberFormattingOptions& SetMinimumFractionalDigits(int32 N) { Least = N; Most = std::max(Most, N); return *this; }
	FNumberFormattingOptions& SetMaximumFractionalDigits(int32 N) { Most = N; Least = std::min(Least, N); return *this; }
	static const FNumberFormattingOptions& DefaultNoGrouping()
	{
		static FNumberFormattingOptions O = FNumberFormattingOptions().SetUseGrouping(false);
		return O;
	}
};
struct FText
{
	FString S;
	FText() {}
	static FText FromString(const FString& A) { FText T; T.S = A; return T; }
	static FText FromName(const FName& A) { return FromString(A.ToString()); }
	static FText GetEmpty() { return FText(); }
	template <class N> static FText AsNumber(N V, const FNumberFormattingOptions* O = nullptr)
	{
		static const FNumberFormattingOptions Plain;
		const FNumberFormattingOptions& How = O ? *O : Plain;
		FString T;
		if constexpr (std::is_floating_point_v<N>)
		{
			const std::wstring D = PrintWords(L"%.*f", std::array<FPrintArg, 2>{FPrintArg::Of(How.Most), FPrintArg::Of((double)std::fabs(V))}.data(), 2);
			const size_t P = D.find('.');
			FString Whole = How.bGroup ? FString::FormatAsNumber(std::stoll(D)) : FString(D.substr(0, P));
			std::wstring Rest = P == std::wstring::npos ? L"" : D.substr(P + 1);
			while ((int32)Rest.size() > How.Least && !Rest.empty() && Rest.back() == '0') Rest.pop_back();
			T = (V < 0 ? FString(TEXT("-")) : FString()) + Whole + (Rest.empty() ? FString() : TEXT(".") + FString(Rest));
		}
		else T = How.bGroup ? FString::FormatAsNumber((int64)V) : FString::FromInt((int64)V);
		if (How.bSign && V > 0) T = TEXT("+") + T;
		return FromString(T);
	}
	template <class N> static FText AsPercent(N V, const FNumberFormattingOptions* = nullptr) { return FromString(FString::Printf(TEXT("%d%%"), (int32)std::lround(V * 100))); }
	template <class... A> static FText Format(const FText& F, const A&... V)
	{
		const FString L[] = {Words(V)...};
		FString O = F.S;
		for (size_t K = 0; K < sizeof...(A); ++K) O = O.Replace(*FString::Printf(TEXT("{%d}"), (int32)K), *L[K]);
		return FromString(O);
	}
	static FString Words(const FText& T) { return T.S; }
	template <class N> static std::enable_if_t<std::is_arithmetic_v<N>, FString> Words(N V) { return AsNumber(V).S; }
	const FString& ToString() const { return S; }
	bool IsEmpty() const { return S.IsEmpty(); }
	bool IsEmptyOrWhitespace() const { return S.TrimStartAndEnd().IsEmpty(); }
	bool EqualTo(const FText& O) const { return S.Equals(O.S); }
	bool IdenticalTo(const FText& O) const { return S.Equals(O.S); }
	FText ToUpper() const { return FromString(S.ToUpper()); }
};
#define LOCTEXT(K, T) FText::FromString(TEXT(T))
#define NSLOCTEXT(N, K, T) FText::FromString(TEXT(T))
#define INVTEXT(T) FText::FromString(TEXT(T))
struct FCString
{
	static int Stricmp(const TCHAR* A, const TCHAR* B) { return FString::Compare(A, B); }
	static int Strcmp(const TCHAR* A, const TCHAR* B) { return wcscmp(A, B); }
	static int Strncmp(const TCHAR* A, const TCHAR* B, size_t N) { return wcsncmp(A, B, N); }
	static int Strnicmp(const TCHAR* A, const TCHAR* B, size_t N) { return FString::Compare(*FString(std::wstring(A).substr(0, N)), *FString(std::wstring(B).substr(0, N))); }
	static int32 Strlen(const TCHAR* A) { return (int32)wcslen(A); }
	static const TCHAR* Strstr(const TCHAR* A, const TCHAR* B) { return wcsstr(A, B); }
	static const TCHAR* Strchr(const TCHAR* A, TCHAR B) { return wcschr(A, B); }
	static const TCHAR* Strifind(const TCHAR* A, const TCHAR* B)
	{
		const int32 P = FString(A).Find(FString(B));
		return P < 0 ? nullptr : A + P;
	}
	static float Atof(const TCHAR* C) { return (float)wcstod(C, nullptr); }
	static double Atod(const TCHAR* C) { return wcstod(C, nullptr); }
	static int32 Atoi(const TCHAR* C) { return (int32)wcstol(C, nullptr, 10); }
	static int64 Atoi64(const TCHAR* C) { return wcstoll(C, nullptr, 10); }
	static bool ToBool(const TCHAR* C) { return Stricmp(C, TEXT("true")) == 0 || Stricmp(C, TEXT("yes")) == 0 || Atoi(C) != 0; }
	static uint64 Strtoui64(const TCHAR* C, TCHAR** E, int32 B) { return wcstoull(C, E, B); }
};
typedef char ANSICHAR;
typedef char UTF8CHAR;
inline bool FString::ToBool() const { return FCString::ToBool(**this); }
struct FCStringAnsi
{
	static int32 Strlen(const char* X) { return (int32)strlen(X); }
	static double Atod(const char* X) { return atof(X); }
	static int Strcmp(const char* A, const char* B) { return strcmp(A, B); }
};
struct FTCHARToUTF8
{
	std::string S;
	FTCHARToUTF8(const TCHAR* A) : S(NarrowOf(A, wcslen(A))) {}
	FTCHARToUTF8(const TCHAR* A, int32 N) : S(NarrowOf(A, N)) {}
	FTCHARToUTF8(const FStringView& A) : S(NarrowOf(A.P, A.N)) {}
	const char* Get() const { return S.c_str(); }
	int32 Length() const { return (int32)S.size(); }
	operator const char*() const { return S.c_str(); }
};
struct FUTF8ToTCHAR
{
	std::wstring S;
	FUTF8ToTCHAR(const char* A) : S(WideOf(A ? A : "", A ? strlen(A) : 0)) {}
	FUTF8ToTCHAR(const char* A, int32 N) : S(WideOf(A, N)) {}
	const TCHAR* Get() const { return S.c_str(); }
	int32 Length() const { return (int32)S.size(); }
	operator const TCHAR*() const { return S.c_str(); }
};
struct FTCHARToAnsi : FTCHARToUTF8 { using FTCHARToUTF8::FTCHARToUTF8; };
#define TCHAR_TO_UTF8(X) (const char*)FTCHARToUTF8(X).Get()
#define TCHAR_TO_ANSI(X) (const char*)FTCHARToUTF8(X).Get()
#define UTF8_TO_TCHAR(X) (const TCHAR*)FUTF8ToTCHAR(X).Get()
#define ANSI_TO_TCHAR(X) (const TCHAR*)FUTF8ToTCHAR(X).Get()
template <class T> struct TDefaultNumericFormatter {};
template <class E> FString LexToString(E V) { return FString::Printf(TEXT("%lld"), (long long)V); }
inline FString LexToString(bool V) { return V ? TEXT("true") : TEXT("false"); }
