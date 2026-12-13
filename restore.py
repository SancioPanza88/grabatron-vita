"""Extract the game data from the private 0.1 release for a local build."""
import hashlib
from pathlib import Path
import shutil
import sys
import zipfile


def restore(vpk):
    expected = "eb598ead691dd1834c97f7b23c98d0fc6a10f0c816b8c0c28a9787b758e6d0a2"
    if hashlib.sha256(vpk.read_bytes()).hexdigest() != expected:
        raise SystemExit("Checksum mismatch. Use the original Grabatron Vita 0.1 VPK.")
    root = Path(__file__).resolve().parent / "ready"
    if root.exists():
        raise SystemExit("The ready directory already exists. Use a clean checkout.")
    with zipfile.ZipFile(vpk) as archive:
        for info in archive.infolist():
            if info.is_dir() or not info.filename.startswith("game/"):
                continue
            target = root / Path(info.filename).relative_to("game")
            target.parent.mkdir(parents=True, exist_ok=True)
            with archive.open(info) as src, target.open("xb") as dest:
                shutil.copyfileobj(src, dest)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python3 restore.py /path/to/Grabatron-Vita-0.1.vpk")
    restore(Path(sys.argv[1]))
