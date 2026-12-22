#ifndef NODUS_FROM_RADIO_QUEUE_H
#define NODUS_FROM_RADIO_QUEUE_H

#include <stddef.h>
#include <stdint.h>

namespace polyglot {

// One serialized owner, one recipient per object. The adapter authorizes each
// connection and must drain old callbacks before destroying/reusing the object.
class FromRadioQueue {
public:
    static constexpr size_t capacity = 2;  // includes the packet being read
    static constexpr size_t max_size = 512;

    enum class Push { Accepted, Invalid, Full };
    enum class Read { Start, Blob };
    enum class Status { Ready, Busy, InvalidRequest, NoValue, MtuChanged,
                        Exhausted, InvalidOffset = 0x07 };
    enum class Outcome { Success, Failed, Cancelled, Unknown };

    struct Ticket {
        const FromRadioQueue* owner;
        uint64_t serial;
    };

    struct Fragment {
        Status status;
        Ticket ticket;
        const uint8_t* data;
        size_t length;
    };

    FromRadioQueue() = default;
    FromRadioQueue(const FromRadioQueue&) = delete;
    FromRadioQueue& operator=(const FromRadioQueue&) = delete;

    size_t size() const { return count_; }
    Push push(const uint8_t* bytes, size_t length);

    // Start always uses offset zero and restarts an unfinished packet.
    // Blob refers to the current or just finished value, even at offset zero.
    // Only Ready needs completion, including an empty reply (null data).
    // The view survives pushes and rejected requests until finish or disconnect.
    Fragment prepare(Read kind, size_t offset, size_t mtu);

    // True means the pending operation was resolved, even on failure. Only
    // unambiguously matched local success contributes to the confirmed prefix.
    // A ticket cannot be reconstructed from a characteristic handle alone.
    bool finish(Ticket ticket, Outcome outcome);

    // Invalidate all views and progress. Keep queued packets for this same
    // recipient only. A different recipient requires a separate empty context.
    void disconnect();

private:
    struct Packet {
        uint8_t bytes[max_size];
        size_t length;
    };

    // The slot preceding head is reserved for replay. Advancing head moves
    // ownership without copying payloads or exposing a free slot to a reader.
    static constexpr size_t slots = capacity + 1;
    Packet packets_[slots];
    size_t head_ = 0;
    size_t count_ = 0;

    enum class Cursor { Idle, Reading, Replay };
    Cursor cursor_ = Cursor::Idle;
    size_t mtu_ = 0;
    size_t prefix_ = 0;

    uint64_t serial_ = 0;  // never reset across disconnects
    bool pending_ = false;
    size_t offset_ = 0;
    size_t length_ = 0;
};

}  // namespace polyglot

#endif
