/*
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2025-2027 Wing-summer (wingsummer)
 * SPDX-License-Identifier: Apache-2.0
 */


#include "x11context_p.h"

#include "qwindowkit_x11.h"

#ifdef QWK_HAS_X11_CONTEXT
// Layout of the Xlib client message. Display remains an opaque type.
typedef struct {
    int type;
    unsigned long serial; // Serial number of the last request that the server processed
    Bool send_event;      // Whether a SendEvent request sent the event
    Display *display;     // Display from which the event was read
    Window window;
    Atom message_type;
    int format;
    union {
        char b[20];
        short s[10];
        long l[5];
    } data;
} XClientMessageEvent;

// Xlib uses the union to give every event the same size.
union _XEvent {
    // The other members are omitted, and the padding keeps the size of the union.
    XClientMessageEvent xclient;
    long pad[24];
};

namespace QWK {

    X11Context::X11Context() = default;

    X11Context::~X11Context() = default;

    QString X11Context::key() const {
        return QStringLiteral("xcb");
    }

    void X11Context::showSystemMenu(const QPoint &pos) {
        /*
         * showSystemMenu() is public API and may be called before the window is created or
         * after it has been destroyed.
         */
        if (!m_windowId || !m_windowHandle) {
            return;
        }

        auto *x11app = qApp->nativeInterface<QNativeInterface::QX11Application>();
        if (!x11app) {
            return;
        }

        auto display = x11app->display();
        if (!display) {
            return;
        }

        const auto &api = QWK::Private::x11API();
        Q_ASSERT(api.isValid());

        // X11 macros as constexpr constants
        constexpr auto None = 0L;
        constexpr auto ClientMessage = 33;
        constexpr auto False = 0;
        constexpr auto Button3 = 3;
        constexpr auto SubstructureNotifyMask = 1L << 19;
        constexpr auto SubstructureRedirectMask = 1L << 20;

        // The window is identified by its XID.
        auto xwin = static_cast<Window>(m_windowId);
        Atom atom = api.XInternAtom(display, "_GTK_SHOW_WINDOW_MENU", False);
        if (atom == None)
            return; // The window manager can lack support for the atom.
        XEvent ev{};
        ev.xclient.type = ClientMessage;
        ev.xclient.window = xwin;
        ev.xclient.message_type = atom;

        /*
         * The format member is 8, 16 or 32 and specifies whether the data is a list of bytes,
         * shorts or longs.
         */
        ev.xclient.format = 32;

        qreal dpr = m_windowHandle->devicePixelRatio();
        int root_x = qRound(pos.x() * dpr);
        int root_y = qRound(pos.y() * dpr);

        ev.xclient.data.l[0] = Button3; // Right button
        ev.xclient.data.l[1] = root_x;
        ev.xclient.data.l[2] = root_y;

        Window root = api.XDefaultRootWindow(display);
        api.XUngrabPointer(display, 0L);
        api.XSendEvent(display, root, False, SubstructureRedirectMask | SubstructureNotifyMask,
                       &ev);
        api.XFlush(display);
    }
}
#endif // QWK_HAS_X11_CONTEXT
