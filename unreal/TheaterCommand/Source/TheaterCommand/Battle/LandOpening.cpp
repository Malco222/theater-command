#include "Battle/LandOpening.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace LandOpening
{
	namespace
	{
		std::string Capitals(std::string Words)
		{
			std::transform(Words.begin(), Words.end(), Words.begin(), [](unsigned char C) { return static_cast<char>(std::toupper(C)); });
			return Words;
		}

		/** "the 4th Armored", "the Romanian 1st Infantry", and a name with no number at its head as it stands. */
		std::string The(const std::string& Name)
		{
			const size_t Next = Name.find(' ');
			const bool bNumber = !Name.empty() && std::isdigit(static_cast<unsigned char>(Name.front()));
			const bool bSecond = Next != std::string::npos && Next + 1 < Name.size() && std::isdigit(static_cast<unsigned char>(Name[Next + 1])) && Name.find(' ', Next + 1) != std::string::npos;
			return bNumber || bSecond ? "the " + Name : Name;
		}
	}

	bool Parse(const std::string& Note, Read& Out)
	{
		char Name[16] = { 0 }, Said[16] = { 0 };
		Read R;
		if (std::sscanf(Note.c_str(), "%d %lf %lf %d %d %d %15s %15s", &R.N, &R.From, &R.Until, &R.Unit, &R.Target, &R.By, Name, Said) < 7 || R.N < 1 || R.Until < R.From || R.Unit < 0 || R.Target < 0)
		{
			return false;
		}
		const std::string Which = Name;
		if (Which == "wavering") R.Because = Why::Wavering;
		else if (Which == "flank") R.Because = Why::Flank;
		else if (Which == "held") R.Because = Why::Held;
		else if (Which == "apart") R.Because = Why::Apart;
		else if (Which == "near") R.Because = Why::Near;
		else return false;
		R.Odds = std::string(Said) == "good" ? "IN YOUR FAVOR" : std::string(Said) == "even" ? "ABOUT EVEN" : "";
		Out = R;
		return true;
	}

	std::string Order(const std::string& Unit, const std::string& Target)
	{
		return Capitals("Attack " + The(Target) + " with your " + Unit);
	}

	std::string Reason(const Read& R, const std::string& By)
	{
		std::string Other = By.empty() ? std::string("Another of your units") : The(By);
		Other.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(Other.front())));
		switch (R.Because)
		{
		case Why::Wavering: return "It is shaken: one more blow may break it.";
		case Why::Flank: return Other + " holds it in front, and its side is open to you.";
		case Why::Held: return Other + " already has it busy.";
		case Why::Apart: return "It stands apart: no other enemy you have met is near it.";
		case Why::Near: break;
		}
		return "Your staff has weighed every attack within reach: this one promises most.";
	}

	std::string Command(const Read& R)
	{
		return "{\"do\":\"attack\",\"units\":[" + std::to_string(R.Unit) + "],\"target\":" + std::to_string(R.Target) + "}";
	}

	void Desk::Take(const std::string& Note)
	{
		bHave = Parse(Note, Last);
	}

	const Read* Desk::Up(double Battle) const
	{
		return bHave && Last.N != Answered && Battle >= Last.From && Battle <= Last.Until ? &Last : nullptr;
	}

	double Desk::Left(double Battle) const
	{
		return Last.Until > Last.From ? std::clamp((Last.Until - Battle) / (Last.Until - Last.From), 0.0, 1.0) : 0.0;
	}
}
