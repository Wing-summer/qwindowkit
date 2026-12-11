/*
 * Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SCREENRECTCALLBACK_P_H
#define SCREENRECTCALLBACK_P_H

// Implementation detail. All access is confined to the GUI thread.
#include <QWKCore/qwkglobal.h>
#include <memory>
#include <utility>

namespace QWK::Private {

    /*
     * Storage of the system button area callback, safe against replacement during a call.
     *
     * set() marks the previous entry as outdated before it installs the new one. A Snapshot shares
     * ownership of the entry it was taken from, therefore the callable stays alive while it runs,
     * even if it replaces the callback or deletes its owner. A Snapshot taken before a replacement
     * reports that it is no longer current, and its result is discarded.
     */
    class ScreenRectCallbackState {
        struct Entry {
            ScreenRectCallback callback;
            bool current = true;
        };

    public:
        class Snapshot {
        public:
            explicit operator bool() const {
                return isCurrent() && bool(m_entry->callback);
            }
            bool isCurrent() const {
                return m_entry && m_entry->current;
            }

            QRect operator()(const QSize &size) const {
                if (!*this)
                    return {};
                /*
                 * The reference keeps the callable alive if the callable replaces itself or deletes
                 * its owner.
                 */
                const QRect result = m_entry->callback(size);
                return isCurrent() ? result : QRect{};
            }

        private:
            friend class ScreenRectCallbackState;
            explicit Snapshot(const std::shared_ptr<Entry> &entry) : m_entry(entry) {
            }
            std::shared_ptr<Entry> m_entry;
        };

        ScreenRectCallbackState() = default;
        Q_DISABLE_COPY(ScreenRectCallbackState)
        ~ScreenRectCallbackState() {
            invalidate();
        }

        void set(const ScreenRectCallback &callback) {
            auto next = std::make_shared<Entry>(Entry{callback});
            invalidate();
            m_entry = std::move(next);
        }

        explicit operator bool() const {
            return bool(snapshot());
        }
        Snapshot snapshot() const {
            return Snapshot(m_entry);
        }

    private:
        void invalidate() {
            if (m_entry)
                m_entry->current = false;
        }
        std::shared_ptr<Entry> m_entry;
    };

}

#endif // SCREENRECTCALLBACK_P_H
