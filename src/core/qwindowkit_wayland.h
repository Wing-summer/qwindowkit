/*
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2025-2027 Wing-summer (wingsummer)
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file qwindowkit_wayland.h
 * @brief Dynamically resolved functions of the Wayland client library for the Wayland window
 *        context.
 *
 * The header is installed with the other headers of QWKCore, and it is not part of the
 * QWindowKit API. Its content can change or be removed in any version. The declarations exist
 * only with Qt 6.
 */

#ifndef QWINDOWKIT_WAYLAND_H
#define QWINDOWKIT_WAYLAND_H

#include <QtCore/qglobal.h>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <cstdint>
#include <qguiapplication_platform.h>

/*
 * Opaque types of the Wayland client library, declared here so that the header does not require
 * the Wayland development headers.
 */
struct wl_display;
struct wl_interface;
struct wl_proxy;

namespace QWK {
    namespace Private {
        /**
         * @brief Functions of @c libwayland-client resolved at run time.
         *
         * The Wayland window context requires every function, and QWindowKit falls back to the
         * Qt window context if isValid() returns @c false.
         */
        struct WaylandAPI {
            WaylandAPI() = default;
            Q_DISABLE_COPY(WaylandAPI)

            /** @brief Signature of @c wl_display_flush(). */
            using wl_display_flush_fn = int (*)(::wl_display *);
            /** @brief Signature of @c wl_proxy_marshal_flags(). */
            using wl_proxy_marshal_flags_fn = ::wl_proxy *(*)(::wl_proxy *, std::uint32_t,
                                                              const ::wl_interface *, std::uint32_t,
                                                              std::uint32_t, ...);
            /** @brief Signature of @c wl_proxy_get_version(). */
            using wl_proxy_get_version_fn = std::uint32_t (*)(::wl_proxy *);

            /** @brief @c wl_display_flush(), or null. */
            wl_display_flush_fn wl_display_flush = nullptr;
            /** @brief @c wl_proxy_marshal_flags(), or null. */
            wl_proxy_marshal_flags_fn wl_proxy_marshal_flags = nullptr;
            /** @brief @c wl_proxy_get_version(), or null. */
            wl_proxy_get_version_fn wl_proxy_get_version = nullptr;

            /** @brief Returns whether every function was resolved. */
            inline bool isValid() const {
                return wl_display_flush && wl_proxy_marshal_flags && wl_proxy_get_version;
            }
        };

        /**
         * @brief Returns whether the name of the Qt platform plugin begins with @c wayland,
         *        compared case-insensitively. The first call stores the result.
         */
        bool isWaylandPlatform();

        /**
         * @brief Returns the functions of the Wayland client library.
         *
         * On the @c wayland platform, the first call loads @c libwayland-client and resolves the
         * functions. On other platforms, every function remains null. Later calls return the same
         * instance.
         */
        const WaylandAPI &waylandAPI();
    }
}
#endif // QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#endif // QWINDOWKIT_WAYLAND_H
