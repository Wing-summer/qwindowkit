/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file qwindowkit_windows.h
 * @brief Windows version queries, registry access and message definitions of QWindowKit.
 *
 * The header is available on Windows only. It includes @c <QtCore/qt_windows.h> after defining
 * @c _USER32_ and @c _DWMAPI_, which declares the functions of user32 and dwmapi without
 * @c __declspec(dllimport).
 */

#ifndef QWINDOWKIT_WINDOWS_H
#define QWINDOWKIT_WINDOWS_H

#ifndef _USER32_
#  define _USER32_
#endif

#ifndef _DWMAPI_
#  define _DWMAPI_
#endif

#include <QtCore/qt_windows.h>
#include <QtCore/qglobal.h>

#include <optional>

#include <QWKCore/qwkglobal.h>

/**
 * @def GET_X_LPARAM(lp)
 * @brief Extracts the signed x-coordinate from the @c LPARAM of a mouse message, as
 *        @c <windowsx.h> does.
 */
#ifndef GET_X_LPARAM
#  define GET_X_LPARAM(lp) (static_cast<int>(static_cast<short>(LOWORD(lp))))
#endif

/**
 * @def GET_Y_LPARAM(lp)
 * @brief Extracts the signed y-coordinate from the @c LPARAM of a mouse message, as
 *        @c <windowsx.h> does.
 */
#ifndef GET_Y_LPARAM
#  define GET_Y_LPARAM(lp) (static_cast<int>(static_cast<short>(HIWORD(lp))))
#endif

/**
 * @def RECT_WIDTH(rect)
 * @brief Evaluates to the width of a @c RECT.
 */
#ifndef RECT_WIDTH
#  define RECT_WIDTH(rect) ((rect).right - (rect).left)
#endif

/**
 * @def RECT_HEIGHT(rect)
 * @brief Evaluates to the height of a @c RECT.
 */
#ifndef RECT_HEIGHT
#  define RECT_HEIGHT(rect) ((rect).bottom - (rect).top)
#endif

/**
 * @def USER_DEFAULT_SCREEN_DPI
 * @brief Resolution of a display at 100 percent scaling, 96 dots per inch.
 */
#ifndef USER_DEFAULT_SCREEN_DPI
#  define USER_DEFAULT_SCREEN_DPI (96)
#endif

/*
 * The following messages are undocumented, and the Windows SDK does not define them. The names
 * and values are taken from the following sources:
 * https://github.com/tinysec/public/blob/master/win32k/MessageTable.md
 * https://ulib.sourceforge.io/doxy/a00239.html
 */

/**
 * @def WM_UAHDESTROYWINDOW
 * @brief Undocumented message with the value 0x0090.
 */
#ifndef WM_UAHDESTROYWINDOW
#  define WM_UAHDESTROYWINDOW (0x0090)
#endif

/**
 * @def WM_UNREGISTER_WINDOW_SERVICES
 * @brief Undocumented message with the value 0x0272.
 */
#ifndef WM_UNREGISTER_WINDOW_SERVICES
#  define WM_UNREGISTER_WINDOW_SERVICES (0x0272)
#endif

/**
 * @def WM_NCUAHDRAWCAPTION
 * @brief Undocumented message with the value 0x00AE.
 */
#ifndef WM_NCUAHDRAWCAPTION
#  define WM_NCUAHDRAWCAPTION (0x00AE)
#endif

/**
 * @def WM_NCUAHDRAWFRAME
 * @brief Undocumented message with the value 0x00AF.
 */
#ifndef WM_NCUAHDRAWFRAME
#  define WM_NCUAHDRAWFRAME (0x00AF)
#endif

/**
 * @def WM_NCPOINTERUPDATE
 * @brief Pointer message 0x0241 of Windows 8, which the Windows 7 SDK does not define.
 */
#ifndef WM_NCPOINTERUPDATE
#  define WM_NCPOINTERUPDATE (0x0241)
#endif

/**
 * @def WM_NCPOINTERDOWN
 * @brief Pointer message 0x0242 of Windows 8, which the Windows 7 SDK does not define.
 */
#ifndef WM_NCPOINTERDOWN
#  define WM_NCPOINTERDOWN (0x0242)
#endif

/**
 * @def WM_NCPOINTERUP
 * @brief Pointer message 0x0243 of Windows 8, which the Windows 7 SDK does not define.
 */
#ifndef WM_NCPOINTERUP
#  define WM_NCPOINTERUP (0x0243)
#endif

/**
 * @brief Version information of the operating system, with the layout of @c OSVERSIONINFOW.
 *
 * The structure is declared separately because @c RtlGetVersion(), which fills it, is not
 * declared in the Windows SDK.
 */
using QWK_OSVERSIONINFOW = struct _QWK_OSVERSIONINFOW {
    DWORD dwOSVersionInfoSize; /**< Size of the structure in bytes. */
    DWORD dwMajorVersion;      /**< Major version, 10 for Windows 10 and Windows 11. */
    DWORD dwMinorVersion;      /**< Minor version. */
    DWORD dwBuildNumber;       /**< Build number, 22000 or greater for Windows 11. */
    DWORD dwPlatformId;        /**< Platform identifier. */
    wchar_t szCSDVersion[128]; /**< Name of the latest installed service pack. */
};

namespace QWK {

    /**
     * @brief Functions that the version queries and the implementation of QWindowKit share.
     *
     * The functions are exported for the version queries in this header and are not intended
     * for direct use by applications.
     */
    namespace Private {

        /**
         * @brief Returns the version of the operating system as reported by
         *        @c RtlGetVersion().
         *
         * The result is independent of the compatibility manifest of the application, which
         * restricts the version that @c GetVersionEx() reports. The first call reads the version,
         * and later calls return the stored result.
         *
         * @return The version information. @c dwPlatformId and @c szCSDVersion are filled as
         *         @c RtlGetVersion() fills them.
         */
        QWK_CORE_EXPORT QWK_OSVERSIONINFOW GetRealOSVersion();

        /**
         * @brief Reads a numeric registry value.
         *
         * @param parent An open key or a predefined key such as @c HKEY_CURRENT_USER.
         * @param subKey The path of the key below @a parent.
         * @param valueName The name of the value, or @c nullptr for the default value.
         * @return The value if it has the type @c REG_DWORD, or the type @c REG_QWORD and a value
         *         within the range of @c DWORD. @c std::nullopt if the key or the value is missing
         *         or unreadable, if the value has another type or size, and if a @c REG_QWORD value
         *         exceeds the range of @c DWORD. @c std::nullopt is distinct from a stored zero.
         */
        QWK_CORE_EXPORT std::optional<DWORD> readRegistryDword(HKEY parent, const wchar_t *subKey,
                                                               const wchar_t *valueName);

        /**
         * @brief Returns whether the system is Windows 11 22H2, build 22621, or later.
         * @return @c true on Windows 11 22H2, build 22621, or later, and @c false otherwise.
         */
        inline bool IsWindows1122H2OrGreater_Real() {
            QWK_OSVERSIONINFOW rovi = GetRealOSVersion();
            return (rovi.dwMajorVersion > 10) ||
                   (rovi.dwMajorVersion == 10 &&
                    (rovi.dwMinorVersion > 0 || rovi.dwBuildNumber >= 22621));
        }

        /**
         * @brief Returns whether the system is Windows 11, build 22000, or later.
         * @return @c true on Windows 11, build 22000, or later, and @c false otherwise.
         */
        inline bool IsWindows11OrGreater_Real() {
            QWK_OSVERSIONINFOW rovi = GetRealOSVersion();
            return (rovi.dwMajorVersion > 10) ||
                   (rovi.dwMajorVersion == 10 &&
                    (rovi.dwMinorVersion > 0 || rovi.dwBuildNumber >= 22000));
        }

        /**
         * @brief Returns whether the system is Windows 10 20H1, build 19041, or later.
         * @return @c true on Windows 10 20H1, build 19041, or later, and @c false otherwise.
         */
        inline bool IsWindows1020H1OrGreater_Real() {
            QWK_OSVERSIONINFOW rovi = GetRealOSVersion();
            return (rovi.dwMajorVersion > 10) ||
                   (rovi.dwMajorVersion == 10 &&
                    (rovi.dwMinorVersion > 0 || rovi.dwBuildNumber >= 19041));
        }

        /**
         * @brief Returns whether the system is Windows 10 2004, build 19041, or later.
         * @return @c true on Windows 10 2004, build 19041, or later, and @c false otherwise.
         */
        inline bool IsWindows102004OrGreater_Real() {
            return IsWindows1020H1OrGreater_Real();
        }

        /**
         * @brief Returns whether the system is Windows 10 1903, build 18362, or later.
         * @return @c true on Windows 10 1903, build 18362, or later, and @c false otherwise.
         */
        inline bool IsWindows101903OrGreater_Real() {
            QWK_OSVERSIONINFOW rovi = GetRealOSVersion();
            return (rovi.dwMajorVersion > 10) ||
                   (rovi.dwMajorVersion == 10 &&
                    (rovi.dwMinorVersion > 0 || rovi.dwBuildNumber >= 18362));
        }

        /**
         * @brief Returns whether the system is Windows 10 19H1, build 18362, or later.
         * @return @c true on Windows 10 19H1, build 18362, or later, and @c false otherwise.
         */
        inline bool IsWindows1019H1OrGreater_Real() {
            return IsWindows101903OrGreater_Real();
        }

        /**
         * @brief Returns whether the system is Windows 10 1809, build 17763, or later.
         * @return @c true on Windows 10 1809, build 17763, or later, and @c false otherwise.
         */
        inline bool IsWindows101809OrGreater_Real() {
            QWK_OSVERSIONINFOW rovi = GetRealOSVersion();
            return (rovi.dwMajorVersion > 10) ||
                   (rovi.dwMajorVersion == 10 &&
                    (rovi.dwMinorVersion > 0 || rovi.dwBuildNumber >= 17763));
        }

        /**
         * @brief Returns whether the system is Windows 10 RS5, build 17763, or later.
         * @return @c true on Windows 10 RS5, build 17763, or later, and @c false otherwise.
         */
        inline bool IsWindows10RS5OrGreater_Real() {
            return IsWindows101809OrGreater_Real();
        }

        /**
         * @brief Returns whether the system is Windows 10 or later.
         * @return @c true if the system is Windows 10 or later, and @c false otherwise.
         */
        inline bool IsWindows10OrGreater_Real() {
            QWK_OSVERSIONINFOW rovi = GetRealOSVersion();
            return rovi.dwMajorVersion >= 10;
        }

        /**
         * @brief Returns whether the system is Windows 8.1 or later.
         * @return @c true if the system is Windows 8.1 or later, and @c false otherwise.
         */
        inline bool IsWindows8Point1OrGreater_Real() {
            QWK_OSVERSIONINFOW rovi = GetRealOSVersion();
            return (rovi.dwMajorVersion > 6) ||
                   (rovi.dwMajorVersion == 6 && rovi.dwMinorVersion >= 3);
        }

        /**
         * @brief Returns whether the system is Windows 8 or later.
         * @return @c true if the system is Windows 8 or later, and @c false otherwise.
         */
        inline bool IsWindows8OrGreater_Real() {
            QWK_OSVERSIONINFOW rovi = GetRealOSVersion();
            return (rovi.dwMajorVersion > 6) ||
                   (rovi.dwMajorVersion == 6 && rovi.dwMinorVersion >= 2);
        }

        /**
         * @brief Returns whether the system is Windows 10 and not Windows 11.
         * @return @c true if the system is Windows 10 and not Windows 11, and @c false otherwise.
         */
        inline bool IsWindows10Only_Real() {
            return IsWindows10OrGreater_Real() && !IsWindows11OrGreater_Real();
        }

    }

    /*
     * The following queries store their result in a function-local static variable, therefore
     * every query reads the version once per process.
     */

    /**
     * @brief Returns whether the system is Windows 8 or later.
     * @return @c true if the system is Windows 8 or later, and @c false otherwise.
     */
    inline bool isWin8OrGreater() {
        static const bool result = Private::IsWindows8OrGreater_Real();
        return result;
    }

    /**
     * @brief Returns whether the system is Windows 8.1 or later.
     * @return @c true if the system is Windows 8.1 or later, and @c false otherwise.
     */
    inline bool isWin8Point1OrGreater() {
        static const bool result = Private::IsWindows8Point1OrGreater_Real();
        return result;
    }

    /**
     * @brief Returns whether the system is Windows 10 or later.
     * @return @c true if the system is Windows 10 or later, and @c false otherwise.
     */
    inline bool isWin10OrGreater() {
        static const bool result = Private::IsWindows10OrGreater_Real();
        return result;
    }

    /**
     * @brief Returns whether the system is Windows 10 1809, build 17763, or later.
     * @return @c true on Windows 10 1809, build 17763, or later, and @c false otherwise.
     */
    inline bool isWin101809OrGreater() {
        static const bool result = Private::IsWindows101809OrGreater_Real();
        return result;
    }

    /**
     * @brief Returns whether the system is Windows 10 RS5, build 17763, or later.
     * @return @c true on Windows 10 RS5, build 17763, or later, and @c false otherwise.
     */
    inline bool isWin10RS5OrGreater() {
        return isWin101809OrGreater();
    }

    /**
     * @brief Returns whether the system is Windows 10 1903, build 18362, or later.
     * @return @c true on Windows 10 1903, build 18362, or later, and @c false otherwise.
     */
    inline bool isWin101903OrGreater() {
        static const bool result = Private::IsWindows101903OrGreater_Real();
        return result;
    }

    /**
     * @brief Returns whether the system is Windows 10 19H1, build 18362, or later.
     * @return @c true on Windows 10 19H1, build 18362, or later, and @c false otherwise.
     */
    inline bool isWin1019H1OrGreater() {
        return isWin101903OrGreater();
    }

    /**
     * @brief Returns whether the system is Windows 10 20H1, build 19041, or later.
     * @return @c true on Windows 10 20H1, build 19041, or later, and @c false otherwise.
     */
    inline bool isWin1020H1OrGreater() {
        static const bool result = Private::IsWindows1020H1OrGreater_Real();
        return result;
    }

    /**
     * @brief Returns whether the system is Windows 10 2004, build 19041, or later.
     * @return @c true on Windows 10 2004, build 19041, or later, and @c false otherwise.
     */
    inline bool isWin102004OrGreater() {
        return isWin1020H1OrGreater();
    }

    /**
     * @brief Returns whether the system is Windows 11, build 22000, or later.
     * @return @c true on Windows 11, build 22000, or later, and @c false otherwise.
     */
    inline bool isWin11OrGreater() {
        static const bool result = Private::IsWindows11OrGreater_Real();
        return result;
    }

    /**
     * @brief Returns whether the system is Windows 11 22H2, build 22621, or later.
     * @return @c true on Windows 11 22H2, build 22621, or later, and @c false otherwise.
     */
    inline bool isWin1122H2OrGreater() {
        static const bool result = Private::IsWindows1122H2OrGreater_Real();
        return result;
    }

    /**
     * @brief Returns whether the system is Windows 10 and not Windows 11.
     * @return @c true if the system is Windows 10 and not Windows 11, and @c false otherwise.
     */
    inline bool isWin10Only() {
        static const bool result = Private::IsWindows10Only_Real();
        return result;
    };

    /**
     * @brief Returns whether a @c WM_SETTINGCHANGE message reports a change of the system color
     *        settings.
     *
     * @param wParam The @c WPARAM of the message.
     * @param lParam The @c LPARAM of the message.
     * @return @c true if @a wParam is zero and @a lParam names the section
     *         @c ImmersiveColorSet, which Windows sends after the light or dark mode or the accent
     *         color has changed. @c false otherwise.
     */
    inline bool isImmersiveColorSetChange(WPARAM wParam, LPARAM lParam) {
        return !wParam && lParam &&
               std::wcscmp(reinterpret_cast<LPCWSTR>(lParam), L"ImmersiveColorSet") == 0;
    }

}

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
Q_DECLARE_METATYPE(QMargins)
#endif

#endif // QWINDOWKIT_WINDOWS_H
