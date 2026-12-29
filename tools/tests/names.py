"""okrun started under another name runs that name's launch record (0.8.1, docs/names.md).

A directory holds names that are links to okrun (copies on Windows) and, beside
each, `<name>.okrun'. Each case starts a name and checks what its target
observed and how the start ended:

  - an image: the name it was started under, the record's arguments before the
    caller's, the status it ends with; `${arch}' in its path;
  - an image with values: entered by the runner started again with them;
  - a program of the system, with `set' and `prepend'; its own path as
    argument zero;
  - a name found by a search of PATH (argument zero holds no directory);
  - refusals: a target that is not there, a word the runner does not know, no
    target, a record too large --- each written with the record's path;
  - a copy of the runner: the image that starts itself again by the file of its
    loader and its own path, with and without a name it states, and one that
    starts other images; and with okrun beside the copy, which is then the loader;
  - a copy started with an argument zero that names another place, or no place;
  - a name that is a link to another, which has the record, once and twice;
  - a name without a record is okrun's own command line, as before.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--okrun', required=True, type=Path)
parser.add_argument('--image', required=True, type=Path, help='launch.oke of this architecture')
parser.add_argument('--arch', required=True)
args = parser.parse_args()
okrun = args.okrun.resolve()
image = args.image.resolve()
windows = os.name == 'nt'
python = Path(sys.executable).resolve()
failures = []


def name(directory: Path, n: str, record: str) -> Path:
    """`directory/n' as okrun, with `record' beside it (None: no record)."""
    target = directory / (n + ('.exe' if windows else ''))
    if windows:
        shutil.copyfile(okrun, target)
    else:
        target.symlink_to(okrun)
    if record is not None:
        (directory / (n + '.okrun')).write_text(record, encoding='utf-8', newline='\n')
    return target


def run(argv, env=None, cwd=None, executable=None):
    r = subprocess.run(argv, env=env, cwd=cwd, executable=executable, text=True, capture_output=True, timeout=60)
    return r.returncode, r.stdout.replace('\r', ''), r.stderr.replace('\r', '')


def expect(what, cond, detail):
    print(('ok    ' if cond else 'FAIL  ') + what)
    if not cond:
        print('      ' + str(detail))
        failures.append(what)


with tempfile.TemporaryDirectory(prefix='okrun-names-') as d:
    root = Path(d)
    bin_dir = root / 'bin'
    lib = root / 'lib' / args.arch
    bin_dir.mkdir()
    lib.mkdir(parents=True)
    shutil.copyfile(image, lib / 'launch.oke')
    env = os.environ.copy()
    env.pop('OKRUN_LAUNCH', None)

    # An image: the name as started, the record's arguments, then the caller's.
    greet = name(bin_dir, 'greet', '# an image beside its name\nimage ../lib/${arch}/launch.oke\narg first one\n')
    rc, out, err = run([str(greet), 'x', '3'], env=env)
    expect('an image is entered with the name it was started under',
           rc == 3 and out.splitlines() == [f'argv0 {greet}', 'arg first one', 'arg x', 'arg 3', 'value none'],
           (rc, out, err))

    # An image with values of its own.
    valued = name(bin_dir, 'valued', 'image ../lib/${arch}/launch.oke\nset OKRUN_LAUNCH=from the record\n')
    rc, out, err = run([str(valued), '5'], env=env)
    expect('an image observes the values its record sets',
           rc == 5 and out.splitlines() == [f'argv0 {valued}', 'arg 5', 'value from the record'], (rc, out, err))

    # A program of the system, with values set and prepended.
    code = ('import os,sys; print("|".join(sys.argv[1:])); print(os.environ.get("OKRUN_LAUNCH")); '
            'print(os.environ.get("OKRUN_LIST")); sys.exit(int(sys.argv[-1]))')
    native = name(bin_dir, 'native', f'program {python.as_posix()}\narg -c\narg {code}\nset OKRUN_LAUNCH=set\n'
                                      'prepend OKRUN_LIST=front\n')
    sep = ';' if windows else ':'
    rc, out, err = run([str(native), 'a b', '4'], env={**env, 'OKRUN_LIST': 'back'})
    expect('a program of the system gets the arguments and values, and its status is the start\'s',
           rc == 4 and out.splitlines() == ['a b|4', 'set', f'front{sep}back'], (rc, out, err))
    rc, out, err = run([str(native), '0'], env=env)
    expect('a prepended value with nothing before it is the value',
           rc == 0 and out.splitlines()[2:] == ['front'], (rc, out, err))

    # As many arguments as the system starts a program with (0.8.5): 516 words
    # were the most before, and an archiver given a library's objects was refused.
    many = [f'a{i}' for i in range(3000)]
    counting = 'import sys; print(len(sys.argv) - 1, sys.argv[-1])'
    counted = name(bin_dir, 'counted', f'program {python.as_posix()}\narg -c\narg {counting}\n')
    rc, out, err = run([str(counted), *many], env=env)
    expect('a program of the system gets three thousand arguments',
           rc == 0 and out.split() == ['3000', 'a2999'], (rc, out[-200:], err))
    for n, value in [('manyimage', 'none'), ('manyvalued', 'v')]:
        record = 'image ../lib/${arch}/launch.oke\n' + ('' if value == 'none' else f'set OKRUN_LAUNCH={value}\n')
        rc, out, err = run([str(name(bin_dir, n, record)), *many, '4'], env=env)
        lines = out.splitlines()
        expect(f'an image gets three thousand arguments ({n})',
               rc == 4 and len(lines) == 3003 and lines[1] == 'arg a0' and lines[-2:] == ['arg 4', f'value {value}'],
               (rc, len(lines), lines[-3:], err))

    # A program of the system observes its own path as argument zero, as it
    # does when it is started by that path (0.8.4): CMake finds its modules
    # beside the path it was started by, which was this runner's link before.
    # What it observes started by its path is the measure: a framework build of
    # Python on macOS starts itself again inside its application bundle, and
    # reports that program's path either way.
    probe = 'import sys; print(sys.orig_argv[0])'
    own = name(bin_dir, 'own', f'program {python.as_posix()}\narg -c\narg {probe}\n')
    _, direct, _ = run([python.as_posix(), '-c', probe], env=env)
    rc, out, err = run([str(own)], env=env)
    expect('a program of the system observes as argument zero what it observes started by its path, not the name',
           rc == 0 and out.strip() and os.path.normcase(out.strip()) == os.path.normcase(direct.strip())
           and Path(out.strip()).name != own.name,
           (rc, out, err, direct))

    # A name found by a search of PATH: argument zero holds no directory. The
    # file is named apart from the vector, as a shell that searched PATH does;
    # Windows names the copy itself, elsewhere the runner searches PATH.
    rc, out, err = run(['greet', '6'], env={**env, 'PATH': str(bin_dir) + os.pathsep + env.get('PATH', '')},
                       executable=str(greet))
    expect('a name found on PATH finds its record',
           rc == 6 and out.splitlines()[1:] == ['arg first one', 'arg 6', 'value none'], (rc, out, err))

    # A copy of the runner, as every name is on Windows (0.9.1). What starts the
    # image again is the copy and the image's own path; under a link it is okrun.
    copies = root / 'copies'
    copies.mkdir()
    again = copies / ('again' + ('.exe' if windows else ''))
    shutil.copy2(okrun, again)
    (copies / 'again.okrun').write_text('image ../lib/${arch}/launch.oke\narg first\n', encoding='utf-8', newline='\n')
    itself = str((lib / 'launch.oke').resolve())
    rc, out, err = run([str(again), itself, 'x', '3'], env=env)
    expect('an image started by its loader\'s file and its own path does not see the path',
           rc == 3 and out.splitlines() == [f'argv0 {again}', 'arg first', 'arg x', 'arg 3', 'value none'], (rc, out, err))
    # As a program that states the name it is to have starts itself (0.10.2).
    rc, out, err = run([str(again), '--argv0=named', '--', itself, 'x', '3'], env=env)
    expect('nor the words of the runner before it, and has the name they state',
           rc == 3 and out.splitlines() == ['argv0 named', 'arg first', 'arg x', 'arg 3', 'value none'], (rc, out, err))
    # A launcher passes the command line it got to the file it chose (0.10.6):
    # argument zero is then the launcher's, and the record is beside the file.
    for what, given in (('another place', str(root / 'shims' / again.name)), ('another name', 'called')):
        rc, out, err = run([given, 'x', '3'], env=env, executable=str(again))
        expect(f'a copy started with {what} as argument zero finds the record beside it',
               rc == 3 and out.splitlines() == [f'argv0 {given}', 'arg first', 'arg x', 'arg 3', 'value none'], (rc, out, err))
    rc, out, err = run(['okrun', itself, '3'], env=env, executable=str(again))
    expect('and started as okrun it is okrun',
           rc == 3 and out.splitlines()[1:] == ['arg 3', 'value none'], (rc, out, err))
    other = root / 'lib' / 'other.oke'
    shutil.copyfile(image, other)
    rc, out, err = run([str(again), str(other), '3'], env=env)
    expect('another image is an argument as any other',
           rc == 3 and out.splitlines()[1:] == ['arg first', f'arg {other}', 'arg 3', 'value none'], (rc, out, err))
    # An image that starts itself, another one and a program of the system: its
    # loader is this copy, which is not to read the record then.
    starts = image.parent / 'starts.oke'
    if starts.is_file() and (image.parent / 'exits.oke').is_file():
        for one in ('starts.oke', 'exits.oke'):
            shutil.copyfile(image.parent / one, lib / one)
        under = copies / ('under' + ('.exe' if windows else ''))
        shutil.copy2(okrun, under)
        (copies / 'under.okrun').write_text('image ../lib/${arch}/starts.oke\n', encoding='utf-8', newline='\n')
        rc, out, err = run([str(under), python.as_posix(), '-c', 'raise SystemExit(5)'], env=env)
        expect('an image under a copy of the runner starts other images', 'starts: ok' in out.splitlines(), (rc, out, err))
    # The runner beside the copy is the loader of the image and of what it starts,
    # as under a link: nobody who starts an image again names the copy then.
    beside = copies / ('okrun' + ('.exe' if windows else ''))
    shutil.copy2(okrun, beside)
    if starts.is_file():
        rc, out, err = run([str(under), python.as_posix(), '-c', 'raise SystemExit(5)'], env=env)
        expect('an image under a copy with okrun beside it starts other images', 'starts: ok' in out.splitlines(), (rc, out, err))
        rc, out, err = run([str(under), 'loader'], env=env)
        expect('and has that okrun as its loader', out.split()[:1] == ['loader'] and Path(out.split(None, 1)[1].strip()).name == beside.name, (rc, out, err))
    beside.unlink()
    if not windows:
        elsewhere = root / 'elsewhere'
        elsewhere.mkdir()
        (elsewhere / 'called').symlink_to(again)
        (elsewhere / 'twice').symlink_to('called')
        (elsewhere / 'greets').symlink_to(os.path.relpath(greet, elsewhere))
        for called, words in (('called', ['arg first']), ('twice', ['arg first']), ('greets', ['arg first one'])):
            rc, out, err = run([str(elsewhere / called), '4'], env=env)
            expect(f'a link starts what the record beside the name it leads to states ({called})',
                   rc == 4 and out.splitlines() == [f'argv0 {elsewhere / called}', *words, 'arg 4', 'value none'],
                   (rc, out, err))
        rc, out, err = run(['twice', '4'], env={**env, 'PATH': str(elsewhere) + os.pathsep + env.get('PATH', '')},
                           executable=str(elsewhere / 'twice'))
        expect('and found by a search of PATH as well', rc == 4 and out.splitlines()[1:] == ['arg first', 'arg 4', 'value none'], (rc, out, err))
        rc, out, err = run([str(greet), itself, '4'], env=env)
        expect('under a link to the runner the image\'s path is an argument as any other',
               rc == 4 and out.splitlines()[1:] == ['arg first one', f'arg {itself}', 'arg 4', 'value none'], (rc, out, err))

    # Refusals, each naming the record.
    for n, record, says in [
        ('missing', 'image ../lib/${arch}/nothing.oke\n', 'names a target that is not there'),
        ('unknown', 'image ../lib/${arch}/launch.oke\nexport A=1\n', 'has a word this runner does not know: export'),
        ('targetless', 'arg x\n', 'states no image and no program'),
        ('large', 'arg ' + 'x' * (70 * 1024) + '\n', 'larger than 64 KiB'),
    ]:
        p = name(bin_dir, n, record)
        rc, out, err = run([str(p)], env=env)
        expect(f'a record that {says.split(":")[0]} is refused with its path',
               rc == 127 and f'{n}.okrun' in err and says in err, (rc, out, err))

    # No record: okrun's own command line.
    plain = name(bin_dir, 'plain', None)
    rc, out, err = run([str(plain), str(lib / 'launch.oke'), '2'], env=env)
    expect('a name without a record is okrun\'s own command line',
           rc == 2 and out.splitlines()[1:] == ['arg 2', 'value none'], (rc, out, err))
    rc, out, err = run([str(okrun), '--argv0=told', str(lib / 'launch.oke'), '1'], env=env)
    expect('okrun under its own name is unchanged',
           rc == 1 and out.splitlines()[0] == 'argv0 told', (rc, out, err))

if failures:
    print(f'{len(failures)} case(s) failed')
    sys.exit(1)
print('okrun by name: images, values, programs of the system, PATH, refusals and the unchanged command line held')
