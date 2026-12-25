#include "Battle/ModelText.h"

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
}
