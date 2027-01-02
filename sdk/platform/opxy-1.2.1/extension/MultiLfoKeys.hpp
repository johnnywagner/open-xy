/// @file
/// Recognize Shift + M4 in the existing 1.2.1 key queue without delaying ordinary M4.
#pragma once

#include <opxy/hardware/Facts.hpp>

#include "MultiLfo.hpp"
#include "Stock.hpp"

namespace opxy::platform::multi_lfo::page {
/// The 1.2.1 scanner visits M4 (9) before Shift (55). The producer publishes
/// each four-word record before advancing write. Only inspect the current pair.
struct KeyQueue {
    u32 keys[256][4]; ///< Key, level and 64-bit microsecond time, low word first.
    u32 read;         ///< The event being dispatched at 8c0b6184.
    u32 write;        ///< First unused slot.

    /// @return The ring used by stock's key producer and GUI drain.
    static const volatile KeyQueue& stockQueue()
    {
        return *at<const volatile KeyQueue>(0x08023c78);
    }
};

/// A near-simultaneous press may straddle two passes through the key queue.
struct M4Press {
    u32 track = tracks; ///< Only an entry from another tab can be completed later.
    u32 project = 0;    ///< Project generation on entry.
    u32 next = 0;       ///< Only the immediately following queue slot qualifies.
    u32 low = 0;        ///< M4 time in microseconds, low word.
    u32 high = 0;       ///< M4 time in microseconds, high word.

    /// @param event Next published record.
    /// @return A Shift press within 5 ms, including across a low-word wrap.
    bool matches(const volatile u32* event) const
    {
        if (event[0] != u32(hardware::Key::Shift) || !event[1]) {
            return false;
        }
        const u32 time = event[2];
        return time - low <= 5000 && event[3] == high + (time < low);
    }

    /// @param event M4 down on a validated instrument or shared Aux page.
    /// @param from Track entering M4, or tracks if already on the editor.
    /// @return Whether Shift is already queued just behind this press.
    bool shiftFollows(const u32* event, u32 from)
    {
        const auto& queue = KeyQueue::stockQueue();
        const u32 read = queue.read;
        const u32 write = queue.write;
        if (read >= 256 || write >= 256 || read == write || event != queue.keys[read]) {
            return false;
        }
        next = (read + 1) % 256;
        low = event[2];
        high = event[3];
        if (next != write) {
            return matches(queue.keys[next]);
        }

        // M4 goes ahead now. Only a tab entry can be completed after stock
        // takes it. Never reinterpret an editor toggle, cycle or menu exit.
        track = from;
        project = word(OPXY_STOCK(840a0538));
        return false;
    }

    /// @param event Next event offered to the page. Even a release cancels the candidate.
    /// @return Track entering M4 if this completes the chord, or tracks.
    u32 complete(const u32* event)
    {
        const u32 prior = track;
        track = tracks;
        if (prior == tracks || !event || event[0] != u32(hardware::Key::Shift)) {
            return tracks;
        }
        const auto& queue = KeyQueue::stockQueue();
        const u32 write = queue.write;
        if (queue.read != next || write >= 256 || write == next || event != queue.keys[next]) {
            return tracks;
        }
        return matches(event) && project == word(OPXY_STOCK(840a0538)) ? prior : tracks;
    }
};
} // namespace opxy::platform::multi_lfo::page
