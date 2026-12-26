#!/bin/bash
# tools/land-luck/hedges.sh <out>: a small program that writes the hedges and gates the 3D game lays on a land field, for
# the line of sight in the measure (run.sh), and its houses, stone walls and bridges, as the drawn men get them (tools/land-lines). It is this tree's own stand-alone field test
# (unreal/TheaterCommand/Tools/land_field/land_field_test.cpp) as far as the ground is laid, and then only writes them out.
#   <out> <field header.json> <hedges.json>
set -e
ROOT="$(cd "$(dirname "$0")/../../unreal/TheaterCommand" && pwd)"
HERE="$ROOT/Tools/land_field"; SRC="$ROOT/Source/TheaterCommand"
CPP="$1.cpp"
sed '/LandField::Ground GroundMade(F);/q' "$HERE/land_field_test.cpp" > "$CPP"
grep -q 'LandField::Ground GroundMade(F);' "$CPP" || { echo "hedges.sh: the field test lays its ground another way now; see this script" >&2; exit 1; }
cat >> "$CPP" <<'CPP_END'
	static const char* const KindWord[] = { "hedgerow", "bank", nullptr, "garden", "wall", nullptr };
	std::FILE* O = std::fopen(Argv[2], "wb");
	if (!O) return 2;
	std::fprintf(O, "{\"look\":\"%s\",\"hedges\":[", LandScape::NameOf(LandScape::Pick(F)));
	int Lines = 0, Ways = 0;
	for (const LandField::HedgeLine& H : GroundMade.Hedges())
	{
		const char* Word = H.Kind >= 0 && H.Kind < 6 ? KindWord[H.Kind] : nullptr;
		if (!Word || H.Points.size() < 2) continue;
		std::fprintf(O, "%s{\"kind\":\"%s\",\"points\":[", Lines ? "," : "", Word);
		for (size_t P = 0; P < H.Points.size(); ++P) std::fprintf(O, "%s[%.1f,%.1f]", P ? "," : "", H.Points[P].first, H.Points[P].second);
		std::fprintf(O, "]}");
		++Lines;
	}
	std::fprintf(O, "],\"gates\":[");
	for (const LandField::HedgeOpening& Op : GroundMade.Openings())
	{
		if (Op.Kind != 0) continue;
		std::fprintf(O, "%s{\"x\":%.1f,\"y\":%.1f,\"yaw\":%.4f,\"width\":%.1f,\"kind\":\"gate\"}", Ways ? "," : "", Op.X, Op.Y, Op.Yaw, Op.Width);
		++Ways;
	}
	std::fprintf(O, "],\"solids\":[");
	int Boxes = 0, Spans = 0;
	for (const LandField::SolidBox& B : GroundMade.Solids())
	{
		if (!(B.Long > 0.0) || !(B.Deep > 0.0)) continue;
		std::fprintf(O, "%s{\"x\":%.2f,\"y\":%.2f,\"yaw\":%.4f,\"long\":%.2f,\"deep\":%.2f%s}", Boxes ? "," : "", B.X, B.Y, B.Yaw, B.Long, B.Deep, B.bWall ? ",\"wall\":true" : "");
		++Boxes;
	}
	std::fprintf(O, "],\"decks\":[");
	for (const LandField::Deck& D : GroundMade.Decks())
	{
		std::fprintf(O, "%s{\"ax\":%.2f,\"ay\":%.2f,\"bx\":%.2f,\"by\":%.2f,\"half\":%.2f%s}", Spans ? "," : "", D.AX, D.AY, D.BX, D.BY, D.Half, D.bBlown ? ",\"blown\":true" : "");
		++Spans;
	}
	std::fprintf(O, "]}");
	std::fclose(O);
	return 0;
}
CPP_END
# (the field's own files, as the test's run.sh lists them, so a file added there is added here)
FILES=$(grep -m1 '^ *"$HERE/land_field_test.cpp"' "$HERE/run.sh" | sed 's/ *\\$//; s/"$HERE\/land_field_test.cpp"//')
eval "set -- \"$1\" $FILES"; OUT=$1; shift
${CXX:-g++} -std=c++20 -O2 -w -I"$SRC" -I"$HERE" -I"$ROOT/Tools/land_weather" "$CPP" "$@" -pthread -o "$OUT"
rm -f "$CPP"
