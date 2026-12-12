/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#include "win32windowcontext_p.h"

#include <cstdlib>
#include <memory>
#include <optional>

#include <QtCore/QAbstractEventDispatcher>
#include <QtCore/QDateTime>
#include <QtCore/QHash>
#include <QtCore/QScopeGuard>
#include <QtCore/QTimer>
#include <QtGui/QGuiApplication>
#include <QtGui/QPalette>

#include <QtGui/qpa/qwindowsysteminterface.h>

#include <QtGui/private/qhighdpiscaling_p.h>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#  include <QtGui/private/qguiapplication_p.h>
#endif
#include <QtGui/qpa/qplatformwindow.h>
#if QT_VERSION < QT_VERSION_CHECK(6, 2, 0)
#  include <QtGui/qpa/qplatformnativeinterface.h>
#else
#  include <QtGui/qpa/qplatformwindow_p.h>
#endif

#include <QWKCore/qwkconfig.h>

#include "qwkglobal_p.h"
#include "qwkwindowsextra_p.h"

#include <shellapi.h>

#if (QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)) && (QT_VERSION <= QT_VERSION_CHECK(6, 6, 1))
#  error Current Qt version has a critical bug which will break QWK functionality. Please upgrade to > 6.6.1 or downgrade to < 6.6.0
#endif

#ifndef DWM_BB_ENABLE
#  define DWM_BB_ENABLE 0x00000001
#endif

#ifndef ABM_GETAUTOHIDEBAREX
#  define ABM_GETAUTOHIDEBAREX 0x0000000b
#endif

namespace QWK {

    enum IconButtonClickLevelFlag {
        IconButtonClicked       = 1 << 0,
        IconButtonDoubleClicked = 1 << 1,
        IconButtonTriggersClose = 1 << 2,
    };

    // The thickness of an auto-hide taskbar in pixels.
    static constexpr const quint8 kAutoHideTaskBarThickness = 2;

    QWK_USED static constexpr const struct {
        const uint32_t activeLight = MAKE_RGBA_COLOR(110, 110, 110, 255);   // #6E6E6E
        const uint32_t activeDark = MAKE_RGBA_COLOR(51, 51, 51, 255);       // #333333
        const uint32_t inactiveLight = MAKE_RGBA_COLOR(167, 167, 167, 255); // #A7A7A7
        const uint32_t inactiveDark = MAKE_RGBA_COLOR(61, 61, 62, 255);     // #3D3D3E
    } kWindowsColorSet;

    struct ManagedWindow {
        QPointer<Win32WindowContext> context;
        WNDPROC previousProc = nullptr;
        bool destroying = false;
    };
    /*
     * An inactive entry is kept while a later subclass still calls the hooked procedure. An active
     * dispatch frame also keeps the entry across its removal and across reentrant messages.
     */
    using WndProcHash = QHash<HWND, std::shared_ptr<ManagedWindow>>;
    Q_GLOBAL_STATIC_WITH_ARGS(WndProcHash, g_wndProcHash, ())

    /*
     * A native call can run a nested event loop. A live QObject is therefore insufficient, because
     * its HWND can have been destroyed or recreated, or its registration replaced.
     */
    class ManagedWindowGuard {
    public:
        ManagedWindowGuard(Win32WindowContext *ctx, HWND hwnd)
            : context(ctx), window(ctx->window()), hwnd(hwnd), entry(g_wndProcHash->value(hwnd)) {
        }

        bool isCurrent() const {
            return context && window && entry && !entry->destroying && entry->context == context &&
                   g_wndProcHash->value(hwnd) == entry && context->window() == window &&
                   context->windowId() == reinterpret_cast<WId>(hwnd) && ::IsWindow(hwnd);
        }

    private:
        QPointer<Win32WindowContext> context;
        QPointer<QWindow> window;
        HWND hwnd;
        std::shared_ptr<ManagedWindow> entry;
    };

    static bool isLikelyFrameDriftAfterWinIdChange(HWND hwnd, const RECT &expectedFrameRect,
                                                   const RECT &candidateFrameRect) {
        const int dx = candidateFrameRect.left - expectedFrameRect.left;
        const int dy = candidateFrameRect.top - expectedFrameRect.top;
        const int dw = RECT_WIDTH(candidateFrameRect) - RECT_WIDTH(expectedFrameRect);
        const int dh = RECT_HEIGHT(candidateFrameRect) - RECT_HEIGHT(expectedFrameRect);
        const int expectedDrift =
            getTitleBarHeight(hwnd) +
            (isWin11OrGreater() ? getWindowFrameBorderThickness(hwnd) : 0);

        return std::abs(dx) <= 1 && std::abs(dw) <= 2 && std::abs(dh) <= 2 && dy > 0 &&
               std::abs(dy - expectedDrift) <= 2;
    }

    static inline bool
#if !QWINDOWKIT_CONFIG(ENABLE_WINDOWS_SYSTEM_BORDERS)
        constexpr
#endif

        isSystemBorderEnabled() {
        return
#if QWINDOWKIT_CONFIG(ENABLE_WINDOWS_SYSTEM_BORDERS)
            isWin10OrGreater()
#else
            false
#endif
                ;
    }

    static inline void triggerFrameChange(HWND hwnd) {
        Q_ASSERT(hwnd);
        ::SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                       SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER |
                           SWP_FRAMECHANGED);
    }

    static void setInternalWindowFrameMargins(QWindow *window, const QMargins &margins) {
        Q_ASSERT(window);
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
        Q_UNUSED(window);
        Q_UNUSED(margins);
        /*
         * https://github.com/stdware/qwindowkit/issues/48
         *
         * Qt 6.7.0 and later do not require the workaround. Qt fixed the issue in a series of
         * patches, therefore no exact version exists, and Qt 6.7.0 contains most of the patches.
         */
#else // < 6.7.0
        const QVariant marginsVar = QVariant::fromValue(margins);

        /*
         * Qt is informed of the custom margins, because the agent removes the title bar by
         * extending the client area over the whole window, which Qt otherwise does not consider
         * when it changes the window geometry.
         */
        const QPointer<QWindow> windowGuard(window);
        window->setProperty("_q_windowsCustomMargins", marginsVar);
        if (!windowGuard)
            return;
#  if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        if (QPlatformWindow *platformWindow = window->handle()) {
            if (const auto ni = QGuiApplication::platformNativeInterface()) {
                ni->setWindowProperty(platformWindow, QStringLiteral("WindowsCustomMargins"),
                                      marginsVar);
            }
        }
#  else  // >= 6.0.0
        if (const auto platformWindow =
                dynamic_cast<QNativeInterface::Private::QWindowsWindow *>(window->handle())) {
            platformWindow->setCustomMargins(margins);
        }
#  endif // < 6.0.0
#endif   // >= 6.7.0
    }

    static inline MONITORINFOEXW getMonitorForWindow(HWND hwnd) {
        Q_ASSERT(hwnd);
        // MONITOR_DEFAULTTONEAREST finds the monitor also if the window is minimized.
        HMONITOR monitor = ::MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFOEXW monitorInfo{};
        monitorInfo.cbSize = sizeof(monitorInfo);
        ::GetMonitorInfoW(monitor, &monitorInfo);
        return monitorInfo;
    }

    static inline void moveWindowToMonitor(HWND hwnd, const MONITORINFOEXW &activeMonitor) {
        Q_ASSERT(hwnd);
        RECT currentMonitorRect = getMonitorForWindow(hwnd).rcMonitor;
        RECT activeMonitorRect = activeMonitor.rcMonitor;
        // The window is already on the target monitor.
        if (currentMonitorRect == activeMonitorRect) {
            return;
        }
        RECT currentWindowRect{};
        ::GetWindowRect(hwnd, &currentWindowRect);
        auto newWindowX =
            activeMonitorRect.left + (currentWindowRect.left - currentMonitorRect.left);
        auto newWindowY = activeMonitorRect.top + (currentWindowRect.top - currentMonitorRect.top);
        ::SetWindowPos(hwnd, nullptr, newWindowX, newWindowY, RECT_WIDTH(currentWindowRect),
                       RECT_HEIGHT(currentWindowRect),
                       SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);
    }

    static inline bool isFullScreen(HWND hwnd) {
        Q_ASSERT(hwnd);
        RECT windowRect{};
        ::GetWindowRect(hwnd, &windowRect);
        // Compare to the full area of the screen, not the work area.
        return (windowRect == getMonitorForWindow(hwnd).rcMonitor);
    }

    static inline bool isMaximized(HWND hwnd) {
        Q_ASSERT(hwnd);
        return ::IsZoomed(hwnd);
    }

    static inline bool isMinimized(HWND hwnd) {
        Q_ASSERT(hwnd);
        return ::IsIconic(hwnd);
    }

    static inline bool isWindowNoState(HWND hwnd) {
        Q_ASSERT(hwnd);
#if 0
        WINDOWPLACEMENT wp{};
        wp.length = sizeof(wp);
        ::GetWindowPlacement(hwnd, &wp);
        return ((wp.showCmd == SW_NORMAL) || (wp.showCmd == SW_RESTORE));
#else
        if (isFullScreen(hwnd)) {
            return false;
        }
        const auto style = static_cast<DWORD>(::GetWindowLongPtrW(hwnd, GWL_STYLE));
        return (!(style & (WS_MINIMIZE | WS_MAXIMIZE)));
#endif
    }

    static inline void bringWindowToFront(HWND hwnd) {
        Q_ASSERT(hwnd);
        HWND oldForegroundWindow = ::GetForegroundWindow();
        if (!oldForegroundWindow) {
            // A null foreground window is not an API error.
            return;
        }
        MONITORINFOEXW activeMonitor = getMonitorForWindow(oldForegroundWindow);
        // A hidden window cannot be brought to the front, therefore it is shown first.
        if (!::IsWindowVisible(hwnd)) {
            ::ShowWindow(hwnd, SW_SHOW);
        }
        if (isMinimized(hwnd)) {
            // A minimized window is restored.
            ::ShowWindow(hwnd, SW_RESTORE);
            // Moves the restored window to the monitor of the previous foreground window.
            moveWindowToMonitor(hwnd, activeMonitor);
            /*
             * A restored window always becomes the foreground window, which makes the remaining
             * steps unnecessary.
             */
            return;
        }
        /*
         * The window is not minimized and is brought to the front explicitly. A message to the
         * current foreground window first checks whether its thread hangs.
         */
        if (!::SendMessageTimeoutW(oldForegroundWindow, WM_NULL, 0, 0,
                                   SMTO_BLOCK | SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 1000,
                                   nullptr)) {
            // The foreground window hangs, and the window cannot be activated.
            return;
        }
        DWORD windowThreadProcessId = ::GetWindowThreadProcessId(oldForegroundWindow, nullptr);
        DWORD currentThreadId = ::GetCurrentThreadId();
        /*
         * Windows changes the Z order only for a window of the foreground thread. Attaching the
         * input of this thread to the foreground thread lifts the restriction.
         */
        ::AttachThreadInput(windowThreadProcessId, currentThreadId, TRUE);

        [[maybe_unused]] const auto &cleaner =
            qScopeGuard([windowThreadProcessId, currentThreadId]() {
                ::AttachThreadInput(windowThreadProcessId, currentThreadId, FALSE);
            });

        ::BringWindowToTop(hwnd);
        // Activating the window also switches to the virtual desktop of the window.
        ::SetActiveWindow(hwnd);
        // Moves the window to the monitor of the previous foreground window.
        moveWindowToMonitor(hwnd, activeMonitor);
    }

    /*
     * Returns false if the user cancels the menu or the window is replaced while the menu is open,
     * and true otherwise.
     */
    static bool showSystemMenu_sys(Win32WindowContext *context, HWND hWnd, const POINT &pos,
                                   const bool selectFirstEntry, const bool fixedSize) {
        Q_ASSERT(hWnd);
        const ManagedWindowGuard guard(context, hWnd);
        HMENU hMenu = ::GetSystemMenu(hWnd, FALSE);
        if (!hMenu) {
            /*
             * The window has no system menu, most likely because it lacks WS_SYSMENU. The case is
             * not an error, and the function returns early.
             */
            return true;
        }

        const auto windowStyles = ::GetWindowLongPtrW(hWnd, GWL_STYLE);
        const bool allowMaximize = windowStyles & WS_MAXIMIZEBOX;
        const bool allowMinimize = windowStyles & WS_MINIMIZEBOX;

        const bool maxOrFull = isMaximized(hWnd) || isFullScreen(hWnd);
        ::EnableMenuItem(hMenu, SC_CLOSE, (MF_BYCOMMAND | MFS_ENABLED));
        ::EnableMenuItem(
            hMenu, SC_MAXIMIZE,
            (MF_BYCOMMAND |
             ((maxOrFull || fixedSize || !allowMaximize) ? MFS_DISABLED : MFS_ENABLED)));
        ::EnableMenuItem(
            hMenu, SC_RESTORE,
            (MF_BYCOMMAND |
             ((maxOrFull && !fixedSize && allowMaximize) ? MFS_ENABLED : MFS_DISABLED)));
        /*
         * The first menu item is highlighted if the keyboard opens the menu, because Windows
         * provides no function that preselects a menu item. A highlighted item is not selected,
         * therefore Windows draws a second highlight for the selected item when the mouse or the
         * keyboard moves the selection, and the first highlight remains. No solution for the second
         * highlight is known.
         */
        ::HiliteMenuItem(hWnd, hMenu, SC_RESTORE,
                         (MF_BYCOMMAND | (selectFirstEntry ? MFS_HILITE : MFS_UNHILITE)));
        ::EnableMenuItem(hMenu, SC_MINIMIZE,
                         (MF_BYCOMMAND | (allowMinimize ? MFS_ENABLED : MFS_DISABLED)));
        ::EnableMenuItem(hMenu, SC_SIZE,
                         (MF_BYCOMMAND | ((maxOrFull || fixedSize) ? MFS_DISABLED : MFS_ENABLED)));
        ::EnableMenuItem(hMenu, SC_MOVE, (MF_BYCOMMAND | (maxOrFull ? MFS_DISABLED : MFS_ENABLED)));

        /*
         * The default menu item appears in bold. A menu has at most one default item, and the item
         * ID UINT_MAX clears the default item.
         */
        UINT defaultItemId = UINT_MAX;
        if (isWin11OrGreater()) {
            if (maxOrFull) {
                defaultItemId = SC_RESTORE;
            } else {
                defaultItemId = SC_MAXIMIZE;
            }
        }
        if (defaultItemId == UINT_MAX) {
            defaultItemId = SC_CLOSE;
        }
        ::SetMenuDefaultItem(hMenu, defaultItemId, FALSE);

        // The system menu opens at the requested position.
        const auto result = ::TrackPopupMenu(
            hMenu,
            (TPM_RETURNCMD | (QGuiApplication::isRightToLeft() ? TPM_RIGHTALIGN : TPM_LEFTALIGN) |
             TPM_RIGHTBUTTON),
            pos.x, pos.y, 0, hWnd, nullptr);

        if (!guard.isCurrent())
            return false;

        /*
         * The highlight of the first menu item is removed after the menu closes, because it
         * otherwise remains.
         */
        ::HiliteMenuItem(hWnd, hMenu, SC_RESTORE, (MF_BYCOMMAND | MFS_UNHILITE));

        if (!result) {
            // The user canceled the menu.
            return false;
        }

        // The command that the user chose is sent to the window.
        ::PostMessageW(hWnd, WM_SYSCOMMAND, result, 0);
        return true;
    }

    static inline constexpr Win32WindowContext::WindowPart getHitWindowPart(int hitTestResult) {
        switch (hitTestResult) {
            case HTCLIENT:
                return Win32WindowContext::ClientArea;
            case HTCAPTION:
                return Win32WindowContext::TitleBar;
            case HTSYSMENU:
            case HTHELP:
            case HTREDUCE:
            case HTZOOM:
            case HTCLOSE:
                return Win32WindowContext::ChromeButton;
            case HTLEFT:
            case HTRIGHT:
            case HTTOP:
            case HTTOPLEFT:
            case HTTOPRIGHT:
            case HTBOTTOM:
            case HTBOTTOMLEFT:
            case HTBOTTOMRIGHT:
                return Win32WindowContext::ResizeBorder;
            case HTBORDER:
                return Win32WindowContext::FixedBorder;
            default:
                break;
        }
        return Win32WindowContext::Outside;
    }

    static bool isValidWindow(HWND hWnd, bool checkVisible, bool checkTopLevel) {
        Q_ASSERT(hWnd);
        if (!::IsWindow(hWnd)) {
            return false;
        }
        const LONG_PTR styles = ::GetWindowLongPtrW(hWnd, GWL_STYLE);
        if (styles & WS_DISABLED) {
            return false;
        }
        const LONG_PTR exStyles = ::GetWindowLongPtrW(hWnd, GWL_EXSTYLE);
        if (exStyles & WS_EX_TOOLWINDOW) {
            return false;
        }
        RECT rect{};
        if (!::GetWindowRect(hWnd, &rect)) {
            return false;
        }
        if ((rect.left >= rect.right) || (rect.top >= rect.bottom)) {
            return false;
        }
        if (checkVisible) {
            if (!::IsWindowVisible(hWnd)) {
                return false;
            }
        }
        if (checkTopLevel) {
            if (::GetAncestor(hWnd, GA_ROOT) != hWnd) {
                return false;
            }
        }
        return true;
    }

    static inline constexpr bool isNonClientMessage(const UINT message) {
        if (((message >= WM_NCCREATE) && (message <= WM_NCACTIVATE)) ||
            ((message >= WM_NCMOUSEMOVE) && (message <= WM_NCMBUTTONDBLCLK)) ||
            ((message >= WM_NCXBUTTONDOWN) && (message <= WM_NCXBUTTONDBLCLK))
            || ((message >= WM_NCPOINTERUPDATE) && (message <= WM_NCPOINTERUP))
            || ((message == WM_NCMOUSEHOVER) || (message == WM_NCMOUSELEAVE))) {
            return true;
        } else {
            return false;
        }
    }

    static MSG createMessageBlock(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
        Q_ASSERT(hWnd);

        MSG msg{};
        msg.hwnd = hWnd;
        msg.message = message;
        msg.wParam = wParam;
        msg.lParam = lParam;

        const DWORD dwScreenPos = ::GetMessagePos();
        msg.pt.x = GET_X_LPARAM(dwScreenPos);
        msg.pt.y = GET_Y_LPARAM(dwScreenPos);
        if (!isNonClientMessage(message)) {
            ::ScreenToClient(hWnd, &msg.pt);
        }

        msg.time = ::GetMessageTime();
        return msg;
    }

    static inline constexpr bool isInputMessage(UINT m) {
        switch (m) {
            case WM_IME_STARTCOMPOSITION:
            case WM_IME_ENDCOMPOSITION:
            case WM_IME_COMPOSITION:
            case WM_INPUT:
            case WM_TOUCH:
            case WM_MOUSEHOVER:
            case WM_MOUSELEAVE:
            case WM_NCMOUSEHOVER:
            case WM_NCMOUSELEAVE:
            case WM_SIZING:
            case WM_MOVING:
            case WM_SYSCOMMAND:
            case WM_COMMAND:
            case WM_DWMNCRENDERINGCHANGED:
            case WM_PAINT:
                return true;
            default:
                break;
        }
        return (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) ||
               (m >= WM_NCMOUSEMOVE && m <= WM_NCXBUTTONDBLCLK) ||
               (m >= WM_KEYFIRST && m <= WM_KEYLAST);
    }

    static inline QByteArray nativeEventType() {
        return QByteArrayLiteral("windows_generic_MSG");
    }

    // Dispatch to QAbstractEventDispatcher
    static bool filterNativeEvent(MSG *msg, LRESULT *result) {
        Q_ASSERT(msg);
        Q_ASSERT(result);
        auto dispatcher = QAbstractEventDispatcher::instance();
        QT_NATIVE_EVENT_RESULT_TYPE filterResult = *result;
        if (dispatcher && dispatcher->filterNativeEvent(nativeEventType(), msg, &filterResult)) {
            *result = LRESULT(filterResult);
            return true;
        }
        return false;
    }

    // Dispatch to QWindowSystemInterface
    static bool filterNativeEvent(QWindow *window, MSG *msg, LRESULT *result) {
        Q_ASSERT(window);
        Q_ASSERT(msg);
        Q_ASSERT(result);
        QT_NATIVE_EVENT_RESULT_TYPE filterResult = *result;
        if (QWindowSystemInterface::handleNativeEvent(window, nativeEventType(), msg,
                                                      &filterResult)) {
            *result = LRESULT(filterResult);
            return true;
        }
        return false;
    }

    static inline bool forwardFilteredEvent(QWindow *window, HWND hWnd, UINT message, WPARAM wParam,
                                            LPARAM lParam, LRESULT *result) {
        Q_ASSERT(window);
        Q_ASSERT(hWnd);
        Q_ASSERT(result);

        MSG msg = createMessageBlock(hWnd, message, wParam, lParam);

        /*
         * https://github.com/qt/qtbase/blob/e26a87f1ecc40bc8c6aa5b889fce67410a57a702/src/plugins/platforms/windows/qwindowscontext.cpp#L1025
         * The implementation matches the Windows platform plugin of Qt.
         */

        /*
         * The native event filters run here. Input messages that
         * QEventDispatcherWin32::processEvents() sends are excluded, as described in QTBUG-67095.
         */
        if (!isInputMessage(msg.message) && filterNativeEvent(&msg, result))
            return true;

        auto platformWindow = window->handle();
        if (platformWindow && filterNativeEvent(platformWindow->window(), &msg, result))
            return true;

        return false;
    }

    /*
     * https://github.com/qt/qtbase/blob/e26a87f1ecc40bc8c6aa5b889fce67410a57a702/src/plugins/platforms/windows/qwindowscontext.cpp#L1556
     *
     * QWindowsContext::windowsProc() passes the messages to all global native event filters. The
     * hooked window procedure has already handled some of them, which Qt does not know, and Qt
     * would call DefWindowProc() for them. A global native event filter therefore forwards the
     * result of the hooked procedure, which tells Qt whether a message was handled. Qt handles
     * window messages only in the main thread, which makes the global state safe.
     */
    class WindowsNativeEventFilter : public AppNativeEventFilter {
    public:
        struct MessageContext {
            QPointer<Win32WindowContext> context;
            HWND hwnd;
            UINT message;
            WPARAM wParam;
            LPARAM lParam;
        };

        bool nativeEventFilter(const QByteArray &eventType, void *message,
                               QT_NATIVE_EVENT_RESULT_TYPE *result) override {
            Q_UNUSED(eventType)

            // Qt passes null pointers on some machines.
            if (!result || !message) {
                return false;
            }

            auto msg = static_cast<const MSG *>(message);
            switch (msg->message) {
                case WM_NCCALCSIZE: {
                    /*
                     * https://github.com/qt/qtbase/blob/e26a87f1ecc40bc8c6aa5b889fce67410a57a702/src/plugins/platforms/windows/qwindowscontext.cpp#L1546
                     *
                     * Qt reads the unprocessed data of WM_NCCALCSIZE, therefore the message is
                     * processed after Qt has read it.
                     *
                     * Only the message of the managed window itself is handled. While its hooked
                     * window procedure is on the stack, Qt can lay out the widgets synchronously,
                     * for example when Windows maximizes or restores the window after a double
                     * click on the caption, Win+Up or snapping, and native child windows then
                     * receive WM_NCCALCSIZE as well. These windows keep the default handling,
                     * because the frame adjustments of the top-level window would otherwise shift
                     * their client area.
                     *
                     * See https://github.com/stdware/qwindowkit/issues/256
                     */
                    const auto frame = currentMessage;
                    const auto ctx = frame ? frame->context.data() : nullptr;
                    const auto entry = g_wndProcHash->value(msg->hwnd);
                    if (ctx && frame->hwnd == msg->hwnd && frame->message == msg->message &&
                        frame->wParam == msg->wParam && frame->lParam == msg->lParam && entry &&
                        !entry->destroying && entry->context == ctx && ctx->window() &&
                        ctx->windowId() == reinterpret_cast<WId>(msg->hwnd)) {
                        LRESULT res;
                        if (ctx->nonClientCalcSizeHandler(msg->hwnd, msg->message, msg->wParam,
                                                          msg->lParam, &res)) {
                            *result = decltype(*result)(res);
                            return true;
                        }
                    }
                    break;
                }

                    /*
                     * case WM_NCHITTEST: {
                     *     // The child window must return HTTRANSPARENT when processing
                     *     // WM_NCHITTEST for the parent window to receive WM_NCHITTEST.
                     *     if (!currentMessage || !currentMessage->context) {
                     *         auto rootHWnd = ::GetAncestor(msg->hwnd, GA_ROOT);
                     *         if (rootHWnd != msg->hwnd) {
                     *             if (auto ctx = g_wndProcHash->value(rootHWnd)) {
                     *                 *result = HTTRANSPARENT;
                     *                 return true;
                     *             }
                     *         }
                     *     }
                     *     break;
                     * }
                     */
            }
            return false;
        }

        static inline WindowsNativeEventFilter *instance = nullptr;
        /*
         * Points into the stack of the synchronous window procedure. Each frame has its own guarded
         * context, therefore a nested message cannot overwrite or revive the owner of an outer
         * frame.
         */
        static inline const MessageContext *currentMessage = nullptr;

        static inline void install() {
            if (instance) {
                return;
            }
            instance = new WindowsNativeEventFilter();
        }

        static inline void uninstall() {
            if (!instance) {
                return;
            }
            delete std::exchange(instance, nullptr);
        }
    };

    /*
     * https://github.com/qt/qtbase/blob/e26a87f1ecc40bc8c6aa5b889fce67410a57a702/src/plugins/platforms/windows/qwindowscontext.cpp#L1025
     * Qt filters some messages before it passes the remaining messages to the event dispatcher.
     * The Snap Layout of Windows 11 requires the handling of non-client messages that this
     * filtering removes, and the platform plugin of Qt offers no way to change the filtering.
     * QWindowKit therefore replaces the window procedure of the Qt windows. The hooked procedure
     * receives every message before Qt, rebuilds the MSG structure, and passes it to the window
     * context. The system menu does not depend on the native implementation, therefore its
     * handling is separate and always takes place in this procedure.
     *
     * Event flow of Qt without the hook:
     *      [Entry]             Windows Message Queue
     *                          |
     *      [Qt Window Proc]    qwindowscontext.cpp#L1547: qWindowsWndProc()
     *                              ```
     *                              const bool handled = QWindowsContext::instance()->windowsProc
     *                                  (hwnd, message, et, wParam, lParam, &result,
     *                                  &platformWindow);
     *                              ```
     *                          |
     *      [Non-Input Filter]  qwindowscontext.cpp#L1025: QWindowsContext::windowsProc()
     *                              ```
     *                              if (!isInputMessage(msg.message) &&
     *                                  filterNativeEvent(&msg, result))
     *                                  return true;
     *                              ```
     *                          |
     *      [User Filter]       qwindowscontext.cpp#L1588: QWindowsContext::windowsProc()
     *                              ```
     *                              QAbstractEventDispatcher *dispatcher =
     *                              QAbstractEventDispatcher::instance();
     *                              qintptr filterResult = 0;
     *                              if (dispatcher &&
     *                              dispatcher->filterNativeEvent(nativeEventType(), msg,
     *                              &filterResult)) {
     *                                  *result = LRESULT(filterResult);
     *                                  return true;
     *                              }
     *                              ```
     *                          |
     *      [Extra work]        The rest of QWindowsContext::windowsProc() and qWindowsWndProc()
     *
     * The global native event filters receive only the non-input messages. Every message reaches
     * QWidget::nativeEvent() of the widget as a local filter, which would require a class derived
     * from QWidget of the application. The window procedure is hooked instead, so that neither
     * restriction applies.
     */

    extern "C" LRESULT QT_WIN_CALLBACK QWKHookedWndProc(HWND hWnd, UINT message, WPARAM wParam,
                                                        LPARAM lParam) {
        Q_ASSERT(hWnd);
        if (!hWnd) {
            return FALSE;
        }

        const auto entry = g_wndProcHash->value(hWnd);
        const WindowsNativeEventFilter::MessageContext frame{
            entry && !entry->destroying && message != WM_NCDESTROY ? entry->context
                                                                   : QPointer<Win32WindowContext>{},
            hWnd, message, wParam, lParam};
        const auto previousMessage = WindowsNativeEventFilter::currentMessage;
        WindowsNativeEventFilter::currentMessage = &frame;
        const auto contextCleaner = qScopeGuard(
            [previousMessage] { WindowsNativeEventFilter::currentMessage = previousMessage; });
        if (!entry) {
            return ::DefWindowProcW(hWnd, message, wParam, lParam);
        }
        const auto previousProc = entry->previousProc;
        // WM_NCDESTROY always reaches the original procedure chain, also after the agent is gone.
        if (message == WM_NCDESTROY) {
            entry->destroying = true;
            const auto cleanup = qScopeGuard([hWnd, entry] {
                if (g_wndProcHash->value(hWnd) == entry) {
                    g_wndProcHash->remove(hWnd);
                }
                if (g_wndProcHash->isEmpty()) {
                    WindowsNativeEventFilter::uninstall();
                }
            });
            return ::CallWindowProcW(previousProc, hWnd, message, wParam, lParam);
        }

        // The QWindow can be destroyed before the WinIdChange event arrives.
        auto ctx = entry->context.data();
        if (!ctx || !ctx->window()) {
            return ::CallWindowProcW(previousProc, hWnd, message, wParam, lParam);
        }

        /*
         * Qt processes WM_NCCALCSIZE itself, therefore the message is forwarded immediately and
         * handled in the native event filter.
         */
        if (message == WM_NCCALCSIZE) {
            return ::CallWindowProcW(previousProc, hWnd, message, wParam, lParam);
        }

        // The hooked procedure runs first, and its result is saved.
        const ManagedWindowGuard guard(ctx, hWnd);
        LRESULT result;
        const bool handled = ctx->windowProc(hWnd, message, wParam, lParam, &result);
        if (!guard.isCurrent())
            return result;
        if (handled) {
            /*
             * https://github.com/stdware/qwindowkit/issues/45
             * The message is forwarded to the native event filters of the application, which can
             * require some of the messages.
             */
            std::ignore =
                forwardFilteredEvent(ctx->window(), hWnd, message, wParam, lParam, &result);
            return result;
        }

        // Dispatch continues.
        return ::CallWindowProcW(previousProc, hWnd, message, wParam, lParam);
    }

    template <typename IsCurrent>
    static inline void addManagedWindow(QWindow *window, HWND hWnd, Win32WindowContext *ctx,
                                        const IsCurrent &isCurrent) {
        Q_ASSERT(window);
        Q_ASSERT(hWnd);
        Q_ASSERT(ctx);

        /*
         * Qt creates a decorated HWND from its requested client geometry before the hook of
         * WM_NCCALCSIZE is installed. Removing the non-client area while keeping the size of the
         * HWND would turn the former frame into additional client pixels, at the first setup and at
         * every recreation.
         */
        RECT clientRect{};
        RECT frameRect{};
        const bool preserveClientGeometry = !isSystemBorderEnabled() &&
            ::GetClientRect(hWnd, &clientRect) &&
            ::GetWindowRect(hWnd, &frameRect);

        if (isSystemBorderEnabled()) {
            // Informs Qt that the window has custom margins.
            setInternalWindowFrameMargins(window, QMargins(0, -getTitleBarHeight(hWnd), 0, 0));
            if (!isCurrent())
                return;
        }

        auto entry = g_wndProcHash->value(hWnd);
        if (entry) {
            /*
             * The hooked procedure is already part of the chain of this HWND. Installing it again
             * over a later subclass would create a cycle in the chain.
             */
            if (entry->destroying || (entry->context && entry->context != ctx)) {
                qWarning("QWindowKit: window already managed or being destroyed");
                return;
            }
        } else {
            entry = std::make_shared<ManagedWindow>();
            ::SetLastError(ERROR_SUCCESS);
            entry->previousProc = reinterpret_cast<WNDPROC>(::SetWindowLongPtrW(
                hWnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(QWKHookedWndProc)));
            if (!entry->previousProc) {
                qWarning("QWindowKit: failed to subclass window (error %lu)", ::GetLastError());
                return;
            }
            g_wndProcHash->insert(hWnd, entry);
        }
        entry->context = ctx;

        // Installation of the global native event filter
        WindowsNativeEventFilter::install();

        /*
         * A WM_NCCALCSIZE is forced, because the title bar otherwise becomes visible while Qt
         * recreates the window, for example in setWindowFlags(). Users of the library observed the
         * issue.
         */
        if (preserveClientGeometry && isWindowNoState(hWnd)) {
            ::SetWindowPos(hWnd, nullptr, frameRect.left, frameRect.top,
                           RECT_WIDTH(clientRect), RECT_HEIGHT(clientRect),
                           SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        } else {
            triggerFrameChange(hWnd);
        }
    }

    static inline void removeManagedWindow(HWND hWnd, Win32WindowContext *ctx) {
        Q_ASSERT(hWnd);

        const auto entry = g_wndProcHash->value(hWnd);
        // An old context must not remove a new registration for a reused HWND.
        if (!entry || entry->context != ctx)
            return;
        entry->context = nullptr;

        /*
         * A later subclass is never unlinked. The original procedure remains available until the
         * hook can be removed, or until WM_NCDESTROY retires the entry of this HWND.
         */
        if (!::IsWindow(hWnd)) {
            g_wndProcHash->remove(hWnd);
        } else if (!entry->destroying && reinterpret_cast<WNDPROC>(::GetWindowLongPtrW(
                                             hWnd, GWLP_WNDPROC)) == QWKHookedWndProc) {
            ::SetLastError(ERROR_SUCCESS);
            if (::SetWindowLongPtrW(hWnd, GWLP_WNDPROC,
                                    reinterpret_cast<LONG_PTR>(entry->previousProc))) {
                g_wndProcHash->remove(hWnd);
            } else {
                qWarning("QWindowKit: failed to restore window procedure (error %lu)",
                         ::GetLastError());
            }
        }

        // The event filter is removed after all windows are destroyed.
        if (g_wndProcHash->empty()) {
            WindowsNativeEventFilter::uninstall();
        }
    }

    Win32WindowContext::Win32WindowContext() = default;

    Win32WindowContext::~Win32WindowContext() {
        if (m_windowId) {
            removeManagedWindow(reinterpret_cast<HWND>(m_windowId), this);
        }
    }

    QString Win32WindowContext::key() const {
        return QStringLiteral("win32");
    }

    void Win32WindowContext::raiseWindow() {
        if (!m_windowId)
            return;
        m_delegate->setWindowVisible(m_host, true);
        const auto hwnd = reinterpret_cast<HWND>(m_windowId);
        bringWindowToFront(hwnd);
    }

    void Win32WindowContext::showSystemMenu(const QPoint &pos) {
        if (!m_windowId)
            return;
        auto hWnd = reinterpret_cast<HWND>(m_windowId);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        const QPoint nativeGlobalPos = QHighDpi::toNativeGlobalPosition(pos, m_windowHandle.data());
#else
        const QPoint nativeGlobalPos = QHighDpi::toNativePixels(pos, m_windowHandle.data());
#endif
        std::ignore =
            showSystemMenu_sys(this, hWnd, qpoint2point(nativeGlobalPos), false, isHostSizeFixed());
    }

#if QWINDOWKIT_CONFIG(ENABLE_WINDOWS_SYSTEM_BORDERS)
    QColor Win32WindowContext::windows10BorderColor() const {
        if (!m_windowId || !m_windowHandle)
            return {};
        const auto hwnd = reinterpret_cast<HWND>(m_windowId);
        const bool dark = isDarkThemeActive() && isDarkWindowFrameEnabled(hwnd);
        if (m_delegate->isWindowActive(m_host)) {
            return isWindowFrameBorderColorized()
                       ? getAccentColor()
                       : QColor(dark ? kWindowsColorSet.activeDark : kWindowsColorSet.activeLight);
        }
        return QColor(dark ? kWindowsColorSet.inactiveDark : kWindowsColorSet.inactiveLight);
    }

    void Win32WindowContext::drawWindows10BorderNative() {
        if (!m_windowId)
            return;

        /*
         * https://github.com/microsoft/terminal/blob/71a6f26e6ece656084e87de1a528c4a8072eeabd/src/cascadia/WindowsTerminal/NonClientIslandWindow.cpp#L1025
         * https://docs.microsoft.com/en-us/windows/win32/dwm/customframe#extending-the-client-frame
         *
         * A black rectangle makes DWM show the native top border.
         */
        QWK::drawWindows10BorderNative(reinterpret_cast<HWND>(m_windowId));
    }

    void Win32WindowContext::setWindows10BorderActive(bool active) {
        if (!m_windowId)
            return;
        windows10BorderInactive = !active;
        applyFrameMargins(effectiveExtraMargins(
            windowAttribute(QStringLiteral("extra-margins")).value<QMargins>()));
    }
#endif

    QVariant Win32WindowContext::windowAttribute(const QString &key) const {
        if (key == QStringLiteral("window-rect")) {
            if (!m_windowId)
                return {};

            RECT frame{};
            auto hwnd = reinterpret_cast<HWND>(m_windowId);
            // According to MSDN, WS_OVERLAPPED is not allowed for AdjustWindowRect.
            auto style = static_cast<DWORD>(::GetWindowLongPtrW(hwnd, GWL_STYLE) & ~WS_OVERLAPPED);
            auto exStyle = static_cast<DWORD>(::GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
            const DynamicApis &apis = DynamicApis::instance();
            if (apis.pAdjustWindowRectExForDpi) {
                apis.pAdjustWindowRectExForDpi(&frame, style, FALSE, exStyle,
                                               getDpiForWindow(hwnd));
            } else {
                ::AdjustWindowRectEx(&frame, style, FALSE, exStyle);
            }
            return QVariant::fromValue(rect2qrect(frame));
        }

        if (key == QStringLiteral("win10-border-needed")) {
            return isSystemBorderEnabled() && !isWin11OrGreater();
        }

        if (key == QStringLiteral("windows-system-border-enabled")) {
            return isSystemBorderEnabled();
        }

        if (key == QStringLiteral("border-thickness")) {
            return m_windowId
                       ? getWindowFrameBorderThickness(reinterpret_cast<HWND>(m_windowId))
                       : 0;
        }

        if (key == QStringLiteral("title-bar-height")) {
            return m_windowId ? getTitleBarHeight(reinterpret_cast<HWND>(m_windowId)) : 0;
        }
        return AbstractWindowContext::windowAttribute(key);
    }

    void Win32WindowContext::winIdChanged(WId winId, WId oldWinId) {
        appliedFrameMargins = {};
        ++frameMarginsRevision;
        const QPointer<Win32WindowContext> self(this);
        const auto revision = m_windowRevision;
        const auto isCurrent = [self, revision] {
            return self && self->m_windowRevision == revision;
        };
        // Reset of the context data
        mouseLeaveBlocked = false;
        lastHitTestResult = WindowPart::Outside;
        lastHitTestResultRaw = HTNOWHERE;
        iconButtonClickTime = 0;
        iconButtonClickLevel = 0;
        windows10BorderInactive = false;

        // Release of the resources of the previous window if its window id is valid
        if (oldWinId) {
            const auto oldHWnd = reinterpret_cast<HWND>(oldWinId);
            if (!restoringFrameRectAfterWinIdChange && isValidWindow(oldHWnd, false, true) &&
                isWindowNoState(oldHWnd)) {
                hasFrameRectBeforeWinIdChange =
                    ::GetWindowRect(oldHWnd, &frameRectBeforeWinIdChange) != FALSE;
            }
            removeManagedWindow(oldHWnd, this);
        }
        if (!winId) {
            QTimer::singleShot(0, this, [this]() {
                if (!m_windowId) {
                    hasFrameRectBeforeWinIdChange = false;
                    hasPendingFrameRectAfterWinIdChange = false;
                }
            });
            return;
        }

        // Installation of the window hook
        auto hWnd = reinterpret_cast<HWND>(winId);
        if (!isSystemBorderEnabled() &&
            !windowAttribute(QStringLiteral("extra-margins")).isValid()) {
            static auto margins = QVariant::fromValue(QMargins(1, 1, 1, 1));

            /*
             * Without the system border, the window loses its shadow. If DWM composition is
             * enabled, the frame must be extended by at least 1 pixel, otherwise the extension has
             * no effect.
             *
             * The default margins are installed only once. The cached margins of the user and the
             * order of the materials survive the recreation of the native window and are applied
             * again below.
             */
            setWindowAttribute(QStringLiteral("extra-margins"), margins);
            if (!isCurrent())
                return;
        }

        /*
         * WS_SYSMENU is removed, because the icons of the native system buttons otherwise appear if
         * Mica is enabled and the title bar is transparent.
         */
        {
            auto style = ::GetWindowLongPtrW(hWnd, GWL_STYLE);
            if (isSystemBorderEnabled()) {
                ::SetWindowLongPtrW(hWnd, GWL_STYLE, style & (~WS_SYSMENU));
            } else {
                ::SetWindowLongPtrW(hWnd, GWL_STYLE,
                                    (style | WS_THICKFRAME | WS_CAPTION) & (~WS_SYSMENU));
            }
        }

        if (!isCurrent())
            return;
        // Registration of the managed window
        addManagedWindow(m_windowHandle, hWnd, this, isCurrent);
        if (!isCurrent())
            return;

        if (hasFrameRectBeforeWinIdChange && !restoringFrameRectAfterWinIdChange) {
            pendingFrameRectAfterWinIdChange = frameRectBeforeWinIdChange;
            hasPendingFrameRectAfterWinIdChange = true;
            const RECT expectedFrameRect = pendingFrameRectAfterWinIdChange;
            hasFrameRectBeforeWinIdChange = false;

            QTimer::singleShot(0, this, [this, winId, expectedFrameRect]() {
                if (m_windowId != winId || !m_windowHandle) {
                    return;
                }

                const auto hWnd = reinterpret_cast<HWND>(m_windowId);
                if (!isValidWindow(hWnd, false, true) || !isWindowNoState(hWnd)) {
                    hasPendingFrameRectAfterWinIdChange = false;
                    return;
                }

                RECT currentFrameRect{};
                if (!::GetWindowRect(hWnd, &currentFrameRect)) {
                    hasPendingFrameRectAfterWinIdChange = false;
                    return;
                }

                if (!isLikelyFrameDriftAfterWinIdChange(hWnd, expectedFrameRect,
                                                        currentFrameRect)) {
                    hasPendingFrameRectAfterWinIdChange = false;
                    return;
                }

                restoringFrameRectAfterWinIdChange = true;
                ::SetWindowPos(hWnd, nullptr, expectedFrameRect.left, expectedFrameRect.top, 0, 0,
                               SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
                restoringFrameRectAfterWinIdChange = false;
                hasPendingFrameRectAfterWinIdChange = false;
            });
        }
    }

    bool Win32WindowContext::windowProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam,
                                        LRESULT *result) {
        Q_ASSERT(hWnd);
        Q_ASSERT(result);

        *result = FALSE;

        /*
         * These messages are not handled, because handling them crashes. WM_QUIT is never posted to
         * a window procedure.
         */
        switch (message) {
            case WM_DESTROY:
            case WM_CLOSE:
            case WM_NCDESTROY:
            // Undocumented messages:
            case WM_UAHDESTROYWINDOW:
            case WM_UNREGISTER_WINDOW_SERVICES:
                return false;
            default:
                break;
        }

        if (!isValidWindow(hWnd, false, true)) {
            return false;
        }

        if (message == WM_WINDOWPOSCHANGING && hasPendingFrameRectAfterWinIdChange &&
            !restoringFrameRectAfterWinIdChange) {
            auto pos = reinterpret_cast<WINDOWPOS *>(lParam);
            if (pos && !(pos->flags & SWP_NOMOVE)) {
                RECT candidateFrameRect{};
                candidateFrameRect.left = pos->x;
                candidateFrameRect.top = pos->y;
                if (pos->flags & SWP_NOSIZE) {
                    RECT currentFrameRect{};
                    if (::GetWindowRect(hWnd, &currentFrameRect)) {
                        candidateFrameRect.right =
                            candidateFrameRect.left + RECT_WIDTH(currentFrameRect);
                        candidateFrameRect.bottom =
                            candidateFrameRect.top + RECT_HEIGHT(currentFrameRect);
                    }
                } else {
                    candidateFrameRect.right = candidateFrameRect.left + pos->cx;
                    candidateFrameRect.bottom = candidateFrameRect.top + pos->cy;
                }

                if (candidateFrameRect.right > candidateFrameRect.left &&
                    candidateFrameRect.bottom > candidateFrameRect.top &&
                    isLikelyFrameDriftAfterWinIdChange(hWnd, pendingFrameRectAfterWinIdChange,
                                                       candidateFrameRect)) {
                    pos->x = pendingFrameRectAfterWinIdChange.left;
                    pos->y = pendingFrameRectAfterWinIdChange.top;
                }
            }
        }

        // Snap Layout
        if (snapLayoutHandler(hWnd, message, wParam, lParam, result)) {
            return true;
        }

        // Main implementation
        if (customWindowHandler(hWnd, message, wParam, lParam, result)) {
            return true;
        }

        // System menu
        if (!noSystemMenu && systemMenuHandler(hWnd, message, wParam, lParam, result)) {
            return true;
        }

        // Forwarding to the native event filters of the application
        if (!m_nativeDispatch.isEmpty()) {
            MSG msg = createMessageBlock(hWnd, message, wParam, lParam);
            QT_NATIVE_EVENT_RESULT_TYPE res = 0;
            if (nativeDispatch(nativeEventType(), &msg, &res)) {
                *result = LRESULT(res);
                return true;
            }
        }
        return false; // Not handled
    }

    bool Win32WindowContext::extendFrameMargins(const QMargins &margins) {
        const auto nativeMargins = qmargins2margins(margins);
        return SUCCEEDED(DynamicApis::instance().pDwmExtendFrameIntoClientArea(
            reinterpret_cast<HWND>(m_windowId), &nativeMargins));
    }

    bool Win32WindowContext::applyFrameMargins(const QMargins &margins) {
        const QPointer<Win32WindowContext> self(this);
        const auto windowRevision = m_windowRevision;
        const auto revision = frameMarginsRevision;
        const bool applied = extendFrameMargins(margins);
        if (!self || m_windowRevision != windowRevision || frameMarginsRevision != revision)
            return false;
        if (applied) {
            appliedFrameMargins = margins;
            ++frameMarginsRevision;
        }
        return applied;
    }

    bool Win32WindowContext::supportsSystemBackdrop() const {
        /*
         * The official API is used from its documented minimum build. Earlier builds use the
         * private ACCENT_POLICY path instead of rejecting the attribute.
         */
        return isWin1122H2OrGreater();
    }

    HRESULT Win32WindowContext::querySystemBackdrop(int *type) const {
        return DynamicApis::instance().pDwmGetWindowAttribute(
            reinterpret_cast<HWND>(m_windowId), _DWMWA_SYSTEMBACKDROP_TYPE, type, sizeof(*type));
    }

    HRESULT Win32WindowContext::setSystemBackdrop(int type) {
        return setWindowDwmAttribute(_DWMWA_SYSTEMBACKDROP_TYPE, &type, sizeof(type));
    }

    bool Win32WindowContext::supportsLegacyMica() const {
        return isWin11OrGreater();
    }

    HRESULT Win32WindowContext::setWindowDwmAttribute(DWORD attribute, const void *value,
                                                      DWORD size) {
        return DynamicApis::instance().pDwmSetWindowAttribute(reinterpret_cast<HWND>(m_windowId),
                                                              attribute, value, size);
    }

    bool Win32WindowContext::setBlurBehind(bool enable) {
        if (isWin8OrGreater()) {
            if (!DynamicApis::instance().pSetWindowCompositionAttribute)
                return false;
            ACCENT_POLICY policy{};
            policy.dwAccentState = enable ? ACCENT_ENABLE_BLURBEHIND : ACCENT_DISABLED;
            return setAccentPolicy(policy);
        }
        DWM_BLURBEHIND blur{};
        blur.fEnable = enable;
        blur.dwFlags = DWM_BB_ENABLE;
        return SUCCEEDED(DynamicApis::instance().pDwmEnableBlurBehindWindow(
            reinterpret_cast<HWND>(m_windowId), &blur));
    }

    bool Win32WindowContext::supportsLegacyAcrylic() const {
        const auto &apis = DynamicApis::instance();
        return isWin11OrGreater() && apis.pSetWindowCompositionAttribute;
    }

    bool Win32WindowContext::setAccentPolicy(const ACCENT_POLICY &policy) {
        auto value = policy;
        WINDOWCOMPOSITIONATTRIBDATA data{WCA_ACCENT_POLICY, &value, sizeof(value)};
        return DynamicApis::instance().pSetWindowCompositionAttribute(
            reinterpret_cast<HWND>(m_windowId), &data);
    }

    QMargins Win32WindowContext::effectiveExtraMargins(QMargins margins) const {
        // A negative margin requests glass over the whole client area, which is not narrowed.
        if (windows10BorderInactive && margins.left() >= 0 && margins.top() >= 0 &&
            margins.right() >= 0 && margins.bottom() >= 0) {
            const auto frame = windowAttribute(QStringLiteral("window-rect")).toRect();
            /*
             * The inactive Windows 10 border requires the frame to be extended over the whole title
             * bar, because a transparent seam appears otherwise. The other edges of the application
             * and a larger top extension are preserved, and the temporary correction is not stored.
             */
            margins.setTop(qMax(margins.top(), -frame.top()));
        }
        return margins;
    }

    bool Win32WindowContext::windowAttributeChanged(const QString &key, const QVariant &attribute) {
        const auto hwnd = reinterpret_cast<HWND>(m_windowId);
        Q_ASSERT(hwnd);

        /*
         * Owned by the stack of the setter or the replay of the base class, therefore the object
         * remains usable if a synchronous Windows callback deletes the context.
         */
        const auto *change = m_attributeChange;
        const DynamicApis &apis = DynamicApis::instance();
        const bool material = key == QStringLiteral("mica") || key == QStringLiteral("mica-alt") ||
                              key == QStringLiteral("acrylic-material") ||
                              key == QStringLiteral("dwm-blur");
        auto revision = materialRevision;
        const auto isCurrent = [this, change, material, &revision]() {
            /*
             * The keys share native effects and margins. Successful nested effects, and the partial
             * state left by a failed nested rollback, are kept.
             */
            return change->isCurrent() && (!material || materialRevision == revision);
        };
        const auto ownMaterial = [this, &revision]() { revision = ++materialRevision; };
        const auto restoredMargins = [this]() {
            return effectiveExtraMargins(
                windowAttribute(QStringLiteral("extra-margins")).value<QMargins>());
        };
        /*
         * The frame is extended from the left edge only, because negative margins on all edges can
         * expose the original title bar in the accent color. A left margin of 65536 covers the
         * client area without an extension from the top, in Qt Widgets and in Qt Quick.
         */
        const QMargins materialMargins(65536, 0, 0, 0);
        const auto applyEffect = [this, &isCurrent,
                                  &ownMaterial](const QMargins &margins, const auto &setEffect,
                                                const char *effectName = "Effect") {
            /*
             * Neither the private Mica attribute nor ACCENT_POLICY can be read back reliably. The
             * margins are changed first, and the previous effect remains unchanged if the margin
             * change fails.
             */
            const auto previousMargins = appliedFrameMargins;
            if (!applyFrameMargins(margins) || !isCurrent())
                return false;
            const auto marginRevision = frameMarginsRevision;
            const bool accepted = setEffect();
            if (!isCurrent())
                return false;
            if (!accepted) {
                // A newer successful write of extra-margins in the callback is preserved.
                if (frameMarginsRevision == marginRevision) {
                    const bool restored = applyFrameMargins(previousMargins);
                    if (isCurrent() && !restored) {
                        ownMaterial();
                        qWarning("QWindowKit: %s margins rollback failed; retry the effect update.",
                                 effectName);
                    }
                }
                return false;
            }
            ownMaterial();
            return true;
        };
        const auto &effectBugWorkaround = [this, hwnd, change, &isCurrent]() {
            /*
             * The following workaround is required for Qt Quick windows only. It was found by
             * experiment, and the cause of the defect is unknown.
             */
            if (m_host->isWidgetType()) {
                return true;
            }

            static const char *kPropKey = "_qwk_effectBugWorkaround1";
            if (property(kPropKey).toBool()) {
                return true;
            }
            setProperty(kPropKey, true);
            if (!change->isWindowCurrent())
                return false;

            RECT rect{};
            ::GetWindowRect(hwnd, &rect);
            ::MoveWindow(hwnd, rect.left, rect.top, 1, 1, FALSE);
            if (!change->isWindowCurrent())
                return false;
            ::MoveWindow(hwnd, rect.right - 1, rect.bottom - 1, 1, 1, FALSE);
            if (!change->isWindowCurrent())
                return false;
            ::MoveWindow(hwnd, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                         FALSE);
            return isCurrent();
        };

        if (key == QStringLiteral("no-system-menu")) {
            noSystemMenu = attribute.toBool();
            return true;
        }

        if (key == QStringLiteral("extra-margins")) {
            return applyFrameMargins(effectiveExtraMargins(attribute.value<QMargins>()));
        }

        if (key == QStringLiteral("dark-mode")) {
            if (!isWin101809OrGreater())
                return false;
            const BOOL enable = attribute.toBool();
            const auto attr = isWin1020H1OrGreater() ? _DWMWA_USE_IMMERSIVE_DARK_MODE
                                                     : _DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1;
            /*
             * A failed write to the window is rejected before the menu policy of the process
             * changes.
             */
            if (FAILED(setWindowDwmAttribute(attr, &enable, sizeof(enable))) || !isCurrent())
                return false;
            if (isWin101903OrGreater())
                apis.pSetPreferredAppMode(enable ? PAM_AUTO : PAM_DEFAULT);
            else
                apis.pAllowDarkModeForApp(enable);
            if (!isCurrent())
                return false;
            apis.pFlushMenuThemes();
            return isCurrent();
        }

        if (key == QStringLiteral("mica") || key == QStringLiteral("mica-alt")) {
            const bool modern = supportsSystemBackdrop();
            if (!isCurrent())
                return false;
            if (!modern &&
                (key == QStringLiteral("mica-alt") || !supportsLegacyMica() || !isCurrent()))
                return false;
            const BOOL enable = attribute.toBool();
            const int backdrop = !enable                         ? _DWMSBT_AUTO
                                 : key == QStringLiteral("mica") ? _DWMSBT_MAINWINDOW
                                                                 : _DWMSBT_TABBEDWINDOW;
            if (!applyEffect(enable ? materialMargins : restoredMargins(), [&]() {
                    /*
                     * Build 22000 uses the undocumented Mica attribute 1029 for enabling and
                     * disabling. The minimum build of the official API does not apply to the
                     * attribute.
                     */
                    return SUCCEEDED(modern ? setSystemBackdrop(backdrop)
                                            : setWindowDwmAttribute(_DWMWA_MICA_EFFECT, &enable,
                                                                    sizeof(enable)));
                }))
                return false;
            return isCurrent() && effectBugWorkaround();
        }

        if (key == QStringLiteral("acrylic-material")) {
            const bool modern = supportsSystemBackdrop();
            if (!isCurrent())
                return false;
            if (!modern && (!supportsLegacyAcrylic() || !isCurrent())) {
                return false;
            }

            /*
             * Windows 11 21H2 uses the private ACCENT_POLICY, which works before build 22621,
             * unlike the official backdrop attribute. The gradient color is 0 in the #AABBGGRR
             * format. The luminosity flags are retained deliberately, and the effect is not
             * replaced by an ordinary blur.
             */
            ACCENT_POLICY requestedAccent{};
            requestedAccent.dwAccentState =
                attribute.toBool() ? ACCENT_ENABLE_ACRYLICBLURBEHIND : ACCENT_DISABLED;
            requestedAccent.dwAccentFlags =
                attribute.toBool() ? ACCENT_ENABLE_ACRYLIC_WITH_LUMINOSITY : ACCENT_NONE;
            const auto margins = attribute.toBool() ? materialMargins : restoredMargins();
            if (!modern) {
                if (!applyEffect(
                        margins, [&]() { return setAccentPolicy(requestedAccent); }, "Acrylic"))
                    return false;
                return effectBugWorkaround();
            }

            /*
             * The actual backdrop is recorded, because Mica, Mica Alt or the application can have
             * set it, and the cached acrylic value cannot describe it.
             */
            int previous = _DWMSBT_AUTO;
            if (FAILED(querySystemBackdrop(&previous)) || !isCurrent())
                return false;
            const int requested = attribute.toBool() ? _DWMSBT_TRANSIENTWINDOW : _DWMSBT_AUTO;
            // A failed backdrop write must not leave newly extended margins behind.
            if (FAILED(setSystemBackdrop(requested)) || !isCurrent())
                return false;

            // The frame is extended from the left edge only, as for the other materials.
            const bool extended = applyFrameMargins(margins);
            // No rollback applies to a replacement HWND or over a successful inner write.
            if (!isCurrent())
                return false;
            if (!extended) {
                const bool restored = SUCCEEDED(setSystemBackdrop(previous));
                if (isCurrent() && !restored) {
                    ownMaterial();
                    /*
                     * DWM has no atomic operation for the backdrop and the margins. The cache keeps
                     * its last successful value, and the failure is reported, so that a deviation
                     * of the native state remains detectable. A later explicit write queries DWM
                     * again and can repair the state.
                     */
                    qWarning(
                        "QWindowKit: Acrylic backdrop rollback failed; retry the effect update.");
                }
                return false;
            }
            ownMaterial();
            return isCurrent() && effectBugWorkaround();
        }

        if (key == QStringLiteral("dwm-blur")) {
            // An extended frame breaks the effect for an unknown reason.
            if (!applyEffect(restoredMargins(),
                             [&]() { return setBlurBehind(attribute.toBool()); }))
                return false;
            return isCurrent() && effectBugWorkaround();
        }

        if (key == QStringLiteral("dwm-border-color")) {
            if (!isWin11OrGreater()) {
                return false;
            }
            if (!attribute.canConvert<QColor>()) {
                return false;
            }

            QColor color = attribute.value<QColor>();
            COLORREF colorRef = RGB(color.red(), color.green(), color.blue());
            return SUCCEEDED(
                       setWindowDwmAttribute(_DWMWA_BORDER_COLOR, &colorRef, sizeof(colorRef))) &&
                   isCurrent();
        }
        return false;
    }

    QWK_USED static constexpr const struct {
        const WPARAM wParam = MAKEWPARAM(44500, 61897);
        const LPARAM lParam = MAKELPARAM(62662, 44982); // Unused and reserved.
    } kMessageTag;

    static inline quint64 getKeyState() {
        quint64 result = 0;
        const auto &get = [](const int virtualKey) -> bool {
            return (::GetAsyncKeyState(virtualKey) < 0);
        };
        const bool buttonSwapped = ::GetSystemMetrics(SM_SWAPBUTTON);
        if (get(VK_LBUTTON)) {
            result |= (buttonSwapped ? MK_RBUTTON : MK_LBUTTON);
        }
        if (get(VK_RBUTTON)) {
            result |= (buttonSwapped ? MK_LBUTTON : MK_RBUTTON);
        }
        if (get(VK_SHIFT)) {
            result |= MK_SHIFT;
        }
        if (get(VK_CONTROL)) {
            result |= MK_CONTROL;
        }
        if (get(VK_MBUTTON)) {
            result |= MK_MBUTTON;
        }
        if (get(VK_XBUTTON1)) {
            result |= MK_XBUTTON1;
        }
        if (get(VK_XBUTTON2)) {
            result |= MK_XBUTTON2;
        }
        return result;
    }

    static void emulateClientAreaMessage(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam,
                                         const std::optional<int> &overrideMessage = std::nullopt) {
        Q_ASSERT(hWnd);
        const int myMsg = overrideMessage.value_or(message);
        const auto wParamNew = [myMsg, wParam]() -> WPARAM {
            if (myMsg == WM_NCMOUSELEAVE) {
                /*
                 * Windows ignores the wParam of a mouse leave message. The emulated message carries
                 * a tag in wParam, which distinguishes it from the messages of the system.
                 */
                return kMessageTag.wParam;
            }
            const WPARAM keyState = getKeyState();
            const auto buttonState = [keyState](WPARAM button, bool pressed) {
                return pressed ? (keyState | button) : (keyState & ~button);
            };
            /*
             * The queued transition specifies the button state even after the physical state
             * changes.
             */
            switch (myMsg) {
                case WM_NCLBUTTONDOWN:
                case WM_NCLBUTTONDBLCLK:
                case WM_NCPOINTERDOWN:
                    return buttonState(MK_LBUTTON, true);
                case WM_NCLBUTTONUP:
                case WM_NCPOINTERUP:
                    return buttonState(MK_LBUTTON, false);
                case WM_NCRBUTTONDOWN:
                case WM_NCRBUTTONDBLCLK:
                    return buttonState(MK_RBUTTON, true);
                case WM_NCRBUTTONUP:
                    return buttonState(MK_RBUTTON, false);
                case WM_NCMBUTTONDOWN:
                case WM_NCMBUTTONDBLCLK:
                    return buttonState(MK_MBUTTON, true);
                case WM_NCMBUTTONUP:
                    return buttonState(MK_MBUTTON, false);
                case WM_NCXBUTTONDOWN:
                case WM_NCXBUTTONDBLCLK:
                case WM_NCXBUTTONUP: {
                    const auto xButton = GET_XBUTTON_WPARAM(wParam);
                    WPARAM button = 0;
                    if (xButton == XBUTTON1) {
                        button = MK_XBUTTON1;
                    } else if (xButton == XBUTTON2) {
                        button = MK_XBUTTON2;
                    }
                    return MAKEWPARAM(buttonState(button, myMsg != WM_NCXBUTTONUP), xButton);
                }
                default:
                    return keyState;
            }
        }();
        const auto lParamNew = [myMsg, lParam, hWnd]() -> LPARAM {
            if (myMsg == WM_NCMOUSELEAVE) {
                // lParam is always ignored in mouse leave messages.
                return 0;
            }
            const auto screenPos = POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            POINT clientPos = screenPos;
            ::ScreenToClient(hWnd, &clientPos);
            return MAKELPARAM(clientPos.x, clientPos.y);
        }();
#if 0
#  define SEND_MESSAGE ::SendMessageW
#else
#  define SEND_MESSAGE ::PostMessageW
#endif
        switch (myMsg) {
            case WM_NCHITTEST: // A hit test message is treated as a mouse move.
            case WM_NCMOUSEMOVE:
                SEND_MESSAGE(hWnd, WM_MOUSEMOVE, wParamNew, lParamNew);
                break;
            case WM_NCLBUTTONDOWN:
                SEND_MESSAGE(hWnd, WM_LBUTTONDOWN, wParamNew, lParamNew);
                break;
            case WM_NCLBUTTONUP:
                SEND_MESSAGE(hWnd, WM_LBUTTONUP, wParamNew, lParamNew);
                break;
            case WM_NCLBUTTONDBLCLK:
                SEND_MESSAGE(hWnd, WM_LBUTTONDBLCLK, wParamNew, lParamNew);
                break;
            case WM_NCRBUTTONDOWN:
                SEND_MESSAGE(hWnd, WM_RBUTTONDOWN, wParamNew, lParamNew);
                break;
            case WM_NCRBUTTONUP:
                SEND_MESSAGE(hWnd, WM_RBUTTONUP, wParamNew, lParamNew);
                break;
            case WM_NCRBUTTONDBLCLK:
                SEND_MESSAGE(hWnd, WM_RBUTTONDBLCLK, wParamNew, lParamNew);
                break;
            case WM_NCMBUTTONDOWN:
                SEND_MESSAGE(hWnd, WM_MBUTTONDOWN, wParamNew, lParamNew);
                break;
            case WM_NCMBUTTONUP:
                SEND_MESSAGE(hWnd, WM_MBUTTONUP, wParamNew, lParamNew);
                break;
            case WM_NCMBUTTONDBLCLK:
                SEND_MESSAGE(hWnd, WM_MBUTTONDBLCLK, wParamNew, lParamNew);
                break;
            case WM_NCXBUTTONDOWN:
                SEND_MESSAGE(hWnd, WM_XBUTTONDOWN, wParamNew, lParamNew);
                break;
            case WM_NCXBUTTONUP:
                SEND_MESSAGE(hWnd, WM_XBUTTONUP, wParamNew, lParamNew);
                break;
            case WM_NCXBUTTONDBLCLK:
                SEND_MESSAGE(hWnd, WM_XBUTTONDBLCLK, wParamNew, lParamNew);
                break;
            case WM_NCPOINTERUPDATE:
                SEND_MESSAGE(hWnd, WM_MOUSEMOVE, wParamNew, lParamNew);
                break;
            case WM_NCPOINTERDOWN:
                SEND_MESSAGE(hWnd, WM_LBUTTONDOWN, wParamNew, lParamNew);
                break;
            case WM_NCPOINTERUP:
                SEND_MESSAGE(hWnd, WM_LBUTTONUP, wParamNew, lParamNew);
                break;
            case WM_NCMOUSEHOVER:
                SEND_MESSAGE(hWnd, WM_MOUSEHOVER, wParamNew, lParamNew);
                break;
            case WM_NCMOUSELEAVE:
                SEND_MESSAGE(hWnd, WM_MOUSELEAVE, wParamNew, lParamNew);
                break;
            default:
                // Unreachable.
                break;
        }

#undef SEND_MESSAGE
    }

    static inline void requestForMouseLeaveMessage(HWND hWnd, bool nonClient) {
        Q_ASSERT(hWnd);
        TRACKMOUSEEVENT tme{};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        if (nonClient) {
            tme.dwFlags |= TME_NONCLIENT;
        }
        tme.hwndTrack = hWnd;
        tme.dwHoverTime = HOVER_DEFAULT;
        ::TrackMouseEvent(&tme);
    }

    bool Win32WindowContext::snapLayoutHandler(HWND hWnd, UINT message, WPARAM wParam,
                                               LPARAM lParam, LRESULT *result) {
        Q_ASSERT(hWnd);
        Q_ASSERT(result);
        switch (message) {
            case WM_MOUSELEAVE: {
                if (wParam != kMessageTag.wParam) {
                    /*
                     * Qt calls TrackMouseEvent() for every WM_MOUSEMOVE, which makes Windows send
                     * WM_MOUSELEAVE. The context converts every WM_NCMOUSEMOVE over a system button
                     * into WM_MOUSEMOVE, so that Qt shows the hover state of the button, and
                     * Windows then sends many superfluous WM_MOUSELEAVE messages. Qt would treat
                     * them as the mouse leaving the control and clear the hover state, therefore
                     * they are filtered here.
                     */
                    DWORD dwScreenPos = ::GetMessagePos();
                    POINT screenPoint{GET_X_LPARAM(dwScreenPos), GET_Y_LPARAM(dwScreenPos)};
                    ::ScreenToClient(hWnd, &screenPoint);
                    QPoint qtScenePos = QHighDpi::fromNativeLocalPosition(point2qpoint(screenPoint),
                                                                          m_windowHandle.data());
                    auto dummy = WindowAgentBase::Unknown;
                    if (isInSystemButtons(qtScenePos, &dummy)) {
                        /*
                         * Whether the last WM_MOUSELEAVE was filtered is recorded, because Qt calls
                         * TrackMouseEvent() again only after it has received WM_MOUSELEAVE. Without
                         * the record, the client area stops responding to mouse input.
                         */
                        mouseLeaveBlocked = true;
                        *result = FALSE;
                        return true;
                    }
                }
                mouseLeaveBlocked = false;
                break;
            }

            case WM_MOUSEMOVE: {
                /*
                 * When the mouse is outside the system buttons, the context calls TrackMouseEvent()
                 * on behalf of Qt and clears mouseLeaveBlocked, as if Qt had received the filtered
                 * WM_MOUSELEAVE.
                 */
                if (lastHitTestResult != WindowPart::ChromeButton && mouseLeaveBlocked) {
                    mouseLeaveBlocked = false;
                    requestForMouseLeaveMessage(hWnd, false);
                }
                break;
            }

            case WM_NCMOUSEMOVE:
            case WM_NCLBUTTONDOWN:
            case WM_NCLBUTTONUP:
            case WM_NCLBUTTONDBLCLK:
            case WM_NCRBUTTONDOWN:
            case WM_NCRBUTTONUP:
            case WM_NCRBUTTONDBLCLK:
            case WM_NCMBUTTONDOWN:
            case WM_NCMBUTTONUP:
            case WM_NCMBUTTONDBLCLK:
            case WM_NCXBUTTONDOWN:
            case WM_NCXBUTTONUP:
            case WM_NCXBUTTONDBLCLK:
            case WM_NCPOINTERUPDATE:
            case WM_NCPOINTERDOWN:
            case WM_NCPOINTERUP:
            case WM_NCMOUSEHOVER: {
                if (message == WM_NCMOUSEMOVE) {
                    if (lastHitTestResult != WindowPart::ChromeButton) {
                        /*
                         * https://github.com/qt/qtbase/blob/e26a87f1ecc40bc8c6aa5b889fce67410a57a702/src/widgets/kernel/qwidgetwindow.cpp#L472
                         * At a mouse press, QWidgetWindow implicitly grabs the topmost widget under
                         * the mouse and sets qt_button_down to the widget. No other widget accepts
                         * mouse events until QWidgetWindow receives the mouse release and resets
                         * qt_button_down to null.
                         */

                        /*
                         * A click outside an open pop-up menu closes the menu. If the click is on
                         * the draggable area of the title bar, the other widgets stop accepting
                         * mouse input afterwards.
                         */

                        // Two cases exist if the mouse is in the draggable area of the title bar.

                        /*
                         * 1. If the main window has the focus and the last result of WM_NCHITTEST
                         * is HTCAPTION, Windows handles the click in the title bar, and Qt does not
                         * receive it.
                         */

                        /*
                         * 2. If the main window has an open pop-up menu, a press on the title bar
                         * makes Windows send WM_LBUTTONDOWN to the window of the pop-up menu, which
                         * closes the menu. Qt forwards the event to the QWidget under the mouse,
                         * and the processing by QWidgetWindow grabs the title bar widget
                         * implicitly. After the menu closes, Windows sends WM_NCHITTEST at once,
                         * and the result is HTCAPTION, because the mouse is in the draggable area.
                         * The release therefore arrives as WM_NCLBUTTONUP, a non-client message
                         * that Qt ignores. QWidgetWindow receives no release in the client area,
                         * the grab remains, and other widgets receive no mouse events.
                         */

                        /*
                         * The context does not observe the menu window and cannot capture the mouse
                         * press, therefore the press cannot be recorded. The main window receives
                         * WM_NCMOUSEMOVE immediately after the menu closes, and the context then
                         * posts a mouse release and clears qt_button_down. When WM_NCMOUSEMOVE
                         * arrives, no control can legitimately hold the grab.
                         */

                        /*
                         * A window with the native title bar does not have the problem.
                         * QWidgetWindow also handles the forwarded press when the menu closes, but
                         * the native title bar is not a QWidget, therefore no widget is grabbed,
                         * and qt_button_down remains null.
                         */

                        m_delegate->resetQtGrabbedControl(m_host);

                        /*
                         * If the mouse moves from a system button to another part of the non-client
                         * area, a WM_MOUSELEAVE is sent.
                         */
                        if (mouseLeaveBlocked) {
                            emulateClientAreaMessage(hWnd, message, wParam, lParam,
                                                     WM_NCMOUSELEAVE);
                        }
                    }
                }

                if (lastHitTestResult == WindowPart::ChromeButton) {
                    const ManagedWindowGuard guard(this, hWnd);
                    if (message == WM_NCMOUSEMOVE) {
                        /*
                         * DefWindowProc() is called for WM_NCMOUSEMOVE over a system button, and
                         * the call can process messages in a nested loop. Whether the call can be
                         * avoided is unverified.
                         */
                        *result = ::DefWindowProcW(hWnd, WM_NCMOUSEMOVE, wParam, lParam);
                        if (!guard.isCurrent())
                            return true;
                        emulateClientAreaMessage(hWnd, message, wParam, lParam);
                        return true;
                    }

                    if (lastHitTestResultRaw == HTSYSMENU) {
                        switch (message) {
                            case WM_NCLBUTTONDOWN:
                                if (iconButtonClickLevel == 0) {
                                    /*
                                     * Windows sends WM_SYSCOMMAND with SC_MOUSEMENU and runs a
                                     * nested event loop until the menu closes, which blocks the
                                     * current control flow.
                                     */
                                    iconButtonClickTime = ::GetTickCount64();
                                    *result = ::DefWindowProcW(hWnd, message, wParam, lParam);
                                    if (!guard.isCurrent())
                                        return true;
                                    iconButtonClickTime = 0;
                                    if (iconButtonClickLevel & IconButtonTriggersClose) {
                                        ::PostMessageW(hWnd, WM_SYSCOMMAND, SC_CLOSE, 0);
                                    }
                                    if (iconButtonClickLevel & IconButtonDoubleClicked) {
                                        iconButtonClickLevel = 0;
                                    }
                                    /*
                                     * In the other cases, iconButtonClickLevel is not reset,
                                     * because a nonzero value implies that another WM_NCLBUTTONDOWN
                                     * follows.
                                     */
                                } else {
                                    iconButtonClickLevel = 0;
                                }
                                break;
                            case WM_NCLBUTTONDBLCLK:
                                // Windows sends WM_SYSCOMMAND with SC_CLOSE.
                                *result = ::DefWindowProcW(hWnd, message, wParam, lParam);
                                break;
                            default:
                                *result = FALSE;
                                emulateClientAreaMessage(hWnd, message, wParam, lParam);
                                break;
                        }
                    } else {
                        /*
                         * For historical reasons, a window procedure returns a nonzero value for
                         * the handled X button messages and zero for the other mouse messages.
                         */
                        *result =
                            (((message >= WM_NCXBUTTONDOWN) && (message <= WM_NCXBUTTONDBLCLK))
                                 ? TRUE
                                 : FALSE);
                        emulateClientAreaMessage(hWnd, message, wParam, lParam);
                    }
                    return true;
                }
                break;
            }

            case WM_NCMOUSELEAVE: {
                const WindowPart currentWindowPart = lastHitTestResult;
                if (currentWindowPart == WindowPart::ChromeButton) {
                    /*
                     * After a press on a system button and a mouse movement, Windows treats the
                     * pressed area as HTCLIENT, presumably because of the forwarded
                     * WM_NCLBUTTONDOWN. A WM_NCMOUSELEAVE then arrives immediately, followed by
                     * many WM_MOUSEMOVE messages, therefore the mouse is tracked in advance.
                     * Whether the tracking is still required is unverified.
                     */
                    if (mouseLeaveBlocked) {
                        mouseLeaveBlocked = false;
                        requestForMouseLeaveMessage(hWnd, false);
                    }
                } else {
                    if (mouseLeaveBlocked) {
                        /*
                         * The mouse moves from a system button to another part of the non-client
                         * area. An emulated WM_MOUSELEAVE resets the state of the button.
                         */
                        emulateClientAreaMessage(hWnd, message, wParam, lParam, WM_NCMOUSELEAVE);
                    }

                    if (currentWindowPart == WindowPart::Outside) {
                        /*
                         * The cached window part is not cleared when the mouse leaves the window
                         * from the client area. If the mouse then enters through the non-client
                         * area, the cached part is still HTCLIENT, which has no adverse effect.
                         *
                         * The reason for resetting the grab of Qt here is not recorded. The call is
                         * kept because its removal is untested.
                         */
                        m_delegate->resetQtGrabbedControl(m_host);
                    }
                }
                break;
            }

            default:
                break;
        }
        return false;
    }

    bool Win32WindowContext::customWindowHandler(HWND hWnd, UINT message, WPARAM wParam,
                                                 LPARAM lParam, LRESULT *result) {
        Q_ASSERT(hWnd);
        Q_ASSERT(result);
        switch (message) {
            case WM_NCHITTEST: {
                /*
                 * A Win32 window with WS_THICKFRAME is resized outside its visible area. The style
                 * adds three transparent resize areas beside the left, right and bottom edges, 8
                 * pixels wide at 100 percent scaling, which DWM draws and controls. They belong to
                 * the window area but not to the client area, and therefore to the non-client area.
                 *
                 * If WM_NCCALCSIZE turned the whole window area into client area, the resize areas
                 * would become part of the client area and visible, and resizing would appear to
                 * happen inside the window. Making them transparent again would break the frame
                 * shadow of DWM. Embedding the window into a larger transparent window with a
                 * custom shadow would avoid this, but the embedding complicates the code and the
                 * window structure. Removing only the top area of the window avoids it as well.
                 * Removing the top area, however, also removes the top border, which can
                 * only be restored with painting in WM_PAINT as Windows Terminal does. Such
                 * painting breaks the backing store of Qt and cannot be done from a native event
                 * filter either. The four borders would also become white, which is unsuitable for
                 * the dark mode, and the 8 pixel borders of Windows 7 would look worse than the 1
                 * pixel borders of Windows 10.
                 *
                 * QWindowKit therefore keeps the left, right and bottom edges of the native frame
                 * and removes the whole top part. The window keeps the appearance and the behavior
                 * of a native Win32 window without a title bar, and resizing causes no flicker or
                 * jitter. The top border is painted by QWindowKit, and a suitable color makes it
                 * indistinguishable from the border of the system.
                 */
                [[maybe_unused]] const auto &hitTestRecorder = qScopeGuard([this, result]() {
                    lastHitTestResultRaw = int(*result);
                    lastHitTestResult = getHitWindowPart(lastHitTestResultRaw);
                });

                POINT nativeGlobalPos{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                POINT nativeLocalPos = nativeGlobalPos;
                ::ScreenToClient(hWnd, &nativeLocalPos);

                RECT clientRect{0, 0, 0, 0};
                ::GetClientRect(hWnd, &clientRect);
                auto clientWidth = RECT_WIDTH(clientRect);
                auto clientHeight = RECT_HEIGHT(clientRect);

                QPoint qtScenePos = QHighDpi::fromNativeLocalPosition(point2qpoint(nativeLocalPos),
                                                                      m_windowHandle.data());

                bool isFixedWidth = isHostWidthFixed();
                bool isFixedHeight = isHostHeightFixed();
                bool isFixedSize = isHostSizeFixed();
                WindowAgentBase::SystemButton sysButtonType = WindowAgentBase::Unknown;
                bool isInCaptionButtons = isInSystemButtons(qtScenePos, &sysButtonType);
                /*
                 * Reserved switch that makes the hit test treat the window as not resizable, so
                 * that the resize cursors never appear. No setting exposes the switch.
                 */
                static constexpr bool dontOverrideCursor = false;

                if (isInCaptionButtons) {
                    /*
                     * The result starts with a default value, which shows afterwards whether a
                     * branch has changed it.
                     */
                    *result = HTNOWHERE;
                    /*
                     * The top and right borders remain resizable inside the area of a system
                     * button, as in a native Win32 window, unless the window is maximized, full
                     * screen or minimized.
                     */
                    static constexpr const quint8 kBorderSize = 2;
                    bool isTop = nativeLocalPos.y <= kBorderSize;
                    bool isLeft = nativeLocalPos.x <= kBorderSize;
                    bool isRight = nativeLocalPos.x > clientWidth - kBorderSize;
                    if ((isTop || isLeft || isRight) && isWindowNoState(hWnd)) {
                        if (isFixedSize || dontOverrideCursor) {
                            /*
                             * The window is not resizable, and HTCLIENT keeps the controls below
                             * the cursor hoverable and clickable.
                             */
                            *result = HTCLIENT;
                        } else {
                            if (isTop) {
                                if (isLeft) {
                                    if (isFixedWidth) {
                                        *result = HTTOP;
                                    } else if (isFixedHeight) {
                                        *result = HTLEFT;
                                    } else {
                                        *result = HTTOPLEFT;
                                    }
                                } else if (isRight) {
                                    if (isFixedWidth) {
                                        *result = HTTOP;
                                    } else if (isFixedHeight) {
                                        *result = HTRIGHT;
                                    } else {
                                        *result = HTTOPRIGHT;
                                    }
                                } else {
                                    *result = isFixedHeight ? HTBORDER : HTTOP;
                                }
                            } else {
                                if (isFixedWidth) {
                                    *result = HTBORDER;
                                } else {
                                    *result = isLeft ? HTLEFT : HTRIGHT;
                                }
                            }
                        }
                    }
                    if (*result == HTNOWHERE) {
                        /*
                         * The cursor is inside a system button, and the result reports the role of
                         * the button. The Snap Layout of Windows 11 requires this result.
                         */
                        switch (sysButtonType) {
                            case WindowAgentBase::WindowIcon:
                                *result = HTSYSMENU;
                                break;
                            case WindowAgentBase::Help:
                                *result = HTHELP;
                                break;
                            case WindowAgentBase::Minimize:
                                *result = HTREDUCE;
                                break;
                            case WindowAgentBase::Maximize:
                                *result = HTZOOM;
                                break;
                            case WindowAgentBase::Close:
                                *result = HTCLOSE;
                                break;
                            default:
                                // Unreachable.
                                break;
                        }
                    }
                    if (*result == HTNOWHERE) {
                        /*
                         * The cursor is neither in a resize area nor in a system button. HTCLIENT
                         * lets Qt handle the input.
                         */
                        *result = HTCLIENT;
                    }
                    return true;
                }

                int frameSize = getResizeBorderThickness(hWnd);
                bool isInLeftBorder = nativeLocalPos.x <= frameSize;
                bool isInTopBorder = nativeLocalPos.y <= frameSize;
                bool isInRightBorder = nativeLocalPos.x > clientWidth - frameSize;
                bool isInBottomBorder = nativeLocalPos.y > clientHeight - frameSize;
                bool isInTitleBar = isInTitleBarDraggableArea(qtScenePos);

                /*
                 * The cursor is outside the system buttons. The following code determines the part
                 * of the window under the cursor.
                 */

                bool max = isMaximized(hWnd);
                bool full = isFullScreen(hWnd);

                if (isSystemBorderEnabled()) {
                    /*
                     * This handles the left, right and bottom parts of the frame, which the context
                     * does not change.
                     */
                    LRESULT originalHitTestResult = ::DefWindowProcW(hWnd, WM_NCHITTEST, 0, lParam);
                    if (originalHitTestResult != HTCLIENT) {
                        /*
                         * The cursor is outside the visible window, in one of the three transparent
                         * resize areas. HTCLIENT is not returned even for a window that is not
                         * resizable, because no control of the application can be there, and the
                         * result would confuse Windows.
                         */
                        // HTNOWHERE remains if no branch below assigns another result.
                        *result = HTNOWHERE;
                        if (originalHitTestResult == HTCAPTION) {
                        } else if (isFixedSize || dontOverrideCursor) {
                            *result = HTBORDER;
                        } else if (isFixedWidth || isFixedHeight) {
                            if (originalHitTestResult == HTTOPLEFT) {
                                if (isFixedWidth) {
                                    *result = HTTOP;
                                } else {
                                    *result = HTLEFT;
                                }
                            } else if (originalHitTestResult == HTTOPRIGHT) {
                                if (isFixedWidth) {
                                    *result = HTTOP;
                                } else {
                                    *result = HTRIGHT;
                                }
                            } else if (originalHitTestResult == HTBOTTOMRIGHT) {
                                if (isFixedWidth) {
                                    *result = HTBOTTOM;
                                } else {
                                    *result = HTRIGHT;
                                }
                            } else if (originalHitTestResult == HTBOTTOMLEFT) {
                                if (isFixedWidth) {
                                    *result = HTBOTTOM;
                                } else {
                                    *result = HTLEFT;
                                }
                            } else if (originalHitTestResult == HTLEFT ||
                                       originalHitTestResult == HTRIGHT) {
                                if (isFixedWidth) {
                                    *result = HTBORDER;
                                }
                            } else if (originalHitTestResult == HTTOP ||
                                       originalHitTestResult == HTBOTTOM) {
                                if (isFixedHeight) {
                                    *result = HTBORDER;
                                }
                            }
                        }
                        if (*result == HTNOWHERE) {
                            *result = originalHitTestResult;
                        }
                        return true;
                    }
                    if (full) {
                        *result = HTCLIENT;
                        return true;
                    }
                    if (max) {
                        *result = isInTitleBar ? HTCAPTION : HTCLIENT;
                        return true;
                    }
                    /*
                     * The cursor is inside the client area, therefore it is either on the thin
                     * border above the title bar or on the draggable area, both of which move or
                     * resize the window.
                     */
                    if (isInTopBorder) {
                        /*
                         * HTCLIENT instead of HTBORDER keeps the mouse input of the custom title
                         * bar.
                         */
                        *result = [&]() {
                            if (isFixedSize || isFixedHeight || dontOverrideCursor ||
                                (isFixedWidth && (isInLeftBorder || isInRightBorder))) {
                                if (isInTitleBar) {
                                    return HTCAPTION;
                                } else {
                                    return HTCLIENT;
                                }
                            } else {
                                return HTTOP;
                            }
                        }();
                        return true;
                    }
                    if (isInTitleBar) {
                        *result = HTCAPTION;
                        return true;
                    }
                    *result = HTCLIENT;
                    return true;
                } else {
                    if (full) {
                        *result = HTCLIENT;
                        return true;
                    }
                    if (max || isFixedSize || dontOverrideCursor) {
                        *result = isInTitleBar ? HTCAPTION : HTCLIENT;
                        return true;
                    }
                    if (isFixedWidth || isFixedHeight) {
                        if (isInLeftBorder && isInTopBorder) {
                            if (isFixedWidth) {
                                *result = HTTOP;
                            } else {
                                *result = HTLEFT;
                            }
                        } else if (isInRightBorder && isInTopBorder) {
                            if (isFixedWidth) {
                                *result = HTTOP;
                            } else {
                                *result = HTRIGHT;
                            }
                        } else if (isInRightBorder && isInBottomBorder) {
                            if (isFixedWidth) {
                                *result = HTBOTTOM;
                            } else {
                                *result = HTRIGHT;
                            }
                        } else if (isInLeftBorder && isInBottomBorder) {
                            if (isFixedWidth) {
                                *result = HTBOTTOM;
                            } else {
                                *result = HTLEFT;
                            }
                        } else if (isInLeftBorder || isInRightBorder) {
                            if (isFixedWidth) {
                                *result = HTCLIENT;
                            } else {
                                *result = isInLeftBorder ? HTLEFT : HTRIGHT;
                            }
                        } else if (isInTopBorder || isInBottomBorder) {
                            if (isFixedHeight) {
                                *result = HTCLIENT;
                            } else {
                                *result = isInTopBorder ? HTTOP : HTBOTTOM;
                            }
                        } else {
                            *result = isInTitleBar ? HTCAPTION : HTCLIENT;
                        }
                        return true;
                    } else {
                        if (isInTopBorder) {
                            if (isInLeftBorder) {
                                *result = HTTOPLEFT;
                                return true;
                            }
                            if (isInRightBorder) {
                                *result = HTTOPRIGHT;
                                return true;
                            }
                            *result = HTTOP;
                            return true;
                        }
                        if (isInBottomBorder) {
                            if (isInLeftBorder) {
                                *result = HTBOTTOMLEFT;
                                return true;
                            }
                            if (isInRightBorder) {
                                *result = HTBOTTOMRIGHT;
                                return true;
                            }
                            *result = HTBOTTOM;
                            return true;
                        }
                        if (isInLeftBorder) {
                            *result = HTLEFT;
                            return true;
                        }
                        if (isInRightBorder) {
                            *result = HTRIGHT;
                            return true;
                        }
                    }
                    if (isInTitleBar) {
                        *result = HTCAPTION;
                        return true;
                    }
                    *result = HTCLIENT;
                    return true;
                }
            }

            case WM_WINDOWPOSCHANGING: {
                /*
                 * Toggling the setting "Show accent color on title bars and window borders" or
                 * calling DrawMenuBar() makes Windows send WM_WINDOWPOSCHANGING with the flags
                 * 0x37. Without intervention, the whole client area shifts to the left until the
                 * next repaint. SWP_NOCOPYBITS prevents the shift. The cause of the shift and the
                 * reason why the flag prevents it are unknown.
                 */
                static constexpr const auto kBadWindowPosFlag =
                    SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED;
                const auto windowPos = reinterpret_cast<LPWINDOWPOS>(lParam);
                if (windowPos && windowPos->flags == kBadWindowPosFlag) {
                    windowPos->flags |= SWP_NOCOPYBITS;
                }
                break;
            }

            case WM_SHOWWINDOW: {
                if (!wParam || !isWindowNoState(hWnd) || isFullScreen(hWnd)) {
                    break;
                }
                /*
                 * A window that D3D paints, such as a Qt Quick window, shows a white line at the
                 * top when it is shown for the first time, presumably a remainder of the original
                 * frame. The line disappears after a resize, therefore the window is enlarged by 1
                 * pixel and restored immediately, which the user does not see. The workaround has
                 * no documented basis and can stop working with a later version of Windows.
                 */
                RECT windowRect{};
                ::GetWindowRect(hWnd, &windowRect);
                static constexpr const auto swpFlags = SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE |
                                                       SWP_FRAMECHANGED | SWP_NOOWNERZORDER;
                ::SetWindowPos(hWnd, nullptr, 0, 0, RECT_WIDTH(windowRect) + 1,
                               RECT_HEIGHT(windowRect) + 1, swpFlags);
                ::SetWindowPos(hWnd, nullptr, 0, 0, RECT_WIDTH(windowRect), RECT_HEIGHT(windowRect),
                               swpFlags);
                break;
            }

            default:
                break;
        }

        if (!isSystemBorderEnabled()) {
            switch (message) {
                case WM_NCUAHDRAWCAPTION:
                case WM_NCUAHDRAWFRAME: {
                    /*
                     * The undocumented messages draw the themed window borders. Blocking them
                     * prevents the borders from being drawn over the client area.
                     */
                    *result = FALSE;
                    return true;
                }
                case WM_NCPAINT: {
                    /*
                     * The frame shadow lies in the non-client area. WM_NCPAINT is therefore
                     * blocked only if DWM composition is disabled, because blocking it with
                     * composition enabled removes the frame shadow.
                     */
                    if (!isDwmCompositionEnabled()) {
                        *result = FALSE;
                        return true;
                    } else {
                        break;
                    }
                }
                case WM_NCACTIVATE: {
                    if (isDwmCompositionEnabled()) {
                        /*
                         * DefWindowProc() does not repaint the window border if lParam, normally an
                         * HRGN, is -1, as the section about lParam documents:
                         *
                         * https://docs.microsoft.com/en-us/windows/win32/winmsg/wm-ncactivate
                         *
                         * Setting the result to 0 instead would make the window ignore the change
                         * of its activation state.
                         */
                        *result = ::DefWindowProcW(hWnd, WM_NCACTIVATE, wParam, -1);
                    } else {
                        *result = TRUE;
                    }
                    return true;
                }
                case WM_SETICON:
                case WM_SETTEXT: {
                    /*
                     * The native caption painting is suppressed without hiding the window, because
                     * toggling WS_VISIBLE and forcing frame changes interrupts DirectComposition,
                     * which makes transparent Qt Quick windows blink.
                     */
                    const auto oldStyle = static_cast<DWORD>(::GetWindowLongPtrW(hWnd, GWL_STYLE));
                    /*
                     * DefWindowProc() reads the caption style when it repaints the text and the
                     * icons. The style is restored without a recalculation of the frame, so that
                     * the client geometry, the shadow and the native hit test remain unchanged.
                     */
                    const DWORD newStyle = (oldStyle & ~WS_CAPTION);
                    ::SetWindowLongPtrW(hWnd, GWL_STYLE, static_cast<LONG_PTR>(newStyle));
                    const auto restoreStyle = qScopeGuard([hWnd, oldStyle]() {
                        ::SetWindowLongPtrW(hWnd, GWL_STYLE, static_cast<LONG_PTR>(oldStyle));
                    });
                    const LRESULT originalResult = ::DefWindowProcW(hWnd, message, wParam, lParam);
                    *result = originalResult;
                    return true;
                }
                default:
                    break;
            }
        }
        return false;
    }

    bool Win32WindowContext::nonClientCalcSizeHandler(HWND hWnd, UINT message, WPARAM wParam,
                                                      LPARAM lParam, LRESULT *result) {
        Q_ASSERT(hWnd);
        Q_ASSERT(result);

        Q_UNUSED(message)
        Q_UNUSED(this)

        /*
         * WM_NCCALCSIZE is sent when the size and the position of the client area of a window must
         * be calculated, which lets an application control the client area when the size or the
         * position of the window changes. If wParam is TRUE, lParam points to an NCCALCSIZE_PARAMS
         * structure with the information for calculating the new client rectangle. If wParam is
         * FALSE, lParam points to a RECT that holds the proposed window rectangle on entry and must
         * hold the client area in screen coordinates on return.
         *
         * The non-client area is the part that the system provides, such as the title bar, the
         * borders, the frame shadow, the menu bar and the scroll bars, while Qt paints most of the
         * window itself. The non-client area cannot be removed, but it disappears if the client
         * area covers it, which happens if lParam is left unchanged. Modifying lParam makes the
         * non-client area and the borders visible again. The top margin behaves differently: DWM
         * draws the whole title bar for every top margin unless the top margin is left unchanged
         * and the whole top area, the title bar and the 1 pixel border, is removed. The source code
         * of Windows Terminal confirms this. Keeping all four borders is therefore complicated.
         */

        /*
         * If wParam is FALSE, lParam points to a RECT with the proposed window rectangle. The
         * handler changes the RECT to the new client area, and the return value must be 0.
         *
         * If wParam is TRUE, lParam points to an NCCALCSIZE_PARAMS structure. Its first RECT has
         * the meaning of the RECT of the FALSE case. The other two RECTs and the return value can
         * mark the parts of the source and destination rectangles that are valid and preserved. The
         * handler does not preserve parts of the client area selectively and returns 0, which
         * preserves the whole former client area aligned with the upper left corner of the new
         * client area.
         */

        const auto clientRect = wParam ? &(reinterpret_cast<LPNCCALCSIZE_PARAMS>(lParam))->rgrc[0]
                                       : reinterpret_cast<LPRECT>(lParam);
        /*
         * Workaround for the flicker during resizing of a window that D3D or Vulkan paints. OpenGL
         * does not flicker and is excluded. In measurements on 60, 120, 144 and 240 Hz monitors
         * with V-Sync of Qt Quick disabled, the flicker disappeared at 60 Hz and below and was
         * greatly reduced above 60 Hz.
         *
         * The workaround is effective only if the application disables V-Sync.
         */
        [[maybe_unused]] const auto &flickerReducer = qScopeGuard([this]() {
            // QWK_DISABLE_FLICKER_WORKAROUND disables the workaround.
            static const bool disableThis = qEnvironmentVariableIntValue("QWK_DISABLE_FLICKER_WORKAROUND");
            if (disableThis) {
                return;
            }
            /*
             * When the message arrives, the size of the window has already changed, and the message
             * precedes the notifications of the client size, WM_WINDOWPOSCHANGED and WM_SIZE. D3D
             * and Vulkan paint immediately, so that the user sees the new size as early as
             * possible.
             */
            const auto &isTargetSurface = [](const QSurface::SurfaceType st) {
#if QT_VERSION < QT_VERSION_CHECK(6, 11, 0)
                if (st == QSurface::RasterGLSurface) {
                    return false;
                }
#endif
                return st != QSurface::RasterSurface && st != QSurface::OpenGLSurface &&
                       st != QSurface::OpenVGSurface;
            };
            if (m_windowHandle && isTargetSurface(m_windowHandle->surfaceType()) &&
                isDwmCompositionEnabled() && DynamicApis::instance().pDwmFlush) {
                DynamicApis::instance().pDwmFlush();
            }
        });

        bool max = isMaximized(hWnd);
        bool full = isFullScreen(hWnd);

        if (isSystemBorderEnabled()) {
            /*
             * The original top margin is stored before the default window procedure applies the
             * default frame.
             */
            const LONG originalTop = clientRect->top;
            /*
             * The default frame is applied, because the left, bottom and right edges keep the
             * standard frame, the resize border and the frame shadow. Returning 0 here would remove
             * the whole frame including the resize border and the shadow, which is how most
             * applications customize their title bars on Windows. That approach works, but it keeps
             * less of the native frame.
             */
            const LRESULT originalResult = ::DefWindowProcW(hWnd, WM_NCCALCSIZE, wParam, lParam);
            if (originalResult != 0) {
                *result = originalResult;
                return true;
            }

            /*
             * The top from before the default frame is applied again, which removes the whole top
             * frame, the title bar and the top border. The top frame can only be removed entirely
             * or left unchanged. Modifying the top margin cannot keep the top border, because DWM
             * then draws the original title bar for every margin. The top frame is therefore
             * removed, and the top border is restored separately.
             */
            clientRect->top = originalTop;

            /*
             * On Windows 11, DWM draws a visible frame border at the top of every window with
             * WS_THICKFRAME, typically 1 physical pixel as reported by
             * DWMWA_VISIBLE_FRAME_BORDER_THICKNESS. The border covers the top of the client area,
             * therefore the client rectangle is shifted by its thickness while the window is
             * neither maximized nor full screen.
             */
            if (isWin11OrGreater() && !max && !full) {
                int size = getWindowFrameBorderThickness(hWnd);

                clientRect->top += size;
                clientRect->bottom += size;
            }
        }

        /*
         * A full screen window has the size of WS_POPUP and no borders, and the default frame needs
         * no correction.
         */
        if (max && !full) {
            /*
             * A maximized window is slightly larger than the work area of the monitor. Windows
             * positions the resize handles outside the monitor and clips the window to the monitor,
             * because a maximized window cannot be resized.
             */
            const LONG frameSize = getResizeBorderThickness(hWnd);
            clientRect->top += frameSize;
            if (!isSystemBorderEnabled()) {
                clientRect->bottom -= frameSize;
                clientRect->left += frameSize;
                clientRect->right -= frameSize;
            }
        }
        /*
         * If the monitor has an auto-hide taskbar, the window is reduced slightly on the edge of
         * the taskbar, so that the mouse can still reveal the taskbar. MONITOR_DEFAULTTONEAREST
         * finds the monitor also while the window is restored from the minimized state.
         */
        if (max || full) {
            APPBARDATA abd{};
            abd.cbSize = sizeof(abd);
            const UINT taskbarState = ::SHAppBarMessage(ABM_GETSTATE, &abd);
            // Checks whether an auto-hide taskbar exists at all.
            if (taskbarState & ABS_AUTOHIDE) {
                bool top = false, bottom = false, left = false, right = false;
                /*
                 * ABM_GETAUTOHIDEBAREX exists since Windows 8.1, therefore Windows 7 and Windows 8
                 * use another check.
                 */
                if (isWin8Point1OrGreater()) {
                    const RECT monitorRect = getMonitorForWindow(hWnd).rcMonitor;
                    /*
                     * Returns whether the monitor of the window has an auto-hide taskbar on the
                     * given edge.
                     */
                    const auto hasAutohideTaskbar = [monitorRect](const UINT edge) -> bool {
                        APPBARDATA abd2{};
                        abd2.cbSize = sizeof(abd2);
                        abd2.uEdge = edge;
                        abd2.rc = monitorRect;
                        const auto hTaskbar =
                            reinterpret_cast<HWND>(::SHAppBarMessage(ABM_GETAUTOHIDEBAREX, &abd2));
                        return (hTaskbar != nullptr);
                    };
                    top = hasAutohideTaskbar(ABE_TOP);
                    bottom = hasAutohideTaskbar(ABE_BOTTOM);
                    left = hasAutohideTaskbar(ABE_LEFT);
                    right = hasAutohideTaskbar(ABE_RIGHT);
                } else {
                    int edge = -1;
                    APPBARDATA abd2{};
                    abd2.cbSize = sizeof(abd2);
                    abd2.hWnd = ::FindWindowW(L"Shell_TrayWnd", nullptr);
                    HMONITOR windowMonitor = ::MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
                    HMONITOR taskbarMonitor =
                        ::MonitorFromWindow(abd2.hWnd, MONITOR_DEFAULTTOPRIMARY);
                    if (taskbarMonitor == windowMonitor) {
                        ::SHAppBarMessage(ABM_GETTASKBARPOS, &abd2);
                        edge = int(abd2.uEdge);
                    }
                    top = (edge == ABE_TOP);
                    bottom = (edge == ABE_BOTTOM);
                    left = (edge == ABE_LEFT);
                    right = (edge == ABE_RIGHT);
                }
                /*
                 * The window is reduced slightly on every edge with a taskbar. The reduction does
                 * not reveal the taskbar from a full screen window on the primary display, which
                 * matches Edge, Firefox, Chrome, Sublime Text and PowerPoint, none of which reveals
                 * the taskbar from full screen mode. The reduction works for maximized windows.
                 */
                if (top) {
                    clientRect->top += kAutoHideTaskBarThickness;
                } else if (bottom) {
                    clientRect->bottom -= kAutoHideTaskBarThickness;
                } else if (left) {
                    clientRect->left += kAutoHideTaskBarThickness;
                } else if (right) {
                    clientRect->right -= kAutoHideTaskBarThickness;
                }
            }
        }
        /*
         * WVR_REDRAW reduces the visual artifacts of resizing. The return value must be 0 if wParam
         * is FALSE, as the documentation of Microsoft specifies. A window that D3D paints must not
         * return WVR_REDRAW, because Windows then misplaces the client pixels and the child windows
         * by the width and the height of the upper left non-client area. The defect is confirmed
         * from Windows 7 to Windows 10 and is untested on Windows 11 and on earlier systems.
         */

        /*
         * https://github.com/chromium/chromium/blob/5d297da3cf2a642e9ace2b23fed097370bc70814/ui/views/win/hwnd_message_handler.cc#L2330
         * Chromium does not return WVR_REDRAW, because child HWNDs are otherwise mispositioned.
         */
        *result = FALSE;
        return true;
    }

    bool Win32WindowContext::systemMenuHandler(HWND hWnd, UINT message, WPARAM wParam,
                                               LPARAM lParam, LRESULT *result) {
        Q_ASSERT(hWnd);
        Q_ASSERT(result);
        const auto getNativePosFromMouse = [lParam]() -> POINT {
            return {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        };
        const auto getNativeGlobalPosFromKeyboard = [hWnd]() -> POINT {
            const bool maxOrFull = isMaximized(hWnd) || isFullScreen(hWnd);
            const int frameSize = getResizeBorderThickness(hWnd);
            const int horizontalOffset =
                ((maxOrFull || !isSystemBorderEnabled()) ? 0 : frameSize);
            const auto verticalOffset = [hWnd, maxOrFull, frameSize]() -> int {
                const int titleBarHeight = getTitleBarHeight(hWnd);
                if (!isSystemBorderEnabled()) {
                    return titleBarHeight;
                }
                if (isWin11OrGreater()) {
                    if (maxOrFull) {
                        return (titleBarHeight + frameSize);
                    }
                    return titleBarHeight;
                }
                if (maxOrFull) {
                    return titleBarHeight;
                }
                return titleBarHeight - frameSize;
            }();
            RECT windowPos{};
            ::GetWindowRect(hWnd, &windowPos);
            return {static_cast<LONG>(windowPos.left + horizontalOffset),
                    static_cast<LONG>(windowPos.top + verticalOffset)};
        };
        bool shouldShowSystemMenu = false;
        bool broughtByKeyboard = false;
        POINT nativeGlobalPos{};

        switch (message) {
            case WM_RBUTTONUP: {
                const POINT nativeLocalPos = getNativePosFromMouse();
                const QPoint qtScenePos = QHighDpi::fromNativeLocalPosition(
                    point2qpoint(nativeLocalPos), m_windowHandle.data());
                WindowAgentBase::SystemButton sysButtonType = WindowAgentBase::Unknown;
                if (isInTitleBarDraggableArea(qtScenePos) ||
                    (isInSystemButtons(qtScenePos, &sysButtonType) &&
                     sysButtonType == WindowAgentBase::WindowIcon)) {
                    shouldShowSystemMenu = true;
                    nativeGlobalPos = nativeLocalPos;
                    ::ClientToScreen(hWnd, &nativeGlobalPos);
                }
                break;
            }
            case WM_NCRBUTTONUP: {
                if (wParam == HTCAPTION) {
                    shouldShowSystemMenu = true;
                    nativeGlobalPos = getNativePosFromMouse();
                }
                break;
            }
            case WM_SYSCOMMAND: {
                const WPARAM filteredWParam = (wParam & 0xFFF0);
                switch (filteredWParam) {
                    case SC_MOUSEMENU:
                        shouldShowSystemMenu = true;
                        nativeGlobalPos = getNativeGlobalPosFromKeyboard();
                        break;
                    case SC_KEYMENU:
                        if (lParam == VK_SPACE) {
                            shouldShowSystemMenu = true;
                            broughtByKeyboard = true;
                            nativeGlobalPos = getNativeGlobalPosFromKeyboard();
                        }
                        break;
                    default:
                        break;
                }
                break;
            }
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN: {
                const bool altPressed = ((wParam == VK_MENU) || (::GetKeyState(VK_MENU) < 0));
                const bool spacePressed = ((wParam == VK_SPACE) || (::GetKeyState(VK_SPACE) < 0));
                if (altPressed && spacePressed) {
                    shouldShowSystemMenu = true;
                    broughtByKeyboard = true;
                    nativeGlobalPos = getNativeGlobalPosFromKeyboard();
                }
                break;
            }
            default:
                break;
        }

        if (shouldShowSystemMenu) {
            const ManagedWindowGuard guard(this, hWnd);
            static HHOOK mouseHook = nullptr;
            static std::optional<POINT> mouseClickPos;
            static bool mouseDoubleClicked = false;
            bool mouseHookedLocal = false;
            const auto cleanup = qScopeGuard([&mouseHookedLocal] {
                if (!mouseHookedLocal)
                    return;
                ::UnhookWindowsHookEx(mouseHook);
                mouseHook = nullptr;
                mouseClickPos.reset();
                mouseDoubleClicked = false;
            });

            // A click on the icon button opens the menu.
            if (iconButtonClickTime > 0) {
                POINT menuPos{0, static_cast<LONG>(getTitleBarHeight(hWnd))};
                if (const auto tb = titleBar()) {
                    const int titleBarHeight = m_delegate->mapGeometryToScene(tb).height();
                    menuPos.y = QHighDpi::toNativeLocalPosition(QPoint(0, titleBarHeight), m_windowHandle.data()).y();
                }
                ::ClientToScreen(hWnd, &menuPos);
                nativeGlobalPos = menuPos;

#ifdef Q_CC_MINGW
#  define MOUSE_HOOK CALLBACK
#else
#  define MOUSE_HOOK
#endif

                // Installation of the mouse hook
                if (!mouseHook) {
                    mouseHook = ::SetWindowsHookExW(
                        WH_MOUSE,
                        [](int nCode, WPARAM wParam, LPARAM lParam) -> LRESULT MOUSE_HOOK {
                            if (nCode >= 0) {
                                switch (wParam) {
                                    case WM_LBUTTONDBLCLK:
                                        mouseDoubleClicked = true;
                                        Q_FALLTHROUGH();

                                        // case WM_POINTERDOWN:

                                    case WM_LBUTTONDOWN: {
                                        auto pMouseStruct =
                                            reinterpret_cast<MOUSEHOOKSTRUCT *>(lParam);
                                        if (pMouseStruct) {
                                            mouseClickPos = pMouseStruct->pt;
                                        }
                                        break;
                                    }
                                    default:
                                        break;
                                }
                            }
                            return ::CallNextHookEx(nullptr, nCode, wParam, lParam);
                        },
                        nullptr, ::GetCurrentThreadId());
                    mouseHookedLocal = mouseHook != nullptr;
                }
            }

#undef MOUSE_HOOK

            bool res = showSystemMenu_sys(this, hWnd, nativeGlobalPos, broughtByKeyboard,
                                          isHostSizeFixed());

            // The cleanup guard owns the hook independently of the lifetime of the context.
            *result = FALSE;
            if (!guard.isCurrent())
                return true;

            // The recorded click is checked before the scope guard uninstalls the hook.
            if (mouseHookedLocal) {
                // Emulation of the behavior of the native icon button
                if (!res && mouseClickPos.has_value()) {
                    POINT nativeLocalPos = mouseClickPos.value();
                    ::ScreenToClient(hWnd, &nativeLocalPos);
                    QPoint qtScenePos = QHighDpi::fromNativeLocalPosition(
                        point2qpoint(nativeLocalPos), m_windowHandle.data());
                    WindowAgentBase::SystemButton sysButtonType = WindowAgentBase::Unknown;
                    if (isInSystemButtons(qtScenePos, &sysButtonType) &&
                        sysButtonType == WindowAgentBase::WindowIcon) {
                        iconButtonClickLevel |= IconButtonClicked;
                        if (::GetTickCount64() - iconButtonClickTime <= ::GetDoubleClickTime()) {
                            iconButtonClickLevel |= IconButtonTriggersClose;
                        }
                    }
                }

                if (mouseDoubleClicked) {
                    iconButtonClickLevel |= IconButtonDoubleClicked;
                }
            }

            /*
             * The platform plugin of Qt handles the system menu separately and assumes the native
             * frame, which the window no longer has. The handler returns early, so that the
             * handling of Qt does not run.
             */
            *result = FALSE;
            return true;
        }
        return false;
    }

}
