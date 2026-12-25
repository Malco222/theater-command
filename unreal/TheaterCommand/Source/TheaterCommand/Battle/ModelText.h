#pragma once

#include <cstddef>
#include <string>
#include <vector>

/**
 * (Waste, 25 December 2026.) A model file is megabytes of JSON, nearly all of it numbers: the points, facings,
 * paints and triangles of its near and far shapes. Whoever wanted one small thing from it (the bay's doors, the
 * kill slots) had the whole text built into a tree first, a tenth to a quarter of a second for one aircraft on the
 * Mac, and thrown away again.
 *
 * This finds one field's value in the text without building anything: one pass that steps over what lies between,
 * strings and nested values as wholes. What it finds is the very text of that value, so a reader given just that
 * text reads the same value it would have read out of the whole file.
 *
 * It answers only where that is certain. A field written twice in its object, or in other letters' case than it
 * is asked for (a tree keeps one of two, and may or may not mind the case: nothing here rests on which), or a text
 * that is not as JSON is written where it was passed over: Unsure, and the caller reads the file the long way, as
 * before.
 *
 * Plain C++, no engine: Tools/model_text/run.sh tries it against a whole tree of every model file in the build.
 */
namespace ModelText
{
	/** Where a value lies in a text: from Begin up to, not with, End. Nothing where they meet. */
	struct Span
	{
		size_t Begin = 0;
		size_t End = 0;
		bool Is() const { return End > Begin; }
		size_t Size() const { return End > Begin ? End - Begin : 0; }
	};

	enum class Found
	{
		One,    // the object has the field once, in the very letters asked for, and no other of that name in any case
		None,   // the object is whole and has no such field, in any letters' case
		Unsure, // twice, in other letters' case, or the text is not what was expected: read the file the long way
	};

	/** The text's one value, without the white space round it. */
	Span Top(const std::string& Text);

	/** The value of the field Key of the object that lies at Object (its own field, not one of anything inside it).
	 * Key is plain letters, as the model files' fields are. */
	Found Field(const std::string& Text, Span Object, const char* Key, Span& OutValue);

	/** An array of whole numbers written plainly: digits, at most nine, a minus before them at most, no fraction and
	 * no exponent. False where the array holds anything else or is not whole, and then nothing is said about it: the
	 * caller reads it the long way. (A number so written is the same whole number however it is read.) */
	bool PlainInts(const std::string& Text, Span Array, std::vector<int>& Out);

	/** One list of numbers lifted out of a text: its field's name and its numbers, in the order written. */
	struct Numbers
	{
		std::string Name;
		std::vector<double> Values;
	};

	/** What LiftLists makes of a text. */
	struct Lifted
	{
		std::vector<std::vector<Numbers>> Of; // for each object asked for, in the order asked for: the lists lifted out of it
		std::string Rest;                     // the text again, with [] written where each lifted list stood
		size_t Count = 0;                     // the numbers lifted, in all
	};

	/**
	 * (Waste, 25 December 2026; the game's tc.Speed.ModelFlat.) A model's own read built the whole text into a tree: a
	 * bomber's six megabytes are a million and a half numbers, and a tree makes a thing on the heap for each of them
	 * before the model's reader takes it out again as a number, a quarter of a second for one file on the Mac. Nearly
	 * all of those numbers stand in a dozen long lists of the file's two forms.
	 *
	 * This lifts those lists straight out of the text as numbers, in one pass, and gives the text back without them:
	 * Rest is the text byte for byte, but for [] written where each lifted list stood. Whoever builds a tree builds it
	 * of Rest, a few score kilobytes, and reads there everything but the lifted lists just as before.
	 *
	 * Objects names fields of the text's top object (a model's "near" and "far"); Names the lists wanted in each. A
	 * list is lifted only where it is an array of numbers and nothing else, each written as JSON writes a number; any
	 * other list stays in Rest as it stood. Each number lifted is the double that strtod makes of its letters.
	 *
	 * False, and nothing said, wherever that would not be certain: the text is not one object; an object or a list asked
	 * for is named twice or in other letters' case; a name there is written with an escape; Rest would hold a byte
	 * that is not plain ASCII, or a nought; the text is not as JSON is written where it was passed over. The caller
	 * then reads the file the long way, as before.
	 *
	 * Keeps nothing between calls, and touches nothing but its arguments: it may run on any thread.
	 */
	bool LiftLists(const std::string& Text, const char* const* Objects, size_t ObjectCount, const char* const* Names, size_t NameCount, Lifted& Out);

	/** One number as JSON writes it, from At (a minus or a digit) and no further than End: the double that strtod makes
	 * of its letters, At left past it. False, and At left where it was, if no such number stands there. (LiftLists
	 * reads every number by this; here for its trial, which holds each one against strtod itself.) */
	bool PlainNumber(const std::string& Text, size_t& At, size_t End, double& Out);
}
