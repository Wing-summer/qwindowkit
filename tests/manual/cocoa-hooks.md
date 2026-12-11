<!-- Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware) -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# Cocoa Method Replacement Acceptance

## Contract

While at least one window proxy exists, the Cocoa context replaces three Objective-C methods and restores the saved implementations when the last proxy is released:

| Target | Replacement | Saved implementation |
| --- | --- | --- |
| NSWindow `setStyleMask:` | `setStyleMask` | `oldSetStyleMask` |
| NSWindow `setTitlebarAppearsTransparent:` | `setTitlebarAppearsTransparent` | `oldSetTitlebarAppearsTransparent` |
| Native view `mouseDownCanMoveWindow` | `mouseDownCanMoveWindow` | `oldMouseDownCanMoveWindow` |

The replacements change the arguments or the result for the managed windows only and forward every call to the saved implementation. No other method of NSWindow, in particular `sendEvent:`, `canBecomeKeyWindow` and `canBecomeMainWindow`, is replaced. The replacements are installed when the first proxy is created, and removing the last proxy restores them and releases the window observer.

The implementation is compiled only on macOS, and no automated test of the project exercises the Cocoa runtime. The correctness of the method replacement is therefore established by the following manual acceptance. The double-click policy of the custom title bar has its own acceptance in [cocoa-doubleclick.md](cocoa-doubleclick.md).

## Environment

On a macOS desktop, Core, Widgets, and Quick are built with Qt 5 and Qt 6 and with the Cocoa context enabled. The report records the exact versions of macOS, the SDK, the compiler, and Qt, and the exported symbols of the libraries. The following steps run with real Widgets and Quick windows, including both kinds alive at the same time.

## Procedure

1. Before an agent is created, the implementations of the three replaced selectors and of NSWindow `sendEvent:` are recorded, together with the view classes in use. After the first managed window is created, only the three replaced selectors have changed. Adding another window does not replace them again.
2. Mouse and keyboard input reaches managed and unmanaged windows. Dragging of the title bar, activation, text input, and ordinary button clicks each happen once, and unmanaged windows behave normally.
3. The window enters and leaves full screen mode, and the native close, minimize, and zoom buttons, their placement and their visibility, and the [double-click matrix](cocoa-doubleclick.md) are exercised. Custom title bars stay transparent, and the content remains extended under them.
4. Windows and agents are destroyed in creation order and in reverse order. While one managed window remains, its replacements and its input keep working. After the last one is destroyed, every replaced implementation equals its recorded original, and `sendEvent:` has never changed. Repeated creation and destruction checks the reinstallation.
5. The steps cover hiding and showing, the recreation of the native handle, and destruction immediately after showing while native button work is queued. Pending events are processed after the teardown, and the run checks for crashes, outdated callbacks, and duplicate observer notifications.

Each wait for a transition is bounded, for example to five seconds, all windows are cleaned up between runs, and every failed or unavailable case is recorded. A missing macOS desktop or SDK is missing coverage, not a pass.
