#include "Battle/ModelText.h"

#include <cfloat>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#if defined(_MSC_VER)
#define MODELTEXT_NOINLINE __declspec(noinline)
#else
#define MODELTEXT_NOINLINE __attribute__((noinline))
#endif

namespace ModelText
{
	namespace
	{
		bool IsSpace(char C)
		{
			return C == ' ' || C == '\t' || C == '\n' || C == '\r';
		}

		void SkipSpace(const std::string& Text, size_t& At, size_t End)
		{
			while (At < End && IsSpace(Text[At]))
			{
				++At;
			}
		}

		/** At an opening quote: past the closing one. False if the string does not close before End. */
		bool SkipString(const std::string& Text, size_t& At, size_t End)
		{
			++At;
			while (At < End)
			{
				const char C = Text[At];
				if (C == '\\')
				{
					At += 2; // (whatever is escaped, a quote too, is not the string's end)
					continue;
				}
				++At;
				if (C == '"')
				{
					return true;
				}
			}
			return false;
		}

		/** At a value's first character: past its last. Strings and nested values are stepped over as wholes; what is
		 * inside a nested value is not looked at beyond its strings and its brackets. False where it does not close. */
		bool SkipValue(const std::string& Text, size_t& At, size_t End)
		{
			if (At >= End)
			{
				return false;
			}
			const char First = Text[At];
			if (First == '"')
			{
				return SkipString(Text, At, End);
			}
			if (First == '{' || First == '[')
			{
				int Depth = 0;
				while (At < End)
				{
					const char C = Text[At];
					if (C == '"')
					{
						if (!SkipString(Text, At, End))
						{
							return false;
						}
						continue;
					}
					++At;
					if (C == '{' || C == '[')
					{
						++Depth;
					}
					else if (C == '}' || C == ']')
					{
						if (--Depth == 0)
						{
							return true;
						}
					}
				}
				return false;
			}
			// (a number, true, false or null: up to what ends it)
			const size_t Began = At;
			while (At < End && Text[At] != ',' && Text[At] != '}' && Text[At] != ']' && !IsSpace(Text[At]))
			{
				if (Text[At] == '"' || Text[At] == '{' || Text[At] == '[' || Text[At] == ':')
				{
					return false;
				}
				++At;
			}
			return At > Began;
		}

		char Lower(char C)
		{
			return C >= 'A' && C <= 'Z' ? static_cast<char>(C - 'A' + 'a') : C;
		}
	}

	Span Top(const std::string& Text)
	{
		Span Out;
		Out.Begin = 0;
		Out.End = Text.size();
		// (a byte order mark is not the value's)
		if (Out.End >= 3 && static_cast<unsigned char>(Text[0]) == 0xEF && static_cast<unsigned char>(Text[1]) == 0xBB && static_cast<unsigned char>(Text[2]) == 0xBF)
		{
			Out.Begin = 3;
		}
		while (Out.Begin < Out.End && IsSpace(Text[Out.Begin]))
		{
			++Out.Begin;
		}
		while (Out.End > Out.Begin && IsSpace(Text[Out.End - 1]))
		{
			--Out.End;
		}
		return Out;
	}

	namespace
	{
		Found FieldOf(const std::string& Text, Span Object, const char* Key, Span& OutValue);
	}

	Found Field(const std::string& Text, Span Object, const char* Key, Span& OutValue)
	{
		const Found How = FieldOf(Text, Object, Key, OutValue);
		if (How != Found::One)
		{
			OutValue = Span(); // (nothing is said of a field that is not surely found)
		}
		return How;
	}

	namespace
	{
	Found FieldOf(const std::string& Text, Span Object, const char* Key, Span& OutValue)
	{
		OutValue = Span();
		const size_t End = Object.End <= Text.size() ? Object.End : Text.size();
		size_t At = Object.Begin;
		if (At >= End || Text[At] != '{' || Text[End - 1] != '}')
		{
			return Found::Unsure;
		}
		size_t KeyLength = 0;
		while (Key[KeyLength] != '\0')
		{
			++KeyLength;
		}
		int Times = 0; // (fields of this name, letters' case aside)
		int Exact = 0; // (and of them, those written in the very letters asked for)
		++At;
		SkipSpace(Text, At, End);
		if (At < End && Text[At] == '}')
		{
			return At + 1 == End ? Found::None : Found::Unsure;
		}
		for (;;)
		{
			SkipSpace(Text, At, End);
			if (At >= End || Text[At] != '"')
			{
				return Found::Unsure;
			}
			const size_t NameBegan = At + 1;
			if (!SkipString(Text, At, End))
			{
				return Found::Unsure;
			}
			const size_t NameLength = At - 1 - NameBegan;
			bool bSame = NameLength == KeyLength;
			bool bExact = bSame;
			for (size_t K = 0; K < NameLength; ++K)
			{
				const char C = Text[NameBegan + K];
				if (C == '\\')
				{
					return Found::Unsure; // (a name written with an escape: what it spells is not worked out here)
				}
				bSame = bSame && Lower(C) == Lower(Key[K]);
				bExact = bExact && C == Key[K];
			}
			SkipSpace(Text, At, End);
			if (At >= End || Text[At] != ':')
			{
				return Found::Unsure;
			}
			++At;
			SkipSpace(Text, At, End);
			Span Value;
			Value.Begin = At;
			if (!SkipValue(Text, At, End))
			{
				return Found::Unsure;
			}
			Value.End = At;
			if (bSame)
			{
				++Times;
				Exact += bExact ? 1 : 0;
				OutValue = Value;
			}
			SkipSpace(Text, At, End);
			if (At < End && Text[At] == ',')
			{
				++At;
				continue;
			}
			if (At + 1 == End && Text[At] == '}')
			{
				break;
			}
			return Found::Unsure;
		}
		if (Times == 0)
		{
			return Found::None;
		}
		// (once, and in the very letters asked for: then a tree finds this one whether or not it minds letters' case)
		return Times == 1 && Exact == 1 ? Found::One : Found::Unsure;
	}
	}

	bool PlainInts(const std::string& Text, Span Array, std::vector<int>& Out)
	{
		Out.clear();
		const size_t End = Array.End <= Text.size() ? Array.End : Text.size();
		size_t At = Array.Begin;
		if (At >= End || Text[At] != '[' || Text[End - 1] != ']')
		{
			return false;
		}
		const size_t Last = End - 1;
		++At;
		SkipSpace(Text, At, Last);
		if (At == Last)
		{
			return true; // (an empty array)
		}
		Out.reserve((Last - At) / 2 + 1);
		for (;;)
		{
			SkipSpace(Text, At, Last);
			bool bMinus = false;
			if (At < Last && Text[At] == '-')
			{
				bMinus = true;
				++At;
			}
			const size_t DigitsBegan = At;
			int Value = 0;
			while (At < Last && Text[At] >= '0' && Text[At] <= '9')
			{
				if (At - DigitsBegan >= 9)
				{
					Out.clear();
					return false;
				}
				Value = Value * 10 + (Text[At] - '0');
				++At;
			}
			const size_t Digits = At - DigitsBegan;
			// (no digits, or a nought before more digits, which JSON does not allow: not a plain whole number)
			if (Digits == 0 || (Digits > 1 && Text[DigitsBegan] == '0'))
			{
				Out.clear();
				return false;
			}
			Out.push_back(bMinus ? -Value : Value);
			SkipSpace(Text, At, Last);
			if (At == Last)
			{
				return true;
			}
			if (Text[At] != ',')
			{
				Out.clear();
				return false; // (a fraction, an exponent, a string, a nested value: read the long way)
			}
			++At;
		}
	}

	namespace
	{
		// (LiftLists' numbers.) A number of at most fifteen figures whose tens are 22 at most is two whole doubles and one
		// division or one product of them, and IEEE's one division or product is the nearest double to the true answer:
		// the very double strtod gives (its own short way is this one). Anything longer goes to strtod itself.
		//
		// That holds only while the division is the machine's own. A compiler told to be loose with sums may turn it
		// into a product with one over the ten, which is a last figure out now and then (3 / 10 becomes
		// 0.30000000000000004). So the two sums are kept out of line, each one instruction that nothing can fold into
		// its neighbours, and SumsAreExact tries them with numbers that tell the two apart before any list is lifted.
		MODELTEXT_NOINLINE double Quotient(double Above, double Under)
		{
			return Above / Under;
		}

		MODELTEXT_NOINLINE double Product(double A, double B)
		{
			return A * B;
		}

		const double Tens[23] = { 1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
			1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22 };

		bool SumsAreExact()
		{
#if defined(FLT_EVAL_METHOD) && FLT_EVAL_METHOD == 0
			// (each a number where a product with one over the ten comes out a last figure wrong; through volatiles, so
			// that they are worked out here and now by the very instructions the lists will be read with)
			volatile double Above[10] = { 3.0, 35.0, 9.0, 3.0, 3.0, 5.0, 13.0, 7.0, 3.0, 5.0 };
			volatile int Ten[10] = { 1, 2, 3, 4, 5, 6, 7, 10, 15, 22 };
			const double Right[10] = { 0.3, 0.35, 0.009, 0.0003, 3e-05, 5e-06, 1.3e-06, 7e-10, 3e-15, 5e-22 };
			for (int K = 0; K < 10; ++K)
			{
				const double Got = Quotient(Above[K], Tens[Ten[K]]);
				if (std::memcmp(&Got, &Right[K], sizeof(double)) != 0)
				{
					return false;
				}
			}
			volatile double Whole = 123456789012345.0;
			const double Grown = Product(Whole, Tens[Ten[9]]), GrownRight = 123456789012345e22;
			return std::memcmp(&Grown, &GrownRight, sizeof(double)) == 0;
#else
			return false; // (sums in a wider register, or nobody can say: every number goes to strtod)
#endif
		}

		bool IsDigit(char C)
		{
			return C >= '0' && C <= '9';
		}

		/** One number as JSON writes it, from At; At left past it. bQuick: the short way may be taken (SumsAreExact). */
		bool NumberAt(const std::string& Text, size_t& At, size_t End, bool bQuick, double& Out)
		{
			const char* const Chars = Text.data();
			size_t P = At;
			bool bMinus = false;
			if (P < End && Chars[P] == '-')
			{
				bMinus = true;
				++P;
			}
			if (P >= End || !IsDigit(Chars[P]))
			{
				return false;
			}
			std::uint64_t Figures = 0; // the number's figures as one whole number, while they are nineteen at most
			int Counted = 0;           // its figures from the first that is not a nought
			if (Chars[P] == '0')
			{
				++P;
				if (P < End && IsDigit(Chars[P]))
				{
					return false; // (a nought before more figures: not as JSON writes a number)
				}
			}
			else
			{
				while (P < End && IsDigit(Chars[P]))
				{
					if (Counted < 19)
					{
						Figures = Figures * 10 + static_cast<std::uint64_t>(Chars[P] - '0');
					}
					++Counted;
					++P;
				}
			}
			long Behind = 0; // figures behind the point
			if (P < End && Chars[P] == '.')
			{
				++P;
				const size_t Began = P;
				while (P < End && IsDigit(Chars[P]))
				{
					if (Counted > 0 || Chars[P] != '0')
					{
						if (Counted < 19)
						{
							Figures = Figures * 10 + static_cast<std::uint64_t>(Chars[P] - '0');
						}
						++Counted;
					}
					++P;
				}
				if (P == Began)
				{
					return false;
				}
				Behind = static_cast<long>(P - Began);
			}
			long Raised = 0;
			if (P < End && (Chars[P] == 'e' || Chars[P] == 'E'))
			{
				++P;
				bool bDown = false;
				if (P < End && (Chars[P] == '+' || Chars[P] == '-'))
				{
					bDown = Chars[P] == '-';
					++P;
				}
				const size_t Began = P;
				while (P < End && IsDigit(Chars[P]))
				{
					if (Raised < 100000)
					{
						Raised = Raised * 10 + (Chars[P] - '0');
					}
					++P;
				}
				if (P == Began)
				{
					return false;
				}
				if (bDown)
				{
					Raised = -Raised;
				}
			}
			const long Ten = Raised - Behind;
			if (bQuick && Counted <= 15 && Ten >= -22 && Ten <= 22)
			{
				double Value = static_cast<double>(Figures);
				if (Ten < 0)
				{
					Value = Quotient(Value, Tens[-Ten]);
				}
				else if (Ten > 0)
				{
					Value = Product(Value, Tens[Ten]);
				}
				Out = bMinus ? -Value : Value;
			}
			else
			{
				// (strtod wants its text closed by a nought)
				const size_t Length = P - At;
				char Short[64];
				std::string Long;
				const char* From = Short;
				if (Length < sizeof(Short))
				{
					std::memcpy(Short, Chars + At, Length);
					Short[Length] = '\0';
				}
				else
				{
					Long.assign(Chars + At, Length);
					From = Long.c_str();
				}
				char* Stopped = nullptr;
				const double Value = std::strtod(From, &Stopped);
				if (Stopped != From + Length)
				{
					return false; // (strtod read it otherwise, as where a place writes its point as a comma: not read here)
				}
				Out = Value;
			}
			At = P;
			return true;
		}

		/** At an opening square bracket: an array of numbers and nothing else, read into Out and At left past its close.
		 * False, with At where it was, if it holds anything else or does not close. */
		bool NumbersAt(const std::string& Text, size_t& At, size_t End, bool bQuick, std::vector<double>& Out)
		{
			Out.clear();
			size_t P = At + 1;
			SkipSpace(Text, P, End);
			if (P < End && Text[P] == ']')
			{
				At = P + 1;
				return true; // (an empty list)
			}
			double Value = 0.0;
			if (!NumberAt(Text, P, End, bQuick, Value))
			{
				return false;
			}
			// (A list of numbers closes at the first closing bracket, and has one comma less than numbers: so it is made
			// in one piece, with no room left over. A list that turns out to hold something else fails below.)
			const char* const Chars = Text.data();
			const void* const Close = std::memchr(Chars + P, ']', End - P);
			if (Close == nullptr)
			{
				return false;
			}
			const size_t Last = static_cast<size_t>(static_cast<const char*>(Close) - Chars);
			size_t Commas = 0;
			for (size_t K = P; K < Last; ++K)
			{
				Commas += Chars[K] == ',' ? 1 : 0;
			}
			Out.reserve(Commas + 1);
			for (;;)
			{
				Out.push_back(Value);
				SkipSpace(Text, P, Last);
				if (P == Last)
				{
					At = Last + 1;
					return true;
				}
				if (Chars[P] != ',')
				{
					Out.clear();
					return false;
				}
				++P;
				SkipSpace(Text, P, Last);
				if (!NumberAt(Text, P, Last, bQuick, Value))
				{
					Out.clear();
					return false;
				}
			}
		}

		/** Which of Names the name written at Began is, letters' case aside: its place, or Count for none of them. */
		size_t WhichName(const std::string& Text, size_t Began, size_t Length, const char* const* Names, size_t Count, bool& bOutExact)
		{
			for (size_t N = 0; N < Count; ++N)
			{
				const char* const Name = Names[N];
				bool bSame = std::strlen(Name) == Length;
				bool bExact = bSame;
				for (size_t K = 0; bSame && K < Length; ++K)
				{
					const char C = Text[Began + K];
					bSame = Lower(C) == Lower(Name[K]);
					bExact = bExact && C == Name[K];
				}
				if (bSame)
				{
					bOutExact = bExact;
					return N;
				}
			}
			bOutExact = false;
			return Count;
		}

		/** At a field's opening quote, in an object that ends before End: the name's place and length, and At left at
		 * the field's value. False where it is not written so, or its name is written with an escape. */
		bool FieldNameAt(const std::string& Text, size_t& At, size_t End, size_t& OutBegan, size_t& OutLength)
		{
			if (At >= End || Text[At] != '"')
			{
				return false;
			}
			OutBegan = At + 1;
			if (!SkipString(Text, At, End))
			{
				return false;
			}
			OutLength = At - 1 - OutBegan;
			for (size_t K = 0; K < OutLength; ++K)
			{
				if (Text[OutBegan + K] == '\\')
				{
					return false; // (what such a name spells is not worked out here)
				}
			}
			SkipSpace(Text, At, End);
			if (At >= End || Text[At] != ':')
			{
				return false;
			}
			++At;
			SkipSpace(Text, At, End);
			return true;
		}

		struct Cut
		{
			size_t Begin = 0, End = 0;
		};

		/** At the opening brace of an object asked for, which closes before End: its lists lifted, At left past its
		 * closing brace. False where LiftLists must say nothing. */
		bool LiftFrom(const std::string& Text, size_t& At, size_t End, const char* const* Names, size_t NameCount, bool bQuick,
			std::vector<Numbers>& OutLists, std::vector<Cut>& OutCuts, size_t& OutCount)
		{
			std::vector<unsigned char> Met(NameCount, 0);
			++At;
			SkipSpace(Text, At, End);
			if (At < End && Text[At] == '}')
			{
				++At;
				return true;
			}
			for (;;)
			{
				SkipSpace(Text, At, End);
				size_t NameBegan = 0, NameLength = 0;
				if (!FieldNameAt(Text, At, End, NameBegan, NameLength))
				{
					return false;
				}
				bool bExact = false;
				const size_t Which = WhichName(Text, NameBegan, NameLength, Names, NameCount, bExact);
				bool bLifted = false;
				if (Which < NameCount)
				{
					if (!bExact || ++Met[Which] > 1)
					{
						return false; // (in other letters' case, or twice: which of them a tree would give is not for us to say)
					}
					if (At < End && Text[At] == '[')
					{
						Numbers List;
						size_t Past = At;
						if (NumbersAt(Text, Past, End, bQuick, List.Values))
						{
							List.Name = Names[Which];
							OutCount += List.Values.size();
							OutLists.push_back(std::move(List));
							Cut Taken;
							Taken.Begin = At;
							Taken.End = Past;
							OutCuts.push_back(Taken);
							At = Past;
							bLifted = true;
						}
					}
				}
				if (!bLifted && !SkipValue(Text, At, End))
				{
					return false;
				}
				SkipSpace(Text, At, End);
				if (At < End && Text[At] == ',')
				{
					++At;
					continue;
				}
				if (At < End && Text[At] == '}')
				{
					++At;
					return true;
				}
				return false;
			}
		}
	}

	bool PlainNumber(const std::string& Text, size_t& At, size_t End, double& Out)
	{
		return NumberAt(Text, At, End <= Text.size() ? End : Text.size(), SumsAreExact(), Out);
	}

	bool LiftLists(const std::string& Text, const char* const* Objects, size_t ObjectCount, const char* const* Names, size_t NameCount, Lifted& Out)
	{
		Out = Lifted();
		Lifted Made;
		Made.Of.resize(ObjectCount);
		const bool bQuick = SumsAreExact();
		const Span Whole = Top(Text);
		const size_t End = Whole.End;
		size_t At = Whole.Begin;
		if (At >= End || Text[At] != '{' || Text[End - 1] != '}')
		{
			return false;
		}
		std::vector<Cut> Cuts;
		std::vector<unsigned char> Met(ObjectCount, 0);
		++At;
		SkipSpace(Text, At, End);
		if (At < End && Text[At] == '}')
		{
			if (At + 1 != End)
			{
				return false;
			}
		}
		else
		{
			for (;;)
			{
				SkipSpace(Text, At, End);
				size_t NameBegan = 0, NameLength = 0;
				if (!FieldNameAt(Text, At, End, NameBegan, NameLength))
				{
					return false;
				}
				bool bExact = false;
				const size_t Which = WhichName(Text, NameBegan, NameLength, Objects, ObjectCount, bExact);
				if (Which < ObjectCount && (!bExact || ++Met[Which] > 1))
				{
					return false;
				}
				if (Which < ObjectCount && At < End && Text[At] == '{')
				{
					// (the object closes before the top one's own closing brace)
					if (!LiftFrom(Text, At, End - 1, Names, NameCount, bQuick, Made.Of[Which], Cuts, Made.Count))
					{
						return false;
					}
				}
				else if (!SkipValue(Text, At, End))
				{
					return false;
				}
				SkipSpace(Text, At, End);
				if (At < End && Text[At] == ',')
				{
					++At;
					continue;
				}
				if (At + 1 == End && Text[At] == '}')
				{
					break;
				}
				return false;
			}
		}
		// The text again, without the lifted lists.
		size_t Taken = 0;
		for (const Cut& Each : Cuts)
		{
			Taken += Each.End - Each.Begin;
		}
		Made.Rest.reserve(Text.size() - Taken + 2 * Cuts.size());
		size_t From = 0;
		for (const Cut& Each : Cuts)
		{
			Made.Rest.append(Text, From, Each.Begin - From);
			Made.Rest.append("[]");
			From = Each.End;
		}
		Made.Rest.append(Text, From, Text.size() - From);
		// (whoever reads Rest reads it as plain letters: a byte beyond ASCII, a byte order mark among them, or a
		// nought would be read otherwise by whoever reads the whole file)
		unsigned char Bits = 0;
		bool bNought = false;
		for (const char C : Made.Rest)
		{
			Bits = static_cast<unsigned char>(Bits | static_cast<unsigned char>(C));
			bNought = bNought || C == '\0';
		}
		if ((Bits & 0x80) != 0 || bNought)
		{
			return false;
		}
		Out = std::move(Made);
		return true;
	}
}

#undef MODELTEXT_NOINLINE
