"""Summarize NoSplit schema 1 logs offline without printing arbitrary input."""
from datetime import datetime, timezone
from pathlib import Path
import sys

NAMES = ("workspace", "grid", "slide", "unpin")
STAGES = {"begin", "active", "skipped", "verify", "superseded",
          "unsupported-build", "unsupported-model", "activity"}
RESULTS = {"unchecked", "no-class", "bad-parent", "missing", "inherited", "wrong-type",
           "non-native", "ready", "changed", "installed", "restored", "unknown"}


def parse(line):
    fields = dict(pair.split("=", 1) for pair in line.decode("ascii").split())
    if fields["schema"] != "1" or fields["stage"] not in STAGES:
        raise ValueError("Unsupported format")
    row = {"stage": fields["stage"], "pid": int(fields["pid"]),
           "time": datetime.fromtimestamp(int(fields["epoch"]), timezone.utc)}
    if row["stage"] != "begin":
        statuses = [fields[key] for key in NAMES]
        mask = int(fields["last_owned"], 16)
        counts = [int(fields[key]) for key in
                  ("workspace_reads", "grid_checks", "slide_checks", "unpin_checks")]
        if (not set(statuses) <= RESULTS or not 0 <= mask <= 15 or
                any(n < 0 or n > 0xffffffff for n in counts)):
            raise ValueError("Invalid summary")
        row.update(status=statuses, mask=mask, counts=counts)
    return row


def summarize(paths):
    sessions = []
    malformed = 0
    for path in paths:
        with Path(path).open("rb") as source:
            blob = source.read(65537)
        if len(blob) > 65536:
            raise ValueError("Expected an original log file of at most 64 KiB.")
        for line in blob.splitlines():
            try:
                row = parse(line)
            except (ValueError, OverflowError, OSError, KeyError):
                malformed += 1
                continue
            if (not sessions or row["stage"] == "begin" or
                    sessions[-1][-1]["pid"] != row["pid"]):
                sessions.append([])
            sessions[-1].append(row)
    lines = [f"Launch groups {len(sessions)}. Unreadable lines {malformed}."]
    for rows in sessions:
        last = rows[-1]
        stages = [r["stage"] for r in rows if r["stage"] != "activity"]
        lines.append(f"{rows[0]['time'].isoformat()} to {last['time'].isoformat()} UTC  " +
                     (" > ".join(stages) if stages else "partial log"))
        if last["stage"] == "begin":
            lines.append("  Startup result missing. This alone cannot identify the cause.")
            continue
        if last["stage"].startswith("unsupported"):
            lines.append("  Device or build check declined activation.")
            continue
        if last["stage"] == "skipped":
            lines.append("  Activation skipped. " + ", ".join(
                f"{n} {s}" for n, s in zip(NAMES, last["status"]) if s != "ready"))
            continue
        if "superseded" in stages or last["mask"] != 15:
            lines.append("  Methods no longer owned at last check  " +
                         ", ".join(n for i, n in enumerate(NAMES) if not last["mask"] & (1 << i)))
        elif "verify" not in stages:
            lines.append("  No 30-second verification in these records.")
        lines.append("  Cumulative queries  " + ", ".join(
            f"{n} {c}" for n, c in zip(NAMES, last["counts"])))
    return "\n".join(lines)


if __name__ == "__main__":
    if not 2 <= len(sys.argv) <= 3:
        raise SystemExit("Usage: python3 diagnose.py [NoSplit.previous.log] NoSplit.log")
    try:
        print(summarize(sys.argv[1:]))
    except (OSError, ValueError) as exc:
        raise SystemExit(f"Unable to read logs. {exc}")
