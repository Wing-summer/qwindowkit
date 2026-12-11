/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef WINDOWITEMDELEGATE_P_H
#define WINDOWITEMDELEGATE_P_H

/*
 * Private header of QWindowKit. The header is not part of the QWindowKit API and can change or
 * be removed in any version without notice.
 */

#include <QtCore/QObject>
#include <QtCore/QPoint>
#include <QtGui/QWindow>

#include <QWKCore/private/winidchangeeventfilter_p.h>
#include <QWKCore/qwkglobal.h>

namespace QWK {

    class QWK_CORE_EXPORT WindowItemDelegate {
    public:
        WindowItemDelegate();
        virtual ~WindowItemDelegate();

    public:
        // Item property query
        virtual bool isEnabled(const QObject *obj) const = 0;
        virtual bool isVisible(const QObject *obj) const = 0;
        /*
         * Returns the bounding rectangle of the item in scene coordinates. A transformed item
         * covers only part of the rectangle, therefore hit tests use containsScenePoint().
         */
        virtual QRect mapGeometryToScene(const QObject *obj) const = 0;
        /*
         * Returns whether the scene point hits the item. The default implementation tests the
         * bounding rectangle.
         */
        virtual bool containsScenePoint(const QObject *obj, const QPoint &pos) const;

        // Host property query
        virtual QWindow *hostWindow(const QObject *host) const = 0;
        virtual bool isWindowActive(const QObject *host) const = 0;
        virtual Qt::WindowStates getWindowState(const QObject *host) const = 0;
        virtual Qt::WindowFlags getWindowFlags(const QObject *host) const = 0;
        virtual QRect getGeometry(const QObject *host) const = 0;

        // Callbacks
        virtual void resetQtGrabbedControl(QObject *host) const;
        virtual void setWindowState(QObject *host, Qt::WindowStates state) const = 0;
        /*
         * Takes temporary ownership of the cursor until restoreCursorShape(). The complete initial
         * cursor, including the inheritance state of a widget, is saved once, also across
         * consecutive edge changes. Cursor changes by the application during the ownership are
         * temporary, and the restoration reinstates the saved cursor. Implementations clear the
         * saved state before they call back into Qt.
         */
        virtual void setCursorShape(QObject *host, Qt::CursorShape shape) const = 0;
        virtual void restoreCursorShape(QObject *host) const = 0;
        virtual void setWindowFlags(QObject *host, Qt::WindowFlags flags) const = 0;
        virtual void setWindowVisible(QObject *host, bool visible) const = 0;
        virtual void setGeometry(QObject *host, const QRect &rect) = 0;
        virtual void bringWindowToTop(QObject *host) const = 0;

        // Factories
        virtual WinIdChangeEventFilter *
            createWinIdEventFilter(QObject *host, AbstractWindowContext *context) const;

    private:
        Q_DISABLE_COPY(WindowItemDelegate)
    };

}

#endif // WINDOWITEMDELEGATE_P_H
