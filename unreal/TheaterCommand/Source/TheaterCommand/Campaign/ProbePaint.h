#pragma once

// tc.Speed.ProbePaint's reading (no engine: Tools/probe_paint proves it in the cloud).
//
// A look that is drawn by a paint's own arithmetic has no part to hide: the ground's rows, snow torn into mud, a wet
// street. The paint asks one of its numbers whether to do the work (the fields' "FieldHow", whose first part is 1 for
// snow and 1.25 for snow in rags and mud), so a measurement turns that number and nothing else, inside one fight:
//   tc.Speed.ProbePaint=FieldHow.x:1@1.25
// "the first part of FieldHow made 1 where it is 1.25". Without the @ and what follows, wherever the game told a paint
// that number; but the fields' FieldHow.x is 0 on bare ground and 2 on sand, and made 1 there it would lay snow, so a
// measurement names what it means to turn. Several are joined by plus signs (FieldHow.x:1@1.25+FieldUnder.w:0). A number
// is a paint's vector of four, its part one of x y z w (or r g b a, the same four). A value is a plain number, with no
// exponent: a plus sign only ever joins. A word that is misspelt anywhere is not read at all: a measurement that half
// acts prices nothing.

#include <cstdlib>
#include <string>
#include <vector>

namespace ProbePaint
{
	/** One part of one of a paint's vectors, and the value a measurement gives it. */
	struct Ask
	{
		std::string Name;
		int Part = 0; // (0 to 3: x y z w)
		float Value = 0.0f;
		bool bOnly = false; // (only where the part is Was, to a thousandth)
		float Was = 0.0f;
	};

	/** The part a letter names, or -1. */
	inline int PartOf(char Letter)
	{
		switch (Letter)
		{
		case 'x': case 'X': case 'r': case 'R': return 0;
		case 'y': case 'Y': case 'g': case 'G': return 1;
		case 'z': case 'Z': case 'b': case 'B': return 2;
		case 'w': case 'W': case 'a': case 'A': return 3;
		default: return -1;
		}
	}

	/** Whether a value is a plain number: an optional minus, digits, at most one point, a digit somewhere. */
	inline bool Plain(const std::string& Value)
	{
		bool bDigit = false, bPoint = false;
		for (size_t K = 0; K < Value.size(); ++K)
		{
			const char C = Value[K];
			if (C == '-' && K == 0) continue;
			if (C == '.' && !bPoint) { bPoint = true; continue; }
			if (C < '0' || C > '9') return false;
			bDigit = true;
		}
		return bDigit;
	}

	/**
	 * "FieldHow.x:1@1.25+FieldUnder.w:0.5" as its asks, in the order said. False, with none and why, where any of them
	 * is misspelt, where the same part of the same number is asked twice, or where nothing is said.
	 */
	inline bool Read(const std::string& Said, std::vector<Ask>& Out, std::string* Why = nullptr)
	{
		Out.clear();
		auto Fail = [&Out, Why](const std::string& Because)
		{
			Out.clear();
			if (Why) *Why = Because;
			return false;
		};
		if (Said.empty()) return Fail("nothing is said");
		for (size_t From = 0; From <= Said.size();)
		{
			size_t To = Said.find('+', From);
			if (To == std::string::npos) To = Said.size();
			const std::string One = Said.substr(From, To - From);
			From = To + 1;
			const size_t Colon = One.find(':');
			if (Colon == std::string::npos) return Fail("\"" + One + "\" gives no value after a colon");
			const std::string Which = One.substr(0, Colon), Values = One.substr(Colon + 1);
			const size_t At = Values.find('@');
			const std::string Value = Values.substr(0, At), Where = At == std::string::npos ? std::string() : Values.substr(At + 1);
			const size_t Point = Which.rfind('.');
			if (Point == std::string::npos || Point == 0 || Point + 2 != Which.size()) return Fail("\"" + One + "\" names no part (.x .y .z .w) of a number");
			Ask A;
			A.Name = Which.substr(0, Point);
			A.Part = PartOf(Which[Point + 1]);
			if (A.Part < 0) return Fail("\"" + One + "\" names no part (.x .y .z .w) of a number");
			for (const char C : A.Name)
			{
				const bool bLetter = (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') || C == '_';
				if (!bLetter) return Fail("\"" + A.Name + "\" is no number's name (letters, digits and underscores)");
			}
			if (!Plain(Value)) return Fail("\"" + Value + "\" is no plain number");
			A.Value = static_cast<float>(std::atof(Value.c_str()));
			if (At != std::string::npos)
			{
				if (!Plain(Where)) return Fail("\"" + Where + "\" is no plain number");
				A.bOnly = true;
				A.Was = static_cast<float>(std::atof(Where.c_str()));
			}
			for (const Ask& Earlier : Out)
			{
				if (Earlier.Name == A.Name && Earlier.Part == A.Part) return Fail("\"" + Which + "\" is asked twice");
			}
			Out.push_back(A);
		}
		return true;
	}

	/** A paint's four parts with every ask of that name laid on them, one that says where only where the part is that.
	 * Whether any part changed (by more than a millionth). */
	inline bool Lay(const std::vector<Ask>& Asks, const std::string& Name, float Parts[4])
	{
		bool bChanged = false;
		for (const Ask& A : Asks)
		{
			if (A.Name != Name) continue;
			if (A.bOnly && (Parts[A.Part] - A.Was > 1e-3f || Parts[A.Part] - A.Was < -1e-3f)) continue;
			const float Off = Parts[A.Part] - A.Value;
			if (Off > 1e-6f || Off < -1e-6f) bChanged = true;
			Parts[A.Part] = A.Value;
		}
		return bChanged;
	}

	/** The names asked, each once, in the order first said. */
	inline std::vector<std::string> Names(const std::vector<Ask>& Asks)
	{
		std::vector<std::string> Out;
		for (const Ask& A : Asks)
		{
			bool bHave = false;
			for (const std::string& Each : Out) bHave = bHave || Each == A.Name;
			if (!bHave) Out.push_back(A.Name);
		}
		return Out;
	}
}
