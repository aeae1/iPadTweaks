# iPadTweaks

Two independent, experimental SpringBoard tweaks for **rootless iPadOS 15**. Built for arm64 and arm64e, targeting an M1 iPad Pro running iPadOS 15.2 with Dopamine. Neither current build has been verified on physical hardware. Install one at a time.

| Package | Purpose | Direct download |
| --- | --- | --- |
| [ReynardDefault Lite](ReynardDefaultLite/) | Hand ordinary Safari-bound web links to Reynard. | [ReynardDefaultLite-0.1.0.deb](https://github.com/aeae1/iPadTweaks/raw/refs/heads/main/packages/ReynardDefaultLite-0.1.0.deb) |
| [No Multitasking Dots](NoMultitaskingDots/) | Hide the three dots and suppress the Split View unpin drag. | [NoMultitaskingDots-1.0.2.deb](https://github.com/aeae1/iPadTweaks/raw/refs/heads/main/packages/NoMultitaskingDots-1.0.2.deb) |

[Package checksums](packages/SHA256SUMS) · [Build and test instructions](BUILD.md)

## Install and test

1. Start with a stable jailbreak and active SpringBoard tweak injection. TrollStore by itself cannot load these packages.
2. Read the package notes above. Remove conflicting tweaks first. In particular, remove the original ReynardDefault before trying Lite.
3. Download one .deb and open it in Sileo. Review the queue, install and respring.
4. Run the checks in that package's README and test normal use before installing anything else.

These are standalone downloads. This GitHub project is not an APT source.

## Recovery

If a new package triggers Safe Mode, choose **Dismiss**, remove the last package in Sileo and respring. If you cannot reach the home screen, force restart, then use Dopamine with **Tweak Injection** off to regain Sileo access. Remove the package before turning injection back on. Both tweaks are inactive after an ordinary restart until the jailbreak is active again.

## Reporting a problem

Include the iPadOS version, jailbreak, package version and what happened. Redact device identifiers and personal information. Avoid posting complete diagnostic logs publicly.
