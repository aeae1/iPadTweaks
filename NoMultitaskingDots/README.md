# No Multitasking Dots 1.0.2

Experimental rootless SpringBoard tweak for iPadOS 15. Install over version 1.0.1 in Sileo and respring. No PermaFlex required. Remove any earlier PermaFlex preset first.

**Tested on an 11-inch iPad Pro (3rd generation, 2021, M1) running iPadOS 15.2 with rootless Dopamine.** With ReynardDefault Lite 0.1.0 also active, the dots disappeared, tapping their former location did nothing, and dragging there no longer moved the app.

## What's changed

Version 1.0.1 hid the three-dot control and stopped taps on iPadOS 15.2. Dragging over its old position could still move an app. Version 1.0.2 also asks SpringBoard to decline the Split View unpin gesture. **Intentional drags that use that gesture can also stop working**, including dragging an app out of Split View. The tweak leaves general UIKit touch handling, home gestures and notification gestures alone.

The visual change runs once when the expected view attaches to a window. It does not force later visibility changes, so the control can reappear. The drag change targets one dedicated gesture decision on SBFluidSwitcherGestureManager. If the preferred method is unavailable, it checks the corresponding gesture-start method. A missing class or incompatible signature can leave the normal drag behavior in place.

Avoid 1.0.0. A simulated conflict with another visibility tweak could cause repeated setter calls. The newer versions do not replace the visibility setter.

## Try it

1. Open a full-screen app. Check the top center for the three dots.
2. Tap the former button location, then drag down from it. Check again in portrait and landscape.
3. Test ordinary scrolling, Notification Center, Home and the app switcher. To undo the changes remove No Multitasking Dots and respring.

The [SpringBoard interfaces](https://github.com/xybp888/iOS-SDKs/blob/master/iPhoneOS15.2.sdk/System/Library/PrivateFrameworks/SpringBoard.framework/SpringBoard.tbd), [gesture manager header](https://github.com/lechium/iPhone_OS_15.5/blob/master/System/Library/PrivateFrameworks/SpringBoard/SBFluidSwitcherGestureManager.h), [view declaration](https://github.com/lechium/iPhone_OS_15.5/blob/master/System/Library/PrivateFrameworks/SpringBoard/_SBTopAffordanceView.h) and [MacStatusBarAndDock's notes](https://github.com/BesiktasliSeba/MacStatusBarAndDock/blob/main/statusbar/MSBDStageManager.x) informed this implementation. Some references are for adjacent OS versions.
