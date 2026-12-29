"""Check the live formatter and synthetic schema 1 and 2 regression cases."""
from pathlib import Path
import subprocess
import tempfile
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import diagnose

legacy = (b"v=0.1.0 schema=1 epoch=1700000000 pid=123 stage=skipped "
          b"workspace=ready grid=ready slide=non-native unpin=ready last_owned=0x0 "
          b"workspace_reads=0 grid_checks=0 slide_checks=0 unpin_checks=0\n")
partial = (b"v=0.2.0 schema=2 epoch=1700000010 pid=123 stage=partial "
           b"workspace=installed grid=installed slide=non-native unpin=installed home=installed "
           b"slide_origin=other enabled=0x1b last_owned=0x1b "
           b"workspace_reads=8 grid_checks=2 slide_checks=0 unpin_checks=5 "
           b"home_created=3 home_hidden=2\n")
verified = partial.replace(b"partial", b"verify")
data = subprocess.check_output(["build/simulation", "0"]).splitlines(keepends=True)
assert len(data) == 5
with tempfile.TemporaryDirectory() as folder:
    a, b = (Path(folder) / name for name in ("previous", "current"))

    def summary_for(*lines):
        b.write_bytes(b"".join(lines))
        return diagnose.summarize([b])

    # Rotation mid-launch, one damaged line, then an incomplete launch.
    a.write_bytes(b"".join(data[:2]))
    b.write_bytes(b"".join(data[2:]) + b"private-bad-line\n" + data[0])
    summary = diagnose.summarize([a, b])
    assert "Launch groups 2" in summary and "Unreadable lines 1" in summary
    assert "begin > active > verify" in summary and "unpin 1001" in summary
    assert "Startup result missing" in summary and "private" not in summary
    assert "factory calls 1, hide requests 1" in summary

    # The simulation's GAX case leaves Apple's Slide Over method alone.
    gax = subprocess.check_output(["build/simulation", "16"])
    s = summary_for(gax)
    assert "begin > partial > verify" in s and "Unreadable lines 0" in s
    assert "guided-access" in s and "slide 0, unpin 1001" in s
    assert "Essential methods present" in s and "no longer owned" not in s

    # The original all-or-nothing startup, and a later ownership loss on 0.1.0.
    assert "Activation skipped. slide non-native" in summary_for(legacy)
    assert "grid restored" in summary_for(legacy.replace(b"grid=ready", b"grid=restored"))
    late = (legacy.replace(b"skipped", b"superseded").replace(b"ready", b"installed")
            .replace(b"non-native", b"installed").replace(b"0x0", b"0xb"))
    assert "last check  slide" in summary_for(late)

    # The same rejected Slide Over method leaves all essential methods available.
    # The first record of the new version may have rotated away, even with PID reuse.
    s = summary_for(legacy, partial, verified)
    assert "Launch groups 2. Unreadable lines 0." in s and "partial > verify" in s
    assert "Essential methods present" in s and "Disabled at startup  slide non-native" in s
    assert "factory calls 3, hide requests 2" in s and "no longer owned" not in s
    assert "No 30-second verification" in summary_for(partial)
    for origin in (b"guided-access", b"springboard", b"unknown", b"other", b"unchecked"):
        assert origin.decode() in summary_for(verified.replace(b"origin=other", b"origin=" + origin))
    full = (verified.replace(b"non-native", b"installed").replace(b"other", b"springboard")
            .replace(b"0x1b", b"0x1f"))
    assert "springboard" in summary_for(full) and "Disabled" not in summary_for(full)
    core = (verified.replace(b"home=installed", b"home=missing").replace(b"0x1b", b"0xb")
            .replace(b"home_created=3 home_hidden=2", b"home_created=0 home_hidden=0"))
    s = summary_for(core)
    assert "Essential methods present" in s and "slide non-native, home missing" in s
    assert "no longer owned" not in s

    # A physically installed pass-through is neither a policy nor a lost method.
    inert = (verified.replace(b"non-native", b"inert")
             .replace(b"last_owned=0x1b", b"last_owned=0x1f"))
    s = summary_for(inert)
    assert "Installed but inactive  slide" in s and "no longer owned" not in s
    lost = inert.replace(b"verify", b"superseded")
    s = summary_for(lost.replace(b"last_owned=0x1f", b"last_owned=0x1d"))
    assert "Essential methods unavailable at last check  grid" in s
    assert "Methods no longer owned at last check  grid\n" in s
    s = summary_for(lost.replace(b"last_owned=0x1f", b"last_owned=0xf"))
    assert "Essential methods present" in s and "no longer owned at last check  home" in s
    skipped = (partial.replace(b"partial", b"skipped").replace(b"installed", b"inert")
               .replace(b"enabled=0x1b", b"enabled=0x0"))
    s = summary_for(skipped)
    assert "Activation skipped" in s and "Installed but inactive" in s
    assert "No 30-second verification" not in s

    # Reject malformed diagnostics without repeating untrusted values.
    damaged = [
        partial.replace(b"origin=other", b"origin=private"),
        partial.replace(b"home=installed", b"home=restored"),
        partial.replace(b"home_created=3", b"home_created=-1"),
        partial.replace(b"home_hidden=2", b"home_hidden=4294967296"),
        partial.replace(b"enabled=0x1b", b"enabled=0x1f"),
        partial.replace(b"enabled=0x1b", b"enabled=0x20"),
        partial.replace(b"last_owned=0x1b", b"last_owned=0x20"),
        verified.replace(b"last_owned=0x1b", b"last_owned=0x1"),
        verified.replace(b"verify", b"superseded"),
        partial[:80] + verified,
        legacy.replace(b"skipped", b"partial"),
    ]
    assert summary_for(*damaged) == f"Launch groups 0. Unreadable lines {len(damaged)}."
    b.write_bytes(b"z"*65537)
    try:
        diagnose.summarize([b])
    except ValueError:
        pass
    else:
        raise AssertionError("oversized input accepted")
print("PASS both log schemas, partial activation, ownership, rotation and damaged records")
