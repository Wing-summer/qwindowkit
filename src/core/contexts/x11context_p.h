/*
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2025-2027 Wing-summer (wingsummer)
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef X11CONTEXT_P_H
#define X11CONTEXT_P_H

/*
 * Private header of QWindowKit. The header is not part of the QWindowKit API and can change or
 * be removed in any version without notice.
 */

#include "qtwindowcontext_p.h"
#include "qwindowkit_x11.h"

#ifdef QWK_HAS_X11_CONTEXT
namespace QWK {

    class X11Context : public QtWindowContext {
        Q_OBJECT
    public:
        X11Context();
        ~X11Context() override;

        QString key() const override;
        void showSystemMenu(const QPoint &pos) override;
    };

}
#endif // QWK_HAS_X11_CONTEXT
#endif // X11CONTEXT_P_H
