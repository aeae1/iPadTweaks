"""Summarize NoSplit schema 1 and 2 logs offline without printing arbitrary input."""
from datetime import datetime, timezone
from pathlib import Path
import sys

QUERIES = ("workspace", "grid", "slide", "unpin")
NAMES = QUERIES + ("home",)
ESSENTIAL = 1 | 2 | 8  # workspace, grid and unpin
COUNT_FIELDS = ("workspace_reads", "grid_checks", "slide_checks", "unpin_checks")
ORIGINS = {"springboard", "guided-access", "unknown", "other", "unchecked"}
STAGES = {"begin", "active", "skipped", "verify", "superseded",
          "unsupported-build", "unsupported-model", "activity"}
RESULTS = {"unchecked", "no-class", "bad-parent", "missing", "inherited", "wrong-type",
           "non-native", "ready", "changed", "installed", "unknown"}


def parse(line):
    pairs = line.decode("ascii").split()
    fields = dict(pair.split("=", 1) for pair in pairs)
    if len(fields) != len(pairs):
        raise ValueError("Repeated log field")
    schema = fields["schema"]
    stage = fields["stage"]
    valid_stages = STAGES | {"partial"} if schema == "2" else STAGES
    if schema not in ("1", "2") or stage not in valid_stages:
        raise ValueError("Unsupported format")
    row = {"schema": schema, "stage": stage, "pid": int(fields["pid"]),
           "time": datetime.fromtimestamp(int(fields["epoch"]), timezone.utc)}
    if stage == "begin":
        return row
    names = NAMES if schema == "2" else QUERIES
    valid_results = RESULTS | ({"inert"} if schema == "2" else {"restored"})
    count_fields = COUNT_FIELDS + (("home_created", "home_hidden") if schema == "2" else ())
    statuses = [fields[key] for key in names]
    mask = int(fields["last_owned"], 16)
    counts = [int(fields[key]) for key in count_fields]
    if (not set(statuses) <= valid_results or not 0 <= mask < (1 << len(names)) or
            any(n < 0 or n > 0xffffffff for n in counts)):
        raise ValueError("Invalid summary")
    row.update(status=statuses, mask=mask, counts=counts)
    if schema == "2":
        enabled = int(fields["enabled"], 16)
        origin = fields["slide_origin"]
        if (origin not in ORIGINS or not 0 <= enabled <= 31 or
                (stage == "active" and enabled != 31) or
                (stage == "partial" and not 0 < enabled < 31) or
                (stage == "verify" and (not enabled or enabled & ~mask)) or
                (stage == "superseded" and not enabled & ~mask) or
                (stage == "skipped" and enabled != 0)):
            raise ValueError("Invalid activation")
        row.update(enabled=enabled, origin=origin)
    return row


def methods(bits):
    return ", ".join(name for i, name in enumerate(NAMES) if bits & (1 << i))


def activation(row):
    # A pass-through can remain installed after a race without being enabled.
    enabled = row["enabled"]
    missing = ESSENTIAL & ~(enabled & row["mask"])
    if not enabled:
        lines = ["  Activation skipped."]
    elif missing:
        lines = ["  Essential methods unavailable at last check  " + methods(missing)]
    else:
        lines = ["  Essential methods present at last check  " + methods(ESSENTIAL)]
    if enabled != 31:
        lines.append("  Disabled at startup  " + ", ".join(
            f"{name} {row['status'][i]}" for i, name in enumerate(NAMES) if not enabled & (1 << i)))
    inactive = row["mask"] & ~enabled
    if inactive:
        lines.append("  Installed but inactive  " + methods(inactive))
    lines.append("  Slide Over method origin  " + row["origin"])
    return lines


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
                    sessions[-1][-1]["schema"] != row["schema"] or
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
        if last["schema"] == "2":
            lines.extend(activation(last))
            enabled = last["enabled"]
            if not enabled:
                continue
        elif last["stage"] == "skipped":
            lines.append("  Activation skipped. " + ", ".join(
                f"{n} {s}" for n, s in zip(QUERIES, last["status"]) if s != "ready"))
            continue
        else:
            enabled = 15
        lost = enabled & ~last["mask"]
        if lost:
            lines.append("  Methods no longer owned at last check  " + methods(lost))
        elif "verify" not in stages:
            lines.append("  No 30-second verification in these records.")
        lines.append("  Cumulative queries  " + ", ".join(
            f"{n} {c}" for n, c in zip(QUERIES, last["counts"])))
        if last["schema"] == "2":
            created, hidden = last["counts"][4:]
            lines.append(f"  Home indicator  factory calls {created}, hide requests {hidden}")
    return "\n".join(lines)


if __name__ == "__main__":
    if not 2 <= len(sys.argv) <= 3:
        raise SystemExit("Usage: python3 diagnose.py [NoSplit.previous.log] NoSplit.log")
    try:
        print(summarize(sys.argv[1:]))
    except (OSError, ValueError) as exc:
        raise SystemExit(f"Unable to read logs. {exc}")
