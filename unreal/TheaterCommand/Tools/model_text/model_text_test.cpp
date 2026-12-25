// (Waste, 25 December 2026.) Battle/ModelText against a whole tree of every model file in the build: each field it
// finds must be the very value the tree holds, each array of whole numbers it reads the very numbers, and where it
// cannot be sure it must say so. Built and run by run.sh; no engine.
#include "Battle/LandJson.h"
#include "Battle/ModelText.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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

	// ---- LiftLists (tc.Speed.ModelFlat): a model's long lists of numbers lifted out of its text ----

	bool SameBits(double A, double B)
	{
		return std::memcmp(&A, &B, sizeof(double)) == 0;
	}

	/** One number where Text stands at At, by PlainNumber and by strtod: the same double to the bit, and the same end. */
	bool AsStrtod(const std::string& Text, size_t At, size_t& OutPast)
	{
		double Mine = 0.0;
		OutPast = At;
		const bool bRead = ModelText::PlainNumber(Text, OutPast, Text.size(), Mine);
		char* Stopped = nullptr;
		const double Theirs = std::strtod(Text.c_str() + At, &Stopped);
		return bRead && static_cast<size_t>(Stopped - Text.c_str()) == OutPast && SameBits(Mine, Theirs);
	}

	const char* const LiftObjects[] = { "near", "far" };
	const char* const LiftNames[] = { "points", "facings", "paints", "triangles", "shade", "part", "camo_a", "camo_b", "wear", "blend", "soot", "salt" };
	const size_t LiftNameCount = sizeof(LiftNames) / sizeof(LiftNames[0]);

	void MadeLifts()
	{
		// What is lifted, and the text that is left. A null Rest: nothing may be said (the caller reads the long way).
		struct FCase { const char* Text; const char* Rest; size_t Count; };
		const FCase Cases[] = {
			{ "{}", "{}", 0 },
			{ " {  } \n", " {  } \n", 0 },
			{ "{\"near\":{\"points\":[1,2,3],\"wear\":[4]},\"far\":{\"points\":[]}}", "{\"near\":{\"points\":[],\"wear\":[]},\"far\":{\"points\":[]}}", 4 },
			{ " { \"near\" : { \"points\" : [ 1 , 2.5 ,\n-3e2 ] , \"x\" : [1] } } ", " { \"near\" : { \"points\" : [] , \"x\" : [1] } } ", 3 },
			{ "{\"far\":{\"soot\":[ ]},\"near\":{\"salt\":[\t7\r\n]}}", "{\"far\":{\"soot\":[]},\"near\":{\"salt\":[]}}", 1 },
			{ "{\"near\":{\"other\":[1,2]},\"far\":{}}", "{\"near\":{\"other\":[1,2]},\"far\":{}}", 0 }, // (a list that was not asked for)
			{ "{\"a\":{\"near\":{\"points\":[1]}},\"near\":{\"points\":[2]}}", "{\"a\":{\"near\":{\"points\":[1]}},\"near\":{\"points\":[]}}", 1 }, // (a near inside something else is not the model's)
			{ "{\"near\":{\"b\":{\"points\":[1]},\"points\":[2,3]}}", "{\"near\":{\"b\":{\"points\":[1]},\"points\":[]}}", 2 }, // (nor a list inside something inside a form)
			{ "{\"points\":[1,2],\"near\":{\"wear\":[3]}}", "{\"points\":[1,2],\"near\":{\"wear\":[]}}", 1 }, // (nor a list of the top object's own)
			{ "{\"near\":[1,2],\"far\":null}", "{\"near\":[1,2],\"far\":null}", 0 }, // (a form that is no object)
			{ "{\"near\":{\"points\":[1,\"2\"],\"wear\":[5]}}", "{\"near\":{\"points\":[1,\"2\"],\"wear\":[]}}", 1 }, // (a list that holds a word stays, whole)
			{ "{\"near\":{\"points\":[[1,2],[3]],\"wear\":[5,[6]]}}", "{\"near\":{\"points\":[[1,2],[3]],\"wear\":[5,[6]]}}", 0 },
			{ "{\"near\":{\"points\":\"[1,2]\",\"wear\":{\"a\":[1]},\"soot\":null,\"salt\":7}}", "{\"near\":{\"points\":\"[1,2]\",\"wear\":{\"a\":[1]},\"soot\":null,\"salt\":7}}", 0 },
			{ "{\"near\":{\"points\":[1,null],\"wear\":[true],\"soot\":[{}],\"salt\":[1,2,[]]}}", "{\"near\":{\"points\":[1,null],\"wear\":[true],\"soot\":[{}],\"salt\":[1,2,[]]}}", 0 },
			{ "{\"about\":\"a\\u00e9\\\"]}[{\",\"near\":{\"points\":[1]}}", "{\"about\":\"a\\u00e9\\\"]}[{\",\"near\":{\"points\":[]}}", 1 }, // (brackets and an escape inside a string that is no name)
			// (numbers not as JSON writes them: the list stays as it stood, for whoever reads the rest to judge)
			{ "{\"near\":{\"points\":[01]}}", "{\"near\":{\"points\":[01]}}", 0 },
			{ "{\"near\":{\"points\":[1.]}}", "{\"near\":{\"points\":[1.]}}", 0 },
			{ "{\"near\":{\"points\":[.5]}}", "{\"near\":{\"points\":[.5]}}", 0 },
			{ "{\"near\":{\"points\":[+1]}}", "{\"near\":{\"points\":[+1]}}", 0 },
			{ "{\"near\":{\"points\":[1e]}}", "{\"near\":{\"points\":[1e]}}", 0 },
			{ "{\"near\":{\"points\":[1,]}}", "{\"near\":{\"points\":[1,]}}", 0 },
			{ "{\"near\":{\"points\":[,1]}}", "{\"near\":{\"points\":[,1]}}", 0 },
			{ "{\"near\":{\"points\":[1 2]}}", "{\"near\":{\"points\":[1 2]}}", 0 },
			{ "{\"near\":{\"points\":[-]}}", "{\"near\":{\"points\":[-]}}", 0 },
			{ "{\"near\":{\"points\":[NaN]}}", "{\"near\":{\"points\":[NaN]}}", 0 },
			{ "{\"near\":{\"points\":[1e5.5]}}", "{\"near\":{\"points\":[1e5.5]}}", 0 },
			{ "{\"near\":{\"points\":[0x10]}}", "{\"near\":{\"points\":[0x10]}}", 0 },
			{ "{\"near\":{\"points\":[1,2,3,4,5,6,7,8,9,1.5.5]}}", "{\"near\":{\"points\":[1,2,3,4,5,6,7,8,9,1.5.5]}}", 0 },
			// (not certain: nothing is said)
			{ "{\"near\":{\"points\":[1],\"points\":[2]}}", nullptr, 0 }, // (twice)
			{ "{\"near\":{\"points\":[1],\"Points\":[2]}}", nullptr, 0 },
			{ "{\"near\":{\"Points\":[1]}}", nullptr, 0 }, // (once, in other letters' case)
			{ "{\"near\":{\"points\":[1],\"POINTS\":\"x\"}}", nullptr, 0 },
			{ "{\"near\":{},\"near\":{}}", nullptr, 0 },
			{ "{\"near\":{},\"NEAR\":1}", nullptr, 0 },
			{ "{\"Far\":{}}", nullptr, 0 },
			{ "{\"\\u006eear\":{\"points\":[1]}}", nullptr, 0 }, // (a name written with an escape, which may spell a form)
			{ "{\"a\\\"b\":1,\"near\":{\"points\":[1]}}", nullptr, 0 },
			{ "{\"near\":{\"p\\u006fints\":[1]}}", nullptr, 0 }, // (or a list)
			{ "{\"about\":\"\xC3\xA9\",\"near\":{\"points\":[1]}}", nullptr, 0 }, // (a letter beyond ASCII in the rest)
			{ "\xEF\xBB\xBF{\"near\":{\"points\":[1]}}", nullptr, 0 }, // (a byte order mark)
			{ "[{\"near\":{\"points\":[1]}}]", nullptr, 0 }, // (not an object)
			{ "", nullptr, 0 },
			{ "   ", nullptr, 0 },
			{ "{\"near\":{\"points\":[1,2", nullptr, 0 }, // (cut short)
			{ "{\"near\":{\"points\":[1,2]", nullptr, 0 },
			{ "{\"near\":{\"points\":[1,2]}", nullptr, 0 },
			{ "{\"near\":{\"points\":[1,2]}} x", nullptr, 0 },
			{ "{\"near\":{\"points\":[1,2]x}}", nullptr, 0 },
			{ "{\"near\":{\"points\":[1,2],}}", nullptr, 0 },
			{ "{\"near\":{\"points\" [1,2]}}", nullptr, 0 },
			{ "{\"near\":{points:[1,2]}}", nullptr, 0 },
			{ "{\"near\":{\"points\":[1,2]},}", nullptr, 0 },
			{ "{\"near\":{\"points\":[1,2]} \"far\":{}}", nullptr, 0 },
			{ "{\"near\":{\"points\":}}", nullptr, 0 },
		};
		for (const FCase& Each : Cases)
		{
			const std::string Text(Each.Text);
			ModelText::Lifted Out;
			Out.Rest = "left from before";
			Out.Count = 99;
			const bool bSaid = ModelText::LiftLists(Text, LiftObjects, 2, LiftNames, LiftNameCount, Out);
			if (Each.Rest == nullptr)
			{
				Expect(!bSaid && Out.Rest.empty() && Out.Of.empty() && Out.Count == 0, std::string("made-up lift ") + Each.Text + ": something is said where nothing is certain");
				continue;
			}
			Expect(bSaid && Out.Rest == Each.Rest && Out.Count == Each.Count && Out.Of.size() == 2, std::string("made-up lift ") + Each.Text + ": not lifted as it must be, the rest is " + Out.Rest);
			size_t Held = 0;
			for (const std::vector<ModelText::Numbers>& Form : Out.Of)
			{
				for (const ModelText::Numbers& List : Form)
				{
					Held += List.Values.size();
				}
			}
			Expect(Held == Out.Count, std::string("made-up lift ") + Each.Text + ": the count is not the numbers held");
		}
		// (the very numbers, in their order and under their names, the far form's apart from the near's)
		{
			const std::string Text = "{\"far\":{\"wear\":[9,8],\"points\":[0.5]},\"near\":{\"points\":[1, -2.5, 3e2, 0.1, -0, 0.30000000000000004, 123456789012345678901234567890],\"wear\":[]}}";
			ModelText::Lifted Out;
			const bool bSaid = ModelText::LiftLists(Text, LiftObjects, 2, LiftNames, LiftNameCount, Out);
			const std::vector<double> NearPoints = { 1.0, -2.5, 300.0, 0.1, -0.0, 0.30000000000000004, 123456789012345678901234567890.0 };
			bool bRight = bSaid && Out.Of.size() == 2 && Out.Of[0].size() == 2 && Out.Of[1].size() == 2
				&& Out.Of[0][0].Name == "points" && Out.Of[0][1].Name == "wear" && Out.Of[0][1].Values.empty()
				&& Out.Of[1][0].Name == "wear" && Out.Of[1][0].Values == std::vector<double>({ 9.0, 8.0 })
				&& Out.Of[1][1].Name == "points" && Out.Of[1][1].Values == std::vector<double>({ 0.5 })
				&& Out.Of[0][0].Values.size() == NearPoints.size();
			for (size_t K = 0; bRight && K < NearPoints.size(); ++K)
			{
				bRight = SameBits(Out.Of[0][0].Values[K], NearPoints[K]);
			}
			Expect(bRight, "the lifted numbers are not the text's, in their order and under their names");
			// (other names and other objects asked for: nothing is the model's own in the reader)
			const char* const Others[] = { "far" };
			const char* const Wanted[] = { "wear" };
			Expect(ModelText::LiftLists(Text, Others, 1, Wanted, 1, Out) && Out.Of.size() == 1 && Out.Of[0].size() == 1 && Out.Count == 2
				&& Out.Rest == "{\"far\":{\"wear\":[],\"points\":[0.5]},\"near\":{\"points\":[1, -2.5, 3e2, 0.1, -0, 0.30000000000000004, 123456789012345678901234567890],\"wear\":[]}}",
				"asked for one list of one object, more or less was lifted");
		}
		// One number: what JSON writes is read as strtod reads it, and what it does not write is not read.
		const char* const Good[] = { "0", "-0", "7", "10", "-12.5", "0.001", "1e3", "1E3", "1e+3", "1e-3", "12.5e-1", "0.30000000000000004", "0.1", "0.3", "3e-1",
			"123456789012345", "1234567890123456", "123456789012345678901234567890", "0.000000000000000000000001", "4.9e-324", "2.2250738585072014e-308",
			"1.7976931348623157e308", "1e400", "-1e400", "1e-400", "9007199254740993", "0.1e1", "100e-2", "5e22", "5e23", "5e-22", "5e-23", "0e5", "-0.0e-5",
			"1.5,2", "1.5]", "1.5 ", "1.5.2", "1e5e", "12abc" };
		for (const char* Each : Good)
		{
			const std::string Text(Each);
			size_t Past = 0;
			Expect(AsStrtod(Text, 0, Past) && Past > 0, std::string("made-up number ") + Each + ": not read as strtod reads it");
		}
		const char* const Bad[] = { "", "-", "+1", "01", "-01", ".5", "1.", "1.e5", "1e", "1e+", "1e-", "e5", "NaN", "nan", "Infinity", "-Infinity", "inf", " 1", "x" };
		for (const char* Each : Bad)
		{
			const std::string Text(Each);
			size_t At = 0;
			double Value = 123.0;
			Expect(!ModelText::PlainNumber(Text, At, Text.size(), Value) && At == 0, std::string("made-up number ") + Each + ": read, and JSON writes no such number");
		}
		// (and a few million made at random, long and short, with and without a point and an exponent)
		unsigned long long Seed = 0x9E3779B97F4A7C15ull;
		auto Next = [&Seed](unsigned Under) {
			Seed = Seed * 6364136223846793005ull + 1442695040888963407ull;
			return static_cast<unsigned>((Seed >> 33) % Under);
		};
		int Unlike = 0;
		for (int K = 0; K < 3000000; ++K)
		{
			std::string Text;
			if (Next(2)) { Text += '-'; }
			const unsigned Whole = Next(8) == 0 ? 1 + Next(22) : 1 + Next(6);
			for (unsigned D = 0; D < Whole; ++D)
			{
				Text += static_cast<char>('0' + (D == 0 && Whole > 1 ? 1 + Next(9) : Next(10)));
			}
			if (Next(4) != 0)
			{
				Text += '.';
				const unsigned Behind = Next(8) == 0 ? 1 + Next(24) : 1 + Next(7);
				for (unsigned D = 0; D < Behind; ++D)
				{
					Text += static_cast<char>('0' + Next(10));
				}
			}
			if (Next(6) == 0)
			{
				Text += Next(2) ? 'e' : 'E';
				const unsigned Sign = Next(3);
				if (Sign == 1) { Text += '-'; }
				if (Sign == 2) { Text += '+'; }
				Text += std::to_string(Next(8) == 0 ? Next(340) : Next(30));
			}
			size_t Past = 0;
			if (!AsStrtod(Text, 0, Past) || Past != Text.size())
			{
				if (++Unlike <= 5)
				{
					std::printf("WRONG: the number %s is not read as strtod reads it\n", Text.c_str());
				}
			}
		}
		Expect(Unlike == 0, "numbers made at random are not all read as strtod reads them");
	}

	/** Every number written anywhere in a model's text, outside its strings: read as strtod reads it, to the bit. */
	long long EveryNumber(const std::string& File, const std::string& Text)
	{
		long long Met = 0;
		int Unlike = 0;
		bool bInString = false;
		for (size_t K = 0; K < Text.size();)
		{
			const char C = Text[K];
			if (bInString)
			{
				if (C == '\\') { K += 2; continue; }
				bInString = C != '"';
				++K;
				continue;
			}
			if (C == '"')
			{
				bInString = true;
				++K;
				continue;
			}
			if (C == '-' || (C >= '0' && C <= '9'))
			{
				size_t Past = K;
				Unlike += AsStrtod(Text, K, Past) ? 0 : 1;
				++Met;
				K = Past > K ? Past : K + 1;
				continue;
			}
			++K;
		}
		Expect(Unlike == 0, File + ": " + std::to_string(Unlike) + " of its numbers are not read as strtod reads them");
		return Met;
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
	MadeLifts();
	const int MadeChecks = static_cast<int>(Checks);
	std::vector<std::string> Files;
	for (const std::filesystem::directory_entry& Each : std::filesystem::recursive_directory_iterator(Words[1]))
	{
		if (Each.is_regular_file() && Each.path().extension() == ".json")
		{
			Files.push_back(Each.path().string());
		}
	}
	double WholeSeconds = 0.0, BaySeconds = 0.0, LiftSeconds = 0.0;
	long long Bytes = 0, Numbers = 0, Lifted = 0, RestBytes = 0;
	int WithBay = 0, LiftedFiles = 0;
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

		// The long lists lifted out of the text (tc.Speed.ModelFlat), timed; and every number of the text against strtod.
		{
			ModelText::Lifted Out;
			const double LiftBegan = Now();
			const bool bSaid = ModelText::LiftLists(Text, LiftObjects, 2, LiftNames, LiftNameCount, Out);
			LiftSeconds += Now() - LiftBegan;
			Expect(bSaid, Short + ": its long lists are not lifted out of the text");
			if (bSaid)
			{
				++LiftedFiles;
				Lifted += static_cast<long long>(Out.Count);
				RestBytes += static_cast<long long>(Out.Rest.size());
			}
			Numbers += EveryNumber(Short, Text);
		}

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
	std::printf("  %lld million numbers in the files, each read as strtod reads it; %d files' long lists lifted in %.0f ms: %lld million numbers, %.1f MB of text left\n",
		Numbers / 1000000, LiftedFiles, LiftSeconds * 1000.0, Lifted / 1000000, static_cast<double>(RestBytes) / 1e6);
	if (Wrong > 0 || Files.size() < 100)
	{
		std::printf("FAIL: %d wrong%s\n", Wrong, Files.size() < 100 ? ", and too few model files found" : "");
		return 1;
	}
	std::printf("PASS: every field found is the tree's own, in every model file\n");
	return 0;
}
