"""Use the simulation's real formatted lines, including rotation mid-launch."""
from pathlib import Path
import subprocess
import tempfile
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import diagnose

data = subprocess.check_output(["build/simulation", "0"]).splitlines(keepends=True)
assert len(data) == 5
with tempfile.TemporaryDirectory() as folder:
    a, b = (Path(folder) / name for name in ("previous", "current"))
    a.write_bytes(b"".join(data[:3]))
    b.write_bytes(b"".join(data[3:]) + b"private-bad-line\n" + data[0])
    summary = diagnose.summarize([a, b])
    assert "Launch groups 2" in summary and "Unreadable lines 1" in summary
    assert "begin > active > verify" in summary and "unpin 1001" in summary
    assert "Startup result missing" in summary and "private" not in summary
    b.write_bytes(data[-1].replace(b"verify", b"superseded").replace(b"0xf", b"0xb"))
    assert "last check  slide" in diagnose.summarize([b])
    b.write_bytes(data[1].replace(b"active", b"skipped").replace(b"grid=installed", b"grid=non-native"))
    assert "grid non-native" in diagnose.summarize([b])
    b.write_bytes(b"z"*65537)
    try:
        diagnose.summarize([b])
    except ValueError:
        pass
    else:
        raise AssertionError("oversized input accepted")
print("PASS diagnostic summaries, rotation, damaged records, conflict detection")
