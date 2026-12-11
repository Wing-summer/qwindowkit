/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#include "quickwindowagent.h"
#include "quickwindowagent_p.h"

#include <QtQuick/QQuickWindow>
#include <QtQuick/private/qquickanchors_p.h>

#include "quickitemdelegate_p.h"

namespace QWK {

    QuickWindowAgentPrivate::QuickWindowAgentPrivate() = default;

    QuickWindowAgentPrivate::~QuickWindowAgentPrivate() {
#if defined(Q_OS_WINDOWS) && QWINDOWKIT_CONFIG(ENABLE_WINDOWS_SYSTEM_BORDERS)
        /*
         * The window can have deleted the item already. Otherwise, the filters and the render
         * callbacks of the item are removed before the base class destroys the context on which
         * they depend.
         */
        delete borderItem.data();
#endif
    }

    QuickWindowAgent::QuickWindowAgent(QObject *parent)
        : QuickWindowAgent(*new QuickWindowAgentPrivate(), parent) {
    }

    QuickWindowAgent::~QuickWindowAgent() = default;

    bool QuickWindowAgent::setup(QQuickWindow *window) {
        Q_ASSERT(window);
        if (!window) {
            return false;
        }

        Q_D(QuickWindowAgent);
        if (d->context) {
            return false;
        }

        d->setup(window, new QuickItemDelegate());

#if defined(Q_OS_WINDOWS) && QWINDOWKIT_CONFIG(ENABLE_WINDOWS_SYSTEM_BORDERS)
        d->setupWindows10BorderWorkaround();
#endif
        return true;
    }

    QQuickItem *QuickWindowAgent::titleBar() const {
        Q_D(const QuickWindowAgent);
        return static_cast<QQuickItem *>(d->context->titleBar());
    }

    void QuickWindowAgent::setTitleBar(QQuickItem *item) {
        Q_D(QuickWindowAgent);
        d->replaceTitleBar(item);
    }

    void QuickWindowAgentPrivate::notifyTitleBarReplaced(QObject *item,
                                                         const SystemButtonList &clearedButtons) {
        Q_Q(QuickWindowAgent);
        for (const auto &entry : clearedButtons) {
            Q_EMIT q->systemButtonChanged(entry.first, nullptr);
        }
#ifdef Q_OS_MACOS
        q->setSystemButtonArea(nullptr);
#endif
        Q_EMIT q->titleBarWidgetChanged(static_cast<QQuickItem *>(item));
    }

    // The macOS updates are queued, so that they run after the destruction finishes.
    void QuickWindowAgentPrivate::notifyTitleBarDestroyed(const SystemButtonList &clearedButtons) {
        Q_Q(QuickWindowAgent);
        for (const auto &entry : clearedButtons) {
            Q_EMIT q->systemButtonChanged(entry.first, nullptr);
        }
        Q_EMIT q->titleBarWidgetChanged(nullptr);
#ifdef Q_OS_MACOS
        QMetaObject::invokeMethod(
            q, [q] { q->setSystemButtonArea(nullptr); }, Qt::QueuedConnection);
#endif
    }

    QQuickItem *QuickWindowAgent::systemButton(SystemButton button) const {
        Q_D(const QuickWindowAgent);
        return static_cast<QQuickItem *>(d->context->systemButton(button));
    }

    void QuickWindowAgent::setSystemButton(SystemButton button, QQuickItem *item) {
        Q_D(QuickWindowAgent);
        if (!d->context->setSystemButton(button, item)) {
            return;
        }
        Q_EMIT systemButtonChanged(button, item);
    }

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    bool QuickWindowAgent::isHitTestVisible(QQuickItem *item) const
#else
    bool QuickWindowAgent::isHitTestVisible(const QQuickItem *item) const
#endif
    {
        Q_D(const QuickWindowAgent);
        return d->context->isHitTestVisible(item);
    }

    void QuickWindowAgent::setHitTestVisible(QQuickItem *item, bool visible) {
        Q_D(QuickWindowAgent);
        d->context->setHitTestVisible(item, visible);
    }

    QuickWindowAgent::QuickWindowAgent(QuickWindowAgentPrivate &d, QObject *parent)
        : WindowAgentBase(d, parent) {
    }

}
