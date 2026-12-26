// A live sea battle played by itself (see SeaLiveDrive.h).

#include "Battle/SeaLiveDrive.h"

#include "Battle/SeaDirector.h"

#include <algorithm>
#include <sstream>

namespace SeaLive
{
	namespace
	{
		/** The camera's name for a key of the text. */
		SeaFreeEye::KeyName CameraKey(const std::string& Name)
		{
			using SeaFreeEye::KeyName;
			return Name == "W" ? KeyName::W : Name == "A" ? KeyName::A : Name == "S" ? KeyName::S : Name == "D" ? KeyName::D : Name == "Q" ? KeyName::Q : Name == "E" ? KeyName::E : KeyName::Other;
		}
	}

	bool ReadDrive(const std::string& Text, Drive& Out, std::string& OutWhy)
	{
		struct Known
		{
			const char* Verb;
			size_t Words;
		};
		static const Known Verbs[] = { { "press", 1 }, { "key", 1 }, { "down", 1 }, { "up", 1 }, { "pick", 2 }, { "order", 2 }, { "wheel", 1 }, { "slide", 2 }, { "twist", 1 }, { "picture", 1 }, { "quit", 0 } };
		Out = Drive();
		std::istringstream Lines(Text);
		std::string Line;
		for (int Number = 1; std::getline(Lines, Line); ++Number)
		{
			std::istringstream Words(Line.substr(0, Line.find('#')));
			std::string When;
			DriveStep Step;
			if (!(Words >> When)) continue;
			const auto Bad = [&](const std::string& Why)
			{
				OutWhy = "line " + std::to_string(Number) + ": " + Why;
				Out = Drive();
				return false;
			};
			std::string Seconds = When;
			if (When[0] == '@' || When[0] == '+')
			{
				Step.Clock = When[0] == '@' ? DriveStep::When::Battle : DriveStep::When::After;
				Seconds = When.substr(1);
			}
			else if (When.rfind("over", 0) == 0)
			{
				Step.Clock = DriveStep::When::Over;
				Seconds = When == "over" ? "0" : When[4] == '+' ? When.substr(5) : std::string();
			}
			else if (When.rfind("shot:", 0) == 0)
			{
				const size_t Plus = When.find('+');
				Step.Clock = DriveStep::When::Shot;
				Step.Shot = When.substr(5, Plus == std::string::npos ? Plus : Plus - 5);
				std::replace(Step.Shot.begin(), Step.Shot.end(), '-', ' ');
				Seconds = Plus == std::string::npos ? "0" : When.substr(Plus + 1);
				bool bKnown = false;
				for (int What = 0; What < static_cast<int>(SeaDirector::Kind::Count); ++What) bKnown |= Step.Shot == SeaDirector::NameOf(static_cast<SeaDirector::Kind>(What));
				if (!bKnown || Step.Shot.empty()) return Bad("no such shot as \"" + Step.Shot + "\"");
			}
			char* End = nullptr;
			Step.At = std::strtod(Seconds.c_str(), &End);
			if (Seconds.empty() || *End != '\0') return Bad("no time in \"" + When + "\"");
			if (!(Words >> Step.Verb)) return Bad("nothing to do");
			for (std::string Word; Words >> Word;) Step.Words.push_back(Word);
			const Known* Is = nullptr;
			for (const Known& One : Verbs)
				if (Step.Verb == One.Verb) Is = &One;
			if (!Is) return Bad("no such thing to do as \"" + Step.Verb + "\"");
			if (Step.Words.size() < Is->Words) return Bad("\"" + Step.Verb + "\" wants more words");
			Out.Steps.push_back(Step);
		}
		return true;
	}

	void SidesOf(const SeaShow::Show& Show, const std::vector<SeaAdmiral::Stand>& Stands, std::vector<int>& Out)
	{
		Out.clear();
		for (const SeaAdmiral::Stand& Stand : Stands)
		{
			int Side = -1;
			for (const SeaShow::ShipOut& Ship : Show.Ships())
				if (Ship.Piece == Stand.Piece) { Side = Ship.Side; break; }
			Out.push_back(Side);
		}
	}

	bool Do(const DriveStep& Step, const Bench& At)
	{
		if (!At.Desk || !At.Hands) return false;
		SeaAdmiral::Desk& Desk = *At.Desk;
		const std::string First = Step.Words.empty() ? std::string() : Step.Words[0];
		if (Step.Verb == "press") return At.Night && First != "film" ? At.Night->Press(First) : Desk.Press(First);
		if (Step.Verb == "key")
		{
			if (At.Night && At.Night->Key(First, true, false, false, false))
			{
				At.Night->Key(First, false, false, false, false);
				return true;
			}
			const bool bTook = Desk.Key(First, true, false, false, false);
			Desk.Key(First, false, false, false, false);
			return bTook;
		}
		if (Step.Verb == "down" || Step.Verb == "up") return SeaFreeEye::KeyEvent(*At.Hands, CameraKey(First), Step.Verb == "down", false, false) == SeaFreeEye::KeyTaken::Mine;
		if (Step.Verb == "wheel") At.Hands->Wheel += Step.Number(0);
		if (Step.Verb == "twist") At.Hands->Twist += Step.Number(0);
		if (Step.Verb == "slide")
		{
			At.Hands->SlideRight += Step.Number(0);
			At.Hands->SlideAhead += Step.Number(1);
		}
		if (Step.Verb != "pick" && Step.Verb != "order") return true;
		// (a place of the window: a share of it, or the nth leading ship of a side as she stands in the picture)
		double U = Step.Number(1), V = Step.Number(2), Deep = 0.0;
		if (First != "sea")
		{
			if (!At.Stands || !At.Sides || !At.Glass.OnScreen) return false;
			int Left = static_cast<int>(Step.Number(1));
			bool bFound = false;
			for (size_t K = 0; K < At.Stands->size() && K < At.Sides->size() && !bFound; ++K)
			{
				const SeaAdmiral::Stand& Stand = (*At.Stands)[K];
				if (!Stand.bShown || ((*At.Sides)[K] == At.MySide) != (First == "mine") || Left-- > 0) continue;
				bFound = At.Glass.OnScreen(Stand.X, Stand.Y, 4.0, U, V, Deep);
				if (!bFound) return false;
			}
			if (!bFound) return false;
		}
		if (!(U > 0.0 && U < 1.0 && V > 0.0 && V < 1.0)) return false;
		const int Button = Step.Verb == "pick" ? 0 : 1;
		if (At.Night)
		{
			At.Night->Move(U * At.Wide, V * At.High);
			const bool bDown = At.Night->Down(Button, U * At.Wide, V * At.High, false, false);
			return At.Night->Up(Button, U * At.Wide, V * At.High) || bDown;
		}
		Desk.Move(U * At.Wide, V * At.High);
		const bool bTook = Desk.Down(Button, U * At.Wide, V * At.High, false, false);
		return Desk.Up(Button, U * At.Wide, V * At.High) || bTook;
	}
}
