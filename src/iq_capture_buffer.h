#ifndef NODUS_IQ_CAPTURE_BUFFER_H
#define NODUS_IQ_CAPTURE_BUFFER_H

#include <stddef.h>
#include <stdint.h>

namespace polyglot {

// One serialized owner supplies capacity bytes of writable storage, separate
// from this object, and keeps them alive for the lifetime of the buffer.
class IqCaptureBuffer {
public:
    enum class Status : uint8_t {
        Idle, Recording, Complete, InvalidConfig, Overflow, InvalidInput,
        SourceError, Unverified, Incomplete
    };
    enum class Source : uint8_t { Unknown, Confirmed, Error };

    IqCaptureBuffer(uint8_t* storage, size_t capacity);
    IqCaptureBuffer(const IqCaptureBuffer&) = delete;
    IqCaptureBuffer& operator=(const IqCaptureBuffer&) = delete;

    // Drain previous callbacks and readers first. Reset clears the logical
    // sizes even on failure and leaves the storage untouched. Both lengths
    // must be multiples of a positive pair width and satisfy
    // 0 < window <= planned <= capacity.
    Status reset(size_t window, size_t planned, size_t bytes_per_pair);

    // Copy an entire payload or reject it. A nonempty payload that fits must
    // be readable and disjoint from the storage and this object. Chunks may
    // split pairs. Only Recording accepts an empty chunk (including null).
    // The caller retains rejected input. The first failure lasts until reset.
    bool append(const uint8_t* bytes, size_t length);

    // Stop the source and check its final flags before calling finish.
    // Complete requires exactly the planned length and explicit confirmation.
    // It cannot establish signal continuity. A late nonempty chunk, error or
    // uncertain result revokes success. Drain all calls before sharing data.
    Status finish(Source result);

    Status status() const { return status_; }
    size_t capacity() const { return capacity_; }
    size_t window_size() const { return window_; }
    size_t planned_size() const { return planned_; }

    // Only [0, size()) was written in this capture, even after a failure.
    // A suffix past the window is retained at offset window_size().
    size_t size() const { return stored_; }

private:
    uint8_t* const storage_;
    const size_t capacity_;
    size_t window_ = 0;
    size_t planned_ = 0;
    size_t stored_ = 0;
    Status status_ = Status::Idle;
};

}  // namespace polyglot

#endif
