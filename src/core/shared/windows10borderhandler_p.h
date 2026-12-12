/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef WINDOWS10BORDERHANDLER_P_H
#define WINDOWS10BORDERHANDLER_P_H

/*
 * Private header of QWindowKit. The header is not part of the QWindowKit API and can change or
 * be removed in any version without notice.
 */

#include <QtGui/QWindow>
#include <QtCore/QEvent>

#include <QWKCore/qwindowkit_windows.h>
#include <QWKCore/private/qwkglobal_p.h>
#include <QWKCore/private/abstractwindowcontext_p.h>

namespace QWK {

    class Windows10BorderHandler : public NativeEventFilter, public SharedEventFilter {
    public:
        inline Windows10BorderHandler(AbstractWindowContext *ctx, QObject *owner)
            : ctx(ctx), owner(owner) {
            ctx->installNativeEventFilter(this);
            ctx->installSharedEventFilter(this);
        }

        inline void setupNecessaryAttributes() {
            const auto guard = owner;
            const QPointer<AbstractWindowContext> context(ctx);
            const auto windowId = ctx->windowId();
            if (!ctx->windowAttribute(QStringLiteral("extra-margins")).isValid()) {
                /*
                 * https://github.com/microsoft/terminal/blob/71a6f26e6ece656084e87de1a528c4a8072eeabd/src/cascadia/WindowsTerminal/NonClientIslandWindow.cpp#L940
                 * The top frame must be extended into the client area.
                 */
                static QVariant defaultMargins = QVariant::fromValue(QMargins(0, 1, 0, 0));
                ctx->setWindowAttribute(QStringLiteral("extra-margins"), defaultMargins);
            }
            if (!guard || !context || context->windowId() != windowId)
                return;

            // The dark mode is enabled by default, because the system borders are white otherwise.
            if (!ctx->windowAttribute(QStringLiteral("dark-mode")).isValid())
                ctx->setWindowAttribute(QStringLiteral("dark-mode"), true);
            if (guard && context && context->windowId() == windowId)
                updateExtraMargins(isWindowActive());
        }

        inline bool isNormalWindow() const {
            return !(ctx->window()->windowStates() &
                     (Qt::WindowMinimized | Qt::WindowMaximized | Qt::WindowFullScreen));
        }

        inline void updateExtraMargins(bool windowActive) {
            /*
             * The handler is installed only if win10-border-needed is true. The activation state is
             * platform state and not an attribute value of the application.
             */
            ctx->setWindows10BorderActive(windowActive);
        }

        virtual void updateGeometry() = 0;

        virtual bool isWindowActive() const {
            return ctx->window()->isActive();
        }

    protected:
        bool nativeEventFilter(const QByteArray &eventType, void *message,
                               QT_NATIVE_EVENT_RESULT_TYPE *result) override {
            Q_UNUSED(eventType)
            Q_UNUSED(result)

            const auto msg = static_cast<const MSG *>(message);
            switch (msg->message) {
                case WM_DPICHANGED: {
                    const auto guard = owner;
                    const QPointer<AbstractWindowContext> context(ctx);
                    updateGeometry();
                    if (guard && context)
                        updateExtraMargins(isWindowActive());
                    break;
                }

                case WM_ACTIVATE: {
                    updateExtraMargins(LOWORD(msg->wParam) != WA_INACTIVE);
                    break;
                }

                case WM_THEMECHANGED:
                case WM_SYSCOLORCHANGE:
                case WM_DWMCOLORIZATIONCOLORCHANGED: {
                    /*
                     * After the user changes the accent color in the personalization settings,
                     * Windows draws the native border white, as if the dark mode were disabled,
                     * until the dark mode is applied again. The attribute is therefore written
                     * again.
                     */
                    if (ctx->windowAttribute(QStringLiteral("dark-mode")).toBool()) {
                        ctx->setWindowAttribute(QStringLiteral("dark-mode"), true);
                    }
                    break;
                }

                default:
                    break;
            }
            return false;
        }

        bool sharedEventFilter(QObject *obj, QEvent *event) override {
            Q_UNUSED(obj)

            if (event->type() == QEvent::WinIdChange) {
                if (ctx->windowId()) {
                    const auto guard = owner;
                    const QPointer<AbstractWindowContext> context(ctx);
                    setupNecessaryAttributes();
                    if (guard && context)
                        updateGeometry();
                }
            }
            return false;
        }

    protected:
        AbstractWindowContext *ctx;
        QPointer<QObject> owner;
    };

}

#endif // WINDOWS10BORDERHANDLER_P_H
