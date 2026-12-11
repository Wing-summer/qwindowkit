/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#include "widgetwindowagent_p.h"

#include <QtCore/QSet>
#include <QtCore/QVector>
#include <QtGui/QtEvents>
#include <QtWidgets/QLayout>

namespace QWK {

    /*
     * The automatic safe-area margins of QWidget can leave an empty strip above the title bar. Some
     * supported Qt versions also enable the margins on child widgets. The host, the subtree of the
     * title bar and the ancestor containers between them therefore opt out of the margins.
     */
    class CocoaWidgetSafeAreaHandler : public QObject {
    public:
        explicit CocoaWidgetSafeAreaHandler(QWidget *host) : host(host) {
            host->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
            refreshLayout(host);
        }

        ~CocoaWidgetSafeAreaHandler() override {
            if (titleBar)
                titleBar->removeEventFilter(this);
            clearBoundaryWidgets();
            restoreTitleBar();
        }

        void setTitleBar(QWidget *widget) {
            if (titleBar)
                titleBar->removeEventFilter(this);
            clearBoundaryWidgets();
            restoreTitleBar();
            titleBar = widget;
            if (titleBar)
                titleBar->installEventFilter(this);
            updateTitleBar();
        }

    protected:
        bool eventFilter(QObject *, QEvent *event) override {
            switch (event->type()) {
                case QEvent::ChildAdded:
                case QEvent::ChildRemoved:
                case QEvent::ChildPolished:
                case QEvent::ParentChange:
                case QEvent::Show:
                case QEvent::Hide:
                    if (!updatePending) {
                        updatePending = true;
                        QMetaObject::invokeMethod(
                            this,
                            [this] {
                                updatePending = false;
                                updateTitleBar();
                            },
                            Qt::QueuedConnection);
                    }
                    break;
                default:
                    break;
            }
            return false;
        }

    private:
        struct WidgetState {
            QPointer<QWidget> widget;
            bool respectsSafeArea;
        };

        static void invalidateLayout(QWidget *widget) {
            if (auto layout = widget->layout())
                layout->invalidate();
            widget->updateGeometry();
            widget->update();
        }

        static void refreshLayout(QWidget *widget) {
            invalidateLayout(widget);
            if (auto layout = widget->layout())
                layout->activate();
        }

        static void collectWidgets(QWidget *widget, QSet<QWidget *> &widgets,
                                   QSet<QWidget *> &childWindows) {
            widgets.insert(widget);
            for (auto child : widget->children()) {
                auto childWidget = qobject_cast<QWidget *>(child);
                if (!childWidget)
                    continue;
                if (childWidget->isWindow())
                    childWindows.insert(childWidget);
                else
                    collectWidgets(childWidget, widgets, childWindows);
            }
        }

        void clearBoundaryWidgets() {
            for (const auto &widget : boundaryWidgets) {
                if (widget)
                    widget->removeEventFilter(this);
            }
            boundaryWidgets.clear();
        }

        void watchBoundaryWidgets(QSet<QWidget *> widgets, const QSet<QWidget *> &managedWidgets) {
            auto parent = titleBar ? titleBar->parentWidget() : nullptr;
            while (parent) {
                widgets.insert(parent);
                if (parent->isWindow())
                    break;
                parent = parent->parentWidget();
            }
            widgets.subtract(managedWidgets);
            for (auto widget : widgets) {
                boundaryWidgets.append(widget);
                widget->installEventFilter(this);
            }
        }

        void restoreTitleBar() {
            for (const auto &state : widgets) {
                if (auto widget = state.widget.data()) {
                    widget->removeEventFilter(this);
                    if (state.respectsSafeArea)
                        widget->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea);
                    invalidateLayout(widget);
                }
            }
            widgets.clear();
        }

        /*
         * Recomputes the managed widgets: the title bar, its descendants that are not separate
         * windows, and its ancestors below the host. A widget that leaves the set gets its former
         * value of Qt::WA_ContentsMarginsRespectsSafeArea back, and a widget that enters the set
         * has the attribute removed. The boundary widgets, which are the child windows inside the
         * title bar and the ancestors of the title bar up to its window, are only watched, so that
         * a structural change at the boundary triggers the next update. Updates are queued,
         * because the watched events arrive while Qt changes the widget tree.
         */
        void updateTitleBar() {
            clearBoundaryWidgets();
            QSet<QWidget *> current;
            QSet<QWidget *> childWindows;
            if (host && titleBar && titleBar->window() == host) {
                collectWidgets(titleBar, current, childWindows);
                for (auto parent = titleBar->parentWidget(); parent && parent != host;
                     parent = parent->parentWidget())
                    current.insert(parent);
            }

            QSet<QWidget *> tracked;
            for (auto it = widgets.begin(); it != widgets.end();) {
                auto widget = it->widget.data();
                if (widget && current.contains(widget)) {
                    tracked.insert(widget);
                    ++it;
                    continue;
                }
                if (widget) {
                    if (widget != titleBar)
                        widget->removeEventFilter(this);
                    if (it->respectsSafeArea)
                        widget->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea);
                    invalidateLayout(widget);
                }
                it = widgets.erase(it);
            }

            QVector<QPointer<QWidget>> changed;
            for (auto widget : current) {
                if (!tracked.contains(widget)) {
                    widgets.append(
                        {widget, widget->testAttribute(Qt::WA_ContentsMarginsRespectsSafeArea)});
                    widget->installEventFilter(this);
                }
                if (widget->testAttribute(Qt::WA_ContentsMarginsRespectsSafeArea)) {
                    widget->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
                    changed.append(widget);
                }
            }
            watchBoundaryWidgets(childWindows, current);

            const auto hostWidget = host;
            for (const auto &widget : changed) {
                if (widget)
                    refreshLayout(widget);
            }
            if (!changed.isEmpty() && hostWidget)
                refreshLayout(hostWidget);
        }

        QPointer<QWidget> host;
        QPointer<QWidget> titleBar;
        QVector<QPointer<QWidget>> boundaryWidgets;
        QVector<WidgetState> widgets;
        bool updatePending = false;
    };

    void WidgetWindowAgentPrivate::setupCocoaWindow() {
        // QWK_DISABLE_SAFE_AREA_WORKAROUND=1 keeps the default safe-area margins of Qt.
        if (qEnvironmentVariableIntValue("QWK_DISABLE_SAFE_AREA_WORKAROUND"))
            return;
        if (context->key() == QStringLiteral("cocoa"))
            safeAreaHandler = std::make_unique<CocoaWidgetSafeAreaHandler>(
                static_cast<QWidget *>(context->host()));
    }

    void WidgetWindowAgentPrivate::updateCocoaTitleBar() {
        if (auto handler = static_cast<CocoaWidgetSafeAreaHandler *>(safeAreaHandler.get()))
            handler->setTitleBar(static_cast<QWidget *>(context->titleBar()));
    }

    static inline QRect getWidgetSceneRect(QWidget *widget) {
        return {widget->mapTo(widget->window(), QPoint()), widget->size()};
    }

    /*
     * Connects a system button area widget to the window context. The callback reports the
     * geometry of the widget in window coordinates, and every move or resize of the widget makes
     * the context position the native buttons again. Destroying the widget removes the callback.
     */
    class SystemButtonAreaWidgetEventFilter : public QObject {
    public:
        SystemButtonAreaWidgetEventFilter(QWidget *widget, AbstractWindowContext *ctx,
                                          QObject *parent = nullptr)
            : QObject(parent), ctx(ctx) {
            widget->installEventFilter(this);
            connect(widget, &QObject::destroyed, this,
                    [ctx] { ctx->setSystemButtonAreaCallback({}); });
            ctx->setSystemButtonAreaCallback([area = QPointer<QWidget>(widget)](const QSize &) {
                return area ? getWidgetSceneRect(area) : QRect();
            });
        }
        ~SystemButtonAreaWidgetEventFilter() override = default;

    protected:
        bool eventFilter(QObject *obj, QEvent *event) override {
            Q_UNUSED(obj)
            switch (event->type()) {
                case QEvent::Move:
                case QEvent::Resize: {
                    ctx->updateSystemButtonArea();
                    break;
                }

                default:
                    break;
            }
            return false;
        }

    protected:
        AbstractWindowContext *ctx;
    };

    QWidget *WidgetWindowAgent::systemButtonArea() const {
        Q_D(const WidgetWindowAgent);
        return d->systemButtonAreaWidget;
    }

    void WidgetWindowAgent::setSystemButtonArea(QWidget *widget) {
        Q_D(WidgetWindowAgent);
        /*
         * The QPointer of a destroyed area is null, but the handler of the area must still be
         * disconnected.
         */
        if (d->systemButtonAreaWidget == widget &&
            (widget || !d->systemButtonAreaWidgetEventFilter))
            return;

        auto ctx = d->context.get();
        /*
         * The QPointer is already null during destroyed(). The previous registration is removed
         * nevertheless before another area or a custom callback is installed.
         */
        d->systemButtonAreaWidgetEventFilter.reset();
        d->systemButtonAreaWidget = widget;
        if (!widget) {
            ctx->setSystemButtonAreaCallback({});
            return;
        }
        d->systemButtonAreaWidgetEventFilter =
            std::make_unique<SystemButtonAreaWidgetEventFilter>(widget, ctx);
    }

    ScreenRectCallback WidgetWindowAgent::systemButtonAreaCallback() const {
        Q_D(const WidgetWindowAgent);
        return d->systemButtonAreaWidget ? nullptr : d->context->systemButtonAreaCallback();
    }

    void WidgetWindowAgent::setSystemButtonAreaCallback(const ScreenRectCallback &callback) {
        Q_D(WidgetWindowAgent);
        setSystemButtonArea(nullptr);
        d->context->setSystemButtonAreaCallback(callback);
    }

}
