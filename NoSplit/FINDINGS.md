# Does the old iPad multitasking switch still work?

**The preference survives on iPadOS 15.2. Setting it to false alone is unreliable.** On the inspected M1 iPad system image, another input to the decision defaults to enabled. NoSplit intercepts the resulting interface decision inside SpringBoard. It leaves the preference and global feature flags unchanged.

## What was checked

This analysis used the system volume in Apple's public `iPad_Pro_Spring_2021_15.2_19C56_Restore.ipsw`. The 11-inch third-generation iPad Pro variants iPad13,4 through iPad13,7 share this file. The inspected volume identified itself as `SkyC19C56.J517J518J522J523OS`. Read-only range requests retrieved the relevant parts of the image. The checks covered the shipped preference files, the ARM64e SpringBoard and SpringBoardFoundation class and method records and the control flow of selected UI decisions. The image was never booted or installed. This repository includes no Apple binaries.

1. The file `System/Library/CoreServices/SpringBoard.app/com.apple.springboard-cloud-users.defaults` lists `SBMedusaEnabled` as true and marks it for ubiquitous preferences. SpringBoardFoundation's `SBWorkspaceDefaults` binds the dynamic property `medusaEnabled` to that key. There is no need to edit or synchronize the key.
2. SpringBoard's `SBMainWorkspace` recomputes its cached Boolean in `_updateMedusaEnablementAndNotify:`. In the normal path examined, the workspace default and a helper result are combined with OR, then checked against the platform's nonzero multitasking capability. The helper checks the SpringBoard feature names `IMT` and `Bay`. The image's `System/Library/FeatureFlags/Domain/SpringBoard.plist` has `Bay` enabled. Runtime overrides can change effective flags. This explains why finding the old preference does not establish a working off switch.
3. The normal state-change code can request a layout transition, clear secondary layout roles and post a notification. NoSplit never calls that code, writes the cached field or forces a layout transition. **Close pairs and floating windows before installing.** Existing stored layouts can survive.
4. The switcher's `isMedusaEnabled` forwards to the main workspace. The workspace decision is also queried when evaluating application layout, certain system gestures, drop proposals, keyboard actions and top-center controls. SpringBoard checks this value before creating the three-dot affordance. The separate unpin gesture is why merely hiding the view was insufficient.
5. Two additional branches deserve attention. The mixed-grid switcher tests each item's eligibility for pairing. A floating-app presentation gesture also has its own start decision. Hardware capabilities and per-application declarations have much broader effects, including keyboard handling, orientation, snapshots and status-bar layout. NoSplit leaves them alone.

## Four local decisions

All four signatures were present on the 19C56 device image. Each enabled policy replacement returns false. All are instance methods. The same lookup and exact type checks repeat at runtime.

| Class | Decision | Encoding | Intended effect |
| --- | --- | --- | --- |
| SBMainWorkspace | `isMedusaEnabled` | `B16@0:8` | Decline multiwindow policy queries including top controls and edge drop proposals. |
| SBFluidSwitcherViewController | `displayItemSupportsMedusa:` | `B24@0:8@16` | Make items ineligible for new switcher pairs. Can also affect shelf drag eligibility, previews and card appearance. |
| SBFluidSwitcherGestureManager | `_shouldBeginFloatingApplicationPresentGesture:` | `B24@0:8@16` | Decline presenting a floating app by gesture. |
| SBFluidSwitcherGestureManager | `_shouldSplitViewApplicationUnpinGesture:receiveTouch:` | `B32@0:8@16@24` | Decline the top-center unpin drag. This overlaps No Multitasking Dots 1.0.2. |

NoSplit replaces the standalone dots package. It relies on SpringBoard's own menu creation decision and directly declines the unpin gesture. There is no visibility setter hook or global touch filter. The [initial NoSplit test](README.md#initial-ipad-test) was separate from the standalone dots test.

### Why 0.1.0 could skip every change

One 0.1.0 device test left all methods untouched when the floating presentation method failed its image check. The Apple system image also contains a Guided Access override of this exact selector with the same signature. It lives in `GAXSBFluidSwitcherGestureManagerOverride` in `GAXSpringboardServer.bundle`. A non-native result alone cannot identify its source. Version 0.2.0 identifies this particular image in the log and leaves unexpected implementations untouched. There is no need to change Guided Access settings.

### First device check with 0.2.0

On the same iPad, 0.2.0 identified the Guided Access implementation and left it in place. The workspace, grid, unpin and Home bar controls remained installed at the 30-second check (`0x1b`). SpringBoard queried the workspace and unpin methods, and NoSplit requested that SpringBoard hide each new Home bar graphic. The grid method received no queries during the recorded interval. These checks cannot tell us whether a particular gesture was blocked.

### Home bar

On 19C56, `-[SBHomeGrabberView _newPillView]` has encoding `@16@0:8`. SpringBoard creates a visual child and explicitly disables hit testing on it. It handles pointer input separately. Hiding the parent directly can trigger an assertion. NoSplit calls the validated factory once and returns the same object with the same ownership. On the main thread it requests hiding only for an exact `MTLumaDodgePillView` that still inherits the validated UIKit `UIView` implementation of `setHidden:`. It does not hook that setter, change safe areas, alter keyboard padding or change Home gestures. Existing views and other classes can remain visible.

### Setup and conflicts

Setup runs once on the main queue. Process, model and build guards precede method checks. The workspace, grid and unpin checks must all pass. A failed Slide Over or Home bar preflight only skips that feature. Version 0.2.0 installs forwarding wrappers with their effects disabled, then enables the selected group in one atomic step after verifying all entries. It resolves the currently visible method again so a later category cannot leave an old slot looking active.

A competing change detected during installation leaves NoSplit inactive. The wrappers forward to the validated original implementations. A second write to roll back a slot could overwrite a newer owner, so there are no rollback writes. The runtime offers no atomic compare-and-swap for method replacement. A simultaneous writer can still be displaced between the last check and the swap, and another tweak can wrap or replace a method after activation. A one-time check at about 30 seconds reports the observed ownership without trying to regain it.

## Reynard and other applications

Reynard 0.26.1 supplies a local tab object for reordering and a separate user activity for new windows. For the new-window path, the browser attempts to detach the tab as the destination scene connects. Its tab bar cleans up the lifted-item state on drag completion. Declining a side-by-side destination earlier should leave a tab available. iPadOS can offer other outcomes, including a full-screen window. In the initial device test, an edge drag opened a new Reynard window. The report did not establish whether it occupied the full screen.

NoSplit leaves each app's support for multiple scenes unchanged. Turning that off inside Reynard can cause its startup code to merge saved windows. Blanket rejection of all system drop sessions could also affect files, URLs and notification drags. NoSplit neither intercepts those general delegates nor cancels a transfer in progress. It does not inject into Reynard. It can remain installed through browser updates, although browser behavior can change.

## What could go wrong?

The expected failure modes include an untouched gesture, a full-screen fallback, a stuck or inaccessible existing layout, visual glitches, lost unsaved work, a SpringBoard crash or a repeated respring. A system-wide failure can interrupt all foreground apps. There is no OS or browser patch, new daemon, preferences change, installer script or automated reboot. Persistent device damage is unlikely from this design, but a safe recovery cannot be guaranteed. [Removal and recovery](README.md#undo-and-recovery) should be available before testing.

Host tests exercised 55 Objective-C runtime cases, including 14 writer interleavings and 200,000 concurrent calls. The tests cover optional controls, changed implementations, nested Home bar creation, unexpected child objects and off-main use. Thirty-two simulated launches ran natively and on each of two emulated ARM targets. Separate checks exercised file creation, size limits, rotation, malformed input, file conflicts and both offline log formats. Package checks cover the libraries, imports, page hashes, install paths and process filter. These checks cannot validate a live device, its tweak loader, app switching, actual bar visibility, OS file permissions or a particular combination of tweaks.

## Reference material

- [Device build and Apple download metadata](https://ipsw.me/download/iPad13,4/19C56) and [Apple iPadOS 15 release notes](https://support.apple.com/en-ca/108049)
- [Historical Allow Multiple Apps setting](https://9to5mac.com/2020/02/17/how-to-turn-off-ipad-multitasking/) and [15.2 simulator preference inventory](https://theapplewiki.com/wiki/SpringBoardFoundation_Preferences#SBWorkspaceDefaults)
- [Public 15.2 SpringBoard interface listing](https://github.com/xybp888/iOS-SDKs/blob/master/iPhoneOS15.2.sdk/System/Library/PrivateFrameworks/SpringBoard.framework/SpringBoard.tbd) and [adjacent 15.5 header for SBMainWorkspace](https://github.com/lechium/iPhone_OS_15.5/blob/master/System/Library/PrivateFrameworks/SpringBoard/SBMainWorkspace.h)
- [Apple's multiwindow drag documentation](https://developer.apple.com/documentation/uikit/supporting-multiple-windows-on-ipad)
- Reynard 0.26.1 [drag item](https://github.com/minh-ton/reynard-browser/blob/0.26.1/browser/Reynard/Client/Extensions/UIDragItem%2BTab.swift#L28-L42), [tab bar](https://github.com/minh-ton/reynard-browser/blob/0.26.1/browser/Reynard/Client/Interface/TabBar/TabBar%2BDrag.swift#L88-L103), [scene connection](https://github.com/minh-ton/reynard-browser/blob/0.26.1/browser/Reynard/SceneDelegate.swift#L14-L23) and [window manager](https://github.com/minh-ton/reynard-browser/blob/0.26.1/browser/Reynard/Client/Windows/BrowserWindowManager.swift#L20-L57)
