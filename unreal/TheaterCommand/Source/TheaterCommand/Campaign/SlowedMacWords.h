// Theater Command: an original WW2 strategy game. Personal, non-commercial.

#pragma once

/**
 * (Release 2, 22 December 2026, tc.Speed.Tell.) What the Mac's own two tools say of why the game may be slow: the reading
 * of their words alone, with nothing of Unreal's in it, so that it is tried in the cloud (Tools/speed/speed_rules_test.cpp).
 * SlowedMac.cpp runs the tools. TChar is the letter the text is kept in, char here and Unreal's TCHAR in the game.
 */
namespace SlowedMacWords
{
	template <typename TChar>
	constexpr bool IsGap(TChar Letter) { return Letter == TChar(' ') || Letter == TChar('\t'); }

	template <typename TChar>
	constexpr bool IsEnd(TChar Letter) { return Letter == TChar(0) || Letter == TChar('\n') || Letter == TChar('\r'); }

	/** Whether the text begins with a word (small letters and capitals the same). */
	template <typename TChar>
	bool Begins(const TChar* Text, const char* Word)
	{
		for (; *Word; ++Word, ++Text)
		{
			const TChar Low = *Text >= TChar('A') && *Text <= TChar('Z') ? TChar(*Text + ('a' - 'A')) : *Text;
			const char Asked = *Word >= 'A' && *Word <= 'Z' ? static_cast<char>(*Word + ('a' - 'A')) : *Word;
			if (Low != TChar(Asked))
			{
				return false;
			}
		}
		return true;
	}

	/** Where a word first stands before the line's end; null where it does not. */
	template <typename TChar>
	const TChar* FindInLine(const TChar* Line, const char* Word)
	{
		for (; !IsEnd(*Line); ++Line)
		{
			if (Begins(Line, Word))
			{
				return Line;
			}
		}
		return nullptr;
	}

	/** The next line's start; the text's end after the last. */
	template <typename TChar>
	const TChar* NextLine(const TChar* Line)
	{
		while (!IsEnd(*Line))
		{
			++Line;
		}
		while (*Line == TChar('\n') || *Line == TChar('\r'))
		{
			++Line;
		}
		return Line;
	}

	/**
	 * "pmset -g": whether the settings in use have Low Power Mode on. A MacBook Air says " lowpowermode   1"; a Mac that
	 * has a high power mode as well may say " powermode   1" (0 as usual, 2 high).
	 */
	template <typename TChar>
	bool SaysLowPower(const TChar* Text)
	{
		for (const TChar* Line = Text; *Line; Line = NextLine(Line))
		{
			const TChar* At = Line;
			while (IsGap(*At))
			{
				++At;
			}
			const int Long = Begins(At, "lowpowermode") ? 12 : Begins(At, "powermode") ? 9 : 0;
			if (Long == 0 || !IsGap(At[Long]))
			{
				continue;
			}
			At += Long;
			while (IsGap(*At))
			{
				++At;
			}
			if (*At == TChar('1') && (IsGap(At[1]) || IsEnd(At[1])))
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * Whether a command line asks the game for anything the Play icon does not: any "-Theater..." word but its own. Such a
	 * run is a test, a film or a timing, which is to have the frames it always had and is told nothing.
	 */
	template <typename TChar>
	bool IsTestRun(const TChar* Line)
	{
		static const char* const Own[] = { "-TheaterWorld", "-TheaterSpeedLog", "-TheaterSet", "-TheaterLayoutWatch" };
		bool bWordBegins = true;
		for (; !IsEnd(*Line); ++Line)
		{
			if (bWordBegins && Begins(Line, "-Theater"))
			{
				bool bOwn = false;
				for (const char* Word : Own)
				{
					int Long = 0;
					while (Word[Long])
					{
						++Long;
					}
					bOwn = bOwn || (Begins(Line, Word) && (IsGap(Line[Long]) || IsEnd(Line[Long]) || Line[Long] == TChar('=')));
				}
				if (!bOwn)
				{
					return true;
				}
			}
			if (bWordBegins && Begins(Line, "-unattended") && (IsGap(Line[11]) || IsEnd(Line[11])))
			{
				return true;
			}
			bWordBegins = IsGap(*Line) || *Line == TChar('"');
		}
		return false;
	}

	/** Whether another copy's command line is that of a run nobody plays: a test, pictures, a timing, a night run. */
	template <typename TChar>
	bool IsNobodysRun(const TChar* Line)
	{
		static const char* const Words[] = { " -unattended", " -TheaterShots", " -TheaterSteps", " -TheaterTime", " -TheaterClip", " -TheaterAirTimeEye", " -FilmCritic" };
		for (const char* Word : Words)
		{
			if (FindInLine(Line, Word))
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * "ps -Axww -o pid=,command=": how many other copies of the game are open: Unreal's program itself (not a shell or
	 * another program that names it), on this game's project, and not a run nobody plays. (An older copy of the game kept
	 * beside the Play icon's, as on 15 December, has other words of the game's own on its line and counts.)
	 */
	template <typename TChar>
	int OtherCopies(const TChar* Text, unsigned OwnId)
	{
		int Copies = 0;
		for (const TChar* Line = Text; *Line; Line = NextLine(Line))
		{
			const TChar* At = Line;
			while (IsGap(*At))
			{
				++At;
			}
			unsigned Id = 0;
			while (*At >= TChar('0') && *At <= TChar('9'))
			{
				Id = Id * 10u + static_cast<unsigned>(*At - TChar('0'));
				++At;
			}
			while (IsGap(*At))
			{
				++At;
			}
			const TChar* const Program = FindInLine(At, "MacOS/UnrealEditor");
			const TChar* const FirstWord = FindInLine(At, " -");
			if (Id == 0 || Id == OwnId || *At != TChar('/') || !Program || (FirstWord && FirstWord < Program) || !IsGap(Program[18])
				|| !FindInLine(At, "TheaterCommand.uproject") || !FindInLine(At, " -game") || IsNobodysRun(At))
			{
				continue;
			}
			++Copies;
		}
		return Copies;
	}
}
