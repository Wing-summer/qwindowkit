<!-- Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware) -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# Cocoa Title Bar Double-Click Acceptance

## Contract

A left double-click on the draggable area of a custom title bar toggles between the maximized and the normal state if the window has `Qt::WindowMaximizeButtonHint`, is not of a fixed size, and is not in full screen mode. Clearing the hint is the documented way to disable maximization by the title bar, and it also disables the restoration of a maximized window by a double-click. The Cocoa context and the Qt fallback context apply the same rule.

The rule is a policy of the custom title bar of QWindowKit. It does not prevent native or programmatic state changes. Qt documents the flag as a hint for the maximize button, with a separate hint for the full screen button of macOS: [Qt window flags](https://doc.qt.io/qt-6/qt.html#WindowType-enum). Native title bars of macOS offer configurable double-click actions: [Apple Desktop & Dock settings](https://support.apple.com/en-nz/guide/mac-help/mchlp1119/mac). The event filter of the Cocoa context does not read these preferences.

Both UI modules reach the same event filter. `WidgetItemDelegate` reads `QWidget::windowFlags()` and `windowState()` and writes `setWindowState()`. `QuickItemDelegate` reads `QQuickWindow::flags()` and `windowStates()` and writes `setWindowStates()`. Only the maximized bit is toggled, and the other state bits are preserved.

## Environment

The acceptance runs on a macOS desktop with the Cocoa platform plugin and `QWINDOWKIT_FORCE_QT_WINDOW_CONTEXT=OFF`. Core, Widgets, and Quick are built with Qt 5.15.2 or later and with Qt 6.6.2 or later. The report records the exact versions of macOS, the SDK, the compiler, and Qt, and coverage of another combination is not inferred. Each run uses a real `QWidget` with `WidgetWindowAgent` and a real `QQuickWindow` with `QuickWindowAgent`, each with a registered custom title bar.

## Procedure

Each case sets explicit window flags, including `Qt::CustomizeWindowHint` where required, and verifies their readback beforehand. If Qt hides or recreates the window after a flag change, the window is shown again. The initial states are established programmatically, each native transition is allowed to settle, and both the Qt state and the visible geometry are recorded. The input is a real double-click without drag, away from the native window buttons. A fixed-size case sets equal minimum and maximum sizes on both axes.

| Maximize hint | Initial state | Input, location, constraint | Expected action |
| --- | --- | --- | --- |
| Present | Normal | Left double-click, draggable title bar | Maximize |
| Present | Maximized | Left double-click, draggable title bar | Restore |
| Absent | Normal | Left double-click, draggable title bar | No state change |
| Absent | Maximized | Left double-click, draggable title bar | No state change |
| Either | Full screen | Left double-click, draggable title bar | No state change |
| Either | Normal | Left double-click, fixed-size window | No state change |
| Either | Normal or maximized | Right or middle double-click | No toggle of the state |
| Either | Normal or maximized | Left double-click, client area | No state change |
| Either | Normal or maximized | Left double-click, hit-test visible child of the title bar | No state change |
| Either | Normal or maximized | Left double-click, hidden, disabled, or unregistered title bar | No state change |

The hit-test visible child is an inert item without an action of the application. A right-button press can have its own system menu behavior, therefore state changes caused by it are inspected separately. In the eligible cases, two double-clicks return the window to the initial state, with the unrelated state bits preserved. The cases are repeated after clearing and setting the flag again on the same window, after hiding and showing, and after a resulting change of the native handle. All windows are restored or closed between cases, and each wait for a transition is bounded, for example to five seconds. An unavailable input capability or a timeout is an incomplete or failed case.

The cases are repeated with each native double-click preference available on the tested macOS version. The custom title bar keeps the policy of QWindowKit, and the native window buttons keep working independently. The report records the state and the geometry before and after each row and lists every unavailable case.
