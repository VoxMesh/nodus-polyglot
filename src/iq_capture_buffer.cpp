#include "iq_capture_buffer.h"

#include <string.h>

namespace polyglot {

IqCaptureBuffer::IqCaptureBuffer(uint8_t* storage, size_t capacity)
    : storage_(storage), capacity_(capacity) {}

IqCaptureBuffer::Status IqCaptureBuffer::reset(size_t window, size_t planned,
                                               size_t bytes_per_pair) {
    stored_ = 0;
    if (!storage_ || window == 0 || window > planned || planned > capacity_ ||
        bytes_per_pair == 0 || window % bytes_per_pair != 0 ||
        planned % bytes_per_pair != 0) {
        window_ = 0;
        planned_ = 0;
        status_ = Status::InvalidConfig;
    } else {
        window_ = window;
        planned_ = planned;
        status_ = Status::Recording;
    }
    return status_;
}

bool IqCaptureBuffer::append(const uint8_t* bytes, size_t length) {
    if (status_ != Status::Recording) {
        if (status_ == Status::Complete && length != 0) {
            status_ = Status::Overflow;
        }
        return false;
    }
    if (length == 0) {
        return true;
    }
    // stored_ <= planned_ throughout a recording. Adding first could wrap.
    if (length > planned_ - stored_) {
        status_ = Status::Overflow;
        return false;
    }
    if (!bytes) {
        status_ = Status::InvalidInput;
        return false;
    }

    memcpy(storage_ + stored_, bytes, length);
    stored_ += length;
    return true;
}

IqCaptureBuffer::Status IqCaptureBuffer::finish(Source result) {
    if (status_ != Status::Recording && status_ != Status::Complete) {
        return status_;
    }
    if (result == Source::Error) {
        status_ = Status::SourceError;
    } else if (result != Source::Confirmed) {
        status_ = Status::Unverified;
    } else {
        status_ = stored_ == planned_ ? Status::Complete : Status::Incomplete;
    }
    return status_;
}

}  // namespace polyglot
