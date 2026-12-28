#!/usr/bin/env python3
"""Package locally built Late Night FM editions. No staging or network access."""
import argparse
import hashlib
from pathlib import Path
import re
import zipfile

ROOT = Path(__file__).resolve().parents[1]
BUILD, DIST = ROOT / "build", ROOT / "dist"
VERSION = re.search(r'#define LATENIGHTFM_VERSION "([^"]+)"', (ROOT / "src/params.h").read_text())[1]
TARGETS = {"sp16": "SP-16", "mpc": "MPC-Sample", "mac": "macOS-universal", "win": "Windows-x64"}


def payload(target):
    if target == "mpc":
        return [(BUILD / "LateNightFM.clap", "Melodee/Plugins/hdslave/hdslave Late Night FM.clap")]
    items = []
    for fmt in ("clap", "vst3"):
        name = "LateNightFM." + fmt
        base = BUILD / target / fmt
        item = base / name
        binary = item
        if target == "mac":
            binary = item / "Contents/MacOS/LateNightFM"
            if not (item / "Contents/_CodeSignature/CodeResources").is_file():
                raise ValueError(f"Sign the macOS bundle before packaging {item}")
        elif fmt == "vst3":
            binary = item / "Contents/x86_64-win/LateNightFM.vst3"
        if not binary.is_file():
            raise FileNotFoundError(binary)
        for f in sorted(item.rglob("*")) if item.is_dir() else [item]:
            if f.is_file() and not f.name.startswith("."):
                items.append((f, f.relative_to(base).as_posix()))
    return items


def sp16_files():
    """The DriftOS launcher installs just the instrument. Notices stay in the ZIP."""
    binary = BUILD / "LateNightFM-sp16.clap"
    if not binary.is_file() or binary.is_symlink():
        raise ValueError(f"Expected regular file {binary}")
    notices = [(ROOT / "LICENSE.txt").read_bytes()]
    for name in ("MIT-clap", "MIT-sixteen", "MIT-melodee-screen", "OFL-departure-mono",
                 "OFL-inter", "GCC-runtime-exception", "GPL-3.0"):
        path = ROOT / "licenses" / (name + ".txt")
        notices.extend([path.name.encode(), path.read_bytes()])
    files = {"LateNightFM.clap": binary.read_bytes(),
             "LICENSES.txt": b"\n\n".join(notices)}
    manifest = ["type=plugin", "name=Late Night FM", f"version={VERSION}"]
    for name, data in sorted(files.items()):
        manifest.append(f"file {hashlib.sha256(data).hexdigest()} {len(data)} {name}")
    files["package.txt"] = ("\n".join(manifest) + "\nend\n").encode()
    return files


def desktop_or_mpc_files(target):
    items = payload(target)
    for f in [ROOT / "README.md", ROOT / "LICENSE.txt", ROOT / "THIRD_PARTY.md",
              ROOT / "docs/performance.md", *sorted((ROOT / "docs").glob("*.webp")), *sorted((ROOT / "licenses").rglob("*.txt"))]:
        if "windows" in f.parts and target != "win":
            continue
        items.append((f, "LateNightFM/" + f.relative_to(ROOT).as_posix()))
    return items


def package(target):
    extra = sp16_files() if target == "sp16" else {}
    items = [] if target == "sp16" else desktop_or_mpc_files(target)
    path = DIST / f"LateNightFM-{VERSION}-{TARGETS[target]}.zip"
    tmp = path.with_suffix(".partial")
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in extra.items():
            entry = zipfile.ZipInfo(name)
            entry.create_system = 3
            entry.external_attr = (0o100755 if name.endswith(".clap") else 0o100644) << 16
            z.writestr(entry, data, zipfile.ZIP_DEFLATED, compresslevel=9)
        for source, name in items:
            if not source.is_file() or source.is_symlink():
                raise ValueError(f"Expected regular file {source}")
            z.write(source, name)
    with zipfile.ZipFile(tmp) as z:
        if z.testzip() or len(z.namelist()) != len(set(z.namelist())):
            raise ValueError(f"Invalid archive {tmp}")
        for name, data in extra.items():
            if z.read(name) != data:
                raise ValueError(f"Archive mismatch for {name}")
        for source, name in items:
            if z.read(name) != source.read_bytes():
                raise ValueError(f"Archive mismatch for {name}")
    tmp.replace(path)
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    return f"{digest}  {path.name}\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=TARGETS, help="omit to package all four platforms")
    args = parser.parse_args()
    DIST.mkdir(exist_ok=True)
    lines = "".join(package(t) for t in ([args.target] if args.target else TARGETS))
    if not args.target:
        (DIST / "SHA256SUMS.txt").write_text(lines)
    print(lines, end="")


if __name__ == "__main__":
    main()
