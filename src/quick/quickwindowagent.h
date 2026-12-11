/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file quickwindowagent.h
 * @brief Window agent of Qt Quick.
 */

#ifndef QUICKWINDOWAGENT_H
#define QUICKWINDOWAGENT_H

#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>

#if QT_VERSION >= QT_VERSION_CHECK(6, 3, 0)
#  include <QtQml/qqmlregistration.h>
#endif

#include <QWKCore/windowagentbase.h>
#include <QWKQuick/qwkquickglobal.h>

namespace QWK {

    class QuickWindowAgentPrivate;

    /**
     * @brief Window agent of a @c QQuickWindow.
     *
     * The agent removes the system title bar of the window and makes a Qt Quick item act as the
     * title bar. QML uses the type as @c WindowAgent from the module @c QWindowKit 1.0, which
     * registerTypes() registers. Every function is invokable from QML. The hit-test rules are
     * described in WindowAgentBase.
     *
     * @code
     * import QtQuick
     * import QWindowKit 1.0
     *
     * Window {
     *     id: window
     *     visible: false
     *
     *     WindowAgent {
     *         id: windowAgent
     *     }
     *
     *     Rectangle {
     *         id: titleBar
     *         width: parent.width
     *         height: 32
     *     }
     *
     *     Component.onCompleted: {
     *         windowAgent.setup(window)
     *         windowAgent.setTitleBar(titleBar)
     *         window.visible = true
     *     }
     * }
     * @endcode
     */
    class QWK_QUICK_EXPORT QuickWindowAgent : public WindowAgentBase {
        Q_OBJECT
#if QT_VERSION >= QT_VERSION_CHECK(6, 3, 0)
        QML_NAMED_ELEMENT(WindowAgent)
#endif
        Q_DECLARE_PRIVATE(QuickWindowAgent)
    public:
        /**
         * @brief Constructs an agent that is not installed on a window.
         *
         * @param parent The parent object.
         */
        explicit QuickWindowAgent(QObject *parent = nullptr);

        /**
         * @brief Destroys the agent.
         */
        ~QuickWindowAgent() override;

    public:
        /**
         * @brief Installs the agent on a window.
         *
         * In QML, the function is intended to be called in @c Component.onCompleted while the
         * window is still hidden, and the window is shown afterwards. On Windows 10 with the
         * system borders enabled, the agent also draws the top border of the window.
         *
         * @param window The window.
         * @return @c true if the agent is installed. @c false if @a window is @c nullptr and if
         *         the agent is already installed on a window.
         */
        Q_INVOKABLE bool setup(QQuickWindow *window);

        /**
         * @brief Returns the title bar item.
         *
         * @return The title bar, or @c nullptr if no title bar is set.
         */
        Q_INVOKABLE QQuickItem *titleBar() const;

        /**
         * @brief Sets the title bar item.
         *
         * The title bar is the area that moves the window when it is dragged and that maximizes
         * the window on a double click.
         *
         * Every change of the title bar unsets the system buttons and the hit-test visible items,
         * and emits systemButtonChanged() with @c nullptr for each unset system button before
         * titleBarWidgetChanged(). Destroying the current title bar has the same effect and emits
         * titleBarWidgetChanged() with @c nullptr. Setting the current title bar again has no
         * effect and emits no signal. On macOS, every change of the title bar also unsets the
         * system button area.
         *
         * @param item The title bar, or @c nullptr to remove the title bar.
         *
         * @warning A system button or a hit-test visible item must be unset before it is moved out
         *          of the title bar, and the title bar must be unset before it is moved out of the
         *          window.
         * @sa setSystemButton(), setHitTestVisible()
         */
        Q_INVOKABLE void setTitleBar(QQuickItem *item);

        /**
         * @brief Returns the item registered for a system button role.
         *
         * @param button The role.
         * @return The item, or @c nullptr if no item is registered for the role, and for
         *         @c Unknown and a role outside the enumeration.
         */
        Q_INVOKABLE QQuickItem *systemButton(SystemButton button) const;

        /**
         * @brief Registers an item for a system button role.
         *
         * A system button receives the mouse input on the title bar without
         * setHitTestVisible(). Only the part of the button inside the title bar acts as a system
         * button. The function emits systemButtonChanged() if the registration changes. In QML,
         * the role is passed as @c WindowAgent.Close or as its number.
         *
         * @param button The role. @c Unknown and a role outside the enumeration are ignored.
         * @param item A child or descendant of the title bar, or @c nullptr to unset the role.
         *
         * @warning The title bar must be set first, because setting the title bar unsets every
         *          system button.
         * @sa setTitleBar()
         */
        Q_INVOKABLE void setSystemButton(SystemButton button, QQuickItem *item);

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
        /**
         * @brief Returns whether an item is registered as hit-test visible.
         *
         * @param item The item.
         * @return @c true if @a item is registered with setHitTestVisible(). The result does not
         *         depend on whether a hit test currently ignores the item.
         */
        Q_INVOKABLE bool isHitTestVisible(QQuickItem *item) const;
#else
        /**
         * @brief Returns whether an item is registered as hit-test visible.
         *
         * @param item The item.
         * @return @c true if @a item is registered with setHitTestVisible(). The result does not
         *         depend on whether a hit test currently ignores the item.
         */
        Q_INVOKABLE bool isHitTestVisible(const QQuickItem *item) const;
#endif

        /**
         * @brief Registers or unregisters an item as hit-test visible.
         *
         * A hit-test visible item inside the title bar receives the mouse input instead of moving
         * the window, for example a text field or a custom button without a system button role.
         * An item that a hit test ignores, such as a hidden or disabled item, remains registered,
         * and its area belongs to the draggable title bar until the item can receive mouse input
         * again.
         *
         * @param item A child or descendant of the title bar.
         * @param visible @c true to register the item, @c false to unregister it.
         *
         * @warning The title bar must be set first, because setting the title bar unregisters every
         *          item.
         * @sa setTitleBar()
         */
        Q_INVOKABLE void setHitTestVisible(QQuickItem *item, bool visible = true);

#ifdef Q_OS_MACOS
        /**
         * @brief Returns the item that defines the area of the native system buttons.
         *
         * @return The item, or @c nullptr if no item is set.
         * @note The system button area functions are experimental and can change in a later
         *       version. They exist on macOS only.
         */
        Q_INVOKABLE QQuickItem *systemButtonArea() const;

        /**
         * @brief Places the native close, minimize and zoom buttons in the area of an item.
         *
         * The buttons are centered in the area of the item after the transforms of the item and
         * its ancestors, and their position follows the item. Setting an item replaces a callback
         * set with setSystemButtonAreaCallback().
         *
         * @param item The item, or @c nullptr to restore the native position of the buttons.
         * @note The function is experimental and exists on macOS only.
         */
        Q_INVOKABLE void setSystemButtonArea(QQuickItem *item);

        /**
         * @brief Returns the callback that places the native system buttons.
         *
         * @return The callback set with setSystemButtonAreaCallback(), or an empty callback if no
         *         callback is set or if an item is set with setSystemButtonArea().
         * @note The function is experimental and exists on macOS only.
         */
        Q_INVOKABLE ScreenRectCallback systemButtonAreaCallback() const;

        /**
         * @brief Places the native close, minimize and zoom buttons through a callback.
         *
         * The agent calls the callback whenever the window or the buttons are laid out, and
         * centers the buttons in the returned rectangle. Setting a callback unsets an item set
         * with setSystemButtonArea().
         *
         * @param callback The callback, described at ScreenRectCallback, or an empty callback to
         *        restore the native position of the buttons.
         * @note The function is experimental and exists on macOS only.
         */
        Q_INVOKABLE void setSystemButtonAreaCallback(const ScreenRectCallback &callback);
#endif

    Q_SIGNALS:
        /**
         * @brief Emitted after the title bar has changed.
         *
         * @param item The new title bar, or @c nullptr if the title bar was removed or destroyed.
         */
        void titleBarWidgetChanged(QQuickItem *item);

        /**
         * @brief Emitted after the registration of a system button role has changed.
         *
         * @param button The role.
         * @param item The newly registered item, or @c nullptr if the role was unset.
         */
        void systemButtonChanged(SystemButton button, QQuickItem *item);

    protected:
        /**
         * @brief Constructs the agent with its private implementation.
         *
         * @param d The private implementation, which the agent owns.
         * @param parent The parent object.
         */
        QuickWindowAgent(QuickWindowAgentPrivate &d, QObject *parent = nullptr);
    };

}

#endif // QUICKWINDOWAGENT_H
