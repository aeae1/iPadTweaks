# iPadTweaks

Experimental SpringBoard tweaks for **rootless iPadOS 15**. Packages include arm64 and arm64e builds. Install one at a time.

**Choose one multitasking tweak.** NoSplit includes the top-center behavior and targets multiwindow actions across apps. Remove No Multitasking Dots before testing NoSplit. ReynardDefault Lite can stay installed.

| Package | Purpose | Direct download |
| --- | --- | --- |
| [ReynardDefault Lite](ReynardDefaultLite/) | Hand ordinary Safari-bound web links to Reynard. | [ReynardDefaultLite-0.1.0.deb](https://github.com/aeae1/iPadTweaks/raw/refs/heads/main/packages/ReynardDefaultLite-0.1.0.deb) |
| [No Multitasking Dots](NoMultitaskingDots/) | Hide the three dots and suppress the Split View unpin drag. | [NoMultitaskingDots-1.0.2.deb](https://github.com/aeae1/iPadTweaks/raw/refs/heads/main/packages/NoMultitaskingDots-1.0.2.deb) |
| [NoSplit](NoSplit/) | Target Split View, Slide Over and the dots. Hide the Home bar graphic. Experimental, 11-inch M1 iPad Pro on 15.2 build 19C56 only. | [NoSplit-0.2.0.deb](https://github.com/aeae1/iPadTweaks/raw/refs/heads/main/packages/NoSplit-0.2.0.deb) |

[NoSplit setup, logs and recovery](NoSplit/README.md) · [15.2 technical findings](NoSplit/FINDINGS.md)

[Package checksums](packages/SHA256SUMS) · [Build and test instructions](BUILD.md)

## Tested on iPad

All three tweaks were briefly tested on one **11-inch iPad Pro (3rd generation, 2021, M1) running iPadOS 15.2 with rootless Dopamine**. ReynardDefault Lite and No Multitasking Dots ran together. NoSplit replaced the dots tweak for a separate test.

| Version | Observed on this iPad |
| --- | --- |
| ReynardDefault Lite 0.1.0 | Tapping an external web link opened it directly in Reynard. |
| No Multitasking Dots 1.0.2 | The dots disappeared. Tapping their former location did nothing, and dragging there no longer moved the app. |
| NoSplit 0.2.0 | Dragging a Reynard tab to the screen edge opened a new window. The tester reported normal use after removing Trim. |

**NoSplit 0.2.0 remains experimental.** Four controls passed the 30-second check. NoSplit left the dedicated Slide Over method to Apple’s Guided Access component. Slide Over, app switcher pairing and long-term stability remain unverified. See the [device test notes](NoSplit/README.md#initial-ipad-test).

## Install and test

1. Start with a stable jailbreak and active SpringBoard tweak injection. TrollStore by itself cannot load these packages.
2. Read the package notes above. Remove conflicting tweaks first. In particular, remove the original ReynardDefault before trying Lite.
3. Download one .deb and open it in Sileo. Review the queue, install and respring.
4. Run the checks in that package's README and test normal use before installing anything else.

These are standalone downloads. This GitHub project is not an APT source.

## Recovery

If a new package triggers Safe Mode, choose **Dismiss**, remove the last package in Sileo and respring. If you cannot reach the home screen, force restart, then use Dopamine with **Tweak Injection** off to regain Sileo access. Remove the package before turning injection back on. These tweaks are inactive after an ordinary restart until the jailbreak is active again.

## Reporting a problem

Include the iPadOS version, jailbreak, package version and what happened. Redact device identifiers and personal information. Avoid posting complete diagnostic logs publicly.
