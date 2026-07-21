#!/usr/bin/env python3

import argparse
import subprocess
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
MEDIA_SUFFIXES = {
    ".gb", ".gbc", ".gba", ".sav", ".ss0", ".ss1", ".ss2", ".png", ".gif",
    ".jpg", ".jpeg", ".webp", ".bmp", ".wav", ".flac", ".ogg", ".mp3", ".wasm",
}
EXPRESSIVE_MARKERS = (
    b"thank you mario.",
    b"oh! daisy",
    b"-your quest is over-",
    b"g.yokoi",
    b"s.okada",
    b"m.yamamoto",
    b"special thanks to:",
)
PRIVATE_RUNTIME_MARKERS = (
    b"native-gb-super-mario-land-re",
    b"GBRE Scenario",
    b"gbre_live",
    b"mGBA",
)


def git_lines(*arguments):
    result = subprocess.run(
        ["git", "-C", str(ROOT), *arguments], check=True, capture_output=True, text=True
    )
    return result.stdout.splitlines()


def has_git_history():
    result = subprocess.run(
        ["git", "-C", str(ROOT), "rev-parse", "--is-inside-work-tree"],
        check=False, capture_output=True, text=True,
    )
    return result.returncode == 0 and result.stdout.strip() == "true"


def fail(message):
    raise SystemExit(message)


SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".h", ".hh", ".hpp"}


def publication_files():
    if has_git_history():
        return git_lines("ls-files", "--cached", "--others", "--exclude-standard")

    # Release archives have no .git directory. Every regular file in the
    # extracted tree is publication input, so audit that tree directly.
    return [
        path.relative_to(ROOT).as_posix()
        for path in ROOT.rglob("*")
        if path.is_file()
    ]


def source_blob_names(names):
    return [
        name for name in names
        if (name.startswith("src/") or name.startswith("tests/"))
        and Path(name).suffix.lower() in SOURCE_SUFFIXES
    ]


def reject_markers(data, path):
    lowered = data.lower()
    for marker in EXPRESSIVE_MARKERS:
        if marker.lower() in lowered:
            fail(f"cartridge-authored presentation text remains in {path}: {marker.decode()}")


def audit_current_tree():
    files = publication_files()
    forbidden = [name for name in files if Path(name).suffix.lower() in MEDIA_SUFFIXES]
    if forbidden:
        fail(f"publication tree contains cartridge, generated runtime, or media: {forbidden[0]}")

    for name in source_blob_names(files):
        path = ROOT / name
        if path.is_file():
            reject_markers(path.read_bytes(), name)


def audit_history():
    # An exported source archive has no reachable history to inspect. The
    # clean-checkout gate audits the source repository before creating it.
    if not has_git_history():
        return

    historical = git_lines("rev-list", "--objects", "--all")
    source_objects = {}
    for record in historical:
        fields = record.split(" ", 1)
        if len(fields) == 2 and Path(fields[1]).suffix.lower() in MEDIA_SUFFIXES:
            fail(f"cartridge or extracted media remains in Git history: {fields[1]}")
        if len(fields) == 2 and fields[1] in source_blob_names([fields[1]]):
            source_objects.setdefault(fields[0], fields[1])

    for object_id, name in source_objects.items():
        result = subprocess.run(
            ["git", "-C", str(ROOT), "cat-file", "blob", object_id],
            check=True, capture_output=True,
        )
        reject_markers(result.stdout, f"Git history ({name}, blob {object_id[:12]})")


def cartridge_windows(rom, size=32):
    return {
        rom[offset : offset + size]: offset
        for offset in range(0, len(rom) - size + 1)
        if len(set(rom[offset : offset + size])) >= 8
    }


def audit_artifact(path, rom):
    data = path.read_bytes()
    lowered = data.lower()
    for marker in (*EXPRESSIVE_MARKERS, *PRIVATE_RUNTIME_MARKERS):
        if marker.lower() in lowered:
            fail(f"{path} contains a private or cartridge-authored marker: {marker.decode()}")

    if rom is None:
        return
    windows = cartridge_windows(rom)
    for offset in range(0, len(data) - 31):
        candidate = data[offset : offset + 32]
        cartridge_offset = windows.get(candidate)
        if cartridge_offset is not None:
            fail(
                f"{path} contains 32 consecutive cartridge bytes from "
                f"ROM offset 0x{cartridge_offset:04x}"
            )


def main():
    parser = argparse.ArgumentParser(description="Audit the public SML Modern distribution boundary")
    parser.add_argument("--artifact", action="append", type=Path, default=[])
    parser.add_argument("--rom", type=Path)
    parser.add_argument(
        "--current-only", action="store_true",
        help="audit the publication snapshot without examining pre-rewrite Git history",
    )
    arguments = parser.parse_args()

    audit_current_tree()
    if not arguments.current_only:
        audit_history()
    rom = arguments.rom.read_bytes() if arguments.rom else None
    for artifact in arguments.artifact:
        if not artifact.is_file():
            fail(f"distribution artifact does not exist: {artifact}")
        audit_artifact(artifact, rom)
    print("SML Modern distribution boundary audit passed")


if __name__ == "__main__":
    main()
