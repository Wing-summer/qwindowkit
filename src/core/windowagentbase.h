/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file windowagentbase.h
 * @brief Base class of the window agents of Qt Widgets and Qt Quick.
 */

#ifndef WINDOWAGENTBASE_H
#define WINDOWAGENTBASE_H

#include <memory>

#include <QtCore/QObject>

#include <QWKCore/qwkglobal.h>

namespace QWK {

    class WindowAgentBasePrivate;

    /**
     * @brief Base class of WidgetWindowAgent and QuickWindowAgent.
     *
     * A window agent removes the system title bar of one top-level window and keeps the system
     * behaviors that depend on it: moving by dragging the title bar, resizing at the window
     * edges, the system menu, double-click maximization, and the Snap Layout of Windows 11. The
     * application provides the title bar as an ordinary widget or Qt Quick item and registers it
     * with the agent of its module.
     *
     * A window agent is created by the application and installed on the window with the
     * @c setup() function of the derived class. Every other function requires that @c setup()
     * has returned @c true. An agent is installed on one window for its lifetime.
     *
     * @par Hit tests
     * A hit test classifies a mouse position as a system button, as the draggable area of the
     * title bar, or as client area. The title bar, the system buttons and the hit-test visible
     * items take part. A hit test ignores an item in the following cases:
     * - The item or one of its ancestors is hidden.
     * - The item or one of its ancestors is disabled.
     * - The item is a widget, and the widget or one of its ancestors has
     *   @c Qt::WA_TransparentForMouseEvents set. Qt Quick has no corresponding attribute.
     * - The position is outside the area in which Qt delivers mouse input to the item: outside
     *   the rectangles and masks of a widget and its ancestors, or outside a Qt Quick item after
     *   its full transform and its containment mask.
     * - The position is outside the title bar. Only the part of a system button or of a hit-test
     *   visible item inside the title bar takes part.
     *
     * A window without a title bar, or with an ignored title bar, has no draggable area and no
     * system buttons. A fully transparent item is not ignored: opacity 0, a
     * @c QGraphicsOpacityEffect with opacity 0 and a transparent background leave hit tests
     * unchanged, because Qt delivers mouse input to such items as well.
     */
    class QWK_CORE_EXPORT WindowAgentBase : public QObject {
        Q_OBJECT
        Q_DECLARE_PRIVATE(WindowAgentBase)
    public:
        /**
         * @brief Destroys the agent and its window context, which stops processing the events of
         *        the window.
         */
        ~WindowAgentBase() override;

        /**
         * @brief Role of a system button in the title bar.
         *
         * A system button receives the mouse input on the title bar, and the application
         * performs its action, for example by connecting the @c clicked() signal of a button to
         * @c QWidget::showMinimized(). On Windows, the role also determines the result of the
         * native hit test, on which the Snap Layout of Windows 11 depends.
         *
         * The underlying type is fixed to @c int, so that a number passed from QML or through the
         * meta-object system is well-defined before the agent validates it. The registration
         * functions ignore a role outside the range from @c WindowIcon to @c Close.
         */
        enum SystemButton : int {
            /** No role. The registration functions ignore this value. */
            Unknown,

            /**
             * Window icon. On Windows, a click opens the system menu and a double click closes
             * the window, without an action of the application.
             */
            WindowIcon,

            /** Help button. */
            Help,

            /** Minimize button. */
            Minimize,

            /** Maximize button. On Windows 11, hovering the button opens the Snap Layout. */
            Maximize,

            /** Close button. */
            Close,
        };
        Q_ENUM(SystemButton)

        /**
         * @brief Returns the value of a window attribute.
         *
         * @param key The attribute name, as listed in setWindowAttribute().
         * @return The current value of a read-only attribute, the stored value of an attribute
         *         that was set successfully, or an invalid @c QVariant for an unknown key and a key
         *         that is not stored. Without a native handle, the read-only attributes of Windows
         *         return 0, and @c title-bar-height of macOS returns an invalid @c QVariant.
         * @sa setWindowAttribute()
         */
        Q_INVOKABLE QVariant windowAttribute(const QString &key) const;

        /**
         * @brief Sets a platform-specific window attribute.
         *
         * @param key The attribute name.
         * @param attribute The value, or an invalid @c QVariant to remove the stored value.
         * @return @c true if the value is stored. @c false if the platform rejects the value, if
         *         the key is unknown or read-only on the current platform, if the operating system
         *         lacks the feature, and if the window, the native handle or the agent is
         *         destroyed or replaced during the call.
         *
         * @par Storage and replay
         * If the window has a native handle, the platform applies the value before it is stored.
         * Without a native handle, the value is stored and @c true is returned without a check,
         * and the platform applies the stored values in the order of their successful writes once
         * the native window is created. A stored value that the platform rejects at that time is
         * removed. The stored values are applied again in the same way whenever Qt recreates the
         * native window.
         *
         * An invalid @c QVariant removes the stored value. With a native handle, the platform
         * receives the invalid value first, and the removal succeeds only if the platform accepts
         * it. A boolean attribute treats an invalid value as @c false, @c extra-margins as zero
         * margins and @c glass-tint-color as no tint. @c dwm-border-color, @c no-system-buttons,
         * @c blur-effect, @c glass-effect and @c glass-corner-radius reject an invalid value.
         * Removing a key that is not stored succeeds without a platform call.
         *
         * A successful write of the same key from a callback during the call takes precedence,
         * and the outer call then returns @c false. A failed native call can leave native state
         * that differs from the stored value. A later explicit write of the attribute applies the
         * requested state again.
         *
         * @par Windows attributes
         * - @c no-system-menu, @c bool: @c true suppresses the system menu that a right click on
         *   the title bar or Alt+Space opens. showSystemMenu() is not affected.
         * - @c dark-mode, @c bool, Windows 10 1809 and later: sets the dark frame of DWM. On
         *   Windows 10 1903 and later, the preferred menu theme of the whole process follows the
         *   value. The theme of Qt controls is not changed.
         * - @c dwm-blur, @c bool: enables the blur behind the window.
         * - @c acrylic-material, @c bool, Windows 11 and later: enables the acrylic backdrop.
         *   Windows 11 22H2 and later use the system backdrop of DWM, and earlier builds of
         *   Windows 11 use the accent policy of the window.
         * - @c mica, @c bool, Windows 11 and later: enables the Mica backdrop.
         * - @c mica-alt, @c bool, Windows 11 22H2 and later: enables the Mica Alt backdrop.
         * - @c dwm-border-color, @c QColor, Windows 11 and later: sets the color of the window
         *   border.
         * - @c extra-margins, @c QMargins: sets the margins by which DWM extends the frame into
         *   the client area. The agent manages these margins for the materials and the system
         *   borders, therefore an application value can conflict with them.
         * - @c border-thickness, @c int, read-only: thickness of the system border in physical
         *   pixels.
         * - @c title-bar-height, @c int, read-only: height of the system title bar in physical
         *   pixels, which the system features of the title bar assume.
         *
         * The attributes @c dwm-blur, @c acrylic-material, @c mica and @c mica-alt share the
         * backdrop and the frame margins of the window. The most recent successful write
         * determines the native state. The materials are visible only through the parts of the
         * window that the application paints transparently.
         *
         * @par macOS attributes
         * - @c no-system-buttons, @c bool: @c true hides the native close, minimize and zoom
         *   buttons.
         * - @c blur-effect, @c QString or @c bool: @c "dark", @c "light" and @c "none" select the
         *   vibrancy of the window background. @c true selects the appearance of the system, and
         *   @c false disables the effect.
         * - @c glass-effect, @c QString or @c bool, macOS 26 and later: @c "regular", @c "clear"
         *   and @c "none" select the Liquid Glass style. @c true selects @c "regular", and
         *   @c false disables the effect. Enabling the effect returns @c false on earlier systems.
         * - @c glass-corner-radius, @c qreal: corner radius of the Liquid Glass effect in points.
         *   A negative value is treated as 0.
         * - @c glass-tint-color, @c QColor or @c QString: tint of the Liquid Glass effect. An
         *   invalid value, @c "none", @c "transparent" and an empty string remove the tint.
         * - @c title-bar-height, @c int, read-only: height of the native title bar in points,
         *   which limits the area of the system buttons.
         *
         * The corner radius and the tint are stored while the Liquid Glass effect is disabled and
         * take effect when it is enabled.
         *
         * Linux and the Qt fallback context have no window attributes, and every write to a
         * window with a native handle returns @c false there.
         *
         * @code
         * agent->setWindowAttribute(QStringLiteral("mica"), true);
         * const int height = agent->windowAttribute(QStringLiteral("title-bar-height")).toInt();
         * @endcode
         *
         * @sa windowAttribute()
         */
        Q_INVOKABLE bool setWindowAttribute(const QString &key, const QVariant &attribute);

    public Q_SLOTS:
        /**
         * @brief Shows the native system menu of the window.
         *
         * @param pos The position of the menu in global device-independent coordinates.
         *
         * On Windows, the window shows its own system menu. On X11 and Wayland, the window
         * manager or the compositor shows the menu. The function has no effect on macOS, which
         * has no system menu, with the Qt fallback context, and if the window has no native
         * handle.
         */
        void showSystemMenu(const QPoint &pos);

        /**
         * @brief Moves the window to the center of the geometry of its screen.
         *
         * The geometry of the screen includes the areas of the task bar and the dock. The function
         * has no effect if the window has no native handle.
         */
        void centralize();

        /**
         * @brief Shows the window, restores it if it is minimized, and brings it to the front.
         *
         * On Windows, a minimized window is moved to the monitor of the current foreground window,
         * and the function has no effect on the stacking order if no window is in the foreground.
         * The function has no effect if the window has no native handle.
         */
        void raise();

    protected:
        /**
         * @brief Constructs the agent with its private implementation.
         *
         * @param d The private implementation, which the agent owns.
         * @param parent The parent object.
         */
        explicit WindowAgentBase(WindowAgentBasePrivate &d, QObject *parent = nullptr);

        /**
         * @brief Private implementation of the agent.
         */
        const std::unique_ptr<WindowAgentBasePrivate> d_ptr;
    };

}

#endif // WINDOWAGENTBASE_H
