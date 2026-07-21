#!/usr/bin/env python3

from __future__ import annotations

import argparse
import os
import subprocess
import sys
import tempfile
from pathlib import Path


REPO = Path(__file__).resolve().parents[1]
DEFAULT_SCENARIOS = (
    'sml.expert-opening-spawns',
    'sml.game-over',
    'sml.pipe-room',
    'sml.vehicle-marine-pop',
    'sml.vehicle-sky-pop',
    'sml.world-1-2-completion-route',
)
CONFIGURATIONS = (
    (1920, 1080, '1'),
    (3440, 1440, '0.125'),
    (3840, 2160, '8'),
)


def run_trace(executable: Path, scenario, rom: Path, output: Path,
              environment: dict[str, str]) -> None:
    command = [
        str(executable), str(rom), str(scenario.native.input.path),
        str(scenario.frames), str(output),
    ]
    if scenario.native.setup is not None:
        command.append(str(scenario.native.setup))
    subprocess.run(command, check=True, env=environment, capture_output=True, text=True)


def main() -> int:
    parser = argparse.ArgumentParser(
        description='Compare direct and virtual-controller Expanded scenario traces.'
    )
    parser.add_argument('ids', nargs='*', default=DEFAULT_SCENARIOS)
    parser.add_argument('--rom', type=Path,
                        default=REPO / 'roms/Super Mario Land (World) (Rev A).gb')
    parser.add_argument('--build-dir', type=Path, default=REPO / 'build-debug')
    parser.add_argument('--evidence-root', type=Path,
                        default=REPO.parent / 'native-gb-super-mario-land-re')
    arguments = parser.parse_args()

    gbre_tools = arguments.evidence_root.parent / 'GBRE/tools'
    sys.path.insert(0, str(gbre_tools))
    from scenario_model import discover_scenarios  # noqa: PLC0415

    available = {
        scenario.id: scenario
        for scenario in discover_scenarios(arguments.evidence_root / 'scenarios')
    }
    missing = sorted(set(arguments.ids) - available.keys())
    if missing:
        parser.error(f'unknown scenario IDs: {missing}')

    direct = arguments.build_dir / 'sml-modern-scenario-trace'
    controller = arguments.build_dir / 'sml-modern-controller-scenario-trace'
    subprocess.run([
        'cmake', '--build', str(arguments.build_dir), '--parallel', '--target',
        'sml-modern-scenario-trace', 'sml-modern-controller-scenario-trace',
    ], check=True)

    for width, height, zoom in CONFIGURATIONS:
        environment = os.environ.copy()
        environment.update({
            'SDL_VIDEODRIVER': 'dummy',
            'SDL_AUDIODRIVER': 'dummy',
            'SML_MODERN_SCENARIO_WORLD': 'expanded',
            'SML_MODERN_SCENARIO_WIDTH': str(width),
            'SML_MODERN_SCENARIO_HEIGHT': str(height),
            'SML_MODERN_SCENARIO_ZOOM': zoom,
        })
        for identifier in arguments.ids:
            scenario = available[identifier]
            with tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                direct_output = root / 'direct.jsonl'
                controller_output = root / 'controller.jsonl'
                run_trace(direct, scenario, arguments.rom, direct_output, environment)
                run_trace(controller, scenario, arguments.rom, controller_output, environment)
                if direct_output.read_bytes() != controller_output.read_bytes():
                    print(f'MISMATCH: {identifier} at {width}x{height}, zoom {zoom}')
                    return 1
            print(f'MATCH: {identifier} at {width}x{height}, zoom {zoom}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
