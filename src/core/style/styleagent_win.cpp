/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * Copyright (C) 2021-2023 wangwenx190 (Yuhang Zhao)
 * SPDX-License-Identifier: Apache-2.0
 */

#include "styleagent_p.h"
#include "styleagentregistry_p.h"

#include <utility>

#include <QWKCore/private/qwkwindowsextra_p.h>
#include <QWKCore/private/nativeeventfilter_p.h>

namespace QWK {

    Q_GLOBAL_STATIC_WITH_ARGS(Private::StyleAgentRegistry, g_styleAgentSet, ())

    static StyleAgent::SystemTheme getSystemTheme() {
        if (isHighContrastModeEnabled()) {
            return StyleAgent::HighContrast;
        } else if (isDarkThemeActive()) {
            return StyleAgent::Dark;
        } else {
            return StyleAgent::Light;
        }
    }

    static void notifyAllStyleAgents() {
        /*
         * A signal receiver can destroy or create agents, or process a nested system
         * notification. The registry skips destroyed agents and stops the outdated batch, which
         * would otherwise deliver the older values to the remaining agents.
         */
        g_styleAgentSet->notify([] { return std::make_pair(getSystemTheme(), getAccentColor()); });
    }

    class SystemSettingEventFilter : public AppNativeEventFilter {
    public:
        bool nativeEventFilter(const QByteArray &eventType, void *message,
                               QT_NATIVE_EVENT_RESULT_TYPE *result) override {
            Q_UNUSED(eventType)

            // Qt passes null pointers on some machines.
            if (!result || !message) {
                return false;
            }

            const auto msg = static_cast<const MSG *>(message);
            bool notify = false;
            switch (msg->message) {
                case WM_THEMECHANGED:
                case WM_SYSCOLORCHANGE:
                case WM_DWMCOLORIZATIONCOLORCHANGED: {
                    notify = true;
                    break;
                }

                case WM_SETTINGCHANGE: {
                    notify = isImmersiveColorSetChange(msg->wParam, msg->lParam);
                    break;
                }

                default:
                    break;
            }

            if (notify) {
                /*
                 * The notification emits signals, and a receiver can destroy the last StyleAgent,
                 * which requests the deletion of this filter while its frame is still on the
                 * stack. The deletion is therefore deferred until the dispatch has returned.
                 */
                ++dispatchDepth;
                notifyAllStyleAgents();
                --dispatchDepth;

                if (dispatchDepth == 0 && uninstallPending) {
                    uninstallPending = false;
                    /*
                     * A new StyleAgent can have been created in the meantime, therefore the
                     * function returns only if no agent remains to be notified.
                     */
                    if (g_styleAgentSet->isEmpty()) {
                        uninstall(); // Deletes the filter. No member is accessed afterwards.
                    }
                }
            }
            return false;
        }

        static inline SystemSettingEventFilter *instance = nullptr;
        static inline int dispatchDepth = 0;
        static inline bool uninstallPending = false;

        static inline void install() {
            if (instance) {
                return;
            }
            instance = new SystemSettingEventFilter();
        }

        static inline void uninstall() {
            if (!instance) {
                return;
            }
            if (dispatchDepth > 0) {
                /*
                 * The call comes from inside nativeEventFilter() of this filter, which deletes
                 * the filter when the dispatch returns.
                 */
                uninstallPending = true;
                return;
            }
            delete std::exchange(instance, nullptr);
        }
    };

    void StyleAgentPrivate::setupSystemThemeHook() {
        systemTheme = getSystemTheme();
        systemAccentColor = getAccentColor();

        g_styleAgentSet->insert(this);
        SystemSettingEventFilter::install();
    }

    void StyleAgentPrivate::removeSystemThemeHook() {
        if (!g_styleAgentSet->remove(this))
            return;

        if (g_styleAgentSet->isEmpty()) {
            SystemSettingEventFilter::uninstall();
        }
    }

}