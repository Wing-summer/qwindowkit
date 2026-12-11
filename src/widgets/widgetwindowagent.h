/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file widgetwindowagent.h
 * @brief Window agent of Qt Widgets.
 */

#ifndef WIDGETWINDOWAGENT_H
#define WIDGETWINDOWAGENT_H

#include <QtWidgets/QWidget>

#include <QWKCore/windowagentbase.h>
#include <QWKWidgets/qwkwidgetsglobal.h>

namespace QWK {

    class WidgetWindowAgentPrivate;

    /**
     * @brief Window agent of a top-level @c QWidget.
     *
     * The agent removes the system title bar of the widget and makes a widget of the application
     * act as the title bar. The hit-test rules are described in WindowAgentBase.
     *
     * @code
     * auto agent = new QWK::WidgetWindowAgent(&window);
     * agent->setup(&window);
     * agent->setTitleBar(titleBar);
     * agent->setSystemButton(QWK::WindowAgentBase::Minimize, minimizeButton);
     * agent->setSystemButton(QWK::WindowAgentBase::Maximize, maximizeButton);
     * agent->setSystemButton(QWK::WindowAgentBase::Close, closeButton);
     * agent->setHitTestVisible(menuBar, true);
     * @endcode
     */
    class QWK_WIDGETS_EXPORT WidgetWindowAgent : public WindowAgentBase {
        Q_OBJECT
        Q_DECLARE_PRIVATE(WidgetWindowAgent)
    public:
        /**
         * @brief Constructs an agent that is not installed on a window.
         *
         * @param parent The parent object. Passing the window that the agent is installed on ties
         *        the lifetime of the agent to the window.
         */
        explicit WidgetWindowAgent(QObject *parent = nullptr);

        /**
         * @brief Destroys the agent.
         */
        ~WidgetWindowAgent() override;

    public:
        /**
         * @brief Installs the agent on a top-level widget.
         *
         * The function is intended to be called at the beginning of the constructor of the
         * window, before size constraints are set and before the window is shown. The window
         * flags of the widget must not be changed with @c QWidget::setWindowFlags() afterwards.
         *
         * The function sets @c Qt::WA_DontCreateNativeAncestors on the widget, because Qt
         * otherwise creates invisible native container windows for a native child widget, which
         * break the event handling of the agent. On Windows 10 with the system borders enabled,
         * the agent also paints the top border of the window. @c QDockWidget is not supported,
         * and debug builds print a warning for it.
         *
         * @param w The top-level widget.
         * @return @c true if the agent is installed. @c false if @a w is @c nullptr and if the
         *         agent is already installed on a window.
         */
        bool setup(QWidget *w);

        /**
         * @brief Returns the title bar widget.
         *
         * @return The title bar, or @c nullptr if no title bar is set.
         */
        QWidget *titleBar() const;

        /**
         * @brief Sets the title bar widget.
         *
         * The title bar is the area that moves the window when it is dragged and that maximizes
         * the window on a double click. It is a child of the window, usually at the top.
         *
         * Every change of the title bar unsets the system buttons and the hit-test visible
         * widgets, and emits systemButtonChanged() with @c nullptr for each unset system button
         * before titleBarChanged(). Destroying the current title bar has the same effect and emits
         * titleBarChanged() with @c nullptr. Setting the current title bar again has no effect
         * and emits no signal. The agent does not delete any of the widgets. On macOS, every
         * change of the title bar also unsets the system button area.
         *
         * @param w The title bar, or @c nullptr to remove the title bar.
         *
         * @warning A system button or a hit-test visible widget must be unset before it is moved
         *          out of the title bar, and the title bar must be unset before it is moved out of
         *          the window.
         * @sa setSystemButton(), setHitTestVisible()
         */
        void setTitleBar(QWidget *w);

        /**
         * @brief Returns the widget registered for a system button role.
         *
         * @param button The role.
         * @return The widget, or @c nullptr if no widget is registered for the role, and for
         *         @c Unknown and a role outside the enumeration.
         */
        QWidget *systemButton(SystemButton button) const;

        /**
         * @brief Registers a widget for a system button role.
         *
         * A system button receives the mouse input on the title bar without
         * setHitTestVisible(). Only the part of the button inside the title bar acts as a system
         * button. The function emits systemButtonChanged() if the registration changes.
         *
         * @param button The role. @c Unknown and a role outside the enumeration are ignored.
         * @param w A child or descendant of the title bar, or @c nullptr to unset the role.
         *
         * @warning The title bar must be set first, because setting the title bar unsets every
         *          system button.
         * @sa setTitleBar()
         */
        void setSystemButton(SystemButton button, QWidget *w);

#ifdef Q_OS_MACOS
        /**
         * @brief Returns the widget that defines the area of the native system buttons.
         *
         * @return The widget, or @c nullptr if no widget is set.
         * @note The system button area functions are experimental and can change in a later
         *       version. They exist on macOS only.
         */
        QWidget *systemButtonArea() const;

        /**
         * @brief Places the native close, minimize and zoom buttons in the area of a widget.
         *
         * The buttons are centered in the area of the widget, and their position follows the
         * geometry of the widget. A widget with a fixed size in a layout of the title bar keeps the
         * buttons in place. Setting a widget replaces a callback set with
         * setSystemButtonAreaCallback().
         *
         * @param widget The widget, or @c nullptr to restore the native position of the buttons.
         * @note The function is experimental and exists on macOS only.
         */
        void setSystemButtonArea(QWidget *widget);

        /**
         * @brief Returns the callback that places the native system buttons.
         *
         * @return The callback set with setSystemButtonAreaCallback(), or an empty callback if no
         *         callback is set or if a widget is set with setSystemButtonArea().
         * @note The function is experimental and exists on macOS only.
         */
        ScreenRectCallback systemButtonAreaCallback() const;

        /**
         * @brief Places the native close, minimize and zoom buttons through a callback.
         *
         * The agent calls the callback whenever the window or the buttons are laid out, and
         * centers the buttons in the returned rectangle. Setting a callback unsets a widget set
         * with setSystemButtonArea().
         *
         * @param callback The callback, described at ScreenRectCallback, or an empty callback to
         *        restore the native position of the buttons.
         * @note The function is experimental and exists on macOS only.
         */
        void setSystemButtonAreaCallback(const ScreenRectCallback &callback);
#endif

        /**
         * @brief Returns whether a widget is registered as hit-test visible.
         *
         * @param w The widget.
         * @return @c true if @a w is registered with setHitTestVisible(). The result does not
         *         depend on whether a hit test currently ignores the widget.
         */
        bool isHitTestVisible(const QWidget *w) const;

        /**
         * @brief Registers or unregisters a widget as hit-test visible.
         *
         * A hit-test visible widget inside the title bar receives the mouse input instead of
         * moving the window, for example a menu bar, a search field or a custom button without a
         * system button role. A widget that a hit test ignores, such as a hidden or disabled
         * widget, remains registered, and its area belongs to the draggable title bar until the
         * widget can receive mouse input again.
         *
         * @param w A child or descendant of the title bar.
         * @param visible @c true to register the widget, @c false to unregister it.
         *
         * @warning The title bar must be set first, because setting the title bar unregisters every
         *          widget.
         * @sa setTitleBar()
         */
        void setHitTestVisible(QWidget *w, bool visible = true);

    Q_SIGNALS:
        /**
         * @brief Emitted after the title bar has changed.
         *
         * @param w The new title bar, or @c nullptr if the title bar was removed or destroyed.
         */
        void titleBarChanged(QWidget *w);

        /**
         * @brief Emitted after the registration of a system button role has changed.
         *
         * @param button The role.
         * @param w The newly registered widget, or @c nullptr if the role was unset.
         */
        void systemButtonChanged(SystemButton button, QWidget *w);

    protected:
        /**
         * @brief Constructs the agent with its private implementation.
         *
         * @param d The private implementation, which the agent owns.
         * @param parent The parent object.
         */
        WidgetWindowAgent(WidgetWindowAgentPrivate &d, QObject *parent = nullptr);
    };

}

#endif // WIDGETWINDOWAGENT_H
