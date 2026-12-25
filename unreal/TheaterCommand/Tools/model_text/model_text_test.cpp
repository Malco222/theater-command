// (Waste, 25 December 2026.) Battle/ModelText against a whole tree of every model file in the build: each field it
// finds must be the very value the tree holds, each array of whole numbers it reads the very numbers, and where it
// cannot be sure it must say so. Built and run by run.sh; no engine.
#include "Battle/LandJson.h"
#include "Battle/ModelText.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace
{
	int Wrong = 0;
	long long Checks = 0;

	void Expect(bool bRight, const std::string& What)
	{
		++Checks;
		if (!bRight)
		{
			if (++Wrong <= 25)
			{
				std::printf("WRONG: %s\n", What.c_str());
			}
		}
	}

	bool Same(const LandJson::Json& A, const LandJson::Json& B)
	{
		if (A.Kind != B.Kind) return false;
		switch (A.Kind)
		{
		case LandJson::Json::Type::Null: return true;
		case LandJson::Json::Type::Bool: return A.Flag == B.Flag;
		case LandJson::Json::Type::Number: return A.Value == B.Value;
		case LandJson::Json::Type::String: return A.Text == B.Text;
		case LandJson::Json::Type::Array:
			if (A.Items.size() != B.Items.size()) return false;
			for (size_t K = 0; K < A.Items.size(); ++K)
			{
				if (!Same(A.Items[K], B.Items[K])) return false;
			}
			return true;
		case LandJson::Json::Type::Object:
			if (A.Keys != B.Keys || A.Values.size() != B.Values.size()) return false;
			for (size_t K = 0; K < A.Values.size(); ++K)
			{
				if (!Same(A.Values[K], B.Values[K])) return false;
			}
			return true;
		}
		return false;
	}

	std::string Upper(std::string Text)
	{
		for (char& C : Text)
		{
			if (C >= 'a' && C <= 'z') C = static_cast<char>(C - 'a' + 'A');
		}
		return Text;
	}

	double Now()
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	/** Every field of the object Whole, found in the text at Where, must be the tree's own. Nested objects too, Deep levels down. */
	void Fields(const std::string& File, const std::string& Text, ModelText::Span Where, const LandJson::Json& Whole, int Deep)
	{
		for (size_t K = 0; K < Whole.Keys.size(); ++K)
		{
			const std::string& Key = Whole.Keys[K];
			ModelText::Span Value;
			const ModelText::Found How = ModelText::Field(Text, Where, Key.c_str(), Value);
			Expect(How == ModelText::Found::One && Value.Is(), File + ": field " + Key + " is not found once");
			if (How != ModelText::Found::One)
			{
				continue;
			}
			ModelText::Span Shouted;
			// (asked for in other letters' case: neither found nor called missing, so the caller reads the long way)
			Expect(Upper(Key) == Key || (ModelText::Field(Text, Where, Upper(Key).c_str(), Shouted) == ModelText::Found::Unsure && !Shouted.Is()),
				File + ": field " + Key + " asked for in other letters' case is not left to the long way");
			LandJson::Json Alone;
			std::string Why;
			const bool bRead = LandJson::Parse(Text.substr(Value.Begin, Value.Size()), Alone, Why);
			Expect(bRead && Same(Alone, Whole.Values[K]), File + ": field " + Key + " read alone is not what the whole tree holds");
			// (an array of numbers: read plainly where it is plain, and then the very numbers)
			const LandJson::Json& Held = Whole.Values[K];
			if (Held.IsArray())
			{
				bool bPlain = true;
				for (const LandJson::Json& Item : Held.Items)
				{
					bPlain = bPlain && Item.IsNumber() && Item.Value == static_cast<double>(static_cast<long long>(Item.Value)) && Item.Value > -1e9 && Item.Value < 1e9;
				}
				std::vector<int> Ints;
				const bool bTook = ModelText::PlainInts(Text, Value, Ints);
				Expect(!bTook || bPlain, File + ": " + Key + " was read as plain whole numbers and is not");
				if (bTook)
				{
					bool bEqual = Ints.size() == Held.Items.size();
					for (size_t N = 0; bEqual && N < Ints.size(); ++N)
					{
						bEqual = Ints[N] == static_cast<int>(Held.Items[N].Value);
					}
					Expect(bEqual, File + ": " + Key + " read as plain whole numbers differs from the tree");
				}
				if (Key == "part" || Key == "paints" || Key == "triangles")
				{
					Expect(bTook, File + ": " + Key + " is whole numbers and was not read plainly");
				}
			}
			if (Held.IsObject() && Deep > 0)
			{
				Fields(File + "." + Key, Text, Value, Held, Deep - 1);
			}
		}
		ModelText::Span Nothing;
		Expect(ModelText::Field(Text, Where, "no_such_field_here", Nothing) == ModelText::Found::None && !Nothing.Is(), File + ": a field that is not there is found");
	}

	void Made()
	{
		using ModelText::Found;
		struct FCase { const char* Text; const char* Key; Found How; const char* Value; };
		const FCase Cases[] = {
			{ "{}", "a", Found::None, "" },
			{ "  { }\n", "a", Found::None, "" },
			{ "{\"a\":1}", "a", Found::One, "1" },
			{ "{ \"a\" : [1, 2, {\"a\": 3}] , \"b\":\"x\" }", "a", Found::One, "[1, 2, {\"a\": 3}]" },
			{ "{\"b\":{\"a\":1},\"c\":2}", "a", Found::None, "" }, // (a field of something inside is not the object's own)
			{ "{\"b\":\"}{][\\\"a\\\":7\",\"a\":-2.5e3}", "a", Found::One, "-2.5e3" }, // (brackets and quotes inside a string)
			{ "{\"b\":\"\\\\\",\"a\":true}", "a", Found::One, "true" }, // (a string that ends in a backslash)
			{ "{\"a\":1,\"a\":2}", "a", Found::Unsure, "" }, // (twice: the tree keeps the last)
			{ "{\"a\":1,\"A\":2}", "a", Found::Unsure, "" }, // (twice, letters' case aside: the engine's tree finds either)
			{ "{\"A\":2}", "a", Found::Unsure, "" }, // (once, in other letters' case: whether a tree finds it is the tree's to say)
			{ "{\"A\":2}", "A", Found::One, "2" },
			{ "{\"Ab\":2,\"b\":1}", "aB", Found::Unsure, "" },
			{ "{\"ab\":2,\"AB\":1}", "ab", Found::Unsure, "" },
			{ "{\"\\u0061\":1}", "a", Found::Unsure, "" }, // (a name written with an escape)
			{ "{\"a\":1", "a", Found::Unsure, "" }, // (cut short)
			{ "{\"a\":[1,2}", "a", Found::Unsure, "" },
			{ "{\"a\":\"x}", "a", Found::Unsure, "" },
			{ "{\"a\" 1}", "a", Found::Unsure, "" },
			{ "{\"a\":1 \"b\":2}", "a", Found::Unsure, "" },
			{ "{\"a\":1,}", "a", Found::Unsure, "" },
			{ "{\"a\":}", "a", Found::Unsure, "" },
			{ "[{\"a\":1}]", "a", Found::Unsure, "" }, // (not an object)
			{ "{\"a\":1} x", "a", Found::Unsure, "" },
			{ "{\"ab\":1,\"b\":{\"a\":[{}]},\"a\":null}", "a", Found::One, "null" },
			{ "", "a", Found::Unsure, "" },
		};
		for (const FCase& Each : Cases)
		{
			const std::string Text(Each.Text);
			ModelText::Span Value;
			const Found How = ModelText::Field(Text, ModelText::Top(Text), Each.Key, Value);
			Expect(How == Each.How, std::string("made-up text ") + Each.Text + ": not judged as it must be");
			Expect(How != Found::One ? !Value.Is() : Text.substr(Value.Begin, Value.Size()) == Each.Value, std::string("made-up text ") + Each.Text + ": the value found is not the field's");
		}
		struct FList { const char* Text; bool bPlain; std::vector<int> Ints; };
		const FList Lists[] = {
			{ "[]", true, {} },
			{ "[ ]", true, {} },
			{ "[0]", true, { 0 } },
			{ "[1, 2,3 ,\n 40]", true, { 1, 2, 3, 40 } },
			{ "[-7,-0,123456789]", true, { -7, 0, 123456789 } },
			{ "[1234567890]", false, {} }, // (ten digits: not taken)
			{ "[1.0]", false, {} },
			{ "[1e2]", false, {} },
			{ "[01]", false, {} },
			{ "[+1]", false, {} },
			{ "[1,]", false, {} },
			{ "[,1]", false, {} },
			{ "[1 2]", false, {} },
			{ "[\"1\"]", false, {} },
			{ "[[1]]", false, {} },
			{ "[null]", false, {} },
			{ "[-]", false, {} },
			{ "[1", false, {} },
			{ "1]", false, {} },
			{ "", false, {} },
		};
		for (const FList& Each : Lists)
		{
			const std::string Text(Each.Text);
			std::vector<int> Ints;
			const bool bTook = ModelText::PlainInts(Text, ModelText::Top(Text), Ints);
			Expect(bTook == Each.bPlain && Ints == Each.Ints, std::string("made-up list ") + Each.Text + ": not read as it must be");
		}
		// (a part of a longer text: nothing outside the span is looked at)
		const std::string Long = "xx{\"a\":[1,2]}yy";
		ModelText::Span In;
		In.Begin = 2;
		In.End = 13;
		ModelText::Span Value;
		std::vector<int> Ints;
		Expect(ModelText::Field(Long, In, "a", Value) == Found::One && ModelText::PlainInts(Long, Value, Ints) && Ints == std::vector<int>({ 1, 2 }), "a span inside a longer text");
		In.End = 99;
		Expect(ModelText::Field(Long, In, "a", Value) == Found::Unsure, "a span that runs past the text's end");
	}
}

int main(int Count, char** Words)
{
	if (Count < 2)
	{
		std::printf("usage: model_text_test <the build's Content/Models>\n");
		return 2;
	}
	Made();
	const int MadeChecks = static_cast<int>(Checks);
	std::vector<std::string> Files;
	for (const std::filesystem::directory_entry& Each : std::filesystem::recursive_directory_iterator(Words[1]))
	{
		if (Each.is_regular_file() && Each.path().extension() == ".json")
		{
			Files.push_back(Each.path().string());
		}
	}
	double WholeSeconds = 0.0, BaySeconds = 0.0;
	long long Bytes = 0;
	int WithBay = 0;
	for (const std::string& File : Files)
	{
		std::string Text;
		Expect(LandJson::ReadFile(File, Text), File + ": not read");
		Bytes += static_cast<long long>(Text.size());
		LandJson::Json Whole;
		std::string Why;
		const double Began = Now();
		const bool bRead = LandJson::Parse(Text, Whole, Why);
		WholeSeconds += Now() - Began;
		Expect(bRead && Whole.IsObject(), File + ": the whole tree is not read: " + Why);
		if (!bRead)
		{
			continue;
		}
		const std::string Short = std::filesystem::path(File).filename().string();
		Fields(Short, Text, ModelText::Top(Text), Whole, 2);

		// What the bay's reader asks of a file, the short way, timed: "parts", and "part" of "near".
		const double BayBegan = Now();
		ModelText::Span Parts, Near, Part;
		std::vector<int> PartOf;
		LandJson::Json PartsRead;
		const ModelText::Found HasParts = ModelText::Field(Text, ModelText::Top(Text), "parts", Parts);
		bool bBay = HasParts == ModelText::Found::One
			&& ModelText::Field(Text, ModelText::Top(Text), "near", Near) == ModelText::Found::One
			&& ModelText::Field(Text, Near, "part", Part) == ModelText::Found::One
			&& ModelText::PlainInts(Text, Part, PartOf)
			&& LandJson::Parse(Text.substr(Parts.Begin, Parts.Size()), PartsRead, Why);
		BaySeconds += Now() - BayBegan;
		const bool bTreeBay = Whole["parts"].IsArray() && Whole["near"]["part"].IsArray();
		Expect(bBay == bTreeBay, Short + ": the short way and the tree do not agree on whether there are parts");
		if (bBay && bTreeBay)
		{
			++WithBay;
			bool bEqual = PartOf.size() == Whole["near"]["part"].Count() && Same(PartsRead, Whole["parts"]);
			for (size_t K = 0; bEqual && K < PartOf.size(); ++K)
			{
				bEqual = PartOf[K] == static_cast<int>(Whole["near"]["part"].At(K).Num());
			}
			Expect(bEqual, Short + ": the short way's parts are not the tree's");
		}
	}
	std::printf("%d made-up checks; %zu model files, %.1f MB, %d with parts: %lld checks\n", MadeChecks, Files.size(), static_cast<double>(Bytes) / 1e6, WithBay, Checks);
	std::printf("  every file read into a whole tree: %.0f ms; what the bay's reader asks, found the short way: %.0f ms\n", WholeSeconds * 1000.0, BaySeconds * 1000.0);
	if (Wrong > 0 || Files.size() < 100)
	{
		std::printf("FAIL: %d wrong%s\n", Wrong, Files.size() < 100 ? ", and too few model files found" : "");
		return 1;
	}
	std::printf("PASS: every field found is the tree's own, in every model file\n");
	return 0;
}
