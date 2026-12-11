/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file qwkglobal.h
 * @brief Export macro of QWKCore and the type aliases and macros shared by the public headers.
 */

#ifndef QWKGLOBAL_H
#define QWKGLOBAL_H

#include <functional>

#include <QtCore/QEvent>
#include <QtGui/QtEvents>

/**
 * @def QWK_CORE_EXPORT
 * @brief Marks a declaration of QWKCore for export from the shared library or import into a
 *        consumer.
 *
 * The macro expands to @c Q_DECL_EXPORT while QWKCore itself is compiled, which the build
 * signals with @c QWK_CORE_LIBRARY, and to @c Q_DECL_IMPORT in a consumer. It expands to nothing
 * if @c QWK_CORE_STATIC is defined, which the CMake package defines for a static build.
 */
#ifndef QWK_CORE_EXPORT
#  ifdef QWK_CORE_STATIC
#    define QWK_CORE_EXPORT
#  else
#    ifdef QWK_CORE_LIBRARY
#      define QWK_CORE_EXPORT Q_DECL_EXPORT
#    else
#      define QWK_CORE_EXPORT Q_DECL_IMPORT
#    endif
#  endif
#endif

#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
/**
 * @brief Type of the result parameter of @c QWidget::nativeEvent() and
 *        @c QWindow::nativeEvent(): @c qintptr in Qt 6 and @c long in Qt 5.
 */
using QT_NATIVE_EVENT_RESULT_TYPE = qintptr;

/**
 * @brief Type of the event passed to @c enterEvent(): @c QEnterEvent in Qt 6 and @c QEvent in
 *        Qt 5.
 */
using QT_ENTER_EVENT_TYPE = QEnterEvent;
#else
using QT_NATIVE_EVENT_RESULT_TYPE = long;
using QT_ENTER_EVENT_TYPE = QEvent;
#endif

/**
 * @def QWINDOWKIT_CONFIG(feature)
 * @brief Evaluates to whether the compile-time switch @c QWINDOWKIT_<feature> of the build is
 *        enabled.
 *
 * The switches are defined in @c <QWKCore/qwkconfig.h> with the value 1 if enabled and -1
 * otherwise. The expansion divides by the switch, therefore a misspelled or undefined switch is
 * a compile error instead of evaluating to false.
 *
 * @code
 * #include <QWKCore/qwkconfig.h>
 *
 * #if QWINDOWKIT_CONFIG(ENABLE_WINDOWS_SYSTEM_BORDERS)
 * // The native Windows 10 top border is drawn by the system.
 * #endif
 * @endcode
 */
#ifndef QWINDOWKIT_CONFIG
#  define QWINDOWKIT_CONFIG(feature) ((1 / QWINDOWKIT_##feature) == 1)
#endif

/**
 * @def QWINDOWKIT_PRINTF_FORMAT(fmtpos, attrpos)
 * @brief Marks a function as taking a @c printf format string, so that GCC and Clang check the
 *        arguments.
 *
 * @param fmtpos The 1-based position of the format string parameter.
 * @param attrpos The 1-based position of the first variadic argument.
 *
 * The macro expands to nothing for other compilers.
 */
#if defined(__GNUC__) || defined(__clang__)
#  define QWINDOWKIT_PRINTF_FORMAT(fmtpos, attrpos)                                                \
      __attribute__((__format__(__printf__, fmtpos, attrpos)))
#else
#  define QWINDOWKIT_PRINTF_FORMAT(fmtpos, attrpos)
#endif

/**
 * @namespace QWK
 * @brief Namespace of all classes and functions of QWindowKit.
 */
namespace QWK {

    /**
     * @brief Function that maps a size to a rectangle.
     *
     * The macOS system button area functions of @c WidgetWindowAgent and @c QuickWindowAgent take
     * a callback of this type. The argument is the width of the window content and the height of
     * the native title bar, in device-independent pixels. The result is the rectangle in window
     * coordinates in which the native system buttons are centered. An empty rectangle keeps the
     * native layout of the buttons.
     */
    using ScreenRectCallback = std::function<QRect(const QSize &)>;

}

#endif // QWKGLOBAL_H
