/*
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2025-2027 Wing-summer (wingsummer)
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file qwindowkit_x11.h
 * @brief Dynamically resolved Xlib functions of the X11 window context.
 *
 * The header is installed with the other headers of QWKCore, and it is not part of the
 * QWindowKit API. Its content can change or be removed in any version. The declarations exist
 * only on Linux with Qt 6 and the @c xcb feature of Qt, which the header reports with
 * @c QWK_HAS_X11_CONTEXT.
 */

#ifndef QWINDOWKIT_X11_H
#define QWINDOWKIT_X11_H

#include <QtCore/qglobal.h>

#if defined(Q_OS_LINUX) && QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <qguiapplication_platform.h>
#  if QT_CONFIG(xcb)
#    define QWK_HAS_X11_CONTEXT
#  endif
#endif

#ifdef QWK_HAS_X11_CONTEXT

/*
 * Xlib types with the definitions of <X11/Xlib.h>, declared here so that the header does not
 * require the Xlib development headers.
 */
using Atom = unsigned long;
using Bool = int;
using XID = unsigned long;
using Window = XID;

union _XEvent;
using XEvent = union _XEvent;

namespace QWK {
    namespace Private {
        /**
         * @brief Xlib functions resolved from @c libX11 at run time.
         *
         * The X11 window context requires every function, and QWindowKit falls back to the Qt
         * window context if isValid() returns @c false.
         */
        struct X11API {
            X11API() = default;
            Q_DISABLE_COPY(X11API)

            /** @brief Signature of @c XInternAtom(). */
            using XInternAtomFn = Atom (*)(Display *, const char *, Bool);
            /** @brief Signature of @c XSendEvent(). */
            using XSendEventFn = int (*)(Display *, Window, Bool, long, XEvent *);
            /** @brief Signature of @c XFlush(). */
            using XFlushFn = int (*)(Display *);
            /** @brief Signature of @c XUngrabPointer(). */
            using XUngrabPointerFn = int (*)(Display *, unsigned long);
            /** @brief Signature of @c XDefaultRootWindow(). */
            using XDefaultRootWindowFn = Window (*)(Display *);

            /** @brief @c XInternAtom(), or null. */
            XInternAtomFn XInternAtom = nullptr;
            /** @brief @c XSendEvent(), or null. */
            XSendEventFn XSendEvent = nullptr;
            /** @brief @c XFlush(), or null. */
            XFlushFn XFlush = nullptr;
            /** @brief @c XUngrabPointer(), or null. */
            XUngrabPointerFn XUngrabPointer = nullptr;
            /** @brief @c XDefaultRootWindow(), or null. */
            XDefaultRootWindowFn XDefaultRootWindow = nullptr;

            /** @brief Returns whether every function was resolved. */
            inline bool isValid() const {
                return XInternAtom && XSendEvent && XFlush && XUngrabPointer && XDefaultRootWindow;
            }
        };

        /**
         * @brief Returns whether the name of the Qt platform plugin begins with @c xcb, compared
         *        case-insensitively. The first call stores the result.
         */
        bool isX11Platform();

        /**
         * @brief Returns the Xlib functions.
         *
         * On the @c xcb platform, the first call loads @c libX11 and resolves the functions. On
         * other platforms, every function remains null. Later calls return the same instance.
         */
        const X11API &x11API();
    }
}
#endif // QWK_HAS_X11_CONTEXT
#endif // QWINDOWKIT_X11_H
