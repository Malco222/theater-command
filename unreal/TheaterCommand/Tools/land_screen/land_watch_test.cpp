// While he only watches (release 2, the land rule rows `stepback` and `keepup`): Battle/LandBattleWatch.cpp, the scene's own
// part, run over a recorded live battle frame by frame with a stand-in for the actor (watch/Battle/LandBattle.h).
// land_watch_test <battle folder>. stepback.sh builds it and runs it.

#include "Battle/LandBattle.h"

#include "Battle/LandBattleState.h"
#include "Battle/LandJson.h"
#include "Battle/LandLive.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <string>

std::wstring FCommandLine::Given;
std::wstring FPaths::Content;
double FPlatformTime::Now = 100.0;
std::set<std::wstring> FLandLive::On;

#if __has_include("Battle/LandSoldiers.h")
struct LandSoldiers::FAhead::FOne {};
LandSoldiers::FAhead::~FAhead() = default;
#endif

namespace
{
	int Bad = 0;
	void Check(bool bGood, const std::string& Words)
	{
		std::printf("  %s %s\n", bGood ? "ok  " : "FAIL", Words.c_str());
		Bad += bGood ? 0 : 1;
	}

	/** His battle at From battle seconds, seen from his own view over his line, and played on by Run. */
	struct Scene
	{
		ALandBattle Battle;
		FLandBattleState* S = nullptr;

		Scene(const std::string& Folder, double From, const std::set<std::wstring>& Rows)
		{
			FLandLive::On = Rows;
			Battle.State = MakeUnique<FLandBattleState>();
			Battle.Live = MakeShared<FLandLive>();
			S = Battle.State.Get();
			std::string Header, Error, Line;
			LandFeed::Grown Grown;
			if (!LandJson::ReadFile(Folder + "/header.json", Header) || !LandFeed::ReadRecording(Header, S->Rec, Error))
			{
				std::printf("%s: %s\n", Folder.c_str(), Error.c_str());
				std::exit(2);
			}
			std::ifstream In(Folder + "/deltas.jsonl");
			while (std::getline(In, Line) && (Line.empty() || LandFeed::AppendDelta(Line, S->Rec, Grown, Error))) {}
			S->Battle = From;
			S->Speed = S->SpeedNow = 1.0;
			S->bFreeView = true;
			S->General.bOn = true;
			LandCommand::General& Clip = S->General.Clipboard;
			Clip.Begin(S->Rec);
			Clip.Update(S->Rec, From);
			double X = 0.0, Y = 0.0, N = 0.0;
			for (const LandCommand::Tag& T : Clip.Tags())
			{
				if (T.bMine && T.bOrderable) { X += T.X; Y += T.Y; N += 1.0; }
			}
			S->EyeWorld.Height = [this](double Px, double Py) { return S->Rec.Ground.HeightAt(Px, Py); };
			LandGeneralEye::Settings Set;
			Set.bLowByHand = Set.bStopShort = true;
			S->bGeneralEye = S->GeneralEye.Begin(S->Rec, S->EyeWorld, LandPlay::Vec(X / N, Y / N, 0.0), Clip.Side() == 1 ? UE_DOUBLE_PI : 0.0, 120.0, Set);
		}

		/** So many real seconds, the frames in the scene's own order: what he does this frame, the watch, his view. */
		void Run(double Seconds, const std::function<void(FLandBattleState&)>& Does = {})
		{
			constexpr double Real = 1.0 / 60.0;
			for (int F = 0; F < static_cast<int>(Seconds / Real + 0.5); ++F)
			{
				S->Battle = std::min(S->Battle + 0.5 * Real * S->Speed, S->Rec.End - 1.0);
				S->General.Clipboard.Update(S->Rec, S->Battle);
				S->GeneralIn = LandGeneralEye::Input();
				if (Does)
				{
					Does(*S);
				}
				Battle.TickWatch(Real);
				Battle.KeepUp(Real);
				S->Pose = S->GeneralEye.Update(S->GeneralIn, Real, S->Battle);
			}
		}
		double Moved(double FromX, double FromY) const { return std::hypot(S->GeneralEye.LookAt().X - FromX, S->GeneralEye.LookAt().Y - FromY); }
	};
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::printf("usage: land_watch_test <battle folder>\n");
		return 2;
	}
	const std::string Folder = Argv[1];
	const std::set<std::wstring> None, Back = { L"stepback" }, Keep = { L"keepup" };
	constexpr double From = 60.0;

	std::printf("his screen steps aside\n");
	{
		Scene A(Folder, From, None);
		const double X = A.S->GeneralEye.LookAt().X, Y = A.S->GeneralEye.LookAt().Y;
		A.Run(30.0);
		Check(A.S->Rest.Away() == 0.0 && A.S->Note.empty() && !A.S->KeepUp.IsOn(), "both rows off: his screen stays, nothing is said");
		Check(A.Moved(X, Y) < 1e-6 && !A.Battle.KeepUpOffered() && !A.Battle.SwitchKeepUp(), "and his view stands where it stood; J keeps its old meaning");
	}
	{
		Scene A(Folder, From, Back);
		A.Run(6.5);
		Check(A.S->Rest.Away() == 0.0, "after 6.5 seconds all of it is there");
		A.Run(2.5);
		Check(A.S->Rest.Away() == 1.0, "after 9 it is away");
		A.S->bRestTouched = true;
		A.Run(0.3);
		Check(A.S->Rest.Away() == 0.0 && !A.S->bRestTouched, "he touches something: back within 0.3 seconds");
		A.Run(20.0, [](FLandBattleState& S) { S.GeneralIn.PanAhead = 1.0; });
		Check(A.S->Rest.Away() == 0.0, "it stays while a key that moves the view is held");
		A.Run(20.0, [](FLandBattleState& S) { S.GeneralIn.EdgeRight = -0.4; });
		Check(A.S->Rest.Away() == 0.0, "and while the pointer at the screen's edge moves it");
		A.S->FieldHover = 1;
		A.Run(12.0);
		const bool bStill = A.S->Rest.Away() == 0.0;
		A.Run(4.0);
		Check(bStill && A.S->Rest.Away() == 1.0, "his pointer left on a unit: twice the wait");
		A.S->FieldHover = -1;
		A.S->Speed = 0.0;
		A.Run(20.0);
		Check(A.S->Rest.Away() == 0.0, "a battle he has stopped keeps his screen");
		A.S->Speed = 1.0;
		A.Run(20.0);
		A.S->General.bAllBackAsk = true;
		A.Run(0.5);
		Check(A.S->Rest.Away() == 0.0, "a question brings it back");
		A.S->General.bAllBackAsk = false;
		A.Run(20.0);
		A.S->AfterUp = 0.5;
		A.Run(0.5);
		Check(A.S->Rest.Away() == 0.0, "so does a broken army's");
		A.S->AfterUp = 0.0;
		A.Run(20.0);
		A.S->bCard = true;
		A.Run(0.5);
		Check(A.S->Rest.Away() == 0.0, "and the result's card");
		A.S->bCard = false;
		A.Run(20.0);
		A.S->General.bFilm = true;
		A.Run(20.0);
		Check(A.S->Rest.Away() == 0.0, "the film has a screen of its own");
		A.S->General.bFilm = false;
		A.S->General.bBox = true;
		A.Run(20.0);
		Check(A.S->Rest.Away() == 0.0, "it stays while he drags");
		A.S->General.bBox = false;
		A.Battle.bLiveBroken = true;
		A.Run(20.0);
		Check(A.S->Rest.Away() == 0.0, "and where the battle has broken off");
	}

	{
		// (a man who only watched never saw YOUR ARMY IS NEAR BREAKING: 26 December 2026)
		Scene A(Folder, From, Back);
		A.S->Words.BreakOwn = 0.4;
		A.Run(9.0);
		Check(A.S->Rest.Away() == 1.0 && A.S->Rest.Keeps() == 0.0, "a quiet battle: nothing of the top bar stays");
		A.S->Words.BreakOwn = 0.8;
		A.Run(1.0);
		Check(A.S->Rest.Away() == 1.0 && A.S->Rest.Keeps() == 1.0, "his army near breaking: the words that say so come back by themselves, the rest stays away");
		A.S->Words.BreakOwn = 0.6;
		A.Run(1.0);
		Check(A.S->Rest.Keeps() == 0.0, "and go again once it stands better");
	}

	std::printf("a quiet stretch passes by itself\n");
	{
		// (the row quietpass: the scene's own clock says how long it has been quiet; here it is put on)
		const auto Quiet = [](FLandBattleState& S) { S.QuietFor = 10.0; };
		Scene A(Folder, From, { L"quietpass" });
		A.Run(14.9, Quiet);
		const bool bEarly = A.Battle.Passed == 0 && A.S->QuietPass.Counts() == 0 && A.S->QuietPass.Says() == "SKIP AHEAD";
		A.Run(1.0, Quiet);
		Check(bEarly && A.S->QuietPass.Counts() == 5 && A.S->QuietPass.Says() == "SKIPPING AHEAD IN 5. MOVE THE MOUSE TO STAY", "nothing for fifteen seconds, then the plate counts from five");
		A.Run(3.5, Quiet);
		const bool bLast = A.Battle.Passed == 0 && A.S->QuietPass.Counts() == 1;
		A.Run(1.0, Quiet);
		Check(bLast && A.Battle.Passed == 1 && A.Battle.Pressed == 0 && A.S->QuietPass.Counts() == 0, "after twenty it goes, once, and not as a press of his");
		A.Run(18.0, Quiet);
		A.S->bRestTouched = true;
		A.Run(18.0, Quiet);
		Check(A.Battle.Passed == 1, "he touches something: the wait begins anew");
		// (he has just stopped a count: it stays stopped however long it is quiet, until something has happened)
		A.Run(60.0, Quiet);
		Check(A.Battle.Passed == 1 && A.S->QuietPass.Says() == "SKIP AHEAD", "a count he stopped does not begin again in the same quiet");
		A.Run(1.0, [](FLandBattleState& S) { S.QuietFor = 0.0; });
		A.Run(16.0, Quiet);
		Check(A.S->QuietPass.Counts() > 0, "after a fight the next quiet counts again");
		A.Run(40.0, [](FLandBattleState& S) { S.QuietFor = 0.0; });
		Check(A.Battle.Passed == 1, "and never while something happens");
		const int Was = A.Battle.Passed;
		A.S->Speed = 0.0;
		A.Run(40.0, Quiet);
		A.S->Speed = 1.0;
		A.S->General.bAllBack = true;
		A.Run(40.0, Quiet);
		A.S->General.bAllBack = false;
		A.S->General.bFilm = true;
		A.Run(40.0, Quiet);
		A.S->General.bFilm = false;
		A.Battle.bMoments = false;
		A.Run(40.0, Quiet);
		Check(A.Battle.Passed == Was, "nor in a battle he has stopped, while his army falls back, in the film view, or without the key N");
		Scene B(Folder, From, Back);
		B.Run(60.0, Quiet);
		Check(B.Battle.Passed == 0 && B.S->QuietPass.Says() == "SKIP AHEAD", "without the row it waits for the key");
		// (a new player's first battle: a staff note is up all the while)
		const auto NoteUp = [](FLandBattleState& S, const char* Id)
		{
			FieldNotes::Words Words;
			FieldNotes::Note One;
			One.Id = Id;
			One.When = "any";
			Words.Notes.push_back(One);
			S.FieldDesk.Begin(Words, FieldNotes::Book(), true);
			FieldNotes::Facts Facts;
			Facts.bGeneral = true;
			for (int K = 0; K < 8; ++K)
			{
				Facts.Real = 100.0 + 0.5 * K;
				S.FieldDesk.Tick(Facts);
			}
		};
		Scene C(Folder, From, { L"quietpass" });
		NoteUp(*C.S, "quiet");
		C.Run(19.0, Quiet);
		const bool bReads = C.S->FieldDesk.Current() && C.Battle.Passed == 0;
		C.Run(2.0, Quiet);
		Check(bReads && C.Battle.Passed == 1, "under the note that says it skips itself, it does");
		Scene D(Folder, From, { L"quietpass" });
		NoteUp(*D.S, "pick");
		D.Run(39.0, Quiet);
		const bool bHeld = D.S->FieldDesk.Current() && D.Battle.Passed == 0;
		D.Run(2.0, Quiet);
		Check(bHeld && D.Battle.Passed == 1, "under any other after forty seconds: he has read it by then");
	}

	std::printf("his view keeps up\n");
	{
		Scene A(Folder, From, Keep);
		const double X = A.S->GeneralEye.LookAt().X, Y = A.S->GeneralEye.LookAt().Y;
		A.Run(10.0);
		Check(A.S->Rest.Away() == 0.0 && !A.S->KeepUp.IsOn() && A.Moved(X, Y) < 1e-6 && A.Battle.KeepUpOffered(), "a view he brought there himself is left alone until he asks");
		const bool bBegan = A.Battle.SwitchKeepUp();
		Check(bBegan && A.S->KeepUp.IsOn() && !A.S->Note.empty(), "J with no unit in hand: it begins, and says so (" + A.S->Note + ")");
		A.Run(40.0);
		const LandFeed::Block* const With = A.S->Rec.BlockOf(A.S->KeepUp.With());
		const LandCommand::Tag* const Tag = With ? A.S->General.Clipboard.TagOf(With->Id) : nullptr;
		Check(Tag && Tag->bMine && A.Moved(Tag->X, Tag->Y) < 350.0, "it is with a unit of his" + (With ? " (" + With->Short + ")" : std::string()));
		Check(A.S->GeneralEye.FollowingAt() == A.S->KeepUp.Number(), "his camera follows the place it is handed");
		for (const LandCommand::Tag& T : A.S->General.Clipboard.Tags())
		{
			if (T.bMine && T.bOrderable && T.Block != A.S->KeepUp.With())
			{
				A.Run(0.02, [&T](FLandBattleState& S) { S.GeneralIn.GoBlock = T.Block; });
				A.Run(6.0);
				Check(A.S->KeepUp.IsOn() && A.S->KeepUp.With() == T.Block, "a unit he asks for: it goes there and stays with it");
				break;
			}
		}
		A.S->Note.clear();
		A.S->bKeepUpTold = false;
		A.Run(0.5, [](FLandBattleState& S) { S.GeneralIn.PanRight = 1.0; });
		Check(!A.S->KeepUp.IsOn() && !A.S->Note.empty(), "he moves the view: it lets go, and says how to have it back (" + A.S->Note + ")");
		A.Run(3.0);
		const double Px = A.S->GeneralEye.LookAt().X, Py = A.S->GeneralEye.LookAt().Y;
		A.Run(20.0);
		Check(A.Moved(Px, Py) < 1e-6, "and from then on his view stands where he put it");
		A.S->Note.clear();
		A.Battle.SwitchKeepUp();
		A.S->Note.clear();
		A.Run(0.5, [](FLandBattleState& S) { S.GeneralIn.PanRight = 1.0; });
		Check(!A.S->KeepUp.IsOn() && A.S->Note.empty(), "the second time it lets go without a word");
	}
	{
		Scene A(Folder, From, Keep);
		A.Run(0.02, [](FLandBattleState& S)
		{
			S.GeneralIn.bOpen = true;
			S.GeneralIn.OpenAt = S.GeneralEye.LookAt();
			S.GeneralIn.OpenAt.Y += 40.0;
			S.GeneralIn.OpenUp = 40.0;
		});
		const bool bWaits = !A.S->KeepUp.IsOn();
		A.Run(25.0);
		Check(bWaits && A.S->KeepUp.IsOn() && A.S->Note.empty(), "after the opening shot it begins by itself, once the shot is down");
		A.S->Rec.bSetup = true;
		A.Run(0.1);
		Check(!A.S->KeepUp.IsOn(), "never while he sets up his line");
	}
	std::printf(Bad ? "%d FAILED\n" : "ALL CHECKS PASSED\n", Bad);
	return Bad ? 1 : 0;
}
