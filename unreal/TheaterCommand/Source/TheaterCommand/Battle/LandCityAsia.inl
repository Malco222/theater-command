// The towns of East Asia in a land battle: China, Manchuria, Korea, Japan and Formosa (inside the trials "citywalls" to
// "wallwork", as every town is). LandCity.cpp alone reads this, after its own shapes, its mason and its roofs.
//
// Until 26 December 2026 Seoul, Hsinking and Taihoku were ruined European stone towns, gables, red tiles and chimneys (the land
// testers' LOOKS10-6). A street there is of shop houses five to seven metres wide, wall to wall, two storeys and now and then
// three, each its own owner's and its own colour: boards let into a sill for a shop front, a small tiled roof over the
// pavement, a painted board hung out over the street; over it all gray tile, laid in ribs down a slope that hangs a little, far
// out over the wall. The houses beyond stand each alone, one storey under a wide roof. The heart keeps a few blocks as the
// banks and offices of those cities were, brick and stone after Europe's.

/** Whose way a town is built in. */
enum class Eastern : int
{
	No,
	North,   // gray brick, a gable with a coping (China north of the Huai, Manchuria)
	South,   // limewashed walls, the party walls stepped up over the roofs against fire (China south of it)
	Korea,   // plaster between posts, a deep roof with its corners up
	Japan,   // weathered boards and plaster, a low roof with straight eaves
	Formosa  // brick and plaster fronts over arcades, a pediment to each
};

/** By where the field lies: the countries' borders as straight lines, good to a province. */
Eastern EasternAt(double Lat, double Lon)
{
	if (Lat > 21.7 && Lat < 25.6 && Lon > 119.8 && Lon < 122.2) return Eastern::Formosa;
	if ((Lat >= 24.0 && Lat < 31.0 && Lon >= 123.0 && Lon < 146.0) || (Lat >= 31.0 && Lat < 34.6 && Lon >= 129.2 && Lon < 146.0) ||
	    (Lat >= 34.6 && Lat < 41.6 && Lon >= 130.9 && Lon < 146.0) || (Lat >= 41.6 && Lat < 45.7 && Lon >= 139.2 && Lon < 146.0))
		return Eastern::Japan;
	if (Lat >= 33.0 && Lon >= 124.4 && Lon < 130.9 && Lat < 40.0 + 0.42 * (Lon - 124.4)) return Eastern::Korea;
	// (not Mongolia, not the Amur's and Ussuri's far banks, not Indochina, Burma or Luzon)
	const bool bNorthern = Lon > 117.0 ? Lat < 49.6 : Lat < 42.5;
	const bool bChina = Lon > 99.0 && bNorthern && (Lon < 131.2 || (Lat > 45.2 && Lat < 48.4 && Lon < 134.5)) && (Lat >= 22.6 || (Lon > 107.8 && Lat >= 18.0 && (Lat >= 21.7 || Lon < 117.5)));
	return !bChina ? Eastern::No : Lat < 33.2 ? Eastern::South : Eastern::North;
}

/** The colours a house there wears, its own by Key; the blocks of the heart keep the style they were given. */
Paints EasternPaints(const Paints& From, Eastern Land, uint64_t Key)
{
	Paints P = From;
	P.bFlat = false;
	P.bMud = false;
	const double U = Unit(Hash(Key, 0xEA51)), Old = 0.9 + 0.2 * Unit(Hash(Key, 0xEA52));
	Tone Face = Rgb(112, 110, 105);
	bool bPlaster = false;
	uint8_t Made = LandField::OfBrick;
	const Tone GrayBrick = Rgb(110, 107, 101), RedBrick = Rgb(132, 82, 64), Lime = Rgb(172, 167, 153), Ochre = Rgb(166, 150, 120), Boards = Rgb(98, 84, 69);
	switch (Land)
	{
	case Eastern::North:
		Face = U < 0.66 ? GrayBrick : U < 0.82 ? RedBrick : Ochre;
		bPlaster = U >= 0.82;
		break;
	case Eastern::South:
		Face = U < 0.62 ? Lime : U < 0.86 ? GrayBrick : Ochre;
		bPlaster = U < 0.62 || U >= 0.86;
		break;
	case Eastern::Korea:
		Face = U < 0.56 ? Rgb(172, 164, 145) : U < 0.8 ? Boards : RedBrick;
		bPlaster = U < 0.56;
		Made = U >= 0.56 && U < 0.8 ? static_cast<uint8_t>(LandField::OfBoards) : static_cast<uint8_t>(LandField::OfBrick);
		break;
	case Eastern::Japan:
		Face = U < 0.64 ? Varied(Boards, 0.82 + 0.4 * Unit(Hash(Key, 0xEA53)), 0.0) : Rgb(168, 161, 144);
		bPlaster = U >= 0.64;
		Made = LandField::OfBoards;
		break;
	default:
		Face = U < 0.5 ? Rgb(130, 84, 67) : U < 0.82 ? Lime : Ochre;
		bPlaster = U >= 0.5;
		break;
	}
	P.bPlaster = bPlaster;
	for (int K = 0; K < 3; ++K) P.Face[K] = Wearing(Varied(Face, Old * (0.96 + 0.04 * K), 0.0), bPlaster ? static_cast<uint8_t>(LandField::OfRender) : Made);
	// (under the plaster: clay on a lath of bamboo in Japan and Korea, the bricks elsewhere)
	const bool bClay = Land == Eastern::Japan || (Land == Eastern::Korea && U < 0.8);
	P.Core = bClay ? Wearing(Varied(Rgb(118, 98, 74), Old, 0.0), LandField::OfDaub) : Wearing(Land == Eastern::Formosa || (Land != Eastern::South && U >= 0.66) ? Varied(RedBrick, 0.95, 0.0) : Varied(GrayBrick, 0.95, 0.02), LandField::OfBrick);
	P.Trim = Wearing(Land == Eastern::Formosa ? Rgb(160, 152, 134) : Rgb(126, 121, 111), LandField::OfHewn);
	P.Inner = Wearing(Rgb(132, 123, 106), LandField::OfRender);
	const double V = Unit(Hash(Key, 0xEA54));
	const Tone Tile = Land == Eastern::Japan ? Rgb(78, 81, 85) : Land == Eastern::Formosa && V < 0.45 ? Rgb(112, 80, 66) : Rgb(86, 86, 84);
	P.Roof = Wearing(Varied(Tile, 0.88 + 0.26 * V, 0.0), LandField::OfTile);
	P.Timber = Wearing(Varied(Land == Eastern::North ? Rgb(92, 67, 53) : Rgb(86, 68, 52), 0.85 + 0.3 * Unit(Hash(Key, 0xEA55)), 0.0), LandField::OfWood);
	P.Rubble[0] = Wearing(P.Core, LandField::OfRubble);
	P.Rubble[1] = Wearing(Rgb(126, 119, 105), LandField::OfRubble);
	P.Rubble[2] = Wearing(Varied(Tile, 0.95, 0.0), LandField::OfRubble);
	if (!From.bWorked)
	{
		for (Tone* C : { &P.Face[0], &P.Face[1], &P.Face[2], &P.Core, &P.Trim, &P.Inner, &P.Roof, &P.Timber, &P.Rubble[0], &P.Rubble[1], &P.Rubble[2] }) C->Made = LandField::OfNone;
	}
	return P;
}

/** The tall blocks on the main streets, of the 1920s and 1930s: banks, offices and stores of poured concrete under gray or sand
 * coloured render, one in five faced with dull brown tiles, their roofs flat. (Under the north's brick and slates they stood in
 * Seoul like cotton mills, blood red in a low sun.) */
Paints EasternBlock(const Paints& From, uint64_t Key)
{
	Paints P = From;
	P.bFlat = true;
	P.bOffice = true;
	const double U = Unit(Hash(Key, 0xEA60)), Old = 0.88 + 0.2 * Unit(Hash(Key, 0xEA61));
	const bool bTiled = U >= 0.8;
	const Tone Face = U < 0.45 ? Rgb(138, 134, 125) : bTiled ? Rgb(107, 89, 76) : Rgb(156, 145, 122);
	P.bPlaster = !bTiled;
	for (int K = 0; K < 3; ++K) P.Face[K] = Wearing(Varied(Face, Old * (0.95 + 0.05 * K), 0.0), bTiled ? LandField::OfBrick : LandField::OfRender);
	P.Core = Wearing(Rgb(116, 104, 92), LandField::OfBrick);
	P.Trim = Wearing(Varied(Rgb(150, 144, 131), Old, 0.0), LandField::OfRender);
	P.Inner = Wearing(Rgb(130, 124, 112), LandField::OfRender);
	P.Roof = Wearing(Rgb(104, 101, 95), LandField::OfRender);
	P.Rubble[0] = Wearing(P.Core, LandField::OfRubble);
	P.Rubble[1] = Wearing(Rgb(126, 121, 111), LandField::OfRubble);
	P.Rubble[2] = Wearing(Rgb(98, 92, 84), LandField::OfRubble);
	return P;
}

/**
 * A tiled roof as East Asia lays it: a ridge along x, two slopes that hang in a slack line from it far out over the walls, the
 * eaves drawn up toward the corners. Hip 1: a plain gable at each end. Less: from that share of the way down, a skirt of roof
 * runs round the ends too, the small gable standing over it.
 */
struct HungRoof
{
	double HL = 5.0, HD = 4.5;     // the walls' half length and depth
	double Eaves = 6.5;            // the slope's height over the walls' faces
	double High = 2.4;             // the ridge over that
	double Over = 0.9, OverEnd = 0.3; // how far it stands out over the front and back, and over the ends
	double Lift = 0.0;             // how far a corner is drawn up
	double Horn = 0.0;             // how far the ridge's ends are
	double Hip = 1.0;
	double HoleX = 0.0, HoleR = 0.0; // a shell's hole in one slope, its middle along the ridge and its half width; none: 0
	int HoleSide = -1;             // the slope it is in: -1 the front, 1 the back

	double Reach() const { return HD + Over; }
	/** How much of its fall lies above a share V of the way out from the ridge (0 to 1): steep at the ridge, slack at the eaves. */
	static double Fallen(double V) { return 0.42 * V + 0.58 * (1.0 - std::pow(1.0 - V, 1.8)); }
	double Fall() const { return High / Fallen(HD / Reach()); }
	double Ridge() const { return Eaves + High; }
	/** The slope's height a share V out from the ridge, not at a corner. */
	double At(double V) const { return Ridge() - Fall() * Fallen(std::clamp(V, 0.0, 1.0)); }
	/** Its half length a share V out. */
	double Half(double V) const
	{
		const double Whole = HL + OverEnd;
		return Hip >= 1.0 ? Whole : Whole - (1.0 - std::max(V, Hip)) * Reach();
	}
	double Drawn(double Along, double V) const { return Lift * std::pow(Smooth(0.45, 1.0, std::fabs(Along)), 1.5) * V * V; }
	/** A place on the front (Side -1) or the back (1) slope: Along -1 to 1 of its length there, V out from the ridge. */
	V3d Slope(int Side, double Along, double V) const { return { Along * Half(V), Side * Reach() * V, At(V) + Drawn(Along, V) }; }
	/** A place on an end's skirt (Side -1 at -x, 1 at +x), Along -1 to 1 of its width there. */
	V3d Skirt(int Side, double Along, double V) const { return { Side * Half(V), Along * Reach() * V, At(V) + Drawn(Along, V) }; }
};

/** What was written from point From on and faces the sky faces it only so far (Up, of 1): the snow lies on a face by how level it
 * is, and a plain face that stands for a heap of rubble or a hole took all of it. */
void LeanFrom(Writer& W, size_t From, double Up)
{
	for (size_t K = From; K < W.M.Points(); ++K)
	{
		if (static_cast<double>(W.M.Normals[3 * K + 2]) <= Up) continue;
		const double X = W.M.Normals[3 * K], Y = W.M.Normals[3 * K + 1], Flat = std::hypot(X, Y), Side = std::sqrt(1.0 - Up * Up);
		W.M.Normals[3 * K] = static_cast<float>(Flat > 0.05 ? X / Flat * Side : 0.0);
		W.M.Normals[3 * K + 1] = static_cast<float>(Flat > 0.05 ? Y / Flat * Side : Side);
		W.M.Normals[3 * K + 2] = static_cast<float>(Up);
	}
}

/** Four corners turned to face the way their normals do. */
void Faced(Writer& W, const V3d (&Q)[4], const V3d (&N)[4], const Tone (&C)[4])
{
	uint32_t Id[4];
	for (int K = 0; K < 4; ++K) Id[K] = W.Vert(Q[K].X, Q[K].Y, Q[K].Z, N[K].X, N[K].Y, N[K].Z, C[K]);
	const bool bTurn = Dot3(Cross3(Q[1] - Q[0], Q[2] - Q[0]) + Cross3(Q[2] - Q[0], Q[3] - Q[0]), N[0] + N[2]) < 0.0;
	W.Tri(Id[0], Id[bTurn ? 2 : 1], Id[bTurn ? 1 : 2]);
	W.Tri(Id[0], Id[bTurn ? 3 : 2], Id[bTurn ? 2 : 3]);
}

void LayHungRoof(Writer& W, const Paints& P, const HungRoof& F, uint64_t Key, int Lod)
{
	const Tone Under = Varied(P.Timber, 0.62, 0.0), Boards = Mixed(P.Timber, P.Dust, 0.2);
	const auto Dice = [Key](int A, int B, uint64_t Which) { return Unit(Hash(Key ^ Which, static_cast<uint64_t>(A + 64), static_cast<uint64_t>(B + 64))); };
	const auto Ink = [&](const V3d& Q, double V) {
		// (rain and soot run down it; moss sits low on it, dust along the eaves; no two tilers' patches one gray)
		const double N1 = Noise(Q.X / 2.1, Q.Y / 0.9 + Q.Z, Key ^ 0x2F), N2 = Noise(Q.X / 0.7, Q.Y / 3.0, Key ^ 0x31);
		const Tone C = Varied(P.Roof, 0.98 + 0.13 * N1 + 0.05 * N2, 0.02 * N1);
		return Mixed(C, Wearing(Rgb(92, 93, 72), C.Made), 0.32 * Smooth(0.1, 0.6, N1) * Smooth(0.3, 0.9, V));
	};
	const int High = P.bPlainest ? 1 : Lod == 0 ? 7 : Lod == 1 ? 4 : 2;
	// One sheet of it: Place(along, v) from V0 down to the eaves, over Long metres; Hole says where the tiles are gone.
	const auto Sheet = [&](auto&& Place, double V0, double Long, auto&& Gone, bool bHoled) {
		const double Step = Lod == 0 ? 0.62 : Lod == 1 ? 1.5 : 1e9;
		const int Wide = P.bPlainest || (Lod >= 2 && F.Lift <= 0.12) ? 1 : Lod >= 2 ? 4 : std::max(4, static_cast<int>(std::lround(Long / Step)));
		const auto U = [&](int I) { return -1.0 + 2.0 * I / Wide; };
		const auto V = [&](int J) { return V0 + (1.0 - V0) * J / High; };
		const auto Up = [&](double A, double B) {
			constexpr double E = 0.01;
			const V3d N = Norm3(Cross3(Place(std::min(1.0, A + E), B) - Place(std::max(-1.0, A - E), B), Place(A, std::min(1.0, B + E)) - Place(A, std::max(V0, B - E))));
			return N.Z < 0.0 ? N * -1.0 : N;
		};
		const double Wall = F.HD / F.Reach();
		for (int J = 0; J < High; ++J)
			for (int I = 0; I < Wide; ++I)
			{
				const double Ua = U(I), Ub = U(I + 1), Va = V(J), Vb = V(J + 1);
				const double Off = bHoled ? Gone(0.5 * (Ua + Ub), 0.5 * (Va + Vb)) + 0.45 * (Dice(I, J, 0x7063) - 0.5) : 9.0;
				if (Off < 1.0) continue;
				const bool bBare = Lod == 0 && Off < 1.35; // (the boards under the tiles, a hand lower)
				const V3d Q[4] = { Place(Ua, Va), Place(Ub, Va), Place(Ub, Vb), Place(Ua, Vb) };
				const V3d N[4] = { Up(Ua, Va), Up(Ub, Va), Up(Ub, Vb), Up(Ua, Vb) };
				const Tone Bare = Varied(Boards, 0.75 + 0.35 * Dice(I, J, 0x7064), 0.0);
				const V3d Sunk{ 0.0, 0.0, bBare ? -0.06 : 0.0 };
				Faced(W, { Q[0] + Sunk, Q[1] + Sunk, Q[2] + Sunk, Q[3] + Sunk }, N, { bBare ? Bare : Ink(Q[0], Va), bBare ? Bare : Ink(Q[1], Va), bBare ? Bare : Ink(Q[2], Vb), bBare ? Bare : Ink(Q[3], Vb) });
				if (Lod >= 2) continue;
				// (its underside, where one can stand under it: the eaves, and through a hole all of it)
				if (F.HoleR > 0.0 || Vb > Wall)
				{
					const V3d Down{ 0.0, 0.0, -0.13 };
					const V3d M[4] = { N[0] * -1.0, N[1] * -1.0, N[2] * -1.0, N[3] * -1.0 };
					Faced(W, { Q[0] + Down, Q[1] + Down, Q[2] + Down, Q[3] + Down }, M, { Under, Under, Under, Under });
				}
				if (J + 1 == High)
				{
					// (the eaves' edge: the tiles' ends, a line of round ones, over the board)
					V3d Out = Q[3] - Q[0];
					Out.Z = 0.0;
					Out = Norm3(Out);
					const V3d Down{ 0.0, 0.0, -0.15 };
					const Tone Edge = Varied(P.Roof, 0.78, 0.0);
					Faced(W, { Q[3], Q[2], Q[2] + Down, Q[3] + Down }, { Out, Out, Out, Out }, { Edge, Edge, Under, Under });
				}
				// The ribs: the round tiles over the joints, every two hands along, each cell's own so none runs over a hole.
				if (Lod != 0 || bBare) continue;
				for (int K = 0; K < 2; ++K)
				{
					const double A = Lerp(Ua, Ub, 0.25 + 0.5 * K);
					const V3d Top = Place(A, Va), Foot = Place(A, Vb), Nt = Up(A, Va), Nf = Up(A, Vb);
					const V3d Side = Norm3(Cross3(Foot - Top, Nt));
					constexpr double Half = 0.075, Proud = 0.065;
					const Tone Ct = Varied(Ink(Top, Va), 1.1, 0.0), Cf = Varied(Ink(Foot, Vb), 1.1, 0.0);
					for (const double Sd : { -1.0, 1.0 })
					{
						const V3d Turn = Norm3(Side * Sd + Nt * 0.7);
						Faced(W, { Top + Side * (Sd * Half), Foot + Side * (Sd * Half), Foot + Nf * Proud, Top + Nt * Proud }, { Turn, Turn, Nf, Nt }, { Varied(Ct, 0.8, 0.0), Varied(Cf, 0.8, 0.0), Cf, Ct });
					}
				}
			}
	};
	const double Length = 2.0 * (F.HL + F.OverEnd), Hang = F.High / F.HD, Rise = std::hypot(1.0, Hang) * F.Reach();
	const auto GoneOn = [&](double Along, double V) { return std::hypot((Along * F.Half(V) - F.HoleX) / std::max(0.1, F.HoleR), (V - 0.5) * Rise / std::max(0.1, std::min(0.36 * Rise, 0.9 * F.HoleR))); };
	for (const int Side : { -1, 1 })
	{
		const bool bHoled = F.HoleR > 0.0 && Side == F.HoleSide && Lod <= 1;
		Sheet([&](double A, double V) { return F.Slope(Side, A, V); }, 0.0, Length, GoneOn, bHoled);
		if (F.HoleR > 0.0 && Side == F.HoleSide && Lod >= 2)
		{
			const V3d Mid = F.Slope(Side, F.HoleX / F.Half(0.5), 0.5), Down = Norm3(F.Slope(Side, 0.0, 0.7) - F.Slope(Side, 0.0, 0.3)), N = Norm3(Cross3(V3d{ static_cast<double>(-Side), 0.0, 0.0 }, Down));
			const size_t From = W.M.Points();
			TornPatch(W, Mid + N * 0.12, V3d{ 0.95 * F.HoleR, 0.0, 0.0 }, Down * (0.32 * Rise), N.Z < 0.0 ? N * -1.0 : N, Mixed(Varied(P.Timber, 0.6, 0.0), P.Soot, 0.55), Key ^ 0x7003);
			LeanFrom(W, From, 0.45); // (a hole stays dark when snow lies on the roof round it)
		}
		// (the rafters across the hole, some of them broken off)
		if (bHoled)
			for (int K = 0; K < std::max(3, static_cast<int>(2.0 * F.HoleR / (Lod == 0 ? 0.55 : 1.1))); ++K)
			{
				const double X = F.HoleX - F.HoleR + (K + 0.5) * (Lod == 0 ? 0.55 : 1.1), Cut = Dice(K, 0, 0x7065);
				const auto On = [&](double V) { return F.Slope(Side, X / F.Half(V), V) + V3d{ 0.0, 0.0, -0.16 }; };
				if (Cut > 0.6) Beam(W, On(0.05), On(0.95), 0.11, P.Timber);
				else Beam(W, On(0.95), On(0.95 - (0.25 + 0.5 * Cut)), 0.11, Mixed(P.Timber, P.Char, 0.6));
			}
	}
	const auto None = [](double, double) { return 9.0; };
	if (F.Hip < 1.0)
		for (const int Side : { -1, 1 })
		{
			Sheet([&](double A, double V) { return F.Skirt(Side, A, V); }, F.Hip, 2.0 * F.Reach(), None, false);
			// (the small gable over the skirt, a hand back from the slopes' ends)
			const double X = Side * (F.Half(0.0) - (Lod >= 2 ? 0.02 : 0.3)), Out = Side;
			const int Cuts = Lod == 0 ? 4 : 2;
			const Tone Wall = Mixed(P.Face[Key % 3], P.Timber, 0.35);
			for (int K = 0; K < Cuts; ++K)
			{
				const double Va = F.Hip * K / Cuts, Vb = F.Hip * (K + 1) / Cuts, Foot = F.At(F.Hip) - 0.1;
				for (const double Sd : { -1.0, 1.0 })
				{
					const V3d N{ Out, 0.0, 0.0 };
					Faced(W, { { X, Sd * F.Reach() * Va, Foot }, { X, Sd * F.Reach() * Vb, Foot }, { X, Sd * F.Reach() * Vb, F.At(Vb) }, { X, Sd * F.Reach() * Va, F.At(Va) } }, { N, N, N, N }, { Wall, Wall, Varied(Wall, 0.7, 0.0), Varied(Wall, 0.7, 0.0) });
				}
			}
		}
	// The ridge: courses of tile a foot high, its ends drawn up; pieces of it down where the hole reaches it.
	const double Tip = F.Half(0.0) - 0.02;
	const int Runs = P.bPlainest || Lod >= 2 ? (F.Horn > 0.1 ? 4 : 1) : Lod == 1 ? 6 : 12;
	const auto Crest = [&](double A) { return V3d{ A * Tip, 0.0, F.Ridge() - 0.08 + F.Horn * std::pow(Smooth(0.4, 1.0, std::fabs(A)), 1.6) }; };
	const Tone Cap = Varied(P.Roof, 1.12, 0.0);
	for (int K = 0; K < Runs; ++K)
	{
		const double Aa = -1.0 + 2.0 * K / Runs, Ab = -1.0 + 2.0 * (K + 1) / Runs;
		if (F.HoleR > 0.0 && Lod <= 1 && std::fabs(0.5 * (Aa + Ab) * Tip - F.HoleX) < 0.7 * F.HoleR && Dice(K, 1, 0x7066) < 0.6) continue;
		const V3d A = Crest(Aa), B = Crest(Ab);
		const V3d C[8] = { A + V3d{ 0, -0.15, 0 }, B + V3d{ 0, -0.15, 0 }, B + V3d{ 0, 0.15, 0 }, A + V3d{ 0, 0.15, 0 }, A + V3d{ 0, -0.1, 0.36 }, B + V3d{ 0, -0.1, 0.36 }, B + V3d{ 0, 0.1, 0.36 }, A + V3d{ 0, 0.1, 0.36 } };
		Hexa(W, C, false, [&](const V3d& Q, const V3d& N) { return Varied(Cap, (N.Z > 0.5 ? 1.05 : 0.88) + 0.06 * Noise(Q.X / 0.6, 0.5, Key ^ 0x41), 0.0); });
	}
	if (Lod >= 2) return;
	for (const int Side : { -1, 1 })
	{
		// (the end tile; down each hip a ridge of its own)
		const V3d E = Crest(Side);
		Block(W, E, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -0.12, 0.12, -0.2, 0.2, 0.05, 0.62, false, [&](const V3d&, const V3d&) { return Varied(Cap, 0.92, 0.0); });
		if (F.Hip >= 1.0) continue;
		for (const double Sd : { -1.0, 1.0 })
			for (int K = 0; K < 3; ++K)
			{
				const auto On = [&](double T) { const double V = Lerp(F.Hip, 1.0, T); return F.Slope(Sd < 0.0 ? -1 : 1, Side, V) + V3d{ 0.0, 0.0, 0.08 }; };
				Beam(W, On(K / 3.0), On((K + 1) / 3.0), 0.24, Cap);
			}
	}
	// (the rafters' ends under the eaves)
	if (Lod == 0)
		for (const int Side : { -1, 1 })
			for (double X = -F.HL + 0.3; X < F.HL - 0.1; X += 0.62)
			{
				const double V = 0.985, Vi = F.HD / F.Reach() - 0.04;
				if (F.HoleR > 0.0 && Side == F.HoleSide && std::fabs(X - F.HoleX) < 0.8 * F.HoleR) continue;
				Beam(W, F.Slope(Side, X / F.Half(Vi), Vi) + V3d{ 0, 0, -0.2 }, F.Slope(Side, X / F.Half(V), V) + V3d{ 0, 0, -0.2 }, 0.09, P.Timber);
			}
}

/** A front's own things in the street: posts, the shop's boards, a small roof over the pavement, lattices, a hung sign. The
 * front stands on -y at -HD, X0 its left end. */
void EasternFront(Writer& W, const Paints& P, Eastern Land, uint64_t Key, int Lod, int Bays, int Storeys, double Long, double HD, bool bHit, const std::vector<Hole>& Holes)
{
	const V3d Up{ 0, 0, 1 }, Ax{ 1, 0, 0 }, Ay{ 0, 1, 0 };
	const double HL = 0.5 * Long, Bay = Long / Bays;
	const auto Struck = [&](double X, double Z, double Room) { return std::any_of(Holes.begin(), Holes.end(), [&](const Hole& H) { return std::hypot((X + HL - H.S) / (H.RS + Room), (Z - H.Z) / (H.RZ + Room)) < 1.0; }); };
	const auto Dice = [Key](int A, uint64_t Which) { return Unit(Hash(Key ^ Which, static_cast<uint64_t>(A + 16))); };
	const Tone Wood = P.Timber, Dim = Varied(P.Timber, 0.7, 0.0);
	const auto Whole = [](const Tone& C) { return [C](const V3d&, const V3d&) { return C; }; };
	const bool bArcade = Land == Eastern::Formosa;
	// The small roof over the pavement, a yard wide.
	const bool bPent = !bArcade && Dice(0, 0xEB01) < (Land == Eastern::Japan ? 0.95 : Land == Eastern::Korea ? 0.75 : 0.5);
	if (bPent)
	{
		const double Zi = GroundH + 0.1, Zo = GroundH - 0.38, Out = 1.05;
		const int Cells = Lod >= 2 ? 1 : std::max(3, static_cast<int>(std::lround(Long / (Lod == 0 ? 0.9 : 1.8))));
		const V3d N = Norm3(V3d{ 0.0, -(Zi - Zo), Out });
		for (int K = 0; K < Cells; ++K)
		{
			const double Xa = -HL + 0.03 + (Long - 0.06) * K / Cells, Xb = -HL + 0.03 + (Long - 0.06) * (K + 1) / Cells, Xm = 0.5 * (Xa + Xb);
			if (Lod <= 1 && (Struck(Xm, Zi, 0.3) || (bHit && Dice(K, 0xEB02) < 0.16))) continue;
			const Tone Ci = Varied(P.Roof, 0.9 + 0.14 * Dice(K, 0xEB03), 0.0), Co = Varied(Ci, 1.04, 0.0);
			const V3d Q[4] = { { Xa, -HD, Zi }, { Xb, -HD, Zi }, { Xb, -HD - Out, Zo }, { Xa, -HD - Out, Zo } };
			Faced(W, Q, { N, N, N, N }, { Ci, Ci, Co, Co });
			if (Lod >= 2) continue;
			const V3d Thin{ 0, 0, -0.1 }, M = N * -1.0;
			Faced(W, { Q[0] + Thin, Q[1] + Thin, Q[2] + Thin, Q[3] + Thin }, { M, M, M, M }, { Dim, Dim, Dim, Dim });
			const V3d Edge{ 0, -1, 0 };
			const Tone Lip = Varied(P.Roof, 0.75, 0.0);
			Faced(W, { Q[3], Q[2], Q[2] + Thin, Q[3] + Thin }, { Edge, Edge, Edge, Edge }, { Lip, Lip, Dim, Dim });
			if (Lod != 0) continue;
			for (int J = 0; J < 3; ++J) Beam(W, V3d{ Lerp(Xa, Xb, (J + 0.5) / 3.0), -HD, Zi + 0.02 }, V3d{ Lerp(Xa, Xb, (J + 0.5) / 3.0), -HD - Out + 0.02, Zo + 0.02 }, 0.1, Varied(Ci, 1.06, 0.0));
			if (K % 2 == 0) Beam(W, V3d{ Xa + 0.08, -HD, Zo - 0.55 }, V3d{ Xa + 0.08, -HD - 0.8, Zo + 0.02 }, 0.09, Wood);
		}
	}
	if (Lod >= 2) return;
	// Posts at the bays, the beam over the shop, its boards let into the sill: up where it is shut, half of them gone where not.
	for (int B = 0; B <= Bays; ++B)
	{
		const double X = std::clamp(-HL + B * Bay, -HL + 0.1, HL - 0.1), Half = bArcade ? 0.24 : 0.085, Proud = bArcade ? 0.22 : 0.05, Head = GroundH - (bArcade ? 0.1 : 0.25);
		if (Struck(X, 0.5 * Head, 0.1)) continue;
		const Tone Post = bArcade ? P.Face[Key % 3] : Wood;
		Block(W, V3d{ X, -HD, 0.0 }, Ax, Ay, Up, -Half, Half, -Proud, 0.0, 0.0, Head, false, [&](const V3d& Q, const V3d& Nn) { return Varied(Post, (std::fabs(Nn.X) > 0.5 ? 0.82 : 1.0) * (0.8 + 0.2 * Smooth(0.0, 0.8, Q.Z)), 0.0); });
		if (bArcade && Lod == 0) Block(W, V3d{ X, -HD, Head - 0.35 }, Ax, Ay, Up, -Half - 0.07, Half + 0.07, -Proud - 0.07, 0.0, 0.0, 0.3, true, Whole(P.Trim));
	}
	if (!bArcade) Block(W, V3d{ 0, -HD, 0 }, Ax, Ay, Up, -HL + 0.05, HL - 0.05, -0.07, 0.0, 2.72, 2.95, true, Whole(Wood));
	for (int B = 0; B < Bays; ++B)
	{
		const double Mid = -HL + (B + 0.5) * Bay, Half = 0.36 * Bay;
		if (Struck(Mid, 1.6, 0.4)) continue;
		const int Leaves = std::max(3, static_cast<int>(std::lround(2.0 * Half / (Lod == 0 ? 0.32 : 0.8))));
		const double Kept = bHit ? 0.15 + 0.6 * Dice(B, 0xEB04) : 1.0;
		for (int K = 0; K < Leaves; ++K)
		{
			if (Dice(B * 16 + K, 0xEB05) > Kept) continue;
			const double X0 = Mid - Half + 2.0 * Half * K / Leaves, X1 = X0 + 2.0 * Half / Leaves - 0.015, Lean = bHit && Dice(B * 16 + K, 0xEB06) < 0.2 ? 0.22 : 0.0;
			const Tone C = Varied(Wood, 0.95 + 0.4 * Dice(B * 16 + K, 0xEB07), 0.0);
			const V3d Tall = Norm3(V3d{ 0.0, Lean, 1.0 });
			Block(W, V3d{ 0.0, -HD + 0.06 - Lean * 1.1, 0.38 }, Ax, Cross3(Tall, Ax), Tall, X0, X1, -0.02, 0.02, 0.0, 2.34, false, [&](const V3d& Q, const V3d&) { return Varied(C, 0.78 + 0.22 * Smooth(0.2, 1.2, Q.Z), 0.0); });
		}
		// (over it, and before some windows, a lattice of thin bars)
		if (Lod != 0) continue;
		const auto Lattice = [&](double Xa, double Xb, double Za, double Zb) {
			const int Bars = std::max(4, static_cast<int>(std::lround((Xb - Xa) / 0.17)));
			for (int K = 0; K <= Bars; ++K)
				if (!bHit || Dice(K + static_cast<int>(Za * 7.0), 0xEB08) < 0.86) Block(W, V3d{ Lerp(Xa, Xb, static_cast<double>(K) / Bars), -HD, 0.0 }, Ax, Ay, Up, -0.02, 0.02, -0.045, -0.005, Za, Zb, false, Whole(Wood));
			for (const double Z : { Za, 0.5 * (Za + Zb), Zb }) Block(W, V3d{ 0.0, -HD, Z }, Ax, Ay, Up, Xa, Xb, -0.06, 0.0, -0.03, 0.03, true, Whole(Wood));
		};
		if (!bArcade) Lattice(Mid - Half, Mid + Half, 2.98, 3.3);
		for (int K = 1; K < Storeys; ++K)
		{
			const double Wide = 0.5 * Mason::WinOf(Bay) + 0.05, Z = Mason::FloorZ(K) + 0.85;
			if (Dice(B * 8 + K, 0xEB09) < (Land == Eastern::Japan ? 0.75 : bArcade ? 0.15 : 0.45) && !Struck(Mid, Z + 0.9, 0.7)) Lattice(Mid - Wide, Mid + Wide, Z, Z + 1.85);
		}
	}
	// A shop's name on a painted board hung out over the street, its paint gone in flakes; one bracket shot away here and there.
	static const Tone Colours[5] = { Rgb(104, 42, 36), Rgb(46, 44, 42), Rgb(58, 74, 84), Rgb(150, 132, 96), Rgb(70, 82, 62) };
	if (Dice(0, 0xEB10) < 0.62)
	{
		const double X = (Dice(0, 0xEB11) < 0.5 ? -1.0 : 1.0) * (HL - 0.35), Tall = 1.7 + 0.9 * Dice(0, 0xEB12), Wide = 0.5 + 0.2 * Dice(0, 0xEB13), Top = GroundH + 2.7;
		if (!Struck(X, Top - 1.0, 0.8))
		{
			const double Swing = bHit && Dice(0, 0xEB14) < 0.35 ? 0.35 + 0.5 * Dice(0, 0xEB15) : 0.0;
			const V3d Hung = Norm3(V3d{ 0.0, std::sin(Swing), -std::cos(Swing) }), Across = Norm3(V3d{ 0.0, -std::cos(Swing), -std::sin(Swing) });
			const V3d Nail{ X, -HD - 0.22, Top };
			const Tone Paint = Colours[Key % 5], Rim = Varied(Paint, 0.6, 0.0);
			Block(W, Nail, Ax, Across, Hung, -0.03, 0.03, 0.0, Wide, 0.0, Tall, true, [&](const V3d& Q, const V3d& Nn) {
				if (std::fabs(Nn.X) < 0.5) return Rim;
				return Mixed(Paint, Wearing(Rgb(128, 114, 92), LandField::OfNone), 0.4 * Smooth(0.0, 0.5, Noise(Q.Y / 0.3, Q.Z / 0.25, Key)));
			});
			if (Lod == 0)
			{
				// (its border, and the brackets it hangs from)
				for (const double Sd : { -1.0, 1.0 })
					for (const double Z : { 0.06, Tall - 0.1 }) Block(W, Nail + Ax * (Sd * 0.035), Ax, Across, Hung, -0.008, 0.008, 0.04, Wide - 0.04, Z, Z + 0.045, true, Whole(Colours[3]));
				Beam(W, V3d{ X, -HD, Top + 0.05 }, V3d{ X, -HD - 0.3 - Wide, Top + 0.05 }, 0.04, Rgb(52, 48, 44));
				if (Swing <= 0.0) Beam(W, V3d{ X, -HD, Top - 0.75 * Tall }, V3d{ X, -HD - 0.24, Top - 0.75 * Tall }, 0.04, Rgb(52, 48, 44));
			}
		}
	}
	// (or along the front over the door)
	if (!bPent && Dice(0, 0xEB20) < 0.6 && !Struck(0.0, GroundH, 0.9))
	{
		const Tone Paint = Colours[(Key / 5) % 5];
		const double Wide = 0.36 * Long, Tip = bHit && Dice(0, 0xEB21) < 0.3 ? 0.16 : 0.0;
		const V3d Run = Norm3(V3d{ 1.0, 0.0, Tip });
		Block(W, V3d{ 0.0, -HD, GroundH + 0.02 }, Run, Ay, Cross3(Run, Ay), -Wide, Wide, -0.16, -0.1, -0.3, 0.32, true, [&](const V3d& Q, const V3d& Nn) {
			return std::fabs(Nn.Y) > 0.5 ? Mixed(Paint, Wearing(Rgb(128, 114, 92), LandField::OfNone), 0.4 * Smooth(0.0, 0.5, Noise(Q.X / 0.4, Q.Z / 0.25, Key))) : Varied(Paint, 0.6, 0.0);
		});
	}
}

/** What fire leaves of a house of posts and boards: some of its posts, black, a beam across two of them. */
void CharredFrame(Writer& W, const Paints& P, uint64_t Key, double HL, double HD, double Tall, int Lod)
{
	const int NX = std::max(2, static_cast<int>(std::lround(2.0 * HL / 1.9))), NY = std::max(2, static_cast<int>(std::lround(2.0 * HD / 2.2)));
	double Before = 0.0;
	V3d Last{};
	const auto Post = [&](int K, double X, double Y) {
		const double U = Unit(Hash(Key ^ 0xC4A2, static_cast<uint64_t>(K)));
		const double High = U < 0.34 ? 0.0 : Tall * (0.3 + 1.0 * (U - 0.34));
		const V3d Head{ X + 0.3 * (Unit(Hash(Key, 0xC4A3, static_cast<uint64_t>(K))) - 0.5), Y + 0.3 * (Unit(Hash(Key, 0xC4A4, static_cast<uint64_t>(K))) - 0.5), High };
		if (High > 0.5) Beam(W, V3d{ X, Y, -0.2 }, Head, 0.17, P.Char);
		if (High > 1.8 && Before > 1.8 && Lod <= 1)
		{
			const double Z = std::min(High, Before) - 0.25;
			Beam(W, V3d{ Last.X, Last.Y, Z }, V3d{ Head.X, Head.Y, Z - 0.4 * Unit(Hash(Key, 0xC4A5, static_cast<uint64_t>(K))) }, 0.15, P.Char);
		}
		Before = High;
		Last = Head;
	};
	int K = 0;
	for (const double Sd : { -1.0, 1.0 })
	{
		Before = 0.0;
		for (int I = 0; I <= NX; ++I) Post(K++, -HL + 0.25 + (2.0 * HL - 0.5) * I / NX, Sd * (HD - 0.25));
	}
	for (const double Sd : { -1.0, 1.0 })
	{
		Before = 0.0;
		for (int J = 1; J < NY; ++J) Post(K++, Sd * (HL - 0.25), -HD + 0.25 + (2.0 * HD - 0.5) * J / NY);
	}
}

/** The same house from most of a kilometre off (Paints::bPlainest): its walls as plain boxes darkened by the windows they
 * have, Front to Left their tops' lines along each wall, and its roof as two slopes; a ruin's as a ring, the heap in it. */
void EasternFar(Writer& W, const Paints& P, const HungRoof& F, int St, uint64_t Key, bool bPediment, const std::vector<std::pair<double, double>> (&Tops)[4])
{
	const bool bRoofed = St == SHoled || St == SWhole;
	const Tone Face = Mixed(P.Face[Key % 3], Rgb(40, 38, 36), bRoofed ? 0.24 : 0.34), Top = Mixed(P.Dust, P.Core, 0.5);
	if (bRoofed)
	{
		Plain(W, -F.HL, F.HL, -F.HD, F.HD, -WallsDown, F.Eaves, Face, Top);
		if (bPediment) Plain(W, -F.HL, F.HL, -F.HD - 0.02, -F.HD + 0.3, F.Eaves, F.Eaves + 1.1, Face, Top);
		if (F.Hip >= 1.0)
			for (const double Sd : { -1.0, 1.0 })
			{
				const V3d N{ Sd, 0.0, 0.0 }, Foot{ Sd * F.HL, -F.HD, F.Eaves }, Back{ Sd * F.HL, F.HD, F.Eaves }, Peak{ Sd * F.HL, 0.0, F.Ridge() };
				const uint32_t A = W.Vert(Foot.X, Foot.Y, Foot.Z, N.X, N.Y, N.Z, Face), B = W.Vert(Back.X, Back.Y, Back.Z, N.X, N.Y, N.Z, Face), C = W.Vert(Peak.X, Peak.Y, Peak.Z, N.X, N.Y, N.Z, Face);
				if (Sd > 0.0) W.Tri(A, B, C);
				else W.Tri(A, C, B);
			}
		LayHungRoof(W, P, F, Key ^ 0xF7A7, 2);
		return;
	}
	constexpr double Thick = 0.4;
	// (from the street the higher of a wall and the one behind it stands against the sky, metre by metre: the wall in front
	// is as high as that comes to, the one behind as its own ragged top)
	const auto Mean = [&Tops](int Which, bool bWithBehind) {
		const auto High = [](const std::vector<std::pair<double, double>>& Line, double Share) {
			if (Line.empty()) return 0.0;
			const double At = Lerp(Line.front().first, Line.back().first, Share);
			for (size_t K = 1; K < Line.size(); ++K)
				if (At <= Line[K].first) return Lerp(Line[K - 1].second, Line[K].second, (At - Line[K - 1].first) / std::max(1e-6, Line[K].first - Line[K - 1].first));
			return Line.back().second;
		};
		double Sum = 0.0;
		for (int K = 0; K < 32; ++K)
		{
			const double Share = (K + 0.5) / 32.0, Own = High(Tops[Which], Share);
			Sum += bWithBehind ? std::max(Own, High(Tops[(Which + 2) % 4], Share)) : Own;
		}
		return Sum / 32.0;
	};
	const size_t From = W.M.Points();
	Plain(W, -F.HL, F.HL, -F.HD, -F.HD + Thick, -WallsDown, Mean(0, true), Face, Top);
	Plain(W, -F.HL, F.HL, F.HD - Thick, F.HD, -WallsDown, Mean(2, false), Face, Top);
	Plain(W, F.HL - Thick, F.HL, -F.HD, F.HD, -WallsDown, Mean(1, true), Face, Top);
	Plain(W, -F.HL, -F.HL + Thick, -F.HD, F.HD, -WallsDown, Mean(3, false), Face, Top);
	Plain(W, -F.HL + Thick, F.HL - Thick, -F.HD + Thick, F.HD - Thick, 0.0, 0.7, Top, Mixed(P.Dust, P.Char, 0.4));
	LeanFrom(W, From, 0.67);
}

/** The four walls of a house there about its middle, their tops by its state, and what lies inside them. Returns the roof it
 * would carry; the caller lays it where the state leaves one. */
void EasternHouse(Writer& W, const Paints& P, Eastern Land, int Storeys, int Bays, int St, uint64_t Key, int Lod, bool bShop, HungRoof F, double Side)
{
	const double HL = F.HL, HD = F.HD, Long = 2.0 * HL, Deep = 2.0 * HD;
	Rng R(Key ^ 0x2EA7);
	const bool bWooden = Land == Eastern::Japan || Land == Eastern::Korea, bRoofed = St == SHoled || St == SWhole;
	const auto Ragged = [&](double Len, double From, double To, double Dip, uint64_t K) {
		std::vector<std::pair<double, double>> T;
		const int N = std::max(3, static_cast<int>(Len / 1.3));
		for (int I = 0; I <= N; ++I)
		{
			const double U = static_cast<double>(I) / N;
			T.push_back({ Len * U, std::max(0.4, Lerp(From, To, U) - Dip * std::sin(Pi * U) + 1.0 * (Unit(Hash(K, static_cast<uint64_t>(I))) - 0.5) + 0.7 * Noise(Len * U / 2.6, 0.5, K)) });
		}
		return T;
	};
	std::vector<std::pair<double, double>> Front, Back, Left, Right;
	std::vector<Hole> Holes;
	std::vector<uint8_t> Burnt(static_cast<size_t>(std::max(1, Storeys)), 0);
	const bool bPediment = Land == Eastern::Formosa && bShop;
	switch (St)
	{
	case SHoled:
	case SWhole:
	{
		// (whole walls up to the slope, the ends to its line; a coping stands over it north of the Yangtze)
		Front = Back = { { 0.0, F.Eaves - 0.04 }, { Long, F.Eaves - 0.04 } };
		if (bPediment)
		{
			const double E = F.Eaves + 0.75;
			Front = { { 0.0, E }, { 0.24 * Long, E + 0.05 }, { 0.34 * Long, E + 0.55 }, { 0.5 * Long, E + 0.95 }, { 0.66 * Long, E + 0.55 }, { 0.76 * Long, E + 0.05 }, { Long, E } };
		}
		const double Coping = Land == Eastern::North && F.Hip >= 1.0 ? 0.24 : -0.12;
		for (int K = 0; K <= 8; ++K)
		{
			const double Y = -HD + Deep * K / 8.0;
			Left.push_back({ Deep * K / 8.0, F.Hip < 1.0 ? F.Eaves - 0.04 : F.At(std::fabs(Y) / F.Reach()) + Coping });
		}
		Right = Left;
		if (St == SHoled)
		{
			const int Which = Storeys > 1 && R.Next() < 0.7 ? 1 : 0;
			const double RS = R.Range(0.7, 1.25), RZ = R.Range(0.7, 1.15);
			Holes.push_back({ R.Range(0.3, 0.7) * Long, Mason::FloorZ(Which) + 1.6, RS, RZ });
			for (int K = 0; K < Storeys; ++K) Burnt[static_cast<size_t>(K)] = R.Next() < 0.3 ? 1 : 0;
		}
		break;
	}
	case SGutted:
	{
		// (a house of boards burns to its posts: a man's height of clay and boards stands about them)
		const double Loss = bWooden ? 0.4 * F.Eaves : 0.18 * F.Eaves, Stood = bWooden ? 0.66 * F.Eaves : F.Eaves, A = Stood - Loss * R.Next(), B = Stood - Loss * R.Next();
		Front = Ragged(Long, A, B, 0.6 * Loss, Key ^ 0xF1);
		Back = Ragged(Long, A, B, 0.8 * Loss, Key ^ 0xF2);
		Left = Ragged(Deep, A, A, bWooden ? 0.4 : -1.4, Key ^ 0xF3);
		Right = Ragged(Deep, B, B, bWooden ? 0.4 : -1.4, Key ^ 0xF4);
		for (uint8_t& One : Burnt) One = 1;
		break;
	}
	case SHalf:
	{
		const double High = F.Eaves, Low = R.Range(0.9, 2.2), A = Side < 0.0 ? High : Low, B = Side < 0.0 ? Low : High;
		Front = Ragged(Long, A, B, 0.0, Key ^ 0xF5);
		Back = Ragged(Long, A, B, 0.3, Key ^ 0xF6);
		Left = Ragged(Deep, A, A, -0.5, Key ^ 0xF7);
		Right = Ragged(Deep, B, B, 0.0, Key ^ 0xF8);
		for (uint8_t& One : Burnt) One = R.Next() < 0.55 ? 1 : 0;
		break;
	}
	default:
		Front = Ragged(Long, R.Range(0.7, 2.6), R.Range(0.5, 1.8), 0.3, Key ^ 0xF9);
		Back = Ragged(Long, R.Range(0.7, 2.8), R.Range(0.5, 2.2), 0.3, Key ^ 0xFA);
		Left = Ragged(Deep, Front.front().second, Back.front().second, 0.0, Key ^ 0xFB);
		Right = Ragged(Deep, Front.back().second, Back.back().second, 0.0, Key ^ 0xFC);
		Burnt[0] = 1;
		break;
	}
	if (P.bPlainest && Lod >= 2) return EasternFar(W, P, F, St, Key, bPediment, { Front, Right, Back, Left });
	Mason M(W, P);
	const double Thick = bWooden ? 0.24 : 0.38;
	for (int Which = 0; Which < 4; ++Which)
	{
		WallLay L;
		const bool bLong = Which % 2 == 0;
		L.A = Which == 0 ? V3d{ -HL, -HD, 0 } : Which == 1 ? V3d{ HL, -HD, 0 } : Which == 2 ? V3d{ HL, HD, 0 } : V3d{ -HL, HD, 0 };
		L.T = Which == 0 ? V3d{ 1, 0, 0 } : Which == 1 ? V3d{ 0, 1, 0 } : Which == 2 ? V3d{ -1, 0, 0 } : V3d{ 0, -1, 0 };
		L.Out = Which == 0 ? V3d{ 0, -1, 0 } : Which == 1 ? V3d{ 1, 0, 0 } : Which == 2 ? V3d{ 0, 1, 0 } : V3d{ -1, 0, 0 };
		L.Len = bLong ? Long : Deep;
		L.Thick = Thick;
		if (!bLong) L.Skip = Thick;
		L.Storeys = Storeys;
		L.Bays = bLong ? Bays : bShop ? 0 : 2;
		L.bShops = bShop && Which == 0;
		L.bCornice = false;
		L.bShut = St == SWhole;
		L.Rag = bRoofed ? 0.0 : 0.3;
		L.Face = static_cast<int>(Key % 3);
		L.Key = Key ^ (0x5A0ull + static_cast<uint64_t>(Which));
		L.Lod = Lod;
		L.Burnt = Burnt;
		const std::vector<std::pair<double, double>>& Line = Which == 0 ? Front : Which == 1 ? Right : Which == 2 ? Back : Left;
		// (the back and the left end run the other way along)
		if (Which < 2) L.Top = Line;
		else
			for (auto It = Line.rbegin(); It != Line.rend(); ++It) L.Top.push_back({ L.Len - It->first, It->second });
		if (Which == 0) L.Holes = Holes;
		M.Build(L);
	}
	if (Lod <= 1)
		for (const Hole& Hh : Holes) Heap(W, -HL + Hh.S, -HD - 0.7, 1.0, 0.65, 0.3 + 0.05 * Hh.Z, Key ^ 0x5B2, P, Lod, 9, 1, WallsDown);
	// Inside: a floor, the upper one where the walls still carry it; or the heap of what came down, the frame black over it.
	if (Lod <= 1 || !bRoofed)
		Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -HL + 0.15, HL - 0.15, -HD + 0.15, HD - 0.15, -0.3, 0.04, false,
		      [&](const V3d&, const V3d& Nn) { return Nn.Z > 0.5 ? Mixed(P.Dust, P.Char, bRoofed ? 0.2 : 0.5) : P.Inner; });
	if (Lod <= 1 && bRoofed)
		for (int K = 1; K < Storeys; ++K)
			Block(W, V3d{}, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -HL + Thick, HL - Thick, -HD + Thick, HD - Thick, Mason::FloorZ(K) - 0.2, Mason::FloorZ(K), true, [&](const V3d&, const V3d& Nn) { return Nn.Z > 0.5 ? P.Timber : Varied(P.Timber, 0.6, 0.0); });
	if (!bRoofed)
	{
		const double Over = St == SStump ? 0.98 : St == SHalf ? 0.72 : 0.7, High = St == SStump ? R.Range(1.3, 2.2) : R.Range(0.9, 1.7);
		Heap(W, St == SHalf ? -Side * 0.3 * HL : 0.0, 0.0, HL * Over, HD * 0.9, High, Key ^ 0x4EA9, P, Lod, St == SStump ? 30 : 20, 5, St == SGutted ? -1.0 : WallsDown);
		if (bWooden || St == SGutted) CharredFrame(W, P, Key, HL, HD, F.Eaves, Lod);
		return;
	}
	if (St == SHoled)
	{
		F.HoleX = R.Range(-0.3, 0.3) * Long;
		F.HoleR = R.Range(0.2, 0.32) * Long;
		F.HoleSide = R.Next() < 0.6 ? -1 : 1;
	}
	LayHungRoof(W, P, F, Key ^ 0xF7A7, Lod);
	// (the party walls of the south, in steps over the roof, each with its cap of tile)
	if (Land == Eastern::South && bShop)
	{
		const Tone Wall = Varied(P.bPlaster ? P.Face[Key % 3] : Rgb(150, 145, 133), 0.95, 0.0);
		for (const double Sd : { -1.0, 1.0 })
			for (int K = 0; K < 3 && (Lod < 2 || Sd < 0.0); ++K) // (far off, its left one: the next house's stands beside the other)
			{
				const double Y1 = HD * (1.0 - 0.32 * K) + (K == 0 ? 0.25 : 0.0), Y0 = K == 2 ? 0.0 : HD * (1.0 - 0.32 * (K + 1)), Z = F.At(Y0 / F.Reach()) + (K == 2 ? 0.55 : 0.4);
				for (const double Fb : { -1.0, 1.0 })
				{
					const double A = Fb < 0.0 ? -Y1 : Y0, B = Fb < 0.0 ? -Y0 : Y1, X = Sd * (HL - 0.16);
					Block(W, V3d{ X, 0, 0 }, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -0.155, 0.155, A, B, F.At(Y1 / F.Reach()) - 0.5, Z, false, [&](const V3d& Q, const V3d& Nn) { return Lod >= 2 && Nn.Z > 0.5 ? P.Roof : Varied(Wall, 0.92 + 0.12 * Noise(Q.Y / 0.8, Q.Z / 0.6, Key), 0.0); });
					if (Lod >= 2) continue;
					Block(W, V3d{ X, 0, 0 }, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -0.27, 0.27, A - 0.08, B + 0.08, Z, Z + 0.14, true, [&](const V3d&, const V3d&) { return Varied(P.Roof, 0.95, 0.0); });
				}
			}
	}
	if (bShop) EasternFront(W, P, Land, Key ^ 0xF0E7, Lod, Bays, Storeys, Long, HD, St == SHoled, Holes);
	else if (Lod == 0 && (Land == Eastern::Korea || Land == Eastern::Japan))
	{
		// (a house's posts, and the step of boards along its front, on legs that reach the ground where the plot falls away)
		for (int B = 0; B <= Bays * 2; ++B)
			Block(W, V3d{ std::clamp(-HL + Long * B / (Bays * 2.0), -HL + 0.09, HL - 0.09), -HD, 0.0 }, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -0.075, 0.075, -0.045, 0.0, 0.0, F.Eaves - 0.1, false, [&](const V3d&, const V3d&) { return P.Timber; });
		Block(W, V3d{ 0, -HD, 0 }, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -HL + 0.3, HL - 0.3, -0.75, -0.05, 0.36, 0.42, true, [&](const V3d&, const V3d& Nn) { return Nn.Z > 0.5 ? Varied(P.Timber, 1.15, 0.0) : Varied(P.Timber, 0.7, 0.0); });
		for (double X = -HL + 0.4; X <= HL - 0.3; X += 1.6) Block(W, V3d{ X, -HD - 0.68, 0.0 }, V3d{ 1, 0, 0 }, V3d{ 0, 1, 0 }, V3d{ 0, 0, 1 }, -0.05, 0.05, -0.05, 0.05, -WallsDown, 0.36, false, [&](const V3d&, const V3d&) { return Varied(P.Timber, 0.8, 0.0); });
	}
}

/** One mesh's points and triangles after another's, moved along x. */
void Beside(LandField::Mesh& To, const LandField::Mesh& From, double DX)
{
	const uint32_t First = static_cast<uint32_t>(To.Points());
	const size_t At = To.Positions.size();
	To.Positions.insert(To.Positions.end(), From.Positions.begin(), From.Positions.end());
	for (size_t K = At; K < To.Positions.size(); K += 3) To.Positions[K] += static_cast<float>(DX);
	To.Normals.insert(To.Normals.end(), From.Normals.begin(), From.Normals.end());
	To.Colours.insert(To.Colours.end(), From.Colours.begin(), From.Colours.end());
	To.Uvs.insert(To.Uvs.end(), From.Uvs.begin(), From.Uvs.end());
	To.Marks.insert(To.Marks.end(), From.Marks.begin(), From.Marks.end());
	To.Triangles.reserve(To.Triangles.size() + From.Triangles.size());
	for (const uint32_t K : From.Triangles) To.Triangles.push_back(K + First);
}

/** A stretch of an Eastern street on the plot of a terrace's building: two or three shop houses wall to wall, each its own. */
void EasternRow(Writer& W, const Paints& Base, Eastern Land, int Storeys, int St, uint64_t Key, int Lod, double Long, double Deep)
{
	const int Houses = Storeys >= 4 ? 3 : 2;
	const double Each = Long / Houses;
	const int Worst = static_cast<int>(Hash(Key, 0xEC01) % static_cast<uint64_t>(Houses));
	for (int K = 0; K < Houses; ++K)
	{
		const uint64_t Own = Hash(Key, 0xEC02, static_cast<uint64_t>(K));
		const double U = Unit(Hash(Own, 1));
		// (the state is the worst house's; its neighbours came off better or as badly)
		int Is = St;
		if (K != Worst) Is = St == SWhole ? SWhole : St == SHoled ? (U < 0.55 ? SWhole : SHoled) : St == SGutted ? (U < 0.3 ? SHoled : U < 0.85 ? SGutted : SStump) : St == SHalf ? (U < 0.5 ? SHoled : U < 0.75 ? SGutted : SWhole) : (U < 0.6 ? SStump : SHalf);
		else if (St == SHalf && U < 0.4) Is = SStump;
		const int High = Storeys >= 4 ? (Unit(Hash(Own, 2)) < 0.4 ? 3 : 2) : 2;
		const Paints P = EasternPaints(Base, Land, Own);
		HungRoof F;
		F.HL = 0.5 * Each - 0.02;
		F.HD = 0.5 * Deep;
		F.Eaves = EavesOf(High) - 0.4;
		F.High = (Land == Eastern::Japan ? 0.44 : 0.5) * F.HD * (0.94 + 0.14 * Unit(Hash(Own, 3)));
		F.Over = Land == Eastern::Formosa || Land == Eastern::South ? 0.45 : Land == Eastern::North ? 0.6 : 0.95;
		F.OverEnd = Land == Eastern::North || Land == Eastern::South ? -0.26 : 0.0;
		F.Horn = Land == Eastern::South || Land == Eastern::Formosa ? 0.22 : Land == Eastern::Korea ? 0.12 : 0.0;
		LandField::Mesh One;
		Writer Pen(One);
		EasternHouse(Pen, P, Land, High, 2, Is, Own, Lod, true, F, K < Worst ? 1.0 : K > Worst ? -1.0 : U < 0.7 ? 1.0 : -1.0);
		Beside(W.M, One, -0.5 * Long + (K + 0.5) * Each);
	}
}

/** A house alone in its yard, one storey under a wide roof (St as a villa's: 0 holed, 1 burnt, 2 half fallen, 3 whole). */
void EasternVilla(Writer& W, const Paints& Base, Eastern Land, int St, uint64_t Key, int Lod, double Long, double Deep)
{
	const Paints P = EasternPaints(Base, Land, Key);
	HungRoof F;
	const bool bHipped = Land == Eastern::Korea || (Land == Eastern::Japan && Key % 2 == 0);
	F.HL = 0.5 * Long - 0.25;
	F.HD = 0.5 * Deep - 0.75;
	F.Eaves = 3.3;
	F.High = (Land == Eastern::Japan ? 0.5 : 0.56) * F.HD;
	F.Over = Land == Eastern::North ? 0.55 : 1.05;
	F.OverEnd = bHipped ? 0.95 : Land == Eastern::North || Land == Eastern::South || Land == Eastern::Formosa ? -0.2 : 0.4;
	F.Hip = bHipped ? 0.46 : 1.0;
	F.Lift = Land == Eastern::Korea ? 0.42 : Land == Eastern::Japan ? 0.06 : 0.0;
	F.Horn = Land == Eastern::Formosa ? 0.5 : Land == Eastern::Japan ? 0.0 : 0.18;
	EasternHouse(W, P, Land, 1, 3, St == 0 ? SHoled : St == 1 ? SGutted : St == 2 ? SHalf : SWhole, Key, Lod, false, F, Key % 3 == 0 ? 1.0 : -1.0);
}

/**
 * The landmark: in China and Korea a gate of the old city wall, the wall about it long pulled down, two roofs one over the
 * other on a base of cut stone with an arch through it; in Japan and on Formosa a temple's hall on its steps. War has been at
 * it: a shell through the upper roof, the battlements in gaps, the stone chipped and black over the arch.
 */
void EasternGate(Writer& W, const Paints& Base, Eastern Land, uint64_t Key, int Lod)
{
	const V3d Up{ 0, 0, 1 }, Ax{ 1, 0, 0 }, Ay{ 0, 1, 0 };
	const bool bGate = Land == Eastern::North || Land == Eastern::South || Land == Eastern::Korea;
	Paints P = EasternPaints(Base, Land, Key);
	const Tone Stone = Wearing(Land == Eastern::North ? Rgb(112, 108, 100) : Rgb(138, 131, 117), Base.bWorked ? LandField::OfBlocks : LandField::OfNone);
	const Tone Lacquer = Wearing(Land == Eastern::Japan ? Rgb(86, 68, 54) : Rgb(112, 54, 43), Base.bWorked ? LandField::OfWood : LandField::OfNone), Beams = Wearing(Land == Eastern::Japan ? Rgb(92, 74, 58) : Rgb(76, 92, 84), Lacquer.Made);
	const double BL = bGate ? 16.5 : 13.0, BD = bGate ? 6.6 : 6.8, BH = bGate ? 7.4 : 1.3, Batter = bGate ? 0.7 : 0.0;
	const double ArchHalf = 2.5, ArchHigh = 4.9;
	const auto StoneAt = [&](const V3d& Q) {
		const double N1 = Noise(Q.X / 2.2, Q.Z / 1.6 + Q.Y / 3.0, Key ^ 0x57), Black = bGate ? 0.6 * Smooth(3.6, 0.5, std::fabs(Q.X)) * Smooth(ArchHigh - 0.4, ArchHigh + 0.6, Q.Z) : 0.0;
		return Mixed(Mixed(Varied(Stone, 0.98 + 0.12 * N1, 0.02 * N1), Varied(Stone, 0.62, 0.0), 0.5 * Smooth(1.4, 0.0, Q.Z)), P.Soot, Black);
	};
	const auto Course = [&](double X0, double X1, double Y0, double Y1, double Z0, double Z1, bool bUnder) {
		// (a piece of the base between two heights, its faces leaning in as they rise)
		const auto In = [&](double Z) { return Batter * std::clamp(Z / BH, 0.0, 1.0); };
		const auto Px = [&](double X, double Z) { return std::fabs(std::fabs(X) - BL) < 1e-6 ? X - std::copysign(In(Z), X) : X; };
		const auto Py = [&](double Y, double Z) { return Y - std::copysign(In(Z), Y); };
		const V3d C[8] = { { Px(X0, Z0), Py(Y0, Z0), Z0 }, { Px(X1, Z0), Py(Y0, Z0), Z0 }, { Px(X1, Z0), Py(Y1, Z0), Z0 }, { Px(X0, Z0), Py(Y1, Z0), Z0 }, { Px(X0, Z1), Py(Y0, Z1), Z1 }, { Px(X1, Z1), Py(Y0, Z1), Z1 }, { Px(X1, Z1), Py(Y1, Z1), Z1 }, { Px(X0, Z1), Py(Y1, Z1), Z1 } };
		Hexa(W, C, bUnder, [&](const V3d& Q, const V3d& Nn) { return Nn.Z > 0.5 ? Mixed(StoneAt(Q), P.Dust, 0.4) : Nn.Z < -0.5 ? P.Soot : StoneAt(Q); });
	};
	const int Rows = Lod == 0 ? 6 : Lod == 1 ? 3 : 1, Cols = Lod == 0 ? 7 : Lod == 1 ? 3 : 1;
	if (bGate)
	{
		for (const double Sd : { -1.0, 1.0 })
		{
			Course(Sd < 0.0 ? -BL : ArchHalf, Sd < 0.0 ? -ArchHalf : BL, -BD, BD, -WallsDown, 0.0, false);
			for (int J = 0; J < Rows; ++J)
				for (int I = 0; I < Cols; ++I)
				{
					const double A = ArchHalf + (BL - ArchHalf) * I / Cols, B = ArchHalf + (BL - ArchHalf) * (I + 1) / Cols;
					Course(Sd < 0.0 ? -B : A, Sd < 0.0 ? -A : B, -BD, BD, BH * J / Rows, BH * (J + 1) / Rows, false);
				}
		}
		// (the arch's crown, in wedges, and the wall over it)
		const int Wedges = Lod == 0 ? 8 : Lod == 1 ? 4 : 2;
		for (int K = 0; K < Wedges; ++K)
		{
			const double A = -ArchHalf + 2.0 * ArchHalf * K / Wedges, B = -ArchHalf + 2.0 * ArchHalf * (K + 1) / Wedges;
			const auto Crown = [&](double X) { return ArchHigh - ArchHalf + std::sqrt(std::max(0.0, ArchHalf * ArchHalf - X * X)); };
			const double Za = Crown(A), Zb = Crown(B), InA = Batter * Za / BH, InB = Batter * Zb / BH;
			const V3d C[8] = { { A, -BD + InA, Za }, { B, -BD + InB, Zb }, { B, BD - InB, Zb }, { A, BD - InA, Za }, { A, -BD + Batter, BH }, { B, -BD + Batter, BH }, { B, BD - Batter, BH }, { A, BD - Batter, BH } };
			Hexa(W, C, true, [&](const V3d& Q, const V3d& Nn) { return Nn.Z < -0.2 ? Varied(Mixed(Stone, P.Soot, 0.5), 0.7, 0.0) : Nn.Z > 0.5 ? Mixed(StoneAt(Q), P.Dust, 0.4) : StoneAt(Q); });
		}
		// The battlements, some of them shot away.
		if (Lod <= 1)
			for (const double Sd : { -1.0, 1.0 })
				for (double X = -BL + Batter + 0.6; X < BL - Batter; X += 1.9)
				{
					if (Unit(Hash(Key, 0xEC31, static_cast<uint64_t>(std::llround(X * 10.0 + 400.0 + 900.0 * Sd)))) < 0.24) continue;
					Block(W, V3d{ X, Sd * (BD - Batter - 0.28), BH }, Ax, Ay, Up, -0.62, 0.62, -0.28, 0.28, 0.0, 1.15, false, [&](const V3d& Q, const V3d&) { return StoneAt(Q); });
				}
		else
			for (const double Sd : { -1.0, 1.0 }) Plain(W, -BL + Batter, BL - Batter, Sd * (BD - Batter) - 0.28, Sd * (BD - Batter) + 0.28, BH, BH + 0.9, Stone, Stone);
	}
	else
	{
		Block(W, V3d{}, Ax, Ay, Up, -BL, BL, -BD, BD, -WallsDown, BH, false, [&](const V3d& Q, const V3d&) { return StoneAt(Q); });
		if (Lod <= 1)
			for (int K = 0; K < 6; ++K) Block(W, V3d{}, Ax, Ay, Up, -2.6, 2.6, -BD - 0.28 * (6 - K), -BD + 0.05, -0.4, BH * (K + 1) / 6.5, false, [&](const V3d& Q, const V3d& Nn) { return Nn.Z > 0.5 ? Varied(StoneAt(Q), 1.05, 0.0) : Varied(StoneAt(Q), 0.85, 0.0); });
	}
	// The hall over it, tier by tier: its posts, the wall of doors behind them, painted beams, its roof.
	const int Tiers = bGate ? 2 : 1;
	double Z = BH;
	for (int T = 0; T < Tiers; ++T)
	{
		HungRoof F;
		F.HL = bGate ? (T == 0 ? 10.4 : 9.2) : 10.6;
		F.HD = bGate ? (T == 0 ? 3.9 : 2.9) : 4.9;
		const double Tall = bGate ? (T == 0 ? 3.5 : 2.3) : 4.3;
		F.Eaves = Z + Tall;
		F.High = bGate && T == 0 ? 1.55 : bGate ? 2.5 : 4.0;
		F.Over = F.OverEnd = bGate ? 1.55 : 1.9;
		F.Lift = Land == Eastern::Japan ? 0.3 : 0.75;
		F.Horn = Land == Eastern::Japan ? 0.05 : 0.35;
		F.Hip = bGate && T == 0 ? 0.3 : 0.48;
		if (T + 1 == Tiers)
		{
			F.HoleX = (Unit(Hash(Key, 0xEC41)) - 0.5) * F.HL;
			F.HoleR = 1.9;
		}
		const int Bays = bGate ? 5 : 5, Side = bGate ? 2 : 3;
		if (Lod >= 2) Plain(W, -F.HL, F.HL, -F.HD, F.HD, Z, F.Eaves, Varied(Lacquer, 0.62, 0.0), Lacquer);
		else
		{
			// (the wall of doors a stride in: dark, some of it gone)
			const double In = 0.75;
			for (const double Sd : { -1.0, 1.0 })
			{
				for (int B = 0; B < Bays; ++B)
				{
					if (Unit(Hash(Key, 0xEC42, static_cast<uint64_t>(B + 10 * T + (Sd > 0.0 ? 100 : 0)))) < 0.2) continue;
					const double A0 = -F.HL + In + (2.0 * F.HL - 2.0 * In) * B / Bays, A1 = -F.HL + In + (2.0 * F.HL - 2.0 * In) * (B + 1) / Bays;
					Block(W, V3d{ 0, Sd * (F.HD - In), Z }, Ax, Ay, Up, A0, A1, -0.05, 0.05, 0.0, Tall - 0.3, false, [&](const V3d& Q, const V3d&) { return Varied(Lacquer, 0.62 + 0.1 * Noise(Q.X / 0.4, Q.Z / 0.7, Key), 0.0); });
				}
				Block(W, V3d{ Sd * (F.HL - In), 0, Z }, Ax, Ay, Up, -0.06, 0.06, -F.HD + In, F.HD - In, 0.0, Tall - 0.3, false, [&](const V3d&, const V3d&) { return Varied(Lacquer, 0.66, 0.0); });
			}
			const auto Post = [&](double X, double Y) {
				Block(W, V3d{ X, Y, Z }, Ax, Ay, Up, -0.17, 0.17, -0.17, 0.17, 0.0, Tall - 0.05, false, [&](const V3d& Q, const V3d& Nn) { return Varied(Lacquer, (std::fabs(Nn.X) > 0.5 ? 0.85 : 1.0) + 0.1 * Noise(Q.Z / 0.8, X, Key), 0.0); });
			};
			for (int B = 0; B <= Bays; ++B)
				for (const double Sd : { -1.0, 1.0 }) Post(-F.HL + 0.2 + (2.0 * F.HL - 0.4) * B / Bays, Sd * (F.HD - 0.2));
			for (int B = 1; B < Side; ++B)
				for (const double Sd : { -1.0, 1.0 }) Post(Sd * (F.HL - 0.2), -F.HD + 0.2 + (2.0 * F.HD - 0.4) * B / Side);
			// (the painted beams, and under the eaves the brackets' two rows)
			for (int K = 0; K < 2; ++K)
			{
				const double Out = 0.2 + 0.35 * K, Zb = Tall - 0.9 + 0.27 * K;
				Block(W, V3d{ 0, 0, Z }, Ax, Ay, Up, -F.HL - Out + 0.2, F.HL + Out - 0.2, -F.HD - Out + 0.2, F.HD + Out - 0.2, Zb, Zb + 0.24, true, [&](const V3d& Q, const V3d& Nn) {
					const double Checks = std::fmod(std::fabs(std::fabs(Nn.Y) > 0.5 ? Q.X : Q.Y) + 20.0, 1.0) < 0.5 ? 1.0 : 0.82;
					return Varied(Beams, (Nn.Z < -0.5 ? 0.6 : 1.0) * Checks, 0.0);
				});
			}
			if (T > 0 || bGate) Block(W, V3d{ 0, 0, Z }, Ax, Ay, Up, -F.HL, F.HL, -F.HD, F.HD, -0.1, 0.05, false, [&](const V3d&, const V3d&) { return P.Timber; });
		}
		LayHungRoof(W, P, F, Key ^ (0xEC50ull + static_cast<uint64_t>(T)), Lod);
		Z = F.Ridge() - (bGate && T == 0 ? 0.35 : 0.0);
	}
}

/**
 * A house's plainest level given the light of the level before it. That one shows dark shops, open windows and burnt timber the
 * plainest has no triangles for, more on one side than on another, and no one tone of the plaster stands for them all: each
 * side of both is looked at, a ray every half metre, its walls and its roof apart, and the plainest's paint brought to the
 * other's light. The hues, and what one house of a row has over the next, stay. A ruin (bRuin) is first made as high as it
 * must be to hide as much as the other, whose posts, heap and torn walls stand behind one another.
 */
void LightAs(LandField::Mesh& Plainest, const LandField::Mesh& Plain, bool bRuin)
{
	constexpr int Wide = 80, Views = 4, Parts = 2; // (the walls, the roof)
	struct Seen
	{
		double Light[Views][Parts] = {}, Number[Views][Parts] = {};
		double Hides() const
		{
			double Sum = 0.0;
			for (const auto& View : Number) Sum += View[0] + View[1];
			return Sum;
		}
	};
	const auto Look = [](const LandField::Mesh& M) {
		Seen Of;
		for (int View = 0; View < Views; ++View)
		{
			std::vector<double> Near(static_cast<size_t>(Wide) * Wide, 1e9);
			std::vector<uint32_t> Which(Near.size(), 0);
			const double C = View % 2 == 0 ? 0.0 : 1.0, S = 1.0 - C, Way = View < 2 ? 1.0 : -1.0;
			for (size_t T = 0; T + 2 < M.Triangles.size(); T += 3)
			{
				double Px[3], Py[3], Pd[3];
				for (size_t K = 0; K < 3; ++K)
				{
					const size_t I = 3 * static_cast<size_t>(M.Triangles[T + K]);
					const double X = M.Positions[I], Y = M.Positions[I + 1];
					Px[K] = (X * S + Y * C) * 2.0 + 0.5 * Wide;
					Py[K] = M.Positions[I + 2] * 2.0;
					Pd[K] = Way * (X * C + Y * S);
				}
				const double Area = (Px[1] - Px[0]) * (Py[2] - Py[0]) - (Px[2] - Px[0]) * (Py[1] - Py[0]);
				if (std::fabs(Area) < 1e-9) continue;
				const int X0 = std::max(0, static_cast<int>(std::floor(std::min({ Px[0], Px[1], Px[2] })))), X1 = std::min(Wide - 1, static_cast<int>(std::ceil(std::max({ Px[0], Px[1], Px[2] }))));
				const int Y0 = std::max(0, static_cast<int>(std::floor(std::min({ Py[0], Py[1], Py[2] })))), Y1 = std::min(Wide - 1, static_cast<int>(std::ceil(std::max({ Py[0], Py[1], Py[2] }))));
				for (int Y = Y0; Y <= Y1; ++Y)
					for (int X = X0; X <= X1; ++X)
					{
						const double Qx = X + 0.5, Qy = Y + 0.5;
						const double B = ((Qx - Px[0]) * (Py[2] - Py[0]) - (Px[2] - Px[0]) * (Qy - Py[0])) / Area, D = ((Px[1] - Px[0]) * (Qy - Py[0]) - (Qx - Px[0]) * (Py[1] - Py[0])) / Area, A = 1.0 - B - D;
						if (A < 0.0 || B < 0.0 || D < 0.0) continue;
						const size_t Cell = static_cast<size_t>(Y * Wide + X);
						const double Deep = A * Pd[0] + B * Pd[1] + D * Pd[2];
						if (Deep >= Near[Cell]) continue;
						Near[Cell] = Deep;
						Which[Cell] = static_cast<uint32_t>(T);
					}
			}
			for (size_t Cell = 0; Cell < Near.size(); ++Cell)
			{
				if (Near[Cell] >= 1e9) continue;
				double Light = 0.0, Up = 0.0;
				for (size_t K = 0; K < 3; ++K)
				{
					const uint32_t I = M.Triangles[Which[Cell] + K];
					Light += (0.3 * M.Colours[I].R + 0.59 * M.Colours[I].G + 0.11 * M.Colours[I].B) / 3.0;
					Up += static_cast<double>(M.Normals[3 * static_cast<size_t>(I) + 2]) / 3.0;
				}
				const int Part = Up > 0.4 ? 1 : 0;
				Of.Light[View][Part] += Light;
				Of.Number[View][Part] += 1.0;
			}
		}
		return Of;
	};
	const Seen Is = Look(Plain);
	Seen Was = Look(Plainest);
	for (int Go = 0; bRuin && Go < 3 && std::fabs(Is.Hides() / std::max(1.0, Was.Hides()) - 1.0) > 0.03; ++Go)
	{
		const float By = static_cast<float>(std::clamp(Is.Hides() / std::max(1.0, Was.Hides()), 0.5, 2.0));
		for (size_t K = 2; K < Plainest.Positions.size(); K += 3)
			if (Plainest.Positions[K] > 0.72f) Plainest.Positions[K] = std::max(0.72f, Plainest.Positions[K] * By);
		Was = Look(Plainest);
	}
	for (size_t I = 0; I < Plainest.Colours.size(); ++I)
	{
		const double Nx = Plainest.Normals[3 * I], Ny = Plainest.Normals[3 * I + 1], Nz = Plainest.Normals[3 * I + 2];
		if (Nz > 0.97 || Nz < -0.5) continue;
		// (a view looks along +x or +y, or back: it sees what faces the other way)
		const bool bAlong = std::fabs(Nx) > std::fabs(Ny);
		const int View = bAlong ? (Nx < 0.0 ? 1 : 3) : (Ny < 0.0 ? 0 : 2), Part = Nz > 0.4 ? 1 : 0;
		if (Was.Number[View][Part] < 8.0 || Is.Number[View][Part] < 8.0) continue;
		const double By = std::clamp((Is.Light[View][Part] / Is.Number[View][Part]) / std::max(1.0, Was.Light[View][Part] / Was.Number[View][Part]), 0.4, 1.6);
		LandField::Rgb8& C = Plainest.Colours[I];
		const auto Lit = [By](uint8_t Of) { return static_cast<uint8_t>(std::clamp(std::lround(By * Of), 0L, 255L)); };
		C = LandField::Rgb8{ Lit(C.R), Lit(C.G), Lit(C.B) };
	}
}
