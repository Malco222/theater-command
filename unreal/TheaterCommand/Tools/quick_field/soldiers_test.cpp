// tc.Speed.QuickField's 1: a land battle's soldier files read, posed and dressed on the other cores with their gore twins
// (Battle/LandSoldiers.cpp's FAhead, as it stands, over a small stand-in for Unreal's files and tasks, soldiers_stub.h)
// against the same files read one after another on the game thread by LandMen alone, as MakeMen did until 25 December 2026.
// Every number of every man is compared.   soldiers_test <Content> <recording[=nation,nation,date,lat,lon]> ...
#include "soldiers_stub.h"

#include "Battle/LandMenCrouch.h"
#include "Battle/LandMenTrench.h"
#include "Battle/LandSoldiers.cpp"

namespace
{
	int Faults = 0;
	void Check(bool bTrue, const std::string& What)
	{
		if (!bTrue && ++Faults <= 20) std::printf("  FAULT  %s\n", What.c_str());
	}

	/** Everything of a man, run together into bytes. */
	struct Fold
	{
		std::string Out;
		template <class T> requires(std::is_arithmetic_v<T>) void Add(const T& One) { Out.append(reinterpret_cast<const char*>(&One), sizeof(T)); }
		void Add(const std::string& One) { Add(One.size()); Out += One; }
		void Add(const LandMen::Vec3& One) { Out.append(reinterpret_cast<const char*>(&One), sizeof(One)); }
		template <class T> void Add(const std::vector<T>& Them) { Add(Them.size()); for (const auto& One : Them) Add(static_cast<const T&>(One)); }
		template <class A, class B> void Add(const std::pair<A, B>& One) { Add(One.first); Add(One.second); }
		template <class K, class T> void Add(const std::map<K, T>& Them) { Add(Them.size()); for (const auto& One : Them) { Add(One.first); Add(One.second); } }
		template <class T, size_t N> void Add(const T (&Them)[N]) { for (const T& One : Them) Add(One); }
		void Add(const LandMen::Quat& One) { Out.append(reinterpret_cast<const char*>(&One), sizeof(One)); }
		void Add(const LandMen::Keys& K) { Add(K.T); Add(K.Rot); Add(K.Move); }
		void Add(const LandMen::ClipEvent& E) { Add(E.T); Add(E.Until); Add(E.Fx); Add(E.Cue); Add(E.SocketName); Add(E.BoneName); Add(E.Socket); Add(E.Bone); Add(E.bFirstLoopOnly); }
		void Add(const LandMen::Clip& C)
		{
			Add(C.Name); Add(C.Weapon); Add(C.Long); Add(C.Stride); Add(C.bLoop); Add(C.bEndOffset); Add(C.EndOffset); Add(C.RotOf); Add(C.MoveOf); Add(C.Rots); Add(C.Moves); Add(C.Events);
			Add(C.FlashT); Add(C.ReleaseT); Add(C.LeftFoot); Add(C.StyleOf); Add(C.PaceLo); Add(C.PaceHi); Add(C.Seats.size()); Add(C.Props.size());
			for (const auto& P : C.Props) { Add(P.Name); Add(P.Fields); Add(P.T); Add(P.Values); }
		}
		void Add(const LandMen::Mesh& M)
		{
			Add(M.Points); Add(M.At); Add(M.Facing); Add(M.Paint); Add(M.Part); Add(M.Part2); Add(M.W2); Add(M.Shade); Add(M.Tint); Add(M.ShadeClean); Add(M.Dirt); Add(M.DirtWet); Add(M.Wet); Add(M.Snow); Add(M.Ink); Add(M.Triangles);
		}
		void Add(const LandMen::ClothLevel& L)
		{
			Add(L.Points); Add(L.At); Add(L.Facing); Add(L.Uv); Add(L.Part); Add(L.Part2); Add(L.W2); Add(L.Paint); Add(L.Kit); Add(L.Kind); Add(L.Tint); Add(L.Mul); Add(L.Triangles);
		}
		void Add(const LandMen::Cloth& C)
		{
			Add(C.Name); Add(C.Picture); Add(C.Body); Add(C.Heads); Add(C.Kits); Add(C.Paints); Add(C.Muzzle); Add(C.bMuzzle); Add(C.OwnHelmet); Add(C.Bare); Add(C.Gun); Add(C.CapShare); Add(C.Load); Add(C.OwnFinishes);
			Add(C.UnderSpine); Add(C.UnderNeck); Add(C.UnderHead); Add(C.Spine); Add(C.Neck); Add(C.Head); Add(C.Limbs.size());
			for (const auto& G : C.Gaits) for (const auto& One : G) { Add(One.Clip); Add(One.Who); }
			for (const auto& L : C.Limbs) { Add(L.Whole); Add(L.Off); }
		}
		void Add(const LandMen::Soldier& S)
		{
			Add(S.Name); Add(S.Weapon); Add(S.Bones.size());
			for (const auto& B : S.Bones) { Add(B.Name); Add(B.Parent); Add(B.Head); }
			Add(S.Clips); Add(S.Meshes); Add(S.Inks); Add(S.OwnPaints); Add(S.OwnPaintNames); Add(S.HelmetFirst); Add(S.HelmetCount); Add(S.PackFirst); Add(S.PackCount); Add(S.Deaths); Add(S.DeathsGore); Add(S.GoreFrom); Add(S.Styles);
			for (const auto& F : S.Faces) { Add(F.Name); Add(F.Tone); for (const auto& L : F.Lods) { Add(L.At); Add(L.Move); Add(L.Facing); Add(L.TintAt); Add(L.Tint); } }
			for (const auto& F : S.Finishes) { Add(F.Name); Add(F.From); Add(F.To); Add(F.Season); Add(F.Front); Add(F.Share); Add(F.Lods); }
			for (const auto& D : S.Detail) { Add(D.At); Add(D.Mul); Add(D.EyeAt); Add(D.EyeWas); }
			for (const auto& J : S.Joins) { Add(J.Point); Add(J.Part); Add(J.Part2); Add(J.W2); Add(J.Mask); }
			for (const auto& C : S.Cuts) { Add(C.Bone); Add(C.BoneIx); }
			Add(S.bSlung); Add(S.SlungHigh); Add(S.SlungLow); Add(S.WeaponBone()); Add(S.RootChildren());
			Add(static_cast<bool>(S.Dressed));
			if (S.Dressed) Add(*S.Dressed);
		}
	};

	std::string TextAt(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::ostringstream All;
		All << In.rdbuf();
		return All.str();
	}

	/** As MakeMen read one: the file, his poses, his cloth. */
	std::shared_ptr<LandMen::Soldier> AsBefore(const std::string& Folder, const std::string& Army, const LandSoldiers::FHow& How)
	{
		const std::string Text = TextAt(Folder + "soldier_" + Army + ".json"), Cloth = TextAt(Folder + "Cloth/soldier_" + Army + ".json");
		if (Text.empty()) return nullptr;
		auto One = std::make_shared<LandMen::Soldier>();
		std::string Why;
		if (!One->Load(Text, Why, How.bWorn)) return nullptr;
		if (How.bCrouch) LandMen::CrouchLow(*One);
		if (How.bTrench) LandMen::StandTo(*One);
		const bool bWinter = Army.size() > 7 && Army.compare(Army.size() - 7, 7, "_winter") == 0;
		if (How.bCloth && (How.bWinterCloth || !bWinter) && !Cloth.empty()) One->Dress(Cloth, Why);
		return One;
	}
	std::shared_ptr<LandMen::Soldier> TwinAsBefore(const std::string& Folder, const std::string& Army, const LandSoldiers::FHow& How, const LandMen::Soldier& Own)
	{
		const std::string Text = TextAt(Folder + "soldier_" + Army + "_gore.json"), Cloth = TextAt(Folder + "Cloth/soldier_" + Army + "_gore.json");
		if (Text.empty()) return nullptr;
		auto One = std::make_shared<LandMen::Soldier>();
		std::string Why;
		if (!One->Load(Text, Why, How.bWorn)) return nullptr;
		if (How.bTorn && Own.Dressed && !Cloth.empty()) One->DressTorn(Own, Cloth, Why);
		return One;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3) return 2;
	Stub::Game = std::this_thread::get_id();
	FPaths::Content = FString(UTF8_TO_TCHAR(Argv[1]));
	const std::string Content = Argv[1], Folder = Content + "/Models/Soldiers/";
	LandMen::Crowd Rows;
	std::string Error;
	if (!Rows.ReadArmies(TextAt(Content + "/Data/LandBattles/armies.json"), Error)) { std::printf("armies.json: %s\n", Error.c_str()); return 1; }
	LandSoldiers::FHow How;
	How.bWorn = How.bCloth = How.bCrouch = How.bTrench = How.bGore = How.bTorn = true;
	for (int A = 2; A < Argc; ++A)
	{
		const std::string Arg = Argv[A], Name = Arg.substr(0, Arg.find('='));
		std::vector<std::string> Words;
		std::stringstream Rest(Arg.find('=') == std::string::npos ? "" : Arg.substr(Arg.find('=') + 1));
		for (std::string W; std::getline(Rest, W, ',');) Words.push_back(W);
		Words.resize(5);
		LandFeed::Recording Rec;
		if (!LandFeed::ReadRecording(TextAt(Content + "/Data/LandBattles/" + Name + ".json"), Rec, Error)) { std::printf("%s: %s\n", Argv[A], Error.c_str()); return 1; }
		for (size_t K = 0; K < 2; ++K)
			if (!Words[K].empty())
			{
				Rec.Sides[K].Nat = Words[K];
				Rec.Sides[K].StandIn.clear();
				Rec.Sides[K].Army.clear();
			}
		if (!Words[2].empty()) Rec.Date = Words[2];
		if (!Words[3].empty()) Rec.Weather.Lat = std::atof(Words[3].c_str());
		if (!Words[4].empty()) Rec.Weather.Lon = std::atof(Words[4].c_str());
		const int Before = Faults;
		const TSet<FString> Armies = LandSoldiers::FilesOf(Rec, Rows, true);
		LandSoldiers::FAhead Ahead(Armies, How);
		Ahead.Wait();
		LandSoldiers::FHow Else = How;
		Else.bWorn = false;
		Check(Ahead.Fits(How) && !Ahead.Fits(Else), Arg + ": read as asked");
		const int Files = Ahead.Files();
		int Men = 0, Twins = 0;
		size_t Bytes = 0;
		std::string Said;
		for (const FString& Army : Armies)
		{
			const std::string Is(Army.S.begin(), Army.S.end()), At = Arg + ", " + Is;
			const std::shared_ptr<LandMen::Soldier> Was = AsBefore(Folder, Is, How);
			const TUniquePtr<LandSoldiers::FMan> Man = Ahead.Man(Army);
			const TUniquePtr<LandSoldiers::FTwin> Twin = Ahead.Twin(Army);
			Check(Man.IsValid() && (Man->File != nullptr) == (Was != nullptr) && !Man->bWrong && !Man->bDetail && !Man->bDressWrong, At + ": there or not");
			if (!Was || !Man.IsValid() || !Man->File) continue;
			++Men;
			Said += " " + Is;
			Fold Old, New, Again;
			Old.Add(*Was);
			New.Add(*Man->File);
			Again.Add(*LandSoldiers::Read(Army, How).File);
			Check(Old.Out == New.Out && Old.Out == Again.Out, At + ": the man");
			Bytes += Old.Out.size();
			const std::shared_ptr<LandMen::Soldier> TwinWas = TwinAsBefore(Folder, Is, How, *Was);
			Check(Twin.IsValid() && (Twin->File != nullptr) == (TwinWas != nullptr), At + ": his twin there or not");
			if (!TwinWas || !Twin.IsValid() || !Twin->File) continue;
			++Twins;
			Check(Twin->bRead && !Twin->bTornWrong && Twin->bTorn == static_cast<bool>(TwinWas->Dressed), At + ": his twin read and dressed");
			Fold OldTwin, NewTwin;
			OldTwin.Add(*TwinWas);
			NewTwin.Add(*Twin->File);
			Check(OldTwin.Out == NewTwin.Out, At + ": his twin");
			Bytes += OldTwin.Out.size();
		}
		Check(Men > 1 && Men == Files && !Ahead.Man(TEXT("USA")).IsValid() && Ahead.Seconds() > 0.0, Arg + ": how many, and each taken once");
		std::printf("%-44s %2d men, %2d twins, %3zu MB compared, %s:%s\n", Argv[A], Men, Twins, Bytes >> 20, Faults == Before ? "all the same" : "NOT THE SAME", Said.c_str());
		// (and one begun and let go at once: it waits for its tasks)
		{ LandSoldiers::FAhead Gone(Armies, How); }
	}
	std::printf("%s\n", Faults ? "NOT THE SAME MEN" : "the same men, read ahead or not");
	return Faults ? 1 : 0;
}
