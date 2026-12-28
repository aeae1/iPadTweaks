# ReynardDefault Lite 0.1.0

A small, independent implementation of the link handoff idea in [guacforlife/ReynardDefault](https://github.com/guacforlife/ReynardDefault). Experimental rootless package for iPadOS 15. It does not register a new browser in Apple's Settings list.

**Tested on an 11-inch iPad Pro (3rd generation, 2021, M1) running iPadOS 15.2 with rootless Dopamine.** With No Multitasking Dots 1.0.2 also active, tapping an external web link opened it directly in Reynard.

## Using it

1. Install [Reynard](https://github.com/minh-ton/reynard-browser) separately and confirm it opens. Leave Safari selected as the system default.
2. Remove the original ReynardDefault and any other browser redirector. Respring. Keep the browser itself installed.
3. Install Lite in Sileo, then respring. There is no Settings or Control Center toggle.
4. Put `https://example.org/?test=one&next=two#section` in Notes. Tap the link with Reynard closed and again with it running. Check that the whole address reaches Reynard. Opening Safari from its icon should still open Safari.
5. To stop redirecting, remove Lite in Sileo and respring. Do this before removing the browser.

## Design and limits

The app-open callback runs in SpringBoard. A preferences lookup in that path can cause SpringBoard to crash. Lite makes no NSUserDefaults calls and ships no preference bundle. It checks for the registered browser at setup and changes the destination only if the request already targets Safari and its options contain a qualifying HTTP or HTTPS address. The original options object passes through unchanged. The code does not record URLs.

The browser check happens once after SpringBoard starts. Respring after installing or changing the browser. If the expected private classes, method signatures, URL payload or registration are missing at startup or use, the handoff can stay in Safari. The tweak deliberately skips background-thread callbacks, embedded web views, non-web schemes, addresses with user information and launches without a URL. Universal links routed directly to another app are outside its scope. Switching the target relies on private FrontBoard behavior and may have no effect on some versions.

The source was written for this project. Technical references include [the upstream discussion of URL payloads](https://github.com/guacforlife/ReynardDefault/pull/10), [BrowserDefault](https://github.com/LorenzoPane/browserdefault), the [FrontBoard declaration](https://github.com/lechium/iPhone_OS_15.5/blob/master/System/Library/PrivateFrameworks/FrontBoard/FBSystemServiceOpenApplicationRequest.h) and [Reynard's URL handler](https://github.com/minh-ton/reynard-browser/blob/0.26.1/browser/Reynard/SceneDelegate.swift). This project is unaffiliated with those developers.
