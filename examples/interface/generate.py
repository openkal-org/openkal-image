"""generate.py <library> <images> <out> -- the interface of a library of this example, as `mcpp pack' has it made.

<images> has the library for each architecture, <arch>/interface/lib<name>.okso. The request (mcpp SPEC-014 §6.1) takes
the compiler and its words from the build of the images, and the statements from the library's manifest. What the
interface cannot have is held to <library>/missing.txt. OPENKAL_INTERFACE names the program.
"""

import json
import os
import pathlib
import shutil
import subprocess
import sys
import tomllib

library, images, out = (pathlib.Path(a).resolve() for a in sys.argv[1:4])
manifest = tomllib.loads((library / "mcpp.toml").read_text(encoding="utf-8"))
stated = manifest["package"]["metadata"]["interface"]


def directories(words):
    """The directories a unit's headers are looked for in."""
    apart = [words[i + 1] for i, w in enumerate(words[:-1]) if w in ("-I", "-isystem")]
    return apart + [w[len(p):] for w in words for p in ("-I", "-isystem") if w.startswith(p) and len(w) > len(p)]


def compiled(arch, header):
    """(compiler, words, directory) of a unit of the library's image that finds the header: what the library's units are
    compiled with, without what is of the one unit."""
    newest = max(library.glob(f"target/{arch}-openkal/*/compile_commands.json"), key=lambda f: f.stat().st_mtime)
    for unit in json.loads(newest.read_text(encoding="utf-8")):
        given, source = unit["arguments"], pathlib.Path(unit["file"])
        found = next((d for d in [*directories(given), str(source.parent)] if (library / d / header).is_file()), None)
        if source.suffix != ".c" or not found:
            continue
        words = iter(given[1:])
        kept = []
        for word in words:
            if word in ("-o", "-MF", "-MT", "-MQ"):
                next(words)
            elif word not in ("-c", "-MD", "-MMD") and not word.startswith(("-O", "-g", "-std=")) and pathlib.Path(word).name != source.name:
                kept.append(word)
        return given[0], kept, library / found
    sys.exit(f"no unit of {library.name} finds {header}")


header = f"{library.name}.h"
legs = []
for arch in ("x86_64", "aarch64"):
    compiler, words, include = compiled(arch, header)
    image = images / arch / "interface" / f"lib{manifest['package']['name']}.okso"
    legs.append({"name": f"{arch}-openkal", "arch": arch, "image": str(image), "compiler": compiler, "words": words})

shutil.rmtree(out, ignore_errors=True)
out.mkdir(parents=True)
request = out.with_suffix(".request.json")
request.write_text(json.dumps({
    "kind": "mcpp.interface-request", "version": 1, "package": {"name": manifest["package"]["name"], "version": manifest["package"]["version"]},
    "source_root": str(library), "root": str(library), "include_dirs": [str(include)], "headers": [header], "modules": [], "defines": [],
    "standard": "c++23", "settings": stated, "legs": legs, "native": [], "out": str(out), "result": str(out / "result.json")}, indent=1), encoding="utf-8")
subprocess.run([os.environ["OPENKAL_INTERFACE"], str(request)], check=True)

result = json.loads((out / "result.json").read_text(encoding="utf-8"))
missing = "".join(f"{m['at']}  {m['name']}  [{', '.join(m.get('systems', ['every system']))}]  {m['why']}\n" for m in result["missing"])
expected = library / "missing.txt"
if "--write" in sys.argv:
    expected.write_text(missing, encoding="utf-8")
if missing != (expected.read_text(encoding="utf-8") if expected.is_file() else ""):
    sys.exit(f"{library.name}: what its interface cannot have is not what {expected.name} states:\n{missing}")
print(f"  ok  {library.name}: {len(result['sources'])} source(s), {len(result['missing'])} declaration(s) a program cannot have")
# A test the library has of its own, for the programs of this example.
example = include / "test" / "example.c"
if example.is_file():
    (out / "test").mkdir()
    shutil.copy(example, out / "test" / "example.c")
