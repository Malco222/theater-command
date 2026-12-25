// (Waste, 25 December 2026; tc.Speed.ModelFlat.) A model's own read, the game's very lines (Campaign/
// CampaignMiniatures.cpp, cut out by run.sh into raw_slice.inl), built on hand-written stand-ins (raw_shim.h) beside
// the same lines as they stood before the switch (raw_before.inl). For every model file of the build and a row of
// made-up ones, and for both forms and both loads:
//   - the lines as they stood, and the lines of today with the whole text in the tree, build the very same model;
//   - so do the lines of today with the long lists lifted out of the text and only the rest in the tree;
//   - ReadModelFile gives that model with the switch at 0, at 1 and at 2, and at 2 its log says so of every file.
// Every list, every number to its last bit, every mark and scheme: not the hash alone.

#include "raw_shim.h"

#include <filesystem>

namespace OldWay
{
#include "raw_before.inl"
}

namespace NewWay
{
#include "raw_slice.inl"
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

	double Clock()
	{
		return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	template <typename T>
	bool Bits(const T& A, const T& B)
	{
		return std::memcmp(&A, &B, sizeof(T)) == 0;
	}

	template <typename T>
	bool SameList(const TArray<T>& A, const TArray<T>& B)
	{
		return A.Num() == B.Num() && (A.Num() == 0 || std::memcmp(A.GetData(), B.GetData(), static_cast<size_t>(A.Num()) * sizeof(T)) == 0);
	}

	bool SameFlags(const TArray<bool>& A, const TArray<bool>& B)
	{
		return A.Its == B.Its;
	}

	template <typename A, typename B>
	bool SameMarks(const TArray<A>& X, const TArray<B>& Y)
	{
		if (X.Num() != Y.Num())
		{
			return false;
		}
		for (int32 K = 0; K < X.Num(); ++K)
		{
			const A& M = X[K];
			const B& N = Y[K];
			if (!(M.Tag == N.Tag && M.Part == N.Part && Bits(M.At, N.At) && Bits(M.Facing, N.Facing) && Bits(M.Radius, N.Radius) && Bits(M.Curve, N.Curve)
				&& M.bBoth == N.bBoth && SameList(M.Quad, N.Quad) && SameList(M.Bands, N.Bands) && M.bBandsUpright == N.bBandsUpright))
			{
				return false;
			}
		}
		return true;
	}

	template <typename A, typename B>
	bool SameSchemes(const TArray<A>& X, const TArray<B>& Y)
	{
		if (X.Num() != Y.Num())
		{
			return false;
		}
		for (int32 K = 0; K < X.Num(); ++K)
		{
			if (X[K].bInk != Y[K].bInk || !Bits(X[K].Ink, Y[K].Ink) || X[K].Colours.Its.size() != Y[K].Colours.Its.size())
			{
				return false;
			}
			auto Other = Y[K].Colours.Its.begin();
			for (const auto& Each : X[K].Colours.Its)
			{
				if (Each.first != Other->first || !Bits(Each.second, Other->second))
				{
					return false;
				}
				++Other;
			}
		}
		return true;
	}

	/** Everything a read model holds, one against the other: what is unlike, or nothing. */
	template <typename A, typename B>
	std::string Unlike(const TSharedPtr<A>& X, const TSharedPtr<B>& Y)
	{
		if (X.IsValid() != Y.IsValid()) { return "one is there and the other is not"; }
		if (!X.IsValid()) { return ""; }
		const A& P = *X;
		const B& Q = *Y;
		if (!SameList(P.Points, Q.Points)) { return "Points"; }
		if (!SameList(P.Facings, Q.Facings)) { return "Facings"; }
		if (!SameList(P.Paints, Q.Paints)) { return "Paints"; }
		if (!SameList(P.Triangles, Q.Triangles)) { return "Triangles"; }
		if (!SameList(P.Worn, Q.Worn)) { return "Worn"; }
		if (P.bMarks != Q.bMarks || P.bCross != Q.bCross || P.bNumber != Q.bNumber) { return "the marks' flags"; }
		if (!Bits(P.Cross, Q.Cross) || !Bits(P.Number, Q.Number)) { return "Cross or Number"; }
		if (!Bits(P.CrossSize, Q.CrossSize) || !Bits(P.NumberHigh, Q.NumberHigh) || !Bits(P.Roof, Q.Roof) || !Bits(P.CrossLean, Q.CrossLean) || !Bits(P.NumberLean, Q.NumberLean)) { return "the marks' sizes"; }
		if (P.bAircraft != Q.bAircraft || P.bNationPaint != Q.bNationPaint || P.bShip != Q.bShip || P.bPiece != Q.bPiece || P.bFields != Q.bFields || P.bBattle != Q.bBattle || P.bSchemes != Q.bSchemes) { return "the kind's flags"; }
		if (!SameList(P.Salt, Q.Salt)) { return "Salt"; }
		if (!SameFlags(P.ShipMetal, Q.ShipMetal) || !SameFlags(P.ShipPainted, Q.ShipPainted) || !SameFlags(P.ShipPlanks, Q.ShipPlanks)) { return "the ship's paints"; }
		if (!Bits(P.Rust, Q.Rust) || !Bits(P.NumberInk, Q.NumberInk)) { return "Rust or NumberInk"; }
		if (!SameList(P.PaintColours, Q.PaintColours)) { return "PaintColours"; }
		if (!SameList(P.Wear, Q.Wear)) { return "Wear"; }
		if (!SameList(P.Blend, Q.Blend)) { return "Blend"; }
		if (!SameList(P.Soot, Q.Soot)) { return "Soot"; }
		if (!SameList(P.GritRoles, Q.GritRoles)) { return "GritRoles"; }
		if (!SameSchemes(P.Schemes, Q.Schemes)) { return "Schemes"; }
		if (!SameList(P.SchemeFrom, Q.SchemeFrom)) { return "SchemeFrom"; }
		if (!SameList(P.FieldA, Q.FieldA) || !SameList(P.FieldB, Q.FieldB)) { return "FieldA or FieldB"; }
		if (!Bits(P.FieldColourA, Q.FieldColourA) || !Bits(P.FieldColourB, Q.FieldColourB) || !Bits(P.FieldStripe, Q.FieldStripe)) { return "the fields' colours"; }
		if (!SameMarks(P.PlaneMarks, Q.PlaneMarks)) { return "PlaneMarks"; }
		if (!SameMarks(P.LandMarks, Q.LandMarks)) { return "LandMarks"; }
		return "";
	}

	bool SameTree(const FJsonValue& A, const FJsonValue& B);

	bool SameObject(const FJsonObject& A, const FJsonObject& B)
	{
		if (A.Values.Num() != B.Values.Num())
		{
			return false;
		}
		for (int32 K = 0; K < A.Values.Num(); ++K)
		{
			if (A.Values[K].Key != B.Values[K].Key || !SameTree(*A.Values[K].Value, *B.Values[K].Value))
			{
				return false;
			}
		}
		return true;
	}

	bool SameTree(const FJsonValue& A, const FJsonValue& B)
	{
		if (A.Type != B.Type || A.Flag != B.Flag || !Bits(A.Number, B.Number) || A.Text != B.Text || A.Items.Num() != B.Items.Num())
		{
			return false;
		}
		for (int32 K = 0; K < A.Items.Num(); ++K)
		{
			if (!SameTree(*A.Items[K], *B.Items[K]))
			{
				return false;
			}
		}
		return A.Type != EJson::Object || SameObject(*A.Object, *B.Object);
	}

	const char* const Forms[] = { "near", "far" };
	const size_t FlatCount = sizeof(NewWay::FlatLists) / sizeof(NewWay::FlatLists[0]);

	const std::vector<double>* LiftedOf(const std::vector<ModelText::Numbers>& Form, const std::string& Name)
	{
		for (const ModelText::Numbers& Each : Form)
		{
			if (Each.Name == Name)
			{
				return &Each.Values;
			}
		}
		return nullptr;
	}

	/** The tree of the rest must be the whole tree, but for an empty list where each lifted list stood, and each lifted
	 * list must hold the whole tree's numbers to the bit. */
	void RestIsWhole(const std::string& File, const FJsonObject& Whole, const FJsonObject& Rest, const ModelText::Lifted& Lifted)
	{
		bool bSame = Whole.Values.Num() == Rest.Values.Num();
		size_t Met = 0;
		for (int32 K = 0; bSame && K < Whole.Values.Num(); ++K)
		{
			const TPair<FString, TSharedPtr<FJsonValue>>& W = Whole.Values[K];
			const TPair<FString, TSharedPtr<FJsonValue>>& R = Rest.Values[K];
			bSame = W.Key == R.Key;
			const int Form = W.Key == "near" ? 0 : W.Key == "far" ? 1 : -1;
			if (Form < 0 || W.Value->Type != EJson::Object || R.Value->Type != EJson::Object)
			{
				bSame = bSame && SameTree(*W.Value, *R.Value);
				continue;
			}
			const FJsonObject& WholeForm = *W.Value->Object;
			const FJsonObject& RestForm = *R.Value->Object;
			bSame = bSame && WholeForm.Values.Num() == RestForm.Values.Num();
			for (int32 F = 0; bSame && F < WholeForm.Values.Num(); ++F)
			{
				const std::vector<double>* Taken = LiftedOf(Lifted.Of[static_cast<size_t>(Form)], WholeForm.Values[F].Key.Its);
				const FJsonValue& Held = *WholeForm.Values[F].Value;
				const FJsonValue& Left = *RestForm.Values[F].Value;
				bSame = WholeForm.Values[F].Key == RestForm.Values[F].Key;
				if (Taken == nullptr)
				{
					bSame = bSame && SameTree(Held, Left);
					continue;
				}
				++Met;
				bSame = bSame && Held.Type == EJson::Array && Left.Type == EJson::Array && Left.Items.Num() == 0 && Taken->size() == static_cast<size_t>(Held.Items.Num());
				for (size_t N = 0; bSame && N < Taken->size(); ++N)
				{
					const FJsonValue& Item = *Held.Items[static_cast<int32>(N)];
					bSame = Item.Type == EJson::Number && Bits(Item.Number, (*Taken)[N]);
				}
			}
		}
		Expect(bSame, File + ": the rest of the text and the lifted lists are not the whole tree");
		Expect(Met == Lifted.Of[0].size() + Lifted.Of[1].size(), File + ": a list was lifted that the whole tree does not hold in its form");
	}

	struct FTally
	{
		int Files = 0, Lifted = 0, Forms = 0, WithLoads = 0;
		long long Numbers = 0, AskedOfWholeTree = 0, AskedOfRestTree = 0;
		double WholeSeconds = 0.0, ShortSeconds = 0.0, LiftSeconds = 0.0;
	};

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In)
		{
			return false;
		}
		Out.assign(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
		return true;
	}

	/** One model, by its name under Content/Models: every way of reading it against every other. */
	void OneModel(const std::string& Name, FTally& Tally, bool bMadeUp)
	{
		const FString Wide(Name.c_str());
		const std::string Path = Shim::ContentDir + "/Models/" + Name + ".json";
		std::string Text;
		const bool bThere = ReadText(Path, Text);
		++Tally.Files;

		// The trees: of the whole text, and of what is left when the long lists are lifted.
		TSharedPtr<FJsonObject> Whole, Rest;
		bool bWhole = false;
		if (bThere)
		{
			FString AsRead;
			bWhole = FFileHelper::LoadFileToString(AsRead, Path.c_str()) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(AsRead), Whole) && Whole.IsValid();
		}
		ModelText::Lifted Lifted;
		const double LiftBegan = Clock();
		const bool bLifted = bThere && ModelText::LiftLists(Text, Forms, 2, NewWay::FlatLists, FlatCount, Lifted);
		Tally.LiftSeconds += Clock() - LiftBegan;
		bool bRest = false;
		if (bLifted)
		{
			bRest = FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FString(Lifted.Rest.c_str())), Rest) && Rest.IsValid();
			Expect(bRest == bWhole, Name + ": the rest of the text is JSON where the whole is not, or the other way");
			if (bRest && bWhole)
			{
				RestIsWhole(Name, *Whole, *Rest, Lifted);
				++Tally.Lifted;
				Tally.Numbers += static_cast<long long>(Lifted.Count);
			}
		}
		if (!bMadeUp)
		{
			Expect(bWhole, Name + ": not read into a whole tree");
			Expect(bLifted && bRest, Name + ": a model file of the build is not read the short way");
		}

		// BuildRaw: as it stood, as it stands with the whole tree, as it stands with the lifted lists.
		const bool bLoads = bWhole && Whole->Find("loads") != nullptr;
		Tally.WithLoads += bLoads ? 1 : 0;
		uint32 Hashes[2] = { 0, 0 };
		bool bForm[2] = { false, false };
		for (int Far = 0; bWhole && Far < 2; ++Far)
		{
			for (int Torpedo = 0; Torpedo < (bLoads || bMadeUp ? 2 : 1); ++Torpedo)
			{
				const std::string Which = Name + (Far ? " far" : " near") + (Torpedo ? " with a torpedo" : "");
				const TSharedPtr<OldWay::FRaw> Before = OldWay::BuildRaw(Whole, Far != 0, Torpedo != 0);
				Shim::TreeNumbers = 0;
				const TSharedPtr<NewWay::FRaw> Tree = NewWay::BuildRaw(Whole, Far != 0, Torpedo != 0);
				const long long AskedWhole = Shim::TreeNumbers;
				std::string Why = Unlike(Before, Tree);
				Expect(Why.empty(), Which + ": the lines of today, reading the whole tree, build another model than the lines as they stood: " + Why);
				const uint32 Hash = Before.IsValid() ? OldWay::RawHash(*Before) : 0;
				Expect(!Tree.IsValid() || NewWay::RawHash(*Tree) == Hash, Which + ": another hash, reading the whole tree");
				if (Torpedo == 0)
				{
					Hashes[Far] = Hash;
					bForm[Far] = Before.IsValid();
					Tally.Forms += Before.IsValid() ? 1 : 0;
				}
				if (bLifted && bRest)
				{
					Shim::TreeNumbers = 0;
					const TSharedPtr<NewWay::FRaw> Short = NewWay::BuildRaw(Rest, Far != 0, Torpedo != 0, &Lifted.Of[static_cast<size_t>(Far)]);
					Why = Unlike(Before, Short);
					Expect(Why.empty(), Which + ": the short way builds another model: " + Why);
					Expect(!Short.IsValid() || NewWay::RawHash(*Short) == Hash, Which + ": another hash, the short way");
					if (Short.IsValid())
					{
						// (each list at its final size, with no room left over)
						Expect(Short->Points.Its.capacity() == Short->Points.Its.size() && Short->Facings.Its.capacity() == Short->Facings.Its.size()
							&& Short->Paints.Its.capacity() == Short->Paints.Its.size(), Which + ": the short way's lists have room left over");
					}
					if (Torpedo == 0)
					{
						Tally.AskedOfWholeTree += AskedWhole;
						Tally.AskedOfRestTree += Shim::TreeNumbers;
					}
				}
			}
		}

		// ReadModelFile: as it stood, and with the switch at 0, at 1 and at 2.
		for (int Torpedo = 0; Torpedo < (bLoads || bMadeUp ? 2 : 1); ++Torpedo)
		{
			OldWay::FWarmJob Before;
			Before.Name = Wide;
			OldWay::ReadModelFile(Wide, false, Torpedo != 0, Before);
			if (Torpedo == 0)
			{
				Expect(Before.Near.IsValid() == bForm[0] && Before.Far.IsValid() == bForm[1] && (!bWhole || (Before.NearHash == Hashes[0] && Before.FarHash == Hashes[1])),
					Name + ": the file's read as it stood is not the model built above");
			}
			for (int Flat = 0; Flat <= 2; ++Flat)
			{
				const std::string Which = Name + (Torpedo ? " with a torpedo" : "") + ", switch at " + std::to_string(Flat);
				NewWay::FWarmJob Job;
				Job.Name = Wide;
				Shim::Lines.clear();
				NewWay::ReadModelFile(Wide, false, Torpedo != 0, Flat, Job);
				std::string Why = Unlike(Before.Near, Job.Near);
				Expect(Why.empty(), Which + ": another near model: " + Why);
				Why = Unlike(Before.Far, Job.Far);
				Expect(Why.empty(), Which + ": another far model: " + Why);
				Expect(Job.NearHash == Before.NearHash && Job.FarHash == Before.FarHash, Which + ": another hash");
				if (Torpedo == 0 && Flat == 0) { Tally.WholeSeconds += Job.Seconds; }
				if (Torpedo == 0 && Flat == 1) { Tally.ShortSeconds += Job.Seconds; }
				// (one form alone, as the frame that asks for it cold reads it)
				for (int Far = 0; Far < 2; ++Far)
				{
					NewWay::FWarmJob Alone;
					Alone.Name = Wide;
					NewWay::ReadModelFile(Wide, false, Torpedo != 0, Flat, Alone, Far == 0, Far != 0);
					Expect((Far ? !Alone.Near.IsValid() : !Alone.Far.IsValid()) && Unlike(Far ? Before.Far : Before.Near, Far ? Alone.Far : Alone.Near).empty()
						&& (Far ? Alone.FarHash == Before.FarHash : Alone.NearHash == Before.NearHash), Which + ": one form read alone is another model");
				}
				if (Flat != 2)
				{
					Expect(Shim::Lines.empty(), Which + ": the read wrote to the log");
					continue;
				}
				// (the proof's own words: three reads above, the whole file and each form alone, a line for each)
				// (a file that is not read the short way is named only where the old way made something of it)
				const size_t Named = (Before.Near.IsValid() || Before.Far.IsValid() ? 1u : 0u) + (Before.Near.IsValid() ? 1u : 0u) + (Before.Far.IsValid() ? 1u : 0u);
				size_t Same = 0, Declined = 0, Differs = 0;
				for (const std::string& Line : Shim::Lines)
				{
					Same += Line.find("reads the same the short way") != std::string::npos ? 1 : 0;
					Declined += Line.find("is not read the short way") != std::string::npos ? 1 : 0;
					Differs += Line.find("DIFFERENTLY") != std::string::npos ? 1 : 0;
				}
				Expect(Differs == 0, Which + ": the log says the short way reads differently");
				if (bLifted && bRest)
				{
					Expect(Same == 3 && Declined == 0, Which + ": the log does not say of each read that the short way reads the same");
				}
				else
				{
					Expect(Same == 0 && Declined == Named, Which + ": the log does not say that the file is not read the short way");
				}
			}
		}
	}

	void Write(const std::string& Path, const std::string& Text)
	{
		std::ofstream Out(Path, std::ios::binary);
		Out << Text;
	}

	/** A row of made-up model files, the plain and the awkward, each read every way under every habit of the tree. */
	void MadeUp(const std::string& Scratch)
	{
		const std::string Real = Shim::ContentDir;
		Shim::ContentDir = Scratch;
		std::filesystem::create_directories(Scratch + "/Models");
		// (two points more than a triangle needs, so that the bombs' part can be left out; x forward, y right, z up)
		const std::string Points = "[0,0,0, 1,0,0, 0,1,0, 0.5,0.25,-0.125, 1e-3,2.5E+1,-3.25e-2, 0.1,0.2,0.30000000000000004]";
		const std::string Facings = "[0,0,1, 0,0,1, 0,0,1, 0.6,0.8,0, -0.6,0.8,0, 1,0,0]";
		const std::string Rest6 = "\"paints\":[0,1,2,0,1,2],\"triangles\":[0,1,2, 3,4,5],\"shade\":[1,0.5,0.25,1.5,-1,0.75],\"part\":[0,0,0,1,1,1],"
			"\"camo_a\":[0,10,20,30,40,50],\"camo_b\":[5,15,25,35,45,55],\"wear\":[1,2,3,4,5,6],\"blend\":[6,5,4,3,2,1],\"soot\":[0,0,7,7,0,0],\"salt\":[9,8,7,6,5,4]";
		const std::string Form = "{\"points\":" + Points + ",\"facings\":" + Facings + "," + Rest6 + "}";
		const std::string Head = "\"camo\":{\"a\":\"112233\",\"b\":\"445566\",\"stripe\":\"778899\"},\"loads\":[\"bombs\",\"torpedo\"],"
			"\"parts\":[{\"name\":\"hull\"},{\"name\":\"bombs\"}],\"colours\":[\"AABBCC\",\"010203\",\"FFFFFF\"],\"paint_names\":[\"upper\",\"under\",\"planks\"],"
			"\"marks\":[{\"tag\":\"roundel\",\"at\":[1,2,3],\"facing\":[0,0,1],\"radius\":0.5}],\"rust\":\"8A4E28\"";
		struct FCase { const char* Name; std::string Text; };
		std::vector<FCase> Cases;
		for (const char* Kind : { "aircraft", "ship", "battle-vehicle", "piece", "other" })
		{
			Cases.push_back({ Kind, std::string("{\"kind\":\"") + Kind + "\"," + Head + ",\"near\":" + Form + ",\"far\":" + Form + "}" });
		}
		const std::string Plane = "{\"kind\":\"aircraft\"," + Head;
		Cases.push_back({ "spaced", "  {\n \"kind\" : \"aircraft\" ,\n \"near\" :\t{ \"points\" : [ 0 , 0 ,\n0 ,1 ,0 ,0 , 0,1,0 ] , \"facings\":[0,0,1,0,0,1,0,0,1],\"paints\" : [ 0,1 , 2 ] ,\"triangles\":[0,1,2]},\"far\":{\"points\":[],\"facings\":[],\"paints\":[],\"triangles\":[]}\n}\n\n" });
		Cases.push_back({ "near-only", Plane + ",\"near\":" + Form + "}" });
		Cases.push_back({ "far-is-null", Plane + ",\"near\":" + Form + ",\"far\":null}" });
		Cases.push_back({ "empty-object", "{}" });
		Cases.push_back({ "twice-points", Plane + ",\"near\":{\"points\":[9,9,9]," + Form.substr(1) + ",\"far\":" + Form + "}" });
		Cases.push_back({ "twice-near", Plane + ",\"near\":" + Form + ",\"near\":" + Form + ",\"far\":" + Form + "}" });
		Cases.push_back({ "other-case-list", Plane + ",\"near\":{\"Points\":" + Points + ",\"facings\":" + Facings + "," + Rest6 + "},\"far\":" + Form + "}" });
		Cases.push_back({ "other-case-form", Plane + ",\"Near\":" + Form + ",\"far\":" + Form + "}" });
		Cases.push_back({ "both-cases-form", Plane + ",\"near\":" + Form + ",\"NEAR\":" + Form + ",\"far\":" + Form + "}" });
		Cases.push_back({ "escaped-name", Plane + ",\"n\\u0065ar\":" + Form + ",\"far\":" + Form + "}" });
		Cases.push_back({ "escaped-list-name", Plane + ",\"near\":{\"p\\u006fints\":" + Points + ",\"facings\":" + Facings + "," + Rest6 + "},\"far\":" + Form + "}" });
		Cases.push_back({ "nested-near", "{\"kind\":\"aircraft\",\"spare\":{\"near\":{\"points\":[7,7,7],\"wear\":[1]}}," + Head + ",\"near\":" + Form + ",\"far\":" + Form + "}" });
		Cases.push_back({ "list-in-list", Plane + ",\"near\":{\"points\":" + Points + ",\"facings\":" + Facings + ",\"wear\":[[1,2,3],4,5,6,7,8]," + Rest6.substr(0, Rest6.find(",\"wear\"")) + "},\"far\":" + Form + "}" });
		Cases.push_back({ "word-in-list", Plane + ",\"near\":{\"points\":" + Points + ",\"facings\":" + Facings + ",\"soot\":[1,\"2\",3,null,true,6]," + Rest6.substr(0, Rest6.find(",\"soot\"")) + "},\"far\":" + Form + "}" });
		Cases.push_back({ "list-is-a-word", Plane + ",\"near\":{\"points\":" + Points + ",\"facings\":" + Facings + ",\"shade\":\"none\"," + Rest6.substr(0, Rest6.find(",\"shade\"")) + ",\"part\":[0,0,0,1,1,1]},\"far\":" + Form + "}" });
		Cases.push_back({ "bad-number", Plane + ",\"near\":{\"points\":[0,0,0, 1,0,0, 0,1,0, 01,0,0, 0,0,0, 0,0,0],\"facings\":" + Facings + "," + Rest6 + "},\"far\":" + Form + "}" });
		Cases.push_back({ "letter-beyond-ascii", "{\"name\":\"J\xC3\xBCrgen\"," + Plane.substr(1) + ",\"near\":" + Form + ",\"far\":" + Form + "}" });
		Cases.push_back({ "byte-order-mark", "\xEF\xBB\xBF" + Plane + ",\"near\":" + Form + ",\"far\":" + Form + "}" });
		Cases.push_back({ "cut-short", Plane + ",\"near\":" + Form + ",\"far\":{\"points\":[0,0,0" });
		Cases.push_back({ "cut-in-the-rest", Plane + ",\"near\":" + Form + ",\"far\":" + Form + ",\"clips\":{\"a\":[1,2" });
		Cases.push_back({ "bad-brackets", Plane + ",\"near\":" + Form + ",\"far\":" + Form + ",\"clips\":{\"a\":[1,2}]}" });
		Cases.push_back({ "more-after", Plane + ",\"near\":" + Form + ",\"far\":" + Form + "} x" });
		Cases.push_back({ "an-array", "[" + Plane + ",\"near\":" + Form + "}]" });
		Cases.push_back({ "nought-inside", Plane + ",\"about\":\"a" + std::string(1, '\0') + "b\",\"near\":" + Form + ",\"far\":" + Form + "}" });
		Cases.push_back({ "long-numbers", "{\"kind\":\"other\",\"near\":{\"points\":[0.1234567890123456789, 1234567890123456789012345678901234567890, 4.9e-324, 1.7976931348623157e308, -0.0, 0.30000000000000004, 123456789012345678, 9007199254740993, 1e23],"
			"\"facings\":[1e-400,2,3, 4,5,6, 7,8,9],\"paints\":[0,1,2],\"triangles\":[0,1,2]},\"far\":" + Form + "}" });
		FTally Tally;
		int ShortRead = 0;
		for (const FCase& Each : Cases)
		{
			Write(Scratch + "/Models/" + Each.Name + ".json", Each.Text);
			for (int Habit = 0; Habit < 4; ++Habit)
			{
				Shim::bCaseBlind = (Habit & 1) != 0;
				Shim::bLastWins = (Habit & 2) != 0;
				const int Had = Tally.Lifted;
				OneModel(Each.Name, Tally, true);
				if (Habit == 0)
				{
					ShortRead += Tally.Lifted - Had;
					// (which of them the short way takes, and which it leaves to the long way)
					const std::string Name(Each.Name);
					const bool bLeft = Name == "twice-points" || Name == "twice-near" || Name == "other-case-list" || Name == "other-case-form" || Name == "both-cases-form"
						|| Name == "escaped-name" || Name == "escaped-list-name" || Name == "letter-beyond-ascii" || Name == "byte-order-mark" || Name == "cut-short"
						|| Name == "cut-in-the-rest" || Name == "bad-brackets" || Name == "bad-number" || Name == "more-after" || Name == "an-array" || Name == "nought-inside";
					Expect((Tally.Lifted - Had == 1) == !bLeft, "made-up " + Name + ": " + (bLeft ? "read the short way, and must be left to the long way" : "left to the long way, and can be read the short way"));
				}
			}
		}
		OneModel("no-such-file", Tally, true);
		Shim::bCaseBlind = true;
		Shim::bLastWins = true;
		Shim::ContentDir = Real;
		std::printf("%zu made-up model files under four habits of the tree, %d of them read the short way\n", Cases.size(), ShortRead);
	}
}

int main(int Count, char** Words)
{
	if (Count < 3)
	{
		std::printf("usage: raw_test <the build's Content> <a scratch folder> [only this model]\n");
		return 2;
	}
	Shim::ContentDir = Words[1];
	MadeUp(Words[2]);
	const long long MadeChecks = Checks;
	std::vector<std::string> Names;
	const std::filesystem::path Models = std::filesystem::path(Words[1]) / "Models";
	for (const std::filesystem::directory_entry& Each : std::filesystem::recursive_directory_iterator(Models))
	{
		if (Each.is_regular_file() && Each.path().extension() == ".json")
		{
			std::filesystem::path Name = std::filesystem::relative(Each.path(), Models);
			Name.replace_extension();
			if (Count < 4 || Name.generic_string() == Words[3])
			{
				Names.push_back(Name.generic_string());
			}
		}
	}
	std::sort(Names.begin(), Names.end());
	FTally Tally;
	for (const std::string& Name : Names)
	{
		OneModel(Name, Tally, false);
	}
	std::printf("%lld made-up checks; %d model files, %d read the short way, %d forms, %d with two loads: %lld checks\n", MadeChecks, Tally.Files, Tally.Lifted, Tally.Forms, Tally.WithLoads, Checks);
	std::printf("  %.1f million numbers lifted out of the text; numbers asked of the tree for all forms: %.1f million the old way, %lld the short way\n",
		static_cast<double>(Tally.Numbers) / 1e6, static_cast<double>(Tally.AskedOfWholeTree) / 1e6, Tally.AskedOfRestTree);
	std::printf("  every file read, both forms built (this machine, the stand-in tree): %.2f s the old way, %.2f s the short way (the lifting alone %.2f s)\n",
		Tally.WholeSeconds, Tally.ShortSeconds, Tally.LiftSeconds);
	if (Wrong > 0 || (Count < 4 && Tally.Files < 100))
	{
		std::printf("FAIL: %d wrong%s\n", Wrong, Tally.Files < 100 ? ", and too few model files found" : "");
		return 1;
	}
	std::printf("PASS: the short way builds the very model the old way builds, of every model file\n");
	return 0;
}
