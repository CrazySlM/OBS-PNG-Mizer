#!/usr/bin/env python3
"""Build a single-folder Windows plugin ZIP without source code."""
import argparse
import hashlib
import pathlib
import struct
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
PLUGIN = "obs-png-mizer"
LEGACY_DLL = f"obs-plugins/64bit/{PLUGIN}.dll"
LEGACY_DATA = f"data/obs-plugins/{PLUGIN}/"
DLL = f"{PLUGIN}/{PLUGIN}.dll"
DATA = f"{PLUGIN}/data/"
READ_ME = "README - ПРОЧИТАЙ МЕНЯ.txt"


def verify_dll(data):
    assert data[:2] == b"MZ", "Missing PE header"
    offset = struct.unpack_from("<I", data, 60)[0]
    assert data[offset:offset+4] == b"PE\0\0", "Not a PE executable"
    assert struct.unpack_from("<H", data, offset+4)[0] == 0x8664, "Not x64"


def package(legacy, output):
    dll = legacy.pop(LEGACY_DLL)
    verify_dll(dll)
    files = {DLL: dll}
    for path, content in legacy.items():
        if path.startswith(LEGACY_DATA):
            name = path.removeprefix(LEGACY_DATA)
            if name and not any(part in {"", ".", ".."} for part in name.split("/")) and "\\" not in name:
                files[DATA + name] = content
    assert DATA + "LICENSE" in files, "Missing license"
    assert DATA + "AUTHORS.md" in files, "Missing authors"
    # BOM + CRLF for Windows Notepad, including old versions.
    instructions = (ROOT / "docs/README-RELEASE.txt").read_text(encoding="utf-8")
    files[READ_ME] = instructions.replace("\n", "\r\n").encode("utf-8-sig")
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for path, content in sorted(files.items()):
            info = zipfile.ZipInfo(path)
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, content, compresslevel=9)
    result = verify(output)
    assert result == hashlib.sha256(dll).hexdigest(), "DLL changed during packaging"


def verify(output):
    with zipfile.ZipFile(output) as archive:
        assert archive.testzip() is None, "Damaged ZIP"
        names = archive.namelist()
        assert len(names) == len(set(names)), "Duplicate paths"
        assert set(n.split("/")[0] for n in names) == {PLUGIN, READ_ME}
        assert all(n in {DLL, READ_ME} or n.startswith(DATA) for n in names)
        assert not any(n.lower().endswith((".zip", ".cpp", ".hpp")) for n in names)
        assert DATA + "LICENSE" in names and DATA + "AUTHORS.md" in names
        verify_dll(archive.read(DLL))
        assert archive.read(READ_ME).startswith(b"\xef\xbb\xbf"), "README not UTF-8 BOM"
        digest = hashlib.sha256(archive.read(DLL)).hexdigest()
        print(f"DLL SHA256: {digest}; {len(names)} files in {output}")
        return digest


def read_source(source, output):
    with zipfile.ZipFile(source) as archive:
        assert archive.testzip() is None
        files = {x.filename: archive.read(x) for x in archive.infolist() if not x.is_dir()}
        assert "source.zip" in files, "Missing original corresponding source"
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_bytes(files.pop("source.zip"))
    with zipfile.ZipFile(output) as source_zip:
        assert source_zip.testzip() is None
        assert {"LICENSE", "CMakeLists.txt", "src/plugin.cpp"} <= set(source_zip.namelist())
    return files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    pack = commands.add_parser("pack")
    pack.add_argument("install", type=pathlib.Path)
    pack.add_argument("output", type=pathlib.Path)
    repack = commands.add_parser("repack")
    repack.add_argument("original", type=pathlib.Path)
    repack.add_argument("output", type=pathlib.Path)
    repack.add_argument("source_output", type=pathlib.Path)
    check = commands.add_parser("verify")
    check.add_argument("package", type=pathlib.Path)
    args = parser.parse_args()
    if args.command == "pack":
        paths = {p.relative_to(args.install).as_posix(): p.read_bytes()
                 for p in args.install.rglob("*") if p.is_file()}
        package(paths, args.output)
    elif args.command == "repack":
        package(read_source(args.original, args.source_output), args.output)
    else:
        verify(args.package)


if __name__ == "__main__":
    main()
