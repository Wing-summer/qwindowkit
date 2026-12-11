/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#include "styleagent.h"
#include "styleagent_p.h"

namespace QWK {

    StyleAgentPrivate::StyleAgentPrivate() = default;

    StyleAgentPrivate::~StyleAgentPrivate() {
        removeSystemThemeHook();
    }

    void StyleAgentPrivate::init() {
        setupSystemThemeHook();
    }

    void StyleAgentPrivate::notifyThemeChanged(StyleAgent::SystemTheme theme) {
        if (theme == systemTheme)
            return;
        systemTheme = theme;

        Q_Q(StyleAgent);
        Q_EMIT q->systemThemeChanged();
    }

    void StyleAgentPrivate::notifyAccentColorChanged(const QColor &color) {
        /*
         * An invalid color is not a programming error, because the platform code reports an invalid
         * color if the accent color cannot be determined, for example after a failed registry read.
         */
        if (color == systemAccentColor)
            return;
        systemAccentColor = color;

        Q_Q(StyleAgent);
        Q_EMIT q->systemAccentColorChanged();
    }

    StyleAgent::StyleAgent(QObject *parent) : StyleAgent(*new StyleAgentPrivate(), parent) {
    }

    StyleAgent::~StyleAgent() = default;

    StyleAgent::SystemTheme StyleAgent::systemTheme() const {
        Q_D(const StyleAgent);
        return d->systemTheme;
    }

    QColor StyleAgent::systemAccentColor() const {
        Q_D(const StyleAgent);
        return d->systemAccentColor;
    }

    StyleAgent::StyleAgent(StyleAgentPrivate &d, QObject *parent) : QObject(parent), d_ptr(&d) {
        d.q_ptr = this;

        d.init();
    }

}
