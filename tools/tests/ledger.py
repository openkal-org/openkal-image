"""`okld abi' holds a library to its ledger (docs/abi.md).

The library is examples/ledger, built here by clang and ld.lld: 1.0 and 1.1,
the second of which adds a name and keeps a withdrawn one. Its committed ledger
is examples/ledger/abi. The cases:

  - the library holds to its ledger, its names and the facts of its header, and
    `update' of it changes nothing;
  - a ledger begun from nothing, taken through both releases, is the committed
    one, its version script links the same library again, and `check' passes;
  - each change a release may not make is named, one at a time: a name, an
    import, a field, a constant, the order of a virtual table's entries; a
    class's own definition of an entry it had is no change;
  - an entry whose function the linker folded with another is named by its class;
  - a table whose entries the image holds no name for is not passed; those of a
    split image are read from its debug file with --debug;
  - a header that does not compile after the others is named and left out, and
    the rest are measured;
  - a new link does not find a withdrawn name, and with --okrun a program built
    against 1.0 runs with 1.1;
  - a ledger without an image is checked alone, and against an earlier one;
  - `inspect' states the release a library is of and the nodes it offers;
  - a library split for the debugger is linked against as before: the
    program's references carry its nodes and name it by its soname. Linked
    against it without its section table they carry neither, and `check
    --with' names them.
"""
import argparse
import filecmp
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--okld', required=True, type=Path)
parser.add_argument('--clang', default='clang')
parser.add_argument('--lld', default='ld.lld')
parser.add_argument('--okrun', type=Path, help='run a program built against the earlier release')
parser.add_argument('--arch', default='x86_64')
args = parser.parse_args()

root = Path(__file__).resolve().parents[2]
example = root / 'examples' / 'ledger'
okld = str(args.okld.resolve())
failures = []


def run(command, **options):
    return subprocess.run([str(part) for part in command], capture_output=True, text=True, **options)


def must(command, **options):
    done = run(command, **options)
    if done.returncode:
        sys.exit(f'{" ".join(map(str, command))}: status {done.returncode}\n{done.stdout}{done.stderr}')
    return done.stdout


def holds(case, condition, said=''):
    print(('ok    ' if condition else 'FAIL  ') + case)
    if not condition:
        failures.append(case)
        print('      ' + said.strip().replace('\n', '\n      '))


def abi(*words):
    return run([okld, 'abi', *words])


def needs(image):
    """What a sixty-four bit image states it needs: the images, and the
    version nodes of each."""
    b = image.read_bytes()
    number = lambda form, at: struct.unpack_from('<' + form, b, at)
    (phoff,), (phentsize, phnum) = number('Q', 32), number('HH', 54)
    segments = [number('IIQQQQ', phoff + i * phentsize) for i in range(phnum)]

    def at(address):
        return next(o + address - v for kind, _, o, v, _, size in segments if kind == 1 and v <= address < v + size)

    dynamic = next(o for kind, _, o, *_ in segments if kind == 2)
    entries = []
    while number('Q', dynamic)[0]:
        entries.append(number('QQ', dynamic))
        dynamic += 16
    tags = dict(entries)
    string = lambda offset: b[at(tags[5]) + offset:].split(b'\0', 1)[0].decode()
    images = [string(value) for tag, value in entries if tag == 1]
    nodes = set()
    record = at(tags[0x6ffffffe]) if 0x6ffffffe in tags else None
    for _ in range(tags.get(0x6fffffff, 0)):
        _, count, file, first, following = number('HHIII', record)
        aux = record + first
        for _ in range(count):
            _, _, _, name, step = number('IHHII', aux)
            nodes.add((string(file), string(name)))
            aux += step
        record += following
    return images, nodes


with tempfile.TemporaryDirectory() as scratch:
    work = Path(scratch)
    count = 0

    def compile(source, defines):
        global count
        count += 1
        out = work / f'{count}.o'
        target = f'--target={args.arch}-unknown-none-elf'
        language = ['-fno-rtti', '-fno-exceptions'] if source.suffix == '.cpp' else []
        extra = ['-ffixed-x18', '-mno-outline-atomics'] if args.arch == 'aarch64' else []
        must([args.clang, '--no-default-config', target, '-ffreestanding', '-nostdlibinc', '-fPIC', '-fvisibility=hidden',
              '-fno-stack-protector', '-fno-builtin', '-O2', '-ffunction-sections', *extra, *language, '-I', example / 'include',
              *[f'-D{d}' for d in defines], '-c', source, '-o', out])
        return out

    note = work / 'note.S'
    note.write_text(must([okld, 'note-source']))

    def link(out, objects, script=None, more=(), entry=None):
        command = [args.lld, '-shared', '-z', 'max-page-size=65536', '-z', 'now', '-z', 'noexecstack',
                   '-z', 'pack-relative-relocs', '-z', 'rela', '--hash-style=both', '-o', out, *objects, *more]
        command += ['-e', entry] if entry else ['-soname', 'libshapes.okso']
        if script:
            command += ['--version-script', script]
        return run(command)

    def library(directory, release, defines=(), script=None, more=(), split=False):
        """libshapes.okso of a release in `directory', noted and placed; where
        `split', its debugger's part is taken from it first."""
        directory.mkdir(parents=True, exist_ok=True)
        defines = [*defines, *(['SHAPES_1_0'] if release == '1.0' else [])]
        sources = ['src/shapes.c', 'src/shape.cpp', *([] if release == '1.0' else ['compat/scale.c'])]
        objects = [compile(example / s, defines) for s in sources] + [compile(note, [])]
        out = directory / 'libshapes.okso'
        linked = link(out, objects, script, more)
        if linked.returncode:
            sys.exit(f'the library of {release} {defines} does not link:\n{linked.stderr}')
        library.said = linked.stdout + linked.stderr
        if split:
            must([okld, 'debug-split', out, '-o', directory / 'debug'])
        must([okld, 'note', out])
        must([okld, 'place', out])
        return out

    def measured(*defines):
        """What the facts of the header are measured by."""
        return ['--headers', example / 'include', example / 'include' / 'shapes.h', '--type', 'shapes::span_of<int>', '--', args.clang, '--no-default-config',
                '-x', 'c++', f'--target={args.arch}-unknown-none-elf', '-ffreestanding', '-nostdlibinc', '-std=c++20',
                *[f'-D{d}' for d in defines]]

    def script(ledger, name, *words):
        out = work / name
        out.write_text(must([okld, 'abi', 'exports', ledger, '--library', 'LIBSHAPES', *words]))
        return out

    committed = example / 'abi'
    current = library(work / 'now', '1.1', script=script(committed, 'now.ver'))
    done = abi('check', committed, current, *measured())
    holds('the library holds to its ledger', done.returncode == 0 and not done.stdout, done.stdout + done.stderr)
    must([okld, 'check', current])

    copy = work / 'copy'
    shutil.copytree(committed, copy)
    done = abi('update', copy, current, '--version', '1.1.0', *measured())
    same = filecmp.dircmp(committed, copy)
    holds('update of an unchanged library changes nothing, byte for byte',
          done.returncode == 0 and not same.left_only and not same.right_only
          and all(filecmp.cmp(committed / f, copy / f, shallow=False) for f in same.common_files), done.stdout + done.stderr)

    # A ledger begun from nothing, through both releases.
    begun = work / 'begun'
    begun.mkdir()
    first = library(work / 'first', '1.0')
    must([okld, 'abi', 'update', begun, first, '--version', '1.0.0', *measured('SHAPES_1_0')])
    ver = script(begun, 'first.ver')
    first = library(work / 'first', '1.0', script=ver)
    done = abi('check', begun, first, *measured('SHAPES_1_0'))
    holds('a ledger begun from a library links the same library again, and check passes',
          done.returncode == 0 and not done.stdout, done.stdout + done.stderr)
    earlier = work / 'earlier'
    shutil.copytree(begun, earlier)
    found = library(work / 'found', '1.1', script=script(begun, 'open.ver', '--open'))
    must([okld, 'abi', 'update', begun, found, '--version', '1.1.0', *measured()])
    second = library(work / 'second', '1.1', script=script(begun, 'second.ver'))
    done = abi('check', begun, second, '--since', earlier, *measured())
    holds('the next release holds to its ledger and to the earlier one', done.returncode == 0 and not done.stdout,
          done.stdout + done.stderr)

    def stated(directory):
        return {f.name: sorted(l for l in f.read_text().splitlines() if l and not l.startswith('#'))
                for f in directory.glob('*.txt')}

    holds('the ledger begun here states what the committed one states', stated(begun) == stated(committed),
          f'{stated(begun)}\n{stated(committed)}')

    # Each change a release may not make, and what names it.
    changes = [
        ('a name removed', 'CHANGE_NAME', ['shapes_perimeter: offered since 1.1.0, and the image does not have it']),
        ('a name of the runner required anew', 'CHANGE_NEEDS',
         ['kal_exit: the image requires it, and requires.txt does not state it']),
    ]
    for what, macro, expected in changes:
        changed = library(work / macro, '1.1', [macro], script(committed, f'{macro}.ver'), ['--undefined-version'])
        done = abi('check', committed, changed, *measured())
        holds(f'{what} is named', done.returncode == 1 and all(e in done.stdout for e in expected),
              done.stdout + done.stderr)
        again = work / f'{macro}.ledger'
        shutil.copytree(committed, again)
        done = abi('update', again, changed, '--version', '1.2.0', *measured())
        holds(f'update refuses {what}', done.returncode == 1 and filecmp.cmp(committed / 'names.txt', again / 'names.txt',
              shallow=False), done.stdout + done.stderr)

    # Facts of the header, each change built into the library and its header.
    facts = [
        ('a field inserted into a struct', 'CHANGE_FIELD', 'layouts.txt',
         'shapes_box: layouts.txt states `shapes_box 16 4 x@0 y@4 width@8 height@12\', and it is '
         '`shapes_box 20 4 x@0 y@4 depth@8 width@12 height@16\''),
        ('a constant changed', 'CHANGE_CONSTANT', 'constants.txt',
         "SHAPES_MARGIN: constants.txt states `SHAPES_MARGIN 2', and it is `SHAPES_MARGIN 3'"),
        ('an exchange of two entries of a virtual table', 'CHANGE_TABLE', 'tables.txt',
         "_ZTVN6shapes5shapeE: tables.txt states `_ZTVN6shapes5shapeE 0 0 area()const sides()const', and it is "
         "`_ZTVN6shapes5shapeE 0 0 sides()const area()const'"),
    ]
    for what, macro, file, expected in facts:
        changed = library(work / macro, '1.1', [macro], script(committed, f'{macro}.ver'))
        done = abi('check', committed, changed, *measured(macro))
        holds(f'{what} is named', done.returncode == 1 and expected in done.stdout, done.stdout + done.stderr)
        again = work / f'{macro}.ledger'
        shutil.copytree(committed, again)
        done = abi('update', again, changed, '--version', '1.2.0', *measured(macro))
        holds(f'update refuses {what}', done.returncode == 1 and filecmp.cmp(committed / file, again / file, shallow=False),
              done.stdout + done.stderr)
    own = library(work / 'own', '1.1', ['CHANGE_OVERRIDE'], script(committed, 'own.ver', '--open'))
    again = work / 'own.ledger'
    shutil.copytree(committed, again)
    done = abi('update', again, own, '--version', '1.2.0', *measured('CHANGE_OVERRIDE'))
    holds("a class's own definition of an entry it had is no change to its table",
          done.returncode == 0 and filecmp.cmp(committed / 'tables.txt', again / 'tables.txt', shallow=False)
          and '_ZNK6shapes6square4areaEv c++ 1.2.0' in (again / 'names.txt').read_text(), done.stdout + done.stderr)
    folded = library(work / 'folded', '1.1', ['CHANGE_FOLDED'], script(committed, 'folded.ver'),
                     ['--icf=all', '--print-icf-sections'])
    one = 'another' in library.said and 'sides' in library.said
    done, stated = abi('check', committed, folded, *measured()), abi('list', folded)
    holds('an entry whose function is one with another keeps its name',
          one and done.returncode == 0 and '_ZTVN6shapes5shapeE 0 0 area()const sides()const' in stated.stdout,
          f'{library.said}\n{done.stdout}{done.stderr}{stated.stdout}')
    split_unnamed = library(work / 'unnamed', '1.1', ['CHANGE_UNNAMED'], script(committed, 'unnamed.ver'),
                            ['--undefined-version', '--build-id'], split=True)
    done = abi('check', committed, split_unnamed, *measured('CHANGE_UNNAMED'))
    holds('a table with an entry that has no name is not passed',
          done.returncode == 1 and '_ZTVN6shapes5shapeE: a slot of the table has no name in the image' in done.stdout
          and '--debug <directory>' in done.stdout, done.stdout + done.stderr)
    done = abi('list', split_unnamed, '--debug', split_unnamed.parent / 'debug')
    tables = done.stdout.partition('# tables.txt\n')[2]
    holds("the debug file of a split image names its table's entries",
          done.returncode == 0 and '_ZTVN6shapes5shapeE ' in tables and '?' not in tables, done.stdout + done.stderr)

    # A withdrawn name: not for a new link, and still there for what was built.
    program = [compile(example / 'app.c', ['SHAPES_1_0']), compile(note, [])]
    # The runner's names are undefined in an image; asked to say what else is,
    # the linker names the withdrawn one against 1.1 and not against 1.0.
    def unresolved(library_):
        return link(work / 'asked.oke', program, more=[library_, '--no-undefined', '--error-limit=0'], entry='ok_main').stderr

    anew, before = unresolved(current), unresolved(work / 'first' / 'libshapes.okso')
    holds('a new link does not find a withdrawn name', 'shapes_scale' in anew and 'shapes_scale' not in before,
          anew + before)
    built = link(work / 'first' / 'app.oke', program, more=[work / 'first' / 'libshapes.okso'], entry='ok_main')
    holds('a program links against the release that offers it', built.returncode == 0, built.stderr)
    if args.okrun:
        app = work / 'first' / 'app.oke'
        must([okld, 'note', app])
        must([okld, 'place', app])
        shutil.copy(current, work / 'first' / 'libshapes.okso')
        ran = run([args.okrun.resolve(), app], cwd=work)
        holds('a program built against 1.0 runs with 1.1',
              ran.returncode == 0 and 'shapes: a box of 3 by 3' in ran.stdout, ran.stdout + ran.stderr)
        late = work / 'first' / 'late.oke'
        link(late, program, more=[current], entry='ok_main')
        must([okld, 'note', late])
        ran = run([args.okrun.resolve(), late], cwd=work)
        holds('one linked against 1.1 all the same is not run', ran.returncode != 0 and 'shapes_scale' in ran.stderr,
              ran.stdout + ran.stderr)

    stating = library(work / 'stating', '1.1', [], script(committed, 'stating.ver'),
                      ['--package-metadata={%22type%22:%22mcpp%22%2C%22name%22:%22libshapes%22%2C%22version%22:%221.1.0%22}'])
    done = run([okld, 'inspect', stating])
    holds('a library says which release it is of',
          'package       libshapes 1.1.0\n' in done.stdout and 'offers        LIBSHAPES_1.0 LIBSHAPES_1.1\n' in done.stdout,
          done.stdout + done.stderr)

    # Headers of which one does not compile: the error is in what it includes.
    mixed = work / 'mixed'
    (mixed / 'bits').mkdir(parents=True)
    (mixed / 'a.h').write_text('struct mixed_a { int first; };\n')
    (mixed / 'broken.h').write_text('#include "bits/inner.h"\n')
    (mixed / 'bits' / 'inner.h').write_text('#error "not for this target"\n')
    (mixed / 'z.h').write_text('struct mixed_z { long last; };\n')
    done = abi('list', current, '--headers', mixed, '--', args.clang, '--no-default-config', '-x', 'c',
               f'--target={args.arch}-unknown-none-elf', '-ffreestanding', '-nostdlibinc')
    holds('a header that does not compile is named, and the others are measured',
          done.returncode == 0 and f'{mixed.resolve() / "broken.h"} does not compile' in done.stderr
          and 'a.h does not' not in done.stderr and 'z.h does not' not in done.stderr
          and '\nstruct mixed_a 4 4 first@0\n' in done.stdout and '\nstruct mixed_z 8 8 last@0\n' in done.stdout,
          done.stdout + done.stderr)

    # A library split for the debugger, and one without its section table.
    split = library(work / 'split', '1.1', script=script(committed, 'split.ver'), more=['--build-id'], split=True)
    source = work / 'two.c'
    source.write_text('#include <shapes.h>\n'
                      '__attribute__((visibility("default"))) int ok_main(void) {\n'
                      '    return shapes_area(&shapes_unit) + shapes_perimeter(&shapes_unit) != 5;\n}\n')
    two = [compile(source, []), compile(note, [])]

    def program_of(name, library_):
        out = work / 'split' / name
        linked = link(out, two, more=[library_], entry='ok_main')
        if linked.returncode:
            sys.exit(f'{name} does not link:\n{linked.stderr}')
        must([okld, 'note', out])
        must([okld, 'place', out])
        return out

    app = program_of('two.oke', split)
    images, nodes = needs(app)
    holds('linked against a split library, a program names it by its soname and its nodes',
          images == ['libshapes.okso']
          and {('libshapes.okso', 'LIBSHAPES_1.0'), ('libshapes.okso', 'LIBSHAPES_1.1')} <= nodes, f'{images} {nodes}')
    said = must([okld, 'inspect', app])
    holds('inspect states the nodes it uses', 'nodes         LIBSHAPES_1.0 LIBSHAPES_1.1\n' in said, said)
    done = run([okld, 'check', app, '--with', split])
    holds('check --with it passes', done.returncode == 0 and not done.stderr, done.stdout + done.stderr)

    bare = work / 'split' / 'bare' / 'libshapes.okso'
    bare.parent.mkdir()
    data = bytearray(split.read_bytes())
    data[40:48], data[60:64] = bytes(8), bytes(4)
    bare.write_bytes(data)
    lost = program_of('lost.oke', bare)
    done = run([okld, 'check', lost, '--with', bare])
    holds('without its section table the versions are lost, and check --with names each',
          done.returncode == 1 and all(
              f"imports '{name}' of libshapes.okso without its version ({node}): the library was linked where "
              'its versions could not be read' in done.stderr
              for name, node in [('shapes_area', 'LIBSHAPES_1.0'), ('shapes_perimeter', 'LIBSHAPES_1.1')]),
          done.stdout + done.stderr)

    # A ledger alone.
    wrong = work / 'wrong.txt'
    wrong.write_text('a c 1.0.0\na c 1.0.0\nb c 1.0.0 gone 1.1.0\nc c 1.0\n')
    done = abi('check', wrong)
    holds('a line twice, a successor that is no name and a line that is none are named',
          done.returncode == 1 and 'is stated twice' in done.stdout and 'its successor gone' in done.stdout
          and 'not a line of a ledger' in done.stdout, done.stdout + done.stderr)
    wrong.write_text('a c 1.0.0\n')
    since = work / 'since.txt'
    since.write_text('a c 1.0.0\nb c 1.0.0\n')
    done = abi('check', wrong, '--since', since)
    holds('a line removed since an earlier ledger is named',
          done.returncode == 1 and 'b: `b c 1.0.0\' was removed' in done.stdout, done.stdout + done.stderr)
    for ledger in [root / 'ld' / 'SURFACE.txt']:
        done = abi('check', ledger)
        holds(f'{ledger.relative_to(root).as_posix()} holds alone', done.returncode == 0 and not done.stdout,
              done.stdout + done.stderr)
    done = abi('check', work / 'nothing')
    holds('a ledger that is not there ends with 2', done.returncode == 2, done.stdout + done.stderr)

print(f'{len(failures)} failed' if failures else 'okld abi: every case held')
sys.exit(1 if failures else 0)
