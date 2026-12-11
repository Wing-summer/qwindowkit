/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef WINDOWAGENTBASEPRIVATE_H
#define WINDOWAGENTBASEPRIVATE_H

/*
 * Private header of QWindowKit. The header is not part of the QWindowKit API and can change or
 * be removed in any version without notice.
 */

#include <QWKCore/windowagentbase.h>
#include <QWKCore/private/abstractwindowcontext_p.h>

#include <QtCore/QList>
#include <QtCore/QMetaObject>
#include <QtCore/QObject>

namespace QWK {

    class QWK_CORE_EXPORT WindowAgentBasePrivate {
        Q_DECLARE_PUBLIC(WindowAgentBase)
    public:
        WindowAgentBasePrivate();
        virtual ~WindowAgentBasePrivate();

        WindowAgentBase *q_ptr = nullptr;

        AbstractWindowContext *createContext() const;

        void setup(QObject *host, WindowItemDelegate *delegate);

        std::unique_ptr<AbstractWindowContext> context;

        using SystemButtonList = QList<std::pair<WindowAgentBase::SystemButton, QObject *>>;

        // Returns the system buttons set on the context, in the order of their roles.
        SystemButtonList systemButtons() const;

        /*
         * Sets item as the title bar of the context and connects its destroyed signal. Returns
         * false if the context rejects the change, and true otherwise. No notification is emitted
         * if the change is rejected.
         */
        bool replaceTitleBar(QObject *item);

        /*
         * Called after the title bar is replaced with item. clearedButtons lists the system buttons
         * that the replacement unset. Implementations emit the public signals.
         */
        virtual void notifyTitleBarReplaced(QObject *item,
                                            const SystemButtonList &clearedButtons) = 0;

        /*
         * Called after the title bar is destroyed. clearedButtons lists the system buttons that the
         * destruction unset. Implementations emit the public signals.
         */
        virtual void notifyTitleBarDestroyed(const SystemButtonList &clearedButtons) = 0;

    public:
        using WindowContextFactoryMethod = AbstractWindowContext *(*) ();

        static WindowContextFactoryMethod windowContextFactoryMethod;

    private:
        QMetaObject::Connection titleBarDestroyedConnection;
        void handleTitleBarDestroyed();

        Q_DISABLE_COPY(WindowAgentBasePrivate)
    };

}

#endif // WINDOWAGENTBASEPRIVATE_H
