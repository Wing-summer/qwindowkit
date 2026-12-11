/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#include "windowagentbase.h"
#include "windowagentbase_p.h"

#include <QWKCore/qwkconfig.h>

#include "qwkglobal_p.h"

#if defined(Q_OS_WINDOWS)
#  include "win32windowcontext_p.h"
#elif defined(Q_OS_MACOS)
#  include "cocoawindowcontext_p.h"
#elif defined(Q_OS_LINUX) && QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#  include "qwindowkit_x11.h"
#  include "qwindowkit_wayland.h"
#  include "waylandcontext_p.h"
#  include "x11context_p.h"
#endif
#include "qtwindowcontext_p.h"

Q_LOGGING_CATEGORY(qWindowKitLog, "qwindowkit")

namespace QWK {

    WindowAgentBasePrivate::WindowContextFactoryMethod
        WindowAgentBasePrivate::windowContextFactoryMethod = nullptr;

    WindowAgentBasePrivate::WindowAgentBasePrivate() = default;

    WindowAgentBasePrivate::~WindowAgentBasePrivate() = default;

    AbstractWindowContext *WindowAgentBasePrivate::createContext() const {
        if (windowContextFactoryMethod) {
            return windowContextFactoryMethod();
        }
#if QWINDOWKIT_CONFIG(FORCE_QT_WINDOW_CONTEXT)
        return new QtWindowContext();
#else
#  if defined(Q_OS_WINDOWS)
        return new Win32WindowContext();
#  elif defined(Q_OS_MACOS)
        return new CocoaWindowContext();
#  elif defined(Q_OS_LINUX) && QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#    ifdef QWK_HAS_WAYLAND_CONTEXT
        if (Private::isWaylandPlatform() && Private::waylandAPI().isValid()) {
            return new WaylandContext();
        }
#    endif
#    ifdef QWK_HAS_X11_CONTEXT
        if (Private::isX11Platform() && Private::x11API().isValid()) {
            return new X11Context();
        }
#    endif
#  endif
        // Fallback without native features
        return new QtWindowContext();
#endif
    }

    void WindowAgentBasePrivate::setup(QObject *host, WindowItemDelegate *delegate) {
        auto ctx = createContext();
        ctx->setup(host, delegate);
        context.reset(ctx);
    }

    WindowAgentBasePrivate::SystemButtonList WindowAgentBasePrivate::systemButtons() const {
        SystemButtonList result;
        for (int i = WindowAgentBase::WindowIcon; i <= WindowAgentBase::Close; ++i) {
            const auto role = static_cast<WindowAgentBase::SystemButton>(i);
            if (auto button = context->systemButton(role)) {
                result.append({role, button});
            }
        }
        return result;
    }

    bool WindowAgentBasePrivate::replaceTitleBar(QObject *item) {
        const auto cleared = systemButtons();
        if (!context->setTitleBar(item)) {
            return false;
        }

        QObject::disconnect(titleBarDestroyedConnection);
        titleBarDestroyedConnection = {};
        if (item) {
            titleBarDestroyedConnection = QObject::connect(item, &QObject::destroyed, q_ptr,
                                                           [this] { handleTitleBarDestroyed(); });
        }

        notifyTitleBarReplaced(item, cleared);
        return true;
    }

    /*
     * The title bar is destroyed while this function runs. Its derived part, such as the QWidget or
     * the QQuickItem, is already destroyed at this point, therefore only the state at the QObject
     * level and the pointers stored in the context are accessed.
     */
    void WindowAgentBasePrivate::handleTitleBarDestroyed() {
        titleBarDestroyedConnection = {};
        const auto cleared = systemButtons();
        /*
         * QObject clears the title bar QPointer before it emits destroyed(), except for QWidget,
         * whose destructor emits destroyed() earlier. setTitleBar(nullptr) would then compare
         * equal and leave the registrations in place.
         */
        context->removeTitleBar();
        notifyTitleBarDestroyed(cleared);
    }

    WindowAgentBase::~WindowAgentBase() = default;

    QVariant WindowAgentBase::windowAttribute(const QString &key) const {
        Q_D(const WindowAgentBase);
        return d->context->windowAttribute(key);
    }

    bool WindowAgentBase::setWindowAttribute(const QString &key, const QVariant &attribute) {
        Q_D(WindowAgentBase);
        return d->context->setWindowAttribute(key, attribute);
    }

    void WindowAgentBase::showSystemMenu(const QPoint &pos) {
        Q_D(WindowAgentBase);
        d->context->showSystemMenu(pos);
    }

    void WindowAgentBase::centralize() {
        Q_D(WindowAgentBase);
        d->context->centralizeWindow();
    }

    void WindowAgentBase::raise() {
        Q_D(WindowAgentBase);
        d->context->raiseWindow();
    }

    WindowAgentBase::WindowAgentBase(WindowAgentBasePrivate &d, QObject *parent)
        : QObject(parent), d_ptr(&d) {
        d.q_ptr = this;
    }

}
