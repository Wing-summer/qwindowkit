<!-- Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware) -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# TODO

## Wayland: system menu coordinates are unverified

- **File:** `src/core/contexts/waylandcontext.cpp`
- **Introduced by:** the Wayland/X11 backend contribution (Wing-summer).
- **Status:** changed from code reading only. No Wayland machine has tested the current implementation.

`AbstractWindowContext::showSystemMenu()` receives a global position in Qt device-independent coordinates, both from `QtWindowEventFilter` and from the public `WindowAgentBase::showSystemMenu()`. `xdg_toplevel.show_window_menu` presumably expects surface-local coordinates, which has not been checked against the protocol XML. The former implementation forwarded the global position unchanged. If surface-local coordinates are expected, the former implementation displaced the menu by the window position, and the menu appeared correctly only for a window at the screen origin.

The current implementation maps the global position to window-local coordinates with `QWindow::mapFromGlobal()` and removes the Qt high-DPI scale factor with `QHighDpi::toNativeLocalPosition()`. The Wayland buffer scale is not applied, because surface-local coordinates are logical. The content origin equals the surface origin because `QtWindowContext` sets `Qt::FramelessWindowHint`. The implementation returns early if the window handle or the window is absent, because `showSystemMenu()` is public and can be called before the window is created.

The X11 implementation in `x11context.cpp` converts the same global position to root window coordinates by multiplying it with the device pixel ratio, which is the coordinate space of `_GTK_SHOW_WINDOW_MENU`.

### To check

1. Confirm against the xdg-shell protocol XML which coordinate space `show_window_menu` expects.
2. Show the system menu for a window that is not at the screen origin. The error of the former implementation is invisible at the origin.
3. Repeat with `QT_SCALE_FACTOR` set to a value other than 1, and with a fractional compositor scale.

## Code without offline unit tests

- **Directory:** `tests/unit/`
- **Status:** the suites run on the offscreen platform and were measured on macOS only.

The following code has no offline unit test, for the stated reasons:

- `Win32WindowContext`, `windows10borderhandler_p.h`, `widgetwindowagent_win.cpp`, `quickwindowagent_win.cpp` and `styleagent_win.cpp`: the code is compiled only on Windows, and its behavior depends on native window messages and DWM, which the offscreen platform does not provide. The native integration tests in `tests/windows/`, `tests/widgetborder/`, `tests/quickborder/` and `tests/fallbackcursor/` cover this code with real HWNDs. These tests are compiled and run only on Windows, and the development machines have not run them.
- `Private::readRegistryDword()` in `qwindowkit_windows.cpp` is covered by `tst_windowsregistry`, which is compiled and run only on Windows. The test writes values under a volatile key below `HKEY_CURRENT_USER` and has not been run on the macOS development machine.
- `CocoaWindowContext` and the platform hook of `styleagent_mac.mm`: the offscreen platform provides no `NSView` for a window handle, and its event dispatcher does not run the Core Foundation run loop that delivers distributed notifications. The dispatch of the StyleAgent registry, which macOS and Windows share, and the system button area observer are covered through `tst_styleagent`, `tst_screenrectcallback` and `tst_quicksystembuttonarea`. The manual acceptance procedures in `tests/manual/` for title bar double-clicks and for the Cocoa method replacements have not been performed. On macOS, the Widgets and Qt Quick examples were only started on the Cocoa platform for a few seconds without crashes.
- `X11Context`, `WaylandContext`, `qwindowkit_x11.cpp`, `qwindowkit_wayland.cpp` and `styleagent_linux.cpp`: the code is compiled only on Linux, and neither development machine compiles it.

The resize-edge and cursor branch of `QtWindowContext` is compiled out on macOS. `tst_qtwindowcontext` executes the branch on Windows and Linux, and `tests/fallbackcursor` executes the cursor restoration of both delegates on Windows. On macOS, both tests were verified by temporarily disabling the macOS branch in `qtwindowcontext.cpp` and in the test, and by registering `tests/fallbackcursor` temporarily. `tests/fallbackcursor` contains no Windows API call, but it is registered only on Windows, because its offscreen variant has not been run on Linux.

## Warning and optimization flags on unverified toolchains

- **File:** `cmake/ConfigureBuildFlags.cmake`
- **Status:** measured with Apple Clang 21 and Qt 6.12.1 on macOS only.

On macOS, the shared Debug and Release builds and the static Release build compile without warnings under `-Wall -Wextra -Wpedantic -Werror`, and all 32 tests pass in each build. The exported symbols of the three shared libraries are unchanged by link-time optimization and `-dead_strip`, and the installed static archives contain no LLVM bitcode. The following remains unverified:

- MSVC and clang-cl with `/W4 /WX`, GCC on Linux and MinGW with `-Wall -Wextra -Wpedantic -Werror`, and Clang on Linux. The Windows and Linux implementations are compiled on neither development machine. GCC `-Wextra` includes `-Wcast-function-type`, which can report the conversions of `GetProcAddress` results in the Windows implementation.
- Link-time optimization and dead code elimination with MSVC, clang-cl, MinGW, and the Linux toolchains. Among the shared builds, CI builds the Release configuration only with MSVC through Ninja Multi-Config. No CI job builds a Release configuration with clang-cl, MinGW, or the Linux toolchains.
- `/OPT:LBR` with lld-link. Microsoft documents the option for ARM targets only. Whether lld-link accepts it, and whether CMake links clang-cl with lld-link or with link.exe on the runner, has not been checked.
- The resource compiler with the compile options restricted by `$<COMPILE_LANGUAGE:...>`. The restriction was verified with an assembly source on macOS only.
- The `$ORIGIN` install RPATH on Linux. The relative path computation was verified on macOS with `@loader_path`, for executables, application bundles, and shared libraries, and for `CMAKE_INSTALL_LIBDIR` values `lib` and `lib64`.
- The Qt 6.8 and 6.9 headers used by CI, which differ from the measured Qt 6.12.1 headers.

## Implementation questions recorded in comments

- **Files:** `src/core/contexts/win32windowcontext.cpp`, `src/core/contexts/cocoawindowcontext.mm`, `src/widgets/widgetwindowagent.cpp`
- **Status:** the reasons or the necessity of the following behaviors are not recorded, and none of them has a test that would detect a change.

- Win32: `WM_NCMOUSELEAVE` with the window part `Outside` resets the mouse grab of Qt through `resetQtGrabbedControl()`. The reason for the reset is not recorded. Removing the call is untested.
- Win32: `WM_NCMOUSEMOVE` over a system button calls `DefWindowProc()`, which can process messages in a nested loop. Whether the call can be avoided is unverified.
- Win32: `WM_NCMOUSELEAVE` over a system button requests mouse tracking in advance, because Windows reports the pressed button as client area after a forwarded `WM_NCLBUTTONDOWN`. Whether the tracking is still required is unverified.
- macOS: releasing a window proxy does not restore the system title bar, because the NSWindow can already be destroyed and the proxy cannot determine whether it still exists. A window whose agent is destroyed before the window keeps the hidden title bar.
- Win32: the hit test reads the constant `dontOverrideCursor`, which is `false`. A `true` value treats the window as not resizable. No window attribute or option exposes the switch.
- Widgets: `WidgetWindowAgent::setup()` installs the hooks without creating the native window first. Whether `Qt::WA_NativeWindow` on the host is required for a reliable setup is unverified.

## Hit-test cases without handling

- **File:** `src/quick/quickitemdelegate.cpp`
- **Status:** unverified against the input delivery of Qt.

Hit tests follow the full item transform and the containment mask in Qt Quick, and the rectangles, masks and `Qt::WA_TransparentForMouseEvents` of the widget and all its ancestors in Qt Widgets. Hidden and disabled items are ignored in both modules. The following case is not handled:

- An ancestor with `clip: true` in Qt Quick. Whether Qt Quick input delivery excludes points outside a clipping ancestor has not been verified for the supported Qt versions.

## Documentation install ignores `DESTDIR`

- **File:** `cmake/AddDoxygenDocs.cmake`
- **Status:** unchanged behavior, carried over from `qm_setup_doxygen` of qmsetup.

The installation rule of the documentation runs Doxygen with an output directory derived from `CMAKE_INSTALL_PREFIX` alone. `cmake --install` with `DESTDIR` set therefore writes the HTML and the tag file outside the staging directory, while every other installed file is staged. Prefixing the output directory with `$ENV{DESTDIR}` fixes it on Unix. The fix is deferred because the migration from qmsetup keeps the installation behavior unchanged, and because no staged installation with the documentation enabled has been tested.
