# NoSplit 0.2.0

**Experimental. Briefly tested on one iPad.** NoSplit asks SpringBoard to keep apps full screen, including an unmodified copy of Reynard. It targets Split View, Slide Over, switcher pairing, the three-dot menu and dragging the top center of an app. It also hides the Home bar graphic when SpringBoard creates it. There are no settings, app modifications or padding changes.

[Download NoSplit-0.2.0.deb](https://github.com/aeae1/iPadTweaks/raw/refs/heads/main/packages/NoSplit-0.2.0.deb) · [Technical findings](FINDINGS.md) · [Checksums](../packages/SHA256SUMS) · [Build and tests](../BUILD.md)

| Requirement | Supported target |
| --- | --- |
| iPad | 11-inch iPad Pro, 3rd generation, M1, identifiers iPad13,4 through iPad13,7 |
| Software | iPadOS 15.2 build 19C56 with rootless SpringBoard tweak injection |
| Existing tweaks | Replaces No Multitasking Dots. ReynardDefault Lite can stay installed. |

Other models and builds are skipped at runtime. The package manager can check the OS version but cannot enforce this model list. A skipped launch can still write a short diagnostic record. TrollStore alone cannot load a SpringBoard tweak.

## Initial iPad test

On an 11-inch M1 iPad Pro (3rd generation) running iPadOS 15.2 with rootless Dopamine, dragging a Reynard tab to the edge opened a new window. The tester reported that everything still worked well after removing Trim. The exact window layout was not confirmed.

Version 0.1.0 had skipped all changes on this iPad. Version 0.2.0 started in `partial` mode and passed the 30-second check for the workspace, app switcher grid, top-center drag and Home bar controls. It left the dedicated Slide Over method untouched because Apple’s Guided Access component supplied it.

**Slide Over may still be available.** App switcher pairing and long-term stability also remain unverified.

## Before installing

1. Save open documents and important tabs. Close extra Split View and Slide Over windows, including any hidden off the edge. Check the app switcher. NoSplit deliberately leaves existing spaces alone and can make them harder to separate. If the older dots tweak interferes with closing a pair, remove it and respring first.
2. Have a working route back into Sileo with tweak injection disabled. Keep [No Multitasking Dots 1.0.2](https://github.com/aeae1/iPadTweaks/raw/refs/heads/main/packages/NoMultitaskingDots-1.0.2.deb) available if you want to switch back.
3. Upgrading from NoSplit 0.1.0? Install over it. If the separate dots tweak or PermaFlex preset is installed instead, remove that first and respring. Leave ReynardDefault Lite in place. Avoid other multitasking or window management tweaks for this test.
4. Open the NoSplit deb in Sileo. Check for unrelated removals and cancel if any appear. Install, respring, unlock and wait 30 seconds. NoSplit has no Settings pane. No changes to Reynard, Choicy, browser data, OS feature flags or saved preferences are needed.

### If you use Trim

Keep Trim as it is for the first launch to isolate the NoSplit upgrade. Once the main controls and normal gestures are stable, turn off only Trim's **Remove Home Bar** and respring to check NoSplit alone. Remove Trim only if you also want to give up its app and keyboard spacing controls. A bar that was created before activation, a different indicator class or a later visibility change can leave it visible. You can turn Trim's setting back on if needed.

## First test

Use disposable tabs and documents. Test in landscape, then portrait. Stop and remove NoSplit if opening an app, switching apps or unlocking becomes unreliable.

| Try | Expected result |
| --- | --- |
| Inspect the bottom edge, swipe Home, open the app switcher, then try the keyboard and a pointer if available. | The Home bar graphic should disappear in supported views. Normal gestures, pointer input and keyboard layout should still work. |
| Open two ordinary apps in succession. Tap and drag at the top center of each. | No dots, menu or app movement. |
| Drag a Dock icon to either edge. Try to pull in Slide Over. | No side-by-side app. Check Slide Over separately, especially when `slide` was skipped. |
| Drag one app card over another in the switcher. Try a multitasking keyboard shortcut if available. | No new pair. Verify normal card selection and dismissal. |
| In stock Reynard, reorder two tabs. Drag a spare tab to each side from both the tab bar and overview. | Reordering still works. No split or Slide Over. Check that the tab remains accessible and report any new full-screen window separately. |
| Open a web link from Notes. Test scrolling, Home, the keyboard, Control Center, notifications, Picture in Picture, rotation, lock and unlock. | Normal behavior, including the existing browser handoff if installed. |

A previously installed KeepTabs build can hide the effect of NoSplit on tab drags. Do not risk unsaved data to change browsers for this test. A full-screen window, an app's internal panes, and ordinary app switching are outside NoSplit's scope. Individual apps can still offer their own window commands.

## Diagnostics

In Filza, open `/var/mobile/Library/Logs/NoSplit/NoSplit.log`. Look for the newest lines starting with `v=0.2.0`.

The older file is `NoSplit.previous.log`. Each is capped at 64 KiB. Files use owner-only permissions. A serial background queue writes timestamps, the SpringBoard process ID, package version, startup results and aggregate counters. NoSplit never reads a URL, title, notification, item contents, typed text or touch coordinates. Timing can still reveal when the iPad was in use. Nothing is uploaded. Logs may remain after removal. Delete just this folder after removing the package and respringing if desired.

| Stage | Meaning |
| --- | --- |
| `begin` | The queued startup record ran. A missing next line alone cannot diagnose a crash. |
| `active` | All five controls passed and were enabled. This does not prove they blocked a particular gesture. |
| `partial` | The three main controls passed. Slide Over, the Home bar change or both were left alone. |
| `skipped` | An essential check failed or a competing change interrupted installation. No policy was enabled. |
| `unsupported-model`, `unsupported-build` | A device check failed or returned an unexpected value. No policy changes. |
| `verify` | All enabled methods still belonged to NoSplit at a single check about 30 seconds after setup. |
| `superseded` | A later change was detected. NoSplit does not try to regain control. |
| `activity` | Cumulative query counts for this SpringBoard process. Activity summaries are batched for about ten seconds. Idle periods produce no polling records. |

The `enabled` mask records the controls switched on at launch. The `last_owned` mask records which method slots still pointed to NoSplit at the last check. A skipped installation can have pass-through callbacks left in place with `enabled=0x0`.

| Enabled | Controls |
| --- | --- |
| `0x1f` | All five |
| `0x1b` | Workspace, grid, unpin and Home bar. Slide Over presentation left alone. |
| `0xf` | All four multitasking controls. Home bar left alone. |
| `0xb` | Workspace, grid and unpin only |

- The bit values are workspace 1, grid 2, slide 4, unpin 8 and home 16. `slide_origin=guided-access` identifies Apple's implementation in the Guided Access bundle. It does not tell you whether a Guided Access session is active. Leave accessibility settings alone. Other possible results are `springboard`, `unknown`, `other` and `unchecked`.
- `home_created` counts factory calls, including empty returns. `home_hidden` counts completed requests to hide the graphic. A count above zero cannot confirm that the bar stayed hidden. Policy queries can occur during layout. They do not measure successful blocks.
- `no-class`, `bad-parent`, `missing`, `inherited`, `wrong-type` or `non-native` indicate a failed compatibility check. A method marked `ready` passed preflight but was left alone.
- `changed` indicates a competing change during installation. `inert` indicates a wrapper that forwards calls without applying policy. The named results describe setup. Consult the later ownership mask for subsequent changes.
- If the log is absent, check the package, injection status and folder access. A rejected file write stops activity logging and sends a short fallback record to the system log. Very early failures, a blocked queue or an abrupt crash may leave no file or omit the last few seconds. NoSplit does not install a crash handler.

For a report, note the time and the precise gesture. Wait 12 seconds after reproducing it if SpringBoard remains stable. Share only the relevant lines privately. If SpringBoard crashed, save the matching SpringBoard .ips separately and redact identifiers. NoSplit does not collect it.

An optional offline reader supports both log versions, groups records by launch and flags incomplete startups and ownership changes. Run with Python 3 on a computer, omitting the older file if unavailable.

```sh
python3 diagnose.py NoSplit.previous.log NoSplit.log
```

## Undo and recovery

- In normal use, remove NoSplit in Sileo and respring. Reinstall the separate dots package only after removing NoSplit.
- In Safe Mode, choose **Dismiss**, remove NoSplit in Sileo, then respring.
- For a repeated respring loop on this iPad, quickly press and release the volume button nearest the top button, then the farther volume button, then hold the top button until the Apple logo appears. After restarting, use Dopamine with **Tweak Injection** off. Remove NoSplit in Sileo before enabling injection again. A restart alone leaves the package installed.

[Apple restart instructions](https://support.apple.com/en-us/102642) · [Respring loop recovery](https://ios.cfw.guide/troubleshooting/#respring-loops)
