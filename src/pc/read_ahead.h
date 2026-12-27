// The next piece of a file the game reads in order, read by another thread and kept until the game asks for it.
//
// The game's music (AUDIO\XSTREAMS\mx.xwb) is read by the thread that makes the frame, 360 KB every 20 seconds or so:
// on some PCs each of those reads stood still for 200 ms, and the picture with it (issues 29 and 68). Kept in memory
// of our own and not only in Windows' file cache: there a piece already read once took as long the second time.

#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <functional>
#include <mutex>
#include <vector>

namespace xport::pc {

class ReadAhead {
public:
    using Read = std::function<size_t(uint64_t offset, void* destination, size_t size)>;

    // Hands over `size` bytes at `offset` of `file`, waiting if they are being read. False if they are not here, or
    // could not be read: the caller reads them itself.
    bool take(uint64_t file, uint64_t offset, void* destination, size_t size) {
        std::unique_lock<std::mutex> lock(mutex_);
        if (file != file_ || offset < offset_ || offset + size > offset_ + size_) return false;
        done_.wait(lock, [this] { return !read_; });
        if (offset + size > offset_ + data_.size()) return false;
        std::memcpy(destination, data_.data() + (offset - offset_), size);
        return true;
    }

    // Asks for a piece in place of the one before. Called by the one thread that takes them.
    void ask(uint64_t file, uint64_t offset, size_t size, Read read) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            file_ = file;
            offset_ = offset;
            size_ = size;
            read_ = std::move(read);
            ++asked_;
        }
        wake_.notify_one();
    }

    // One piece, on the reading thread: waits for one to be asked and reads it. Without the lock, so that the game
    // never waits for a piece it does not want any more.
    void read_next() {
        std::unique_lock<std::mutex> lock(mutex_);
        wake_.wait(lock, [this] { return static_cast<bool>(read_); });
        const uint64_t asked = asked_, offset = offset_;
        const Read read = read_;
        std::vector<uint8_t> data(size_);
        lock.unlock();
        data.resize(read(offset, data.data(), data.size()));
        lock.lock();
        if (asked != asked_) return;  // another piece was asked meanwhile
        data_ = std::move(data);
        read_ = nullptr;
        lock.unlock();
        done_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable wake_, done_;
    uint64_t file_ = 0, offset_ = 0, asked_ = 0;
    size_t size_ = 0;
    std::vector<uint8_t> data_;
    Read read_;  // set until the piece is here
};

// One piece ahead for each of the last songs. A song that fades out is still read while the next one starts, and in the
// log of issue 68 three of them were read in turns for a minute and a half.
class SongsAhead {
public:
    static constexpr int kSongs = 4;

    // The song that had the bytes, or -1.
    int take(uint64_t file, uint64_t offset, void* destination, size_t size) {
        for (int song = 0; song < kSongs; ++song) {
            if (ahead_[song].take(file, offset, destination, size)) return song;
        }
        return -1;
    }

    // The next piece of the song take() found; a new one (-1) takes the place of the song read the longest ago.
    // Returns the song.
    int ask(int song, uint64_t file, uint64_t offset, size_t size, ReadAhead::Read read) {
        if (song < 0) song = static_cast<int>(std::min_element(used_, used_ + kSongs) - used_);
        used_[song] = ++reads_;
        ahead_[song].ask(file, offset, size, std::move(read));
        return song;
    }

    void read_next(int song) { ahead_[song].read_next(); }

private:
    ReadAhead ahead_[kSongs];
    std::atomic<uint64_t> used_[kSongs]{}, reads_{0};
};

}  // namespace xport::pc
