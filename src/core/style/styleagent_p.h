/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef STYLEAGENTPRIVATE_H
#define STYLEAGENTPRIVATE_H

/*
 * Private header of QWindowKit. The header is not part of the QWindowKit API and can change or
 * be removed in any version without notice.
 */

#include <QWKCore/styleagent.h>

namespace QWK {

    class StyleAgentPrivate {
        Q_DECLARE_PUBLIC(StyleAgent)
    public:
        StyleAgentPrivate();
        ~StyleAgentPrivate();

        void init();

        StyleAgent *q_ptr = nullptr;

        StyleAgent::SystemTheme systemTheme = StyleAgent::Unknown;
        QColor systemAccentColor;

        void setupSystemThemeHook();
        void removeSystemThemeHook();

        void notifyThemeChanged(StyleAgent::SystemTheme theme);
        void notifyAccentColorChanged(const QColor &color);
    };

}

#endif // STYLEAGENTPRIVATE_H
