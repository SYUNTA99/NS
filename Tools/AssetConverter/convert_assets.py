import argparse
from pathlib import Path
import subprocess
import sys


def is_gltf(path: Path) -> bool:
    return path.suffix.lower() in {".glb", ".gltf"} and path.is_file()


def main() -> int:
    parser = argparse.ArgumentParser(description="Convert glTF assets to .mesh and .anim files.")
    parser.add_argument("converter", type=Path, help="path to the built AssetConverter executable")
    parser.add_argument("input", type=Path, help="glTF file or asset directory")
    parser.add_argument("output", type=Path, nargs="?", help="output file base or directory")
    args = parser.parse_args()

    converter = args.converter.resolve()
    source = args.input.resolve()
    output = args.output.resolve() if args.output is not None else source
    if not converter.is_file():
        parser.error(f"converter does not exist: {converter}")

    if source.is_dir():
        jobs = [(path, output / path.relative_to(source)) for path in sorted(source.rglob("*")) if is_gltf(path)]
    elif is_gltf(source):
        jobs = [(source, output)]
    else:
        parser.error(f"input is not a glTF file or asset directory: {source}")

    if not jobs:
        print(f"No glTF files found: {source}", file=sys.stderr)
        return 1

    failed = 0
    for path, destination in jobs:
        try:
            result = subprocess.run([converter, path, destination], check=False)
        except OSError as error:
            print(f"Could not start converter: {error}", file=sys.stderr)
            return 1
        failed += result.returncode != 0

    print(f"Converted {len(jobs) - failed} of {len(jobs)} glTF files.")
    return int(failed != 0)


if __name__ == "__main__":
    sys.exit(main())
