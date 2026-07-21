#!/usr/bin/env python3

from __future__ import annotations

import argparse
import importlib.util
import json
import subprocess
import sys
import tempfile
from pathlib import Path


REPO = Path(__file__).resolve().parents[1]


def load_comparator(evidence_root: Path):
    path = evidence_root / 'scripts/compare-sml-audio.py'
    spec = importlib.util.spec_from_file_location('sml_reference_audio', path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f'could not load audio comparator: {path}')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def capture_modern(executable: Path, rom: Path, music: int, ticks: int) -> list[dict]:
    with tempfile.TemporaryDirectory() as temporary:
        output = Path(temporary) / 'modern.jsonl'
        subprocess.run([
            str(executable), '--rom', str(rom), '--output', str(output),
            '--music', str(music), '--ticks', str(ticks),
        ], check=True)
        return [
            record for record in map(json.loads, output.read_text().splitlines())
            if record.get('kind') == 'tick'
        ]


def main() -> int:
    parser = argparse.ArgumentParser(
        description='Compare every clean SML music program with the cartridge.'
    )
    parser.add_argument(
        'rom', nargs='?', type=Path,
        default=REPO / 'roms/Super Mario Land (World) (Rev A).gb',
    )
    parser.add_argument('--build-dir', type=Path, default=REPO / 'build-debug')
    parser.add_argument('--evidence-root', type=Path,
                        default=REPO.parent / 'native-gb-super-mario-land-re')
    parser.add_argument('--music', type=int, choices=range(1, 20), action='append')
    parser.add_argument('--frames', type=int, default=700)
    parser.add_argument('--ticks', type=int, default=1_024)
    arguments = parser.parse_args()

    subprocess.run([
        'cmake', '--build', str(arguments.build_dir),
        '--target', 'sml-modern-audio-trace', '--parallel',
    ], check=True)
    executable = arguments.build_dir / 'sml-modern-audio-trace'
    comparator = load_comparator(arguments.evidence_root)
    comparator.capture_native = (
        lambda rom, music, ticks: capture_modern(executable, rom, music, ticks)
    )

    forwarded = [str(arguments.rom), '--frames', str(arguments.frames),
                 '--ticks', str(arguments.ticks)]
    for music in arguments.music or []:
        forwarded.extend(('--music', str(music)))
    old_arguments = sys.argv
    try:
        sys.argv = [str(arguments.evidence_root / 'scripts/compare-sml-audio.py'), *forwarded]
        return comparator.main()
    finally:
        sys.argv = old_arguments


if __name__ == '__main__':
    raise SystemExit(main())
