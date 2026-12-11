/*
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef QTWINDOWCONTEXT_P_H
#define QTWINDOWCONTEXT_P_H

/*
 * Private header of QWindowKit. The header is not part of the QWindowKit API and can change or
 * be removed in any version without notice.
 */

#include <QWKCore/private/abstractwindowcontext_p.h>

namespace QWK {

    class QtWindowContext : public AbstractWindowContext {
        Q_OBJECT
    public:
        QtWindowContext();
        ~QtWindowContext() override;

        QString key() const override;

        /*
         * Internal platform interface, which allows tests of the event handling without native
         * input.
         */
        virtual void systemMove();
        virtual void systemResize(Qt::Edges edges);

    protected:
        void winIdChanged(WId winId, WId oldWinId) override;

    protected:
        std::unique_ptr<SharedEventFilter> qtWindowEventFilter;
    };

}

#endif // QTWINDOWCONTEXT_P_H
