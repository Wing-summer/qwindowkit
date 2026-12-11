/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef WIN32WINDOWCONTEXT_P_H
#define WIN32WINDOWCONTEXT_P_H

/*
 * Private header of QWindowKit. The header is not part of the QWindowKit API and can change or
 * be removed in any version without notice.
 */

#include <QWKCore/qwkconfig.h>
#include <QWKCore/qwindowkit_windows.h>
#include <QWKCore/private/abstractwindowcontext_p.h>

namespace QWK {

    struct ACCENT_POLICY;

    class Win32WindowContext : public AbstractWindowContext {
        Q_OBJECT
    public:
        Win32WindowContext();
        ~Win32WindowContext() override;

        enum WindowPart {
            Outside,
            ClientArea,
            ChromeButton,
            ResizeBorder,
            FixedBorder,
            TitleBar,
        };
        Q_ENUM(WindowPart)

        QString key() const override;
        void raiseWindow() override;
        void showSystemMenu(const QPoint &pos) override;
#if QWINDOWKIT_CONFIG(ENABLE_WINDOWS_SYSTEM_BORDERS)
        QColor windows10BorderColor() const override;
        void drawWindows10BorderNative() override;
        void setWindows10BorderActive(bool active) override;
#endif

        QVariant windowAttribute(const QString &key) const override;

    protected:
        void winIdChanged(WId winId, WId oldWinId) override;
        bool windowAttributeChanged(const QString &key, const QVariant &attribute) override;
        QMargins effectiveExtraMargins(QMargins margins) const;
        virtual bool extendFrameMargins(const QMargins &margins);
        bool applyFrameMargins(const QMargins &margins);
        /*
         * Minimal DWM interface, which allows regression tests of the backdrop capability and of
         * the failure paths.
         */
        virtual bool supportsSystemBackdrop() const;
        virtual HRESULT querySystemBackdrop(int *type) const;
        virtual HRESULT setSystemBackdrop(int type);
        virtual bool supportsLegacyMica() const;
        virtual HRESULT setWindowDwmAttribute(DWORD attribute, const void *value, DWORD size);
        virtual bool setBlurBehind(bool enable);
        virtual bool supportsLegacyAcrylic() const;
        virtual bool setAccentPolicy(const ACCENT_POLICY &policy);

    public:
        bool windowProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT *result);

        bool systemMenuHandler(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam,
                               LRESULT *result);

        /*
         * Handles the mouse messages of the system buttons. The Snap Layout of Windows 11 requires
         * that the maximize button reports HTMAXBUTTON to the system, while Qt must still receive
         * the mouse input of every system button. The handler therefore intercepts the non-client
         * mouse messages over the buttons and forwards them to Qt as client messages. The handling
         * is separate from the other message handlers because of its size.
         */
        bool snapLayoutHandler(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam,
                               LRESULT *result);

        bool customWindowHandler(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam,
                                 LRESULT *result);

        bool nonClientCalcSizeHandler(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam,
                                      LRESULT *result);

    protected:
        /*
         * The last hit test result, which the handling of WM_MOUSEMOVE and WM_NCMOUSELEAVE
         * requires.
         */
        WindowPart lastHitTestResult = WindowPart::Outside;
        int lastHitTestResultRaw = HTNOWHERE;

        /*
         * Whether the last mouse leave message was blocked, which the filtering of superfluous
         * WM_MOUSELEAVE messages requires.
         */
        bool mouseLeaveBlocked = false;

        // State of the emulation of the native icon button
        uint64_t iconButtonClickTime = 0;
        int iconButtonClickLevel = 0;

        // Attributes
        bool noSystemMenu = false;
        bool windows10BorderInactive = false;
        QMargins appliedFrameMargins;
        quint64 frameMarginsRevision = 0;
        quint64 materialRevision = 0;

        /*
         * Qt can recreate the HWND while the QWindow stays alive. The last stable frame rectangle
         * is kept, so that the recreation by Qt does not apply an outdated offset between the
         * client area and the frame.
         */
        RECT frameRectBeforeWinIdChange{};
        bool hasFrameRectBeforeWinIdChange = false;
        RECT pendingFrameRectAfterWinIdChange{};
        bool hasPendingFrameRectAfterWinIdChange = false;
        bool restoringFrameRectAfterWinIdChange = false;
    };

}

#endif // WIN32WINDOWCONTEXT_P_H
