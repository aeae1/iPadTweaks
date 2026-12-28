# NoSplit 0.1.0

**Experimental. No physical iPad test yet.** NoSplit asks SpringBoard to keep apps full screen. Its scope includes Split View, Slide Over, pairing cards in the app switcher, the three-dot menu and dragging the top center of an app. It applies across apps, including an unmodified copy of Reynard.

[Download NoSplit-0.1.0.deb](https://github.com/aeae1/iPadTweaks/raw/refs/heads/main/packages/NoSplit-0.1.0.deb) · [Technical findings](FINDINGS.md) · [Checksums](../packages/SHA256SUMS) · [Build and tests](../BUILD.md)

| Requirement | Supported target |
| --- | --- |
| iPad | 11-inch iPad Pro, 3rd generation, M1, identifiers iPad13,4 through iPad13,7 |
| Software | iPadOS 15.2 build 19C56 with rootless SpringBoard tweak injection |
| Existing tweaks | Replaces No Multitasking Dots. ReynardDefault Lite can stay installed. |

Other models and builds are skipped at runtime. The package manager can check the OS version but cannot enforce this model list. A skipped launch can still write a short diagnostic record. TrollStore alone cannot load a SpringBoard tweak.

## Before installing

1. Save open documents and important tabs. Close extra Split View and Slide Over windows, including any hidden off the edge. Check the app switcher. NoSplit deliberately leaves existing spaces alone and can make them harder to separate. If the older dots tweak interferes with closing a pair, remove it and respring first.
2. Have a working route back into Sileo with tweak injection disabled. Keep [No Multitasking Dots 1.0.2](https://github.com/aeae1/iPadTweaks/raw/refs/heads/main/packages/NoMultitaskingDots-1.0.2.deb) available if you want to switch back.
3. Remove No Multitasking Dots or its old PermaFlex preset, then respring. Check that the iPad is stable. Leave ReynardDefault Lite in place. Avoid other multitasking or window management tweaks for this test.
4. Open the NoSplit deb in Sileo. Check for unrelated removals and cancel if any appear. Install, respring, unlock and wait 30 seconds. NoSplit has no Settings pane. No changes to Reynard, Choicy, browser data, OS feature flags or saved preferences are needed.

## First test

Use disposable tabs and documents. Test in landscape, then portrait. Stop and remove NoSplit if opening an app, switching apps or unlocking becomes unreliable.

| Try | Expected result |
| --- | --- |
| Open two ordinary apps in succession. Tap and drag at the top center of each. | No dots, menu or app movement. |
| Drag a Dock icon to either edge. Try to pull in Slide Over. | No side-by-side or floating app. |
| Drag one app card over another in the switcher. Try a multitasking keyboard shortcut if available. | No new pair. Verify normal card selection and dismissal. |
| In stock Reynard, reorder two tabs. Drag a spare tab to each side from both the tab bar and overview. | Reordering still works. No split or Slide Over. Check that the tab remains accessible and report any new full-screen window separately. |
| Open a web link from Notes. Test scrolling, Home, the keyboard, Control Center, notifications, Picture in Picture, rotation, lock and unlock. | Normal behavior, including the existing browser handoff if installed. |

A previously installed KeepTabs build can hide the effect of NoSplit on tab drags. Do not risk unsaved data to change browsers for this test. A full-screen window, an app's internal panes, and ordinary app switching are outside NoSplit's scope. Individual apps can still offer their own window commands.

## Diagnostics

Open this folder in a file manager such as Filza while jailbroken.

```text
/var/mobile/Library/Logs/NoSplit/
```

Start with `NoSplit.log`. The older file is `NoSplit.previous.log`. Each is capped at 64 KiB. Files use owner-only permissions. A serial background queue writes timestamps, the SpringBoard process ID, package version, startup results and aggregate counters. NoSplit never reads a URL, title, notification, item contents, typed text or touch coordinates. Timing can still reveal when the iPad was in use. Nothing is uploaded. Logs may remain after removal. Delete just this folder after removing the package and respringing if desired.

| Stage | Meaning |
| --- | --- |
| `begin` | The queued startup record ran. A missing next line alone cannot diagnose a crash. |
| `active` | All four replacements were installed. |
| `skipped` | Check each named field. A preflight failure stops installation. A detected change during installation triggers best-effort rollback. |
| `unsupported-model`, `unsupported-build` | A device check failed or returned an unexpected value. No policy changes. |
| `verify` | All four method implementations still belonged to NoSplit at a single check about 30 seconds after setup. |
| `superseded` | A later change was detected. NoSplit does not try to regain control. |
| `activity` | Cumulative query counts for this SpringBoard process. Activity summaries are batched for about ten seconds. Idle periods produce no polling records. |

The four fields are `workspace` (general multiwindow policy), `grid` (pair eligibility), `slide` (showing a floating app) and `unpin` (the top drag). Their bits in `last_owned` are 1, 2, 4 and 8. A value of `0xf` means all four were present at the last check. A read can occur during layout without any gesture. Counts do not measure successful blocks.

- `no-class`, `bad-parent`, `missing`, `inherited`, `wrong-type` or `non-native` indicate a failed compatibility check. A method marked `ready` passed preflight but was left alone.
- `changed` indicates a competing change during installation. `restored` means a previous implementation was put back. The four named results refer to setup. Consult the later ownership mask for subsequent changes.
- If the log is absent, check the package, injection status and folder access. A rejected file write stops activity logging and sends a short fallback record to the system log. Very early failures, a blocked queue or an abrupt crash may leave no file or omit the last few seconds. NoSplit does not install a crash handler.

For a report, note the time and the precise gesture. Wait 12 seconds after reproducing it if SpringBoard remains stable. Share only the relevant lines privately. If SpringBoard crashed, save the matching SpringBoard .ips separately and redact identifiers. NoSplit does not collect it.

An optional offline reader groups records by launch and flags incomplete startups and ownership changes. Run with Python 3 on a computer, omitting the older file if unavailable.

```sh
python3 diagnose.py NoSplit.previous.log NoSplit.log
```

## Undo and recovery

- In normal use, remove NoSplit in Sileo and respring. Reinstall the separate dots package only after removing NoSplit.
- In Safe Mode, choose **Dismiss**, remove NoSplit in Sileo, then respring.
- For a repeated respring loop on this iPad, quickly press and release the volume button nearest the top button, then the farther volume button, then hold the top button until the Apple logo appears. After restarting, use Dopamine with **Tweak Injection** off. Remove NoSplit in Sileo before enabling injection again. A restart alone leaves the package installed.

[Apple restart instructions](https://support.apple.com/en-us/102642) · [Respring loop recovery](https://ios.cfw.guide/troubleshooting/#respring-loops)
