/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file qwkquickglobal.h
 * @brief Export macro and QML type registration of QWKQuick.
 */

#ifndef QWKQUICKGLOBAL_H
#define QWKQUICKGLOBAL_H

#include <QtCore/QtGlobal>

/**
 * @def QWK_QUICK_EXPORT
 * @brief Marks a declaration of QWKQuick for export from the shared library or import into a
 *        consumer.
 *
 * The macro expands to @c Q_DECL_EXPORT while QWKQuick itself is compiled, which the build
 * signals with @c QWK_QUICK_LIBRARY, and to @c Q_DECL_IMPORT in a consumer. It expands to nothing
 * if @c QWK_QUICK_STATIC is defined, which the CMake package defines for a static build.
 */
#ifndef QWK_QUICK_EXPORT
#  ifdef QWK_QUICK_STATIC
#    define QWK_QUICK_EXPORT
#  else
#    ifdef QWK_QUICK_LIBRARY
#      define QWK_QUICK_EXPORT Q_DECL_EXPORT
#    else
#      define QWK_QUICK_EXPORT Q_DECL_IMPORT
#    endif
#  endif
#endif

QT_BEGIN_NAMESPACE
class QQmlEngine;
QT_END_NAMESPACE

namespace QWK {

    /**
     * @brief Registers the QML module @c QWindowKit 1.0, which provides the type @c WindowAgent.
     *
     * The registration is global and applies to every QML engine of the application. Only the
     * first call has an effect. The function is called before the first QML document that
     * imports @c QWindowKit is loaded. With Qt 6.3 and later, loading QWKQuick as a shared
     * library already registers the module, and the call additionally references the generated
     * registration, which a static build otherwise discards. QWindowKit installs no QML plugin.
     *
     * @param engine The engine that loads the QML documents. The registration does not depend on
     *        it, and @c nullptr is accepted.
     *
     * @code
     * QQmlApplicationEngine engine;
     * QWK::registerTypes(&engine);
     * engine.load(QUrl(QStringLiteral("qrc:/main.qml")));
     * @endcode
     */
    QWK_QUICK_EXPORT void registerTypes(QQmlEngine *engine);

}

#endif // QWKQUICKGLOBAL_H
