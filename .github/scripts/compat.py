"""The compatibility of images and runners (openkal SPEC clause 12.5), for one okrun.

    python compat.py --okrun <okrun> --work <directory>
                     [--superseded <superseded.oke>] [--examples <directory>]
                     [--host <system>-<architecture>]

A new runner and an old image: the published images below, each pinned by its
digest, run with the okrun given; with --superseded, the image built from
examples/superseded against openkal 0.26.4 prints, for every name openkal 0.27
replaced, what okrun 0.7.5 printed.

An old runner and a new image: with --examples, the images of this build, the
previous release of okrun runs each as the okrun given does, or refuses it
before any of it runs; and the okrun given refuses the image of a later openkal,
stating what it needs.
"""

import argparse
import hashlib
import json
import os
import platform
import re
import struct
import subprocess
import sys
import tarfile
import tempfile
import zipfile

GITHUB = "https://github.com/"

# (the openkal the image was built with, its release asset, its digest, the image
# within the asset or None where the asset is an okb, what --version says). One
# at least for each minor version of openkal that has a published image; each
# release of this repository adds one built with its openkal.
PUBLISHED = [
    ("0.24", "Sunrisepeak/mcpp-language-server/releases/download/v0.0.20/mcppls-0.0.20.okb",
     "f77176d738ec2f7084a400446f7ec41d32657a72681e3002a6034e3338fa6b95", None, "0.0.20"),
    ("0.25", "Sunrisepeak/dirun/releases/download/v0.3.0/dirun-0.3.0-openkal-bundle-all.tar.gz",
     "59e5f3d71497e2be8743f1293ef61efa6c17cb1e984c92e87d713c3c21cb2b6d", "dirun-0.3.0-openkal-bundle-all/lib/{arch}/dirun.oke", "0.3.0"),
    ("0.25", "Sunrisepeak/dirun/releases/download/v0.3.1/dirun-0.3.1-openkal-bundle-all.tar.gz",
     "f1b71ee23f4721412146b54612a67a8fcc47c1ec34a5c5e7810367f6ac061983", "dirun-0.3.1-openkal-bundle-all/lib/{arch}/dirun.oke", "0.3.1"),
    ("0.25", "Sunrisepeak/dirun/releases/download/v0.8.0/dirun-0.8.0-openkal-bundle-all.tar.gz",
     "44997ea002a935072fa06d72a300eba037e68ace57eef732edaf8649216678ed", "dirun-0.8.0-openkal-bundle-all/lib/{arch}/dirun.oke", "0.8.0"),
    ("0.25", "mcpp-community/mtest/releases/download/v0.6.0/mtest-0.6.0.okb",
     "6447e962dacb8475bbb9a2c06565875d5d152ef5ba96b160c2d0f2700c54cedf", None, "0.6.0"),
    ("0.25", "mcpp-community/mtest/releases/download/v0.11.3/mtest-0.11.3.okb",
     "363772f688201bbd59fd7bf527246918bc4d7cf6db1eefbcb1af60c004f183b5", None, "0.11.3"),
    ("<=0.26", "Sunrisepeak/gitany/releases/download/v2026.12.3.1/gitany-2026.12.3.1.okb",
     "e5f9c0a71a749cdbe2573ff2b5c5f602c3e34fe6f22932483558b3a1c3f8701a", None, "2026.12.3.1"),
    ("0.26", "Sunrisepeak/gitany/releases/download/v2026.12.6.3/gitany-2026.12.6.3.okb",
     "336f87711556735abf0fcd4b43c78894e447019c44dac5a9be4d17705dd41dd8", None, "2026.12.6.3"),
    ("0.27", "mcpp-community/mtest/releases/download/v0.11.7/mtest-0.11.7.okb",
     "91a2e7de01f6ab0cba0522351496f8eab4e0e9b81657b86881845fbb2d32be63", None, "0.11.7"),
    ("0.27", "mcpp-community/mcpp/releases/download/v2026.12.20.2/mcpp-2026.12.20.2-openkal-bundle.tar.gz",
     "cd9a3f85bf513d3ba3174d505aab0b4f1cebf93ff1b2ad7112e5061266e8de61", "mcpp-2026.12.20.2-openkal-bundle/lib/{arch}/mcpp.oke", "mcpp 2026.12.20.2"),
    ("0.27", "mcpp-community/mcpp/releases/download/v2026.12.22.1/mcpp-2026.12.22.1-openkal-bundle.tar.gz",
     "614a378d809b91e52e18bcafd1602c361c46c0feea573db253ab15a2d488af76", "mcpp-2026.12.22.1-openkal-bundle/lib/{arch}/mcpp.oke", "mcpp 2026.12.22.1"),
    ("0.27", "openxlings/xlings/releases/download/v2026.12.18.1/xlings-2026.12.18.1-openkal-bundle.tar.gz",
     "abd8bcbaebc7c74b80a9d09d02c24eaf8afab9cbd8ac4bb7f011ddcb19c2f395", "xlings-2026.12.18.1-openkal-bundle/lib/{arch}/xlings.oke", "xlings 2026.12.18.1"),
    ("0.27", "openxlings/xlings/releases/download/v2026.12.22.1/xlings-2026.12.22.1-openkal-bundle.tar.gz",
     "fb56a8185fcf475e793b88560790dfe95dafee77fdbdb3c64623b1260b5da592", "xlings-2026.12.22.1-openkal-bundle/lib/{arch}/xlings.oke", "xlings 2026.12.22.1"),
]

# The runners of earlier releases, by system: the last that bound the replaced
# names (openkal.channel excepted, which no published binary bound) and the
# previous release.
REFERENCE = "0.7.5"
PREVIOUS = "0.8.6"
RUNNERS = {
    "0.7.5": ("mcpplibs/openkal-image", {
        "linux-x86_64": "6c27353615f59d5573acf1f2f3679588e304620f3270fc3a661ae01557396ed6",
        "linux-aarch64": "9b03b163a4063c8769cb566a9be2282cc8a6179b6b506ba31344507ed10101ee",
        "macos-aarch64": "b5e9e160aab637cac69d30226802b524a825cd750c15568e46f5db68b9f826f5",
        "windows-x86_64": "69edf325b6190a340f306c89174246bd285b91e0cca6a0da7279f69752ed03ec",
    }),
    "0.8.6": ("openkal-org/openkal-image", {
        "linux-x86_64": "73828bfcd086d426a25db54990737c8ff56f11b26396085c60e3f14b46e70f9a",
        "linux-aarch64": "fade704c5aea1bf28ef1c9c7f014b3eb5576ad19c0dd6b32b1f476466e86e7d1",
        "macos-aarch64": "a0c13d0d5283230f39207a8ff6eed061b844b9ac7253a5ccb8c69702542d9f13",
        "windows-x86_64": "0ac9f06f1aa45dcbb11cbf36b3c1a83cc71427a50672b0ebf9b4803599520b0d",
        "windows-aarch64": "dfe8abe4241b1bed2abaca64d7653878275a8f97add41fcb52d0dfcdf8b207df",
    }),
}

# The images of this build the previous release is given. Those that wait to be
# ended or print a time are left out.
EXAMPLES = ["hello", "needed", "weak", "later", "conn", "secret", "names", "stack", "fpstate", "exits",
            "launch", "prof", "process-unit", "starts", "forks", "mapped-tail", "data-tail", "superseded", "newer"]
# And the okbs, which lie beside the directories of the images. Each is started
# at the base its image states, as a runner that can keep nothing starts it.
BUNDLES = ["data-tail"]

failures = []


def fail(sentence):
    failures.append(sentence)
    print(f"::error::{sentence}", flush=True)


HOST = None


def host():
    if HOST:
        return HOST
    system = {"Linux": "linux", "Darwin": "macos", "Windows": "windows"}[platform.system()]
    return f"{system}-{'aarch64' if platform.machine().lower() in ('aarch64', 'arm64') else 'x86_64'}"


def fetch(work, path, digest):
    """A release asset, in a new directory of its own, with the content pinned."""
    into = tempfile.mkdtemp(dir=work)
    asset = os.path.join(into, path.rsplit("/", 1)[1])
    subprocess.run(["curl", "-fsSL", "--retry", "5", "--retry-all-errors", "-o", asset, GITHUB + path], check=True)
    with open(asset, "rb") as f:
        have = hashlib.sha256(f.read()).hexdigest()
    if have != digest:
        raise SystemExit(f"::error::{path}: sha256 {have}, pinned {digest}")
    return asset


def unpack(asset):
    into = tempfile.mkdtemp(dir=os.path.dirname(asset))
    if asset.endswith(".zip"):
        with zipfile.ZipFile(asset) as z:
            for info in z.infolist():
                out = z.extract(info, into)
                mode = (info.external_attr >> 16) & 0o777
                if mode:
                    os.chmod(out, mode)
    else:
        with tarfile.open(asset) as t:
            t.extractall(into, **({"filter": "data"} if hasattr(tarfile, "data_filter") else {}))
    return into


def released(work, version):
    """The okrun of an earlier release for this system, or None where it has none."""
    repository, digests = RUNNERS[version]
    system = host()
    if system not in digests:
        return None
    name = f"okrun-{version}-{system}"
    into = unpack(fetch(work, f"{repository}/releases/download/{version}/{name}.zip", digests[system]))
    with open(os.path.join(into, name, "mcpp-package.json"), encoding="utf-8") as f:
        return os.path.join(into, name, json.load(f)["launch"]["program"])


def run(args, env=None):
    """(status, standard output, standard error); the status is None where it did not end."""
    try:
        p = subprocess.run(args, env=env, stdin=subprocess.DEVNULL, capture_output=True, timeout=120)
    except subprocess.TimeoutExpired:
        return None, "", "did not end within two minutes"
    text = lambda b: b.decode("utf-8", "replace").replace("\r", "")
    return p.returncode, text(p.stdout), text(p.stderr)


def published(okrun, work):
    arch = host().split("-", 1)[1]
    home = tempfile.mkdtemp(dir=work)
    env = dict(os.environ, HOME=home, USERPROFILE=home, XLINGS_HOME=os.path.join(home, "xlings"),
               MCPP_HOME=os.path.join(home, "mcpp"))
    for openkal, path, digest, member, says in PUBLISHED:
        asset = fetch(work, path, digest)
        image = os.path.join(unpack(asset), *member.format(arch=arch).split("/")) if member else asset
        status, out, err = run([okrun, image, "--version"], env)
        name = path.rsplit("/", 1)[1]
        if status == 0 and says in out:
            print(f"  ok  openkal {openkal}: {name}")
        else:
            fail(f"openkal {openkal}: {name}: status {status}, {out!r} {err!r}")


def superseded(okrun, work, image):
    """The lines of the replaced names, here and under the reference runner."""
    def lines(runner):
        status, out, err = run([runner, image, tempfile.mkdtemp(dir=work)])
        said = dict(l.split(": ", 1) for l in out.splitlines() if l.startswith("kal_"))
        return status, said, out + err

    status, now, text = lines(okrun)
    print(text)
    if status != 0 or len(now) != 43 or "superseded: done" not in text:
        fail(f"superseded: status {status}, {len(now)} of 43 names")
    before = {}
    reference = released(work, REFERENCE)
    if reference:
        status, before, text = lines(reference)
        if status != 0 or len(before) != 43:
            fail(f"superseded under {REFERENCE}: status {status}, {len(before)} of 43 names\n{text}")
    for name, said in now.items():
        if said.startswith("failed"):
            fail(f"{name}: {said}")
        elif name.startswith("kal_channel_"):
            # openkal.channel: no reference binds it, so the image's own check is it.
            if said != "ok":
                fail(f"{name}: {said}")
        elif reference and name.endswith("_props") and re.fullmatch(r"0x[0-9a-f]+", said) and int(before.get(name, "0x0"), 16) & ~int(said, 16) == 0:
            continue    # what was claimed is claimed still; a later openkal gives a position its meaning
        elif reference and before.get(name) != said:
            fail(f"{name}: {said}; under okrun {REFERENCE}: {before.get(name)}")


def previous(okrun, work, examples):
    old = released(work, PREVIOUS)
    if not old:
        fail(f"no okrun {PREVIOUS} for {host()}")
        return
    for name in EXAMPLES:
        image = os.path.join(examples, name + ".oke")
        if not os.path.isfile(image):
            fail(f"{image} is not there")
            continue
        args = [image] + ([tempfile.mkdtemp(dir=work)] if name == "superseded" else [])
        status, out, err = run([old] + args)
        if status == 127 and not out and err.startswith("okrun:"):
            print(f"  ok  {name}: okrun {PREVIOUS} refuses it: {err.strip()}")
            continue
        here = run([okrun] + args)
        if (status, out) == here[:2] and status is not None:
            print(f"  ok  {name}: okrun {PREVIOUS} runs it as this one does")
        else:
            fail(f"{name}: okrun {PREVIOUS} status {status}, {out!r} {err!r}; this one {here!r}")
    for name in BUNDLES:
        okb = os.path.join(os.path.dirname(examples), name + ".okb")
        status, out, err = run([old, okb], dict(os.environ, OKRUN_PLACE="sealed"))
        if status == 0:
            print(f"  ok  {name}.okb: okrun {PREVIOUS} runs it")
        else:
            fail(f"{name}.okb: okrun {PREVIOUS} status {status}, {out!r} {err!r}")


def later(okrun, work, examples):
    """An image of a later openkal is refused, with the version its note states."""
    status, out, _ = run([okrun, "--version", "--format", "json"])
    if status != 0 or set(json.loads(out)) != {"okrun", "openkal", "format"}:
        fail(f"okrun --version --format json: status {status}, {out!r}")
        return
    has = json.loads(out)["openkal"]
    major, minor, _ = map(int, has.split("."))
    with open(os.path.join(examples, "newer.oke"), "rb") as f:
        data = f.read()
    head = struct.pack("<III", 8, 12, 6) + b"OPENKAL\0"
    at = data.index(head) + len(head)
    stated = os.path.join(tempfile.mkdtemp(dir=work), "stated.oke")
    with open(stated, "wb") as f:
        f.write(data[:at] + struct.pack("<III", major, minor + 1, 0) + data[at + 12:])
    for image, needs in ((os.path.join(examples, "newer.oke"), "needs a later openkal"),
                         (stated, f"needs openkal {major}.{minor + 1}")):
        status, out, err = run([okrun, image])
        wanted = [f"{needs} (kal_example_later); this okrun has {has}", "update it: xlings install okrun"]
        if status == 127 and not out and all(w in err for w in wanted):
            print(f"  ok  refused before any of it ran: {err.strip()}")
        else:
            fail(f"the image of a later openkal: status {status}, {out!r} {err!r}")


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--okrun", required=True)
    p.add_argument("--work", required=True)
    p.add_argument("--superseded")
    p.add_argument("--examples")
    p.add_argument("--host", help="the runner's system and architecture, where not this machine's")
    a = p.parse_args()
    global HOST
    HOST = a.host
    os.makedirs(a.work, exist_ok=True)
    work = os.path.abspath(a.work)
    okrun = os.path.abspath(a.okrun)

    published(okrun, work)
    if a.superseded:
        superseded(okrun, work, os.path.abspath(a.superseded))
    if a.examples:
        previous(okrun, work, os.path.abspath(a.examples))
        later(okrun, work, os.path.abspath(a.examples))
    if failures:
        sys.exit(f"{len(failures)} failure(s)")


if __name__ == "__main__":
    main()
