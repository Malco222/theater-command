"""Writes the small files the game's own sources ask the engine for: one line each, to the stand-ins in shim/.

    gen.py <out folder>            the engine's header names, and "X.generated.h" for each of the game's classes

A "X.generated.h" says for each GENERATED_BODY() of X.h, by its line, what stands above the class (Super) and how one more
of it is made (StaticClass), as Unreal's own header tool does.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.normpath(os.path.join(HERE, '../../Source/TheaterCommand'))


def wanted():
	"""Every name between quotes that is no file of the game's own."""
	names = set()
	for folder, _, files in os.walk(SOURCE):
		for file in files:
			if not file.endswith(('.h', '.cpp', '.inl')):
				continue
			for name in re.findall(r'^\s*#\s*include\s*"([^"]+)"', open(os.path.join(folder, file), encoding='utf8').read(), re.M):
				if not os.path.exists(os.path.join(SOURCE, name)) and not os.path.exists(os.path.join(folder, name)):
					names.add(name)
	return sorted(names)


def generated(name):
	"""The body of X.generated.h."""
	stem = name[:-len('.generated.h')]
	header = next((os.path.join(folder, stem + '.h') for folder, _, files in os.walk(SOURCE) if stem + '.h' in files), None)
	out = ['#pragma once', '#undef TC_FILE', '#define TC_FILE TC_BODY_' + stem]
	above = own = None
	for number, line in enumerate(open(header, encoding='utf8') if header else [], 1):
		found = re.match(r'\s*(class|struct)\s+(?:[A-Z_]+_API\s+)?(\w+)(?:\s*:\s*public\s+(\w+))?', line)
		if found and not line.rstrip().endswith(';'):
			own, above = found.group(2), found.group(3)
		if re.match(r'\s*GENERATED_(BODY|UCLASS_BODY|USTRUCT_BODY)\(', line):
			body = 'public: using Super = %s; static UClass* StaticClass() { return ClassOf<%s>(); } private:' % (above, own) if above and own[0] in 'UA' else ''
			out.append('#define TC_BODY_%s_%d %s' % (stem, number, body))
	return '\n'.join(out) + '\n'


OWN = {'CoreMinimal.h'}
for name in wanted():
	if name in OWN:
		continue
	if name.endswith('.generated.h'):
		text = generated(name)
	elif re.match(r'(Json|Dom/|Serialization/|Policies/)', name):
		text = '#include "CoreMinimal.h"\n#include "Json.h"\n'
	elif re.match(r'(Widgets/|Framework/|Slate|Styling/|Brushes/|Fonts/|Input/|Layout/|Rendering/|Types/)', name):
		text = '#include "CoreMinimal.h"\n#include "Slate.h"\n'
	elif re.match(r'(Misc/|HAL/|Containers/|Async/|Tasks/|Templates/|Algo/|Math/|Internationalization/|ProfilingDebugging/|Delegates/|Logging/)', name):
		text = '#include "CoreMinimal.h"\n'
	else:
		text = '#include "Things.h"\n'
	path = os.path.join(sys.argv[1], name)
	os.makedirs(os.path.dirname(path) or '.', exist_ok=True)
	if not os.path.exists(path) or open(path, encoding='utf8').read() != text:
		open(path, 'w', encoding='utf8').write(text)
