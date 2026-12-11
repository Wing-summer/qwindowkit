// Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
// Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
// SPDX-License-Identifier: Apache-2.0

#include "widgetwindowagent.h"
#include "widgetwindowagent_p.h"

#include <QtGui/QtEvents>
#include <QtGui/QPainter>
#include <QtCore/QDebug>

#include "widgetitemdelegate_p.h"

namespace QWK {

    WidgetWindowAgentPrivate::WidgetWindowAgentPrivate() = default;

    WidgetWindowAgentPrivate::~WidgetWindowAgentPrivate() = default;

    WidgetWindowAgent::WidgetWindowAgent(QObject *parent)
        : WidgetWindowAgent(*new WidgetWindowAgentPrivate(), parent) {
    }

    WidgetWindowAgent::~WidgetWindowAgent() = default;

    bool WidgetWindowAgent::setup(QWidget *w) {
        Q_ASSERT(w);
        if (!w) {
            return false;
        }

#if defined(_DEBUG) || !defined(NDEBUG)
        if (w->inherits("QDockWidget")) {
            qWarning()
                << "QWK::WidgetWindowAgent: QWindowKit does not support QDockWidget as top window.";
        }
#endif

        Q_D(WidgetWindowAgent);
        if (d->context) {
            return false;
        }

        // Qt will create invisible native window container for native QWidget
        // without this attribute, and this behavior will break QWK functionality.
        // So far enabling this attribute is a must for QWK users.
        w->setAttribute(Qt::WA_DontCreateNativeAncestors);
        // Make sure the native window handle is actually created before we apply
        // various hooks.
        // w->setAttribute(Qt::WA_NativeWindow); // ### FIXME: Check

        d->setup(w, new WidgetItemDelegate());

#ifdef Q_OS_MACOS
        d->setupCocoaWindow();
#endif
#if defined(Q_OS_WINDOWS) && QWINDOWKIT_CONFIG(ENABLE_WINDOWS_SYSTEM_BORDERS)
        d->setupWindows10BorderWorkaround();
#endif
        return true;
    }

    QWidget *WidgetWindowAgent::titleBar() const {
        Q_D(const WidgetWindowAgent);
        return static_cast<QWidget *>(d->context->titleBar());
    }

    void WidgetWindowAgent::setTitleBar(QWidget *w) {
        Q_D(WidgetWindowAgent);
        d->replaceTitleBar(w);
    }

    void WidgetWindowAgentPrivate::notifyTitleBarReplaced(QObject *item,
                                                          const SystemButtonList &clearedButtons) {
        Q_Q(WidgetWindowAgent);
        for (const auto &entry : clearedButtons) {
            Q_EMIT q->systemButtonChanged(entry.first, nullptr);
        }
#ifdef Q_OS_MACOS
        q->setSystemButtonArea(nullptr);
        updateCocoaTitleBar();
#endif
        Q_EMIT q->titleBarChanged(static_cast<QWidget *>(item));
    }

    // The macOS updates are queued, so that they run after the destruction finishes.
    void WidgetWindowAgentPrivate::notifyTitleBarDestroyed(const SystemButtonList &clearedButtons) {
        Q_Q(WidgetWindowAgent);
        for (const auto &entry : clearedButtons) {
            Q_EMIT q->systemButtonChanged(entry.first, nullptr);
        }
        Q_EMIT q->titleBarChanged(nullptr);
#ifdef Q_OS_MACOS
        QMetaObject::invokeMethod(
            q,
            [this, q] {
                q->setSystemButtonArea(nullptr);
                updateCocoaTitleBar();
            },
            Qt::QueuedConnection);
#endif
    }

    QWidget *WidgetWindowAgent::systemButton(SystemButton button) const {
        Q_D(const WidgetWindowAgent);
        return static_cast<QWidget *>(d->context->systemButton(button));
    }

    void WidgetWindowAgent::setSystemButton(SystemButton button, QWidget *w) {
        Q_D(WidgetWindowAgent);
        if (!d->context->setSystemButton(button, w)) {
            return;
        }
        Q_EMIT systemButtonChanged(button, w);
    }

    bool WidgetWindowAgent::isHitTestVisible(const QWidget *w) const {
        Q_D(const WidgetWindowAgent);
        return d->context->isHitTestVisible(w);
    }

    void WidgetWindowAgent::setHitTestVisible(QWidget *w, bool visible) {
        Q_D(WidgetWindowAgent);
        d->context->setHitTestVisible(w, visible);
    }

    WidgetWindowAgent::WidgetWindowAgent(WidgetWindowAgentPrivate &d, QObject *parent)
        : WindowAgentBase(d, parent) {
    }

}
