/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#include "widgetwindowagent_p.h"

#include <QtCore/QDebug>
#include <QtCore/QDateTime>
#include <QtGui/QRegion>

#include <QtCore/private/qcoreapplication_p.h>

#include <QWKCore/qwindowkit_windows.h>
#include <QWKCore/private/qwkglobal_p.h>
#include <QWKCore/private/windows10borderhandler_p.h>

namespace QWK {

#if QWINDOWKIT_CONFIG(ENABLE_WINDOWS_SYSTEM_BORDERS)
    /*
     * Painting of the Windows 10 top border in Qt Widgets.
     *
     * A repaint of a widget window ends with QWindowsBackingStore::flush(), which copies the
     * buffer to the screen:
     * https://github.com/qt/qtbase/blob/e26a87f1ecc40bc8c6aa5b889fce67410a57a702/src/plugins/platforms/windows/qwindowsbackingstore.cpp#L42
     * The top border is drawn with GDI after this call, otherwise the flush overwrites it.
     *
     * Two mutually exclusive paths lead to a repaint:
     *
     * 1. Windows sends WM_PAINT, and Qt immediately sends a QExposeEvent or a QResizeEvent to the
     *    QWidgetWindow, whose handler ends with the flush.
     * 2. A timer or user input makes Qt repaint spontaneously. The QWidget receives
     *    QEvent::UpdateRequest, whose handler also ends with the flush.
     *
     * The handler intercepts both events and draws the border after the flush.
     *
     * Qt calls BeginPaint() and EndPaint() itself during WM_PAINT:
     * https://github.com/qt/qtbase/blob/e26a87f1ecc40bc8c6aa5b889fce67410a57a702/src/plugins/platforms/windows/qwindowswindow.cpp#L2440
     * The border must be drawn between these two calls, therefore neither the arrival of WM_PAINT
     * nor the return of the window procedure is a valid point for drawing it.
     */

    class WidgetBorderHandler : public QObject, public Windows10BorderHandler {
    public:
        explicit WidgetBorderHandler(QWidget *widget, AbstractWindowContext *ctx,
                                     QObject *parent = nullptr)
            : QObject(parent), Windows10BorderHandler(ctx, this), widget(widget) {
            widget->installEventFilter(this);

            // First update
            if (ctx->windowId()) {
                setupNecessaryAttributes();
            }
        }

        void updateGeometry() override {
            /*
             * No content margins are set for the painted top border. Margins round incorrectly
             * for the thin border at a fractional device pixel ratio, and without margins the
             * border covers at most about one pixel of the window content.
             */
        }

        bool isWindowActive() const override {
            return widget->isActiveWindow();
        }

        void forwardEventAndDraw(QObject *receiver, QObject *currentFilter, QEvent *event) {
            // https://github.com/qt/qtbase/blob/e26a87f1ecc40bc8c6aa5b889fce67410a57a702/src/widgets/kernel/qapplication.cpp#L3286
            const QPointer<QObject> handlerGuard(this);
            const QPointer<QObject> receiverGuard(receiver);
            const QPointer<AbstractWindowContext> contextGuard(ctx);
            /*
             * Filters may destroy the window, or only the agent together with this handler.
             * A surviving receiver still receives its event if the agent is gone.
             */
            if (!forwardObjectEventFilters(currentFilter, receiver, event) && receiverGuard) {
                // Qt paints and flushes first.
                std::ignore = receiver->event(event);
                QCoreApplicationPrivate::setEventSpontaneous(event, false);
            }

            /*
             * Both native Expose and spontaneous UpdateRequest must finish painting
             * before the top border is drawn. The context is called directly because this
             * handler may be destroyed.
             */
            if (handlerGuard && receiverGuard && contextGuard) {
                contextGuard->drawWindows10BorderNative();
            }
        }

    protected:
        bool sharedEventFilter(QObject *obj, QEvent *event) override {
            Q_UNUSED(obj)

            switch (event->type()) {
                case QEvent::Expose: {
                    /*
                     * Qt sends a QExposeEvent or a QResizeEvent to the QWindow for every WM_PAINT.
                     * When the expose handler runs, Qt has called BeginPaint(), which makes it the
                     * point at which the top border is drawn. A QExposeEvent follows every
                     * QResizeEvent immediately, therefore the resize event is not intercepted.
                     */
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
                    struct ExposeEvent : public QExposeEvent {
                        inline const QRegion &getRegion() const { return m_region; }
                    };
                    auto ee = static_cast<ExposeEvent *>(event);
                    bool exposeRegionValid = !ee->getRegion().isNull();
#else
                    auto ee = static_cast<QExposeEvent *>(event);
                    bool exposeRegionValid = !ee->region().isNull();
#endif
                    auto window = widget->windowHandle();
                    if (window && window->isExposed() && isNormalWindow() && exposeRegionValid) {
                        forwardEventAndDraw(window, ctx, event);
                        return true;
                    }
                    break;
                }
                default:
                    break;
            }
            return Windows10BorderHandler::sharedEventFilter(obj, event);
        }

        bool eventFilter(QObject *obj, QEvent *event) override {
            Q_UNUSED(obj)

            switch (event->type()) {
                case QEvent::UpdateRequest: {
                    if (!isNormalWindow())
                        break;
                    forwardEventAndDraw(widget, this, event);
                    return true;
                }

                case QEvent::WindowActivate:
                case QEvent::WindowDeactivate: {
                    widget->update();
                    break;
                }

                default:
                    break;
            }
            return false;
        }

        QWidget *widget;
    };

    void WidgetWindowAgentPrivate::setupWindows10BorderWorkaround() {
        // Installation of the painting hook
        auto ctx = context.get();
        if (ctx->windowAttribute(QStringLiteral("win10-border-needed")).toBool()) {
            borderHandler =
                std::make_unique<WidgetBorderHandler>(static_cast<QWidget *>(ctx->host()), ctx);
        }
    }
#endif

}
