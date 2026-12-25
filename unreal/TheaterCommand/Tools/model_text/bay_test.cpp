// The air battle's own lines for an aircraft's file (Battle/AirBattle.cpp, from CVarAirFileOnce to the end of BayOf,
// cut out by run.sh into bay_slice.inl), built on hand-written stand-ins (bay_shim.h) and tried with the switch
// tc.Speed.AirFileOnce off and on: every model file of the build and a row of made-up ones must give the bay's
// reader the same answer, the same parts and the same part of every point, and each reader the same text.

#include "bay_shim.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>

namespace AirParts
{
	static FString Wide(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}
#include "bay_slice.inl"
}

namespace
{
	long long Checks = 0;
	int Wrong = 0;

	void Expect(bool bRight, const std::string& What)
	{
		++Checks;
		if (!bRight)
		{
			++Wrong;
			if (Wrong <= 40)
			{
				std::printf("WRONG: %s\n", What.c_str());
			}
		}
	}

	double Now()
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	bool Same(const LandJson::Json& A, const LandJson::Json& B)
	{
		if (A.Kind != B.Kind)
		{
			return false;
		}
		switch (A.Kind)
		{
		case LandJson::Json::Type::Null: return true;
		case LandJson::Json::Type::Bool: return A.Flag == B.Flag;
		case LandJson::Json::Type::Number: return A.Value == B.Value;
		case LandJson::Json::Type::String: return A.Text == B.Text;
		case LandJson::Json::Type::Array:
			if (A.Items.size() != B.Items.size()) { return false; }
			for (size_t K = 0; K < A.Items.size(); ++K)
			{
				if (!Same(A.Items[K], B.Items[K])) { return false; }
			}
			return true;
		case LandJson::Json::Type::Object:
			if (A.Keys != B.Keys) { return false; }
			for (size_t K = 0; K < A.Values.size(); ++K)
			{
				if (!Same(A.Values[K], B.Values[K])) { return false; }
			}
			return true;
		}
		return false;
	}

	/** What the bay's reader is given for a kind, with the switch as it stands. */
	struct FBay
	{
		bool bHas = false;
		TSharedPtr<FJsonObject> Held;
		const TArray<TSharedPtr<FJsonValue>>* Parts = nullptr;
		TArray<int32> Part;
	};

	FBay Ask(const std::string& Kind, int32 Switch)
	{
		AirParts::CVarAirFileOnce.Value = Switch;
		FBay Out;
		Out.bHas = AirParts::BayOf(FString(Kind.c_str()), Out.Held, Out.Parts, Out.Part);
		AirParts::ForgetModelFileTexts();
		return Out;
	}

	bool SameBay(const FBay& A, const FBay& B)
	{
		if (A.bHas != B.bHas)
		{
			return false;
		}
		if (!A.bHas)
		{
			return true;
		}
		if (A.Part.Its != B.Part.Its || !A.Parts || !B.Parts || A.Parts->Num() != B.Parts->Num())
		{
			return false;
		}
		for (int32 K = 0; K < A.Parts->Num(); ++K)
		{
			if (!Same(*(*A.Parts)[K]->Node, *(*B.Parts)[K]->Node))
			{
				return false;
			}
		}
		return true;
	}

	std::string TextOf(const std::string& Kind, int32 Switch, bool& bRead)
	{
		AirParts::CVarAirFileOnce.Value = Switch;
		const std::shared_ptr<const std::string> Held = AirParts::ModelFileText(FPaths::ProjectContentDir() / TEXT("Models") / (FString(Kind.c_str()) + TEXT(".json")));
		AirParts::ForgetModelFileTexts();
		bRead = static_cast<bool>(Held);
		return Held ? *Held : std::string();
	}

	void Write(const std::string& Path, const std::string& Bytes)
	{
		std::ofstream Out(Path, std::ios::binary);
		Out.write(Bytes.data(), static_cast<std::streamsize>(Bytes.size()));
	}

	/** Made-up files. bSame: the switch must change nothing. Not bSame: the one known difference (BayOf's comment):
	 * a fault elsewhere in the file, which the tree refused the whole file for and the short way never sees. */
	void MadeUp(const std::string& Scratch)
	{
		// (Has: whether the bay's reader is given a bay, 1 or 0; -1 where that is the tree's to say: its way with letters'
		// case, or with a name written with an escape)
		struct FCase { const char* Name; std::string Bytes; bool bSame; int Has; };
		const std::string Good = "{\"name\":\"x\",\"parts\":[{\"name\":\"bayL\",\"hinge\":[0,1,2]},{\"name\":\"bomb\"}],\"near\":{\"points\":[0.5,1,2],\"part\":[0,0,1,2,1]},\"far\":{}}";
		const FCase Cases[] = {
			{ "good", Good, true, 1 },
			{ "spaced", "  {\n \"parts\" : [ {\"name\":\"a\"} ] ,\n \"near\" : { \"part\" : [ 1 , 2 ,3 ] } }\n", true, 1 },
			{ "noparts", "{\"near\":{\"part\":[0,1]}}", true, 0 },
			{ "nonear", "{\"parts\":[{}]}", true, 0 },
			{ "nopart", "{\"parts\":[{}],\"near\":{\"points\":[1]}}", true, 0 },
			{ "partsnotlist", "{\"parts\":{\"a\":1},\"near\":{\"part\":[0,1]}}", true, 0 },
			{ "nearnotobject", "{\"parts\":[{}],\"near\":[1,2]}", true, 0 },
			{ "partnotlist", "{\"parts\":[{}],\"near\":{\"part\":7}}", true, 0 },
			{ "emptypart", "{\"parts\":[{}],\"near\":{\"part\":[]}}", true, 1 },
			{ "emptyparts", "{\"parts\":[],\"near\":{\"part\":[0]}}", true, 1 },
			{ "fractions", "{\"parts\":[{}],\"near\":{\"part\":[0,1.0,2.9,-3.5,4e0,12345678901]}}", true, 1 },
			{ "oddlist", "{\"parts\":[{}],\"near\":{\"part\":[0,\"1\",null,true,[2],{}]}}", true, 1 },
			{ "minusnought", "{\"parts\":[{}],\"near\":{\"part\":[-0,0,-1]}}", true, 1 },
			{ "twice", "{\"parts\":[{\"name\":\"first\"}],\"parts\":[{\"name\":\"last\"},{}],\"near\":{\"part\":[0]}}", true, 1 },
			{ "twicenear", "{\"parts\":[{}],\"near\":{\"part\":[0]},\"near\":{\"part\":[1,2]}}", true, 1 },
			{ "twicepart", "{\"parts\":[{}],\"near\":{\"part\":[0],\"part\":[1,2]}}", true, 1 },
			{ "shouted", "{\"PARTS\":[{}],\"near\":{\"part\":[0]}}", true, -1 },
			{ "shoutednear", "{\"parts\":[{}],\"Near\":{\"part\":[0]}}", true, -1 },
			{ "shoutedpart", "{\"parts\":[{}],\"near\":{\"Part\":[0,1]}}", true, -1 },
			{ "bothcases", "{\"parts\":[{\"name\":\"low\"}],\"Parts\":[{\"name\":\"high\"}],\"near\":{\"part\":[0]}}", true, 1 },
			{ "escapedname", "{\"p\\u0061rts\":[{}],\"near\":{\"part\":[0]}}", true, -1 },
			{ "inside", "{\"other\":{\"parts\":[{}],\"near\":{\"part\":[0]}}}", true, 0 },
			{ "instring", "{\"about\":\"\\\"parts\\\":[1],\\\"near\\\":{}\",\"parts\":[{}],\"near\":{\"about\":\"}{\",\"part\":[5]}}", true, 1 },
			{ "mark", std::string("\xEF\xBB\xBF") + Good, true, 1 },
			{ "letters", "{\"about\":\"Bf 109 \xC3\xBC\",\"parts\":[{}],\"near\":{\"part\":[0,1]}}", true, 1 },
			{ "nought", std::string("{\"parts\":[{}],\"near\":{\"part\":[0,1]}}") + std::string(1, '\0') + "tail", true, 1 },
			{ "empty", "", true, 0 },
			{ "notobject", "[1,2,3]", true, 0 },
			{ "cutshort", "{\"parts\":[{}],\"near\":{\"part\":[0,1]", true, 0 },
			{ "partsbroken", "{\"parts\":[{},,],\"near\":{\"part\":[0,1]}}", true, 0 },
			{ "partbroken", "{\"parts\":[{}],\"near\":{\"part\":[0,,1]}}", true, 0 },
			{ "nearbroken", "{\"parts\":[{}],\"near\":{\"part\":[0,1],}}", true, 0 },
			{ "topbroken", "{\"parts\":[{}],\"near\":{\"part\":[0,1]},}", true, 0 },
			{ "tail", "{\"parts\":[{}],\"near\":{\"part\":[0,1]}} x", true, 0 },
			// (the known difference: a fault inside a value that is not asked for)
			{ "faultelsewhere", "{\"parts\":[{}],\"near\":{\"points\":[1,,2],\"part\":[0,1]}}", false, 1 },
		};
		std::filesystem::create_directories(Scratch + "/Models");
		const std::string Before = Shim::ContentDir;
		Shim::ContentDir = Scratch;
		for (const FCase& Each : Cases)
		{
			Write(Scratch + "/Models/" + Each.Name + ".json", Each.Bytes);
		}
		for (int Way = 0; Way < 4; ++Way)
		{
			Shim::bCaseBlind = (Way & 1) != 0;
			Shim::bLastWins = (Way & 2) != 0;
			const std::string How = std::string(Shim::bCaseBlind ? " (a tree blind to case" : " (a tree that minds case") + (Shim::bLastWins ? ", the last of two)" : ", the first of two)");
			for (const FCase& Each : Cases)
			{
				const FBay Off = Ask(Each.Name, 0);
				const FBay On = Ask(Each.Name, 1);
				Expect(SameBay(Off, On) == Each.bSame, std::string("made-up file ") + Each.Name + How + (Each.bSame ? ": the switch changes what the bay's reader is given" : ": the known difference is gone; BayOf's comment and this row say otherwise"));
				Expect(Each.Has < 0 || On.bHas == (Each.Has == 1), std::string("made-up file ") + Each.Name + How + ": not judged as this row says");
				bool bReadOff = false, bReadOn = false;
				const std::string TextOff = TextOf(Each.Name, 0, bReadOff);
				const std::string TextOn = TextOf(Each.Name, 1, bReadOn);
				Expect(bReadOff && bReadOn && TextOff == TextOn, std::string("made-up file ") + Each.Name + ": the readers are given another text with the switch on");
			}
		}
		Shim::bCaseBlind = Shim::bLastWins = true;
		// (no such file: nothing, both ways, and nothing kept)
		Expect(!Ask("nosuchfile", 0).bHas && !Ask("nosuchfile", 1).bHas, "a file that is not there gives a bay");
		bool bRead = true;
		TextOf("nosuchfile", 1, bRead);
		Expect(!bRead, "a file that is not there gives a text");

		// One shape's readers: five that want the text and the bay's twice, then let go. Off: each opens the file for
		// itself. On: it is opened once. A far file beside it (-TheaterOldVehicles) is kept too; a third puts out the older.
		auto Shape = [](int32 Switch)
		{
			AirParts::CVarAirFileOnce.Value = Switch;
			Shim::Opened = 0;
			const FString Path = FPaths::ProjectContentDir() / TEXT("Models") / TEXT("good.json");
			for (int K = 0; K < 5; ++K)
			{
				const std::shared_ptr<const std::string> Held = AirParts::ModelFileText(Path);
				Expect(static_cast<bool>(Held), "a reader is given no text");
			}
			for (int K = 0; K < 2; ++K)
			{
				TSharedPtr<FJsonObject> Held;
				const TArray<TSharedPtr<FJsonValue>>* Parts = nullptr;
				TArray<int32> Part;
				Expect(AirParts::BayOf(FString("good"), Held, Parts, Part) && Part.Num() == 5 && Parts && Parts->Num() == 2, "the bay's reader is not given the good file's bay");
			}
			AirParts::ForgetModelFileTexts();
			return Shim::Opened;
		};
		Expect(Shape(0) == 7, "switch off: a shape's seven readers do not each open the file, as before");
		Expect(Shape(1) == 1, "switch on: a shape's seven readers open the file more than once");
		AirParts::CVarAirFileOnce.Value = 1;
		Shim::Opened = 0;
		const FString A = FPaths::ProjectContentDir() / TEXT("Models") / TEXT("good.json");
		const FString B = FPaths::ProjectContentDir() / TEXT("Models") / TEXT("spaced.json");
		const FString C = FPaths::ProjectContentDir() / TEXT("Models") / TEXT("fractions.json");
		const std::shared_ptr<const std::string> HeldA = AirParts::ModelFileText(A);
		AirParts::ModelFileText(B);
		AirParts::ModelFileText(A);
		AirParts::ModelFileText(B);
		Expect(Shim::Opened == 2, "two files asked for in turn are not both kept");
		AirParts::ModelFileText(C); // (puts out the older, A)
		AirParts::ModelFileText(B);
		Expect(Shim::Opened == 3, "a third file puts out the newer of the two kept");
		AirParts::ModelFileText(A);
		Expect(Shim::Opened == 4, "the older of two kept is not the one put out");
		Expect(HeldA && *HeldA == Good, "a text held by its reader is changed when it is put out");
		AirParts::ForgetModelFileTexts();
		Expect(!AirParts::ModelFileTexts().Texts[0] && !AirParts::ModelFileTexts().Texts[1], "texts are kept after the shape is made");
		AirParts::ModelFileText(A);
		Expect(Shim::Opened == 5, "a text is still had after it was let go");
		AirParts::ForgetModelFileTexts();
		Shim::ContentDir = Before;
	}
}

int main(int Count, char** Words)
{
	if (Count < 3)
	{
		std::printf("usage: bay_test <the build's Content> <a scratch folder>\n");
		return 2;
	}
	MadeUp(Words[2]);
	const long long MadeChecks = Checks;
	Shim::ContentDir = Words[1];
	const std::filesystem::path Models = std::filesystem::path(Words[1]) / "Models";
	std::vector<std::string> Kinds;
	for (const std::filesystem::directory_entry& Each : std::filesystem::recursive_directory_iterator(Models))
	{
		if (Each.is_regular_file() && Each.path().extension() == ".json")
		{
			std::string Kind = std::filesystem::relative(Each.path(), Models).generic_string();
			Kinds.push_back(Kind.substr(0, Kind.size() - 5));
		}
	}
	int WithBay = 0;
	double OffSeconds = 0.0, OnSeconds = 0.0;
	for (const std::string& Kind : Kinds)
	{
		double Began = Now();
		const FBay Off = Ask(Kind, 0);
		OffSeconds += Now() - Began;
		Began = Now();
		const FBay On = Ask(Kind, 1);
		OnSeconds += Now() - Began;
		Expect(SameBay(Off, On), Kind + ": the switch changes what the bay's reader is given");
		WithBay += On.bHas ? 1 : 0;
		bool bReadOff = false, bReadOn = false;
		const std::string TextOff = TextOf(Kind, 0, bReadOff);
		const std::string TextOn = TextOf(Kind, 1, bReadOn);
		Expect(bReadOff && bReadOn && TextOff == TextOn, Kind + ": the readers are given another text with the switch on");
	}
	std::printf("the air battle's own lines on stand-ins: %lld made-up checks; %zu model files, %d with a bay: %lld checks\n", MadeChecks, Kinds.size(), WithBay, Checks);
	std::printf("  the bay's reader over every file, switch off: %.0f ms; on: %.0f ms (stand-in tree, not the engine's)\n", OffSeconds * 1000.0, OnSeconds * 1000.0);
	if (Wrong > 0 || Kinds.size() < 100 || WithBay < 40)
	{
		std::printf("FAIL: %d wrong%s\n", Wrong, Kinds.size() < 100 || WithBay < 40 ? ", or too few model files found" : "");
		return 1;
	}
	std::printf("PASS: with the switch on, every reader is given what it was given before\n");
	return 0;
}
