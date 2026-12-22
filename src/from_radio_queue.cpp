#include "from_radio_queue.h"

#include <string.h>

namespace polyglot {

#if !defined(__cpp_inline_variables)
constexpr size_t FromRadioQueue::capacity;
constexpr size_t FromRadioQueue::max_size;
#endif

FromRadioQueue::Push FromRadioQueue::push(const uint8_t* bytes, size_t length) {
    if (!bytes || length == 0 || length > max_size) {
        return Push::Invalid;
    }
    if (count_ == capacity) {
        return Push::Full;
    }
    Packet& tail = packets_[(head_ + count_) % slots];
    memcpy(tail.bytes, bytes, length);
    tail.length = length;
    ++count_;
    return Push::Accepted;
}

FromRadioQueue::Fragment FromRadioQueue::prepare(Read kind, size_t offset, size_t mtu) {
    const auto reject = [](Status reason) -> Fragment {
        return {reason, {nullptr, 0}, nullptr, 0};
    };
    if (pending_) {
        return reject(Status::Busy);
    }
    if (mtu < 23 || mtu > 517 || (kind != Read::Start && kind != Read::Blob) ||
        (kind == Read::Start && offset != 0)) {
        return reject(Status::InvalidRequest);
    }
    if (serial_ == UINT64_MAX) {
        return reject(Status::Exhausted);
    }

    if (kind == Read::Start) {
        cursor_ = count_ == 0 ? Cursor::Idle : Cursor::Reading;
        mtu_ = mtu;
        prefix_ = 0;
    } else if (cursor_ == Cursor::Idle) {
        return reject(Status::NoValue);
    } else if (mtu != mtu_) {
        return reject(Status::MtuChanged);
    }

    const uint8_t* data = nullptr;
    length_ = 0;
    if (cursor_ != Cursor::Idle) {
        const size_t index = cursor_ == Cursor::Replay ? (head_ + slots - 1) % slots : head_;
        const Packet& packet = packets_[index];
        if (offset > packet.length) {
            return reject(Status::InvalidOffset);
        }
        // The remaining count is already bounded by the 512-byte attribute limit.
        const size_t remaining = packet.length - offset;
        length_ = remaining < mtu - 1 ? remaining : mtu - 1;
        if (length_ != 0) {
            data = packet.bytes + offset;
        }
    }

    offset_ = offset;
    pending_ = true;
    ++serial_;
    return {Status::Ready, {this, serial_}, data, length_};
}

bool FromRadioQueue::finish(Ticket ticket, Outcome outcome) {
    if (!pending_ || ticket.owner != this || ticket.serial != serial_) {
        return false;
    }
    pending_ = false;
    if (outcome != Outcome::Success || cursor_ != Cursor::Reading || offset_ > prefix_) {
        return true;
    }

    const size_t end = offset_ + length_;
    if (end > prefix_) {
        prefix_ = end;
    }
    // A full final fragment below 512 needs a short (possibly empty) tail.
    // A client at the ATT ceiling can stop without requesting offset 512.
    if (end == packets_[head_].length && (length_ < mtu_ - 1 || end == max_size)) {
        cursor_ = Cursor::Replay;
        head_ = (head_ + 1) % slots;
        --count_;
    }
    return true;
}

void FromRadioQueue::disconnect() {
    pending_ = false;
    cursor_ = Cursor::Idle;
    prefix_ = 0;
}

}  // namespace polyglot
