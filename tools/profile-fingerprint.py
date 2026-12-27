"""Fingerprint the inputs that govern ESP-IDF target profile evidence."""

import hashlib
from pathlib import Path
import subprocess
import sys


def matching_builds(ordinary: Path, reference: Path) -> bool:
    """Compare resolved settings and compiler inputs independently of the build location."""
    def normalized(root: Path, name: str) -> bytes:
        return (root / name).read_bytes().replace(bytes(root), b"<build>")

    try:
        return all(normalized(ordinary, name) == normalized(reference, name) for name in (
            "config/sdkconfig.json", "compile_commands.json", "toolchain/cflags",
            "toolchain/cxxflags", "toolchain/ldflags",
        ))
    except FileNotFoundError:
        return False


def profile_fingerprint(project: Path, idf_version: str, profile_inputs: list[str]) -> str:
    inputs = {
        project / name
        for name in (
            "firmware/CMakeLists.txt",
            "firmware/dependencies.lock",
            "firmware/partitions.csv",
            "firmware/sdkconfig.defaults",
            "firmware/sdkconfig.ordinary.defaults",
            "tools/idf.sh",
            "tools/profile-fingerprint.py",
            *profile_inputs,
        )
    }
    for component in ("core", "shared", "services", "presentation", "drivers", "evaluators", "main", "profiles"):
        for path in (project / "firmware" / component).rglob("*"):
            if (
                path.name in {"CMakeLists.txt", "idf_component.yml"}
                or path.name.startswith("Kconfig")
                or path.name.endswith((".cmake", ".sdkconfig.defaults"))
            ) and path.is_file():
                inputs.add(path)

    manifest = hashlib.sha256(f"idf-version\n{idf_version}\nprofile-inputs\n".encode("utf-8"))
    for path in sorted(inputs):
        relative = path.relative_to(project).as_posix()
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        manifest.update(f"{relative} {digest}\n".encode("utf-8"))
    return manifest.hexdigest()


if __name__ == "__main__":
    if sys.argv[1:2] == ["--match"]:
        sys.exit(0 if matching_builds(Path(sys.argv[2]), Path(sys.argv[3])) else 1)
    root = Path(__file__).resolve().parents[1]
    version = subprocess.check_output([root / "tools/idf.sh", "--version"], text=True).strip()
    print(profile_fingerprint(root, version, sys.argv[1:]))
