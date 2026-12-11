/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file styleagent.h
 * @brief Observer of the system theme and the system accent color.
 */

#ifndef STYLEAGENT_H
#define STYLEAGENT_H

#include <memory>

#include <QtCore/QObject>
#include <QtGui/QColor>

#include <QWKCore/qwkglobal.h>

namespace QWK {

    class StyleAgentPrivate;

    /**
     * @brief Reports the theme and the accent color of the operating system.
     *
     * The values do not depend on a window, therefore one instance serves the whole application.
     * Every instance reports the same values. The build includes the class if the CMake option
     * @c QWINDOWKIT_ENABLE_STYLE_AGENT is on, which is the default.
     *
     * - Windows: systemTheme() reports @c Light, @c Dark or @c HighContrast, and
     *   systemAccentColor() reports the accent color of the system. The change signals are
     *   emitted.
     * - macOS: systemTheme() reports @c Light or @c Dark, and systemAccentColor() reports the
     *   control accent color of the system. The change signals are emitted.
     * - Linux: systemTheme() reports @c Unknown, and systemAccentColor() reports the accent color
     *   of the application palette, read once at construction. The change signals are not
     *   emitted.
     *
     * Qt 6.5 and later report the color scheme through @c QStyleHints::colorScheme(), and Qt 6.6
     * and later report the accent color through @c QPalette::Accent. An application that
     * requires only these Qt versions does not need the class.
     *
     * @code
     * auto styleAgent = new QWK::StyleAgent(&app);
     * QObject::connect(styleAgent, &QWK::StyleAgent::systemThemeChanged, [styleAgent] {
     *     const bool dark = styleAgent->systemTheme() == QWK::StyleAgent::Dark;
     *     applyTheme(dark);
     * });
     * @endcode
     */
    class QWK_CORE_EXPORT StyleAgent : public QObject {
        Q_OBJECT
        Q_DECLARE_PRIVATE(StyleAgent)
    public:
        /**
         * @brief Constructs a style agent and reads the current values.
         *
         * @param parent The parent object.
         */
        explicit StyleAgent(QObject *parent = nullptr);

        /**
         * @brief Destroys the style agent. The last destroyed instance stops observing the system.
         */
        ~StyleAgent() override;

        /**
         * @brief Theme of the operating system.
         */
        enum SystemTheme {
            /** The platform does not report a theme. */
            Unknown,

            /** Light theme. */
            Light,

            /** Dark theme. */
            Dark,

            /** High contrast mode of Windows. */
            HighContrast,
        };
        Q_ENUM(SystemTheme)

    public:
        /**
         * @brief Returns the current theme of the operating system.
         *
         * @return The theme, or @c Unknown on platforms that do not report one.
         */
        SystemTheme systemTheme() const;

        /**
         * @brief Returns the current accent color of the operating system.
         *
         * @return The accent color, or an invalid @c QColor if the platform does not provide one.
         */
        QColor systemAccentColor() const;

    Q_SIGNALS:
        /**
         * @brief Emitted after systemTheme() has changed.
         */
        void systemThemeChanged();

        /**
         * @brief Emitted after systemAccentColor() has changed.
         */
        void systemAccentColorChanged();

    protected:
        /**
         * @brief Constructs the style agent with its private implementation.
         *
         * @param d The private implementation, which the agent owns.
         * @param parent The parent object.
         */
        StyleAgent(StyleAgentPrivate &d, QObject *parent = nullptr);

        /**
         * @brief Private implementation of the style agent.
         */
        const std::unique_ptr<StyleAgentPrivate> d_ptr;
    };

}

#endif // STYLEAGENT_H
