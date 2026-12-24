#pragma once
// A finer ship read as the game reads her (Battle/ShipFineCore), for the worn steel's test and picture maker.
#include "Battle/LandJson.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipGritCore.h"

#include <zlib.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

struct ShipFile
{
	ShipFineCore::Mesh Mesh;
	std::vector<ShipFineCore::Coat> Coats;
	std::vector<std::string> Names;   // of her paints
	std::vector<ShipGritCore::Kind> Kinds; // one a paint

	static std::string Text(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(In), {});
	}
	static ShipPaintCore::Linear Linear(const std::string& Hex)
	{
		auto One = [&Hex](size_t From)
		{
			const float C = static_cast<float>(std::strtol(Hex.substr(From, 2).c_str(), nullptr, 16)) / 255.0f;
			return C <= 0.04045f ? C / 12.92f : std::pow((C + 0.055f) / 1.055f, 2.4f);
		};
		return { One(0), One(2), One(4), 1.0f };
	}

	bool Read(const std::string& Folder, const std::string& Name, ShipFineCore::Form Which)
	{
		LandJson::Json File;
		std::string Wrong;
		if (!LandJson::Parse(Text(Folder + "/" + Name + ".json"), File, Wrong))
		{
			return false;
		}
		ShipFineCore::Paints Paints;
		for (const LandJson::Json& Each : File["colours"].Items)
		{
			Paints.Colours.push_back(Linear(Each.Str("")));
		}
		for (const LandJson::Json& Each : File["paint_names"].Items)
		{
			Names.push_back(Each.Str(""));
			Kinds.push_back(ShipGritCore::KindOf(Names.back()));
		}
		Paints.Names(Names);
		Paints.Palette.Rust = Linear("8A4E28");
		Paints.Palette.Salt = Linear("D6D2C6");
		Paints.Palette.bSoot = Paints.Colours.size() > 8;
		if (Paints.Palette.bSoot)
		{
			Paints.Palette.Soot = Paints.Colours[8];
		}
		const std::string Packed = Text(Folder + "/" + Name + "." + ShipFineCore::NameOf(Which) + ".shp");
		const uint8_t* Bytes = reinterpret_cast<const uint8_t*>(Packed.data());
		uint32_t Long = 0;
		const size_t From = ShipFineCore::PackedHead(Bytes, Packed.size(), Long);
		if (From == 0)
		{
			return false;
		}
		std::vector<uint8_t> Raw(Long);
		uLongf Got = Long;
		if (uncompress(Raw.data(), &Got, Bytes + From, static_cast<uLong>(Packed.size() - From)) != Z_OK || Got != Long || !ShipFineCore::Read(Raw.data(), Raw.size(), Mesh))
		{
			return false;
		}
		ShipPaintCore::Options Options;
		Options.bShade = true;
		ShipFineCore::PaintAll(Mesh, Paints, Options, Coats);
		return true;
	}
	ShipGritCore::Kind KindAt(size_t Point) const
	{
		const size_t Paint = Mesh.Paint[Point];
		return Paint < Kinds.size() ? Kinds[Paint] : ShipGritCore::Kind::None;
	}
};
