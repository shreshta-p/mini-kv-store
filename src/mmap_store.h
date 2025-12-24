#pragma once

#include <string>
#include <unordered_map>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#else
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace kvstore {

// WAL record format: [op:1][key_len:4][val_len:4][key_bytes...][val_bytes...]
// op: 'P' = PUT, 'D' = DEL
struct WALRecord {
    char op;
    uint32_t key_len;
    uint32_t val_len;
    std::string key;
    std::string value;
};

class MmapStore {
private:
    std::string file_path_;
    int fd_;
    size_t file_size_;
    size_t capacity_;
    char* mapped_;
    size_t write_offset_;

#ifdef _WIN32
    HANDLE file_handle_;
    HANDLE map_handle_;
#endif

    // Initial capacity for the mmap file
    static constexpr size_t INITIAL_CAPACITY = 1024 * 1024; // 1MB

    void ensureCapacity(size_t needed) {
        if (write_offset_ + needed <= capacity_) {
            return;
        }

        // Need to grow the file
        size_t new_capacity = capacity_ * 2;
        while (new_capacity < write_offset_ + needed) {
            new_capacity *= 2;
        }

        // Unmap current region
        unmap();

        // Resize file
#ifdef _WIN32
        LONG low = (LONG)(new_capacity & 0xFFFFFFFF);
        LONG high = (LONG)(new_capacity >> 32);
        SetFilePointer(file_handle_, low, &high, FILE_BEGIN);
        SetEndOfFile(file_handle_);
#else
        if (ftruncate(fd_, new_capacity) == -1) {
            throw std::runtime_error("Failed to resize file");
        }
#endif

        capacity_ = new_capacity;

        // Remap
        map();
    }

    void map() {
#ifdef _WIN32
        map_handle_ = CreateFileMapping(file_handle_, NULL, PAGE_READWRITE, 0, 0, NULL);
        if (!map_handle_) {
            throw std::runtime_error("Failed to create file mapping");
        }
        mapped_ = (char*)MapViewOfFile(map_handle_, FILE_MAP_ALL_ACCESS, 0, 0, 0);
        if (!mapped_) {
            CloseHandle(map_handle_);
            throw std::runtime_error("Failed to map view of file");
        }
#else
        mapped_ = (char*)mmap(nullptr, capacity_, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
        if (mapped_ == MAP_FAILED) {
            throw std::runtime_error("Failed to mmap file");
        }
#endif
    }

    void unmap() {
        if (mapped_) {
#ifdef _WIN32
            UnmapViewOfFile(mapped_);
            CloseHandle(map_handle_);
#else
            munmap(mapped_, capacity_);
#endif
            mapped_ = nullptr;
        }
    }

public:
    MmapStore(const std::string& path)
        : file_path_(path), fd_(-1), file_size_(0),
          capacity_(INITIAL_CAPACITY), mapped_(nullptr), write_offset_(0) {

#ifdef _WIN32
        file_handle_ = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                   OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file_handle_ == INVALID_HANDLE_VALUE) {
            throw std::runtime_error("Failed to open file: " + path);
        }

        LARGE_INTEGER size;
        if (!GetFileSizeEx(file_handle_, &size)) {
            CloseHandle(file_handle_);
            throw std::runtime_error("Failed to get file size");
        }
        file_size_ = static_cast<size_t>(size.QuadPart);

        if (file_size_ == 0) {
            // New file, set initial size
            LONG low = (LONG)(capacity_ & 0xFFFFFFFF);
            LONG high = (LONG)(capacity_ >> 32);
            SetFilePointer(file_handle_, low, &high, FILE_BEGIN);
            SetEndOfFile(file_handle_);
        } else {
            capacity_ = file_size_;
        }

        fd_ = _open_osfhandle((intptr_t)file_handle_, _O_RDWR);
#else
        fd_ = open(path.c_str(), O_RDWR | O_CREAT, 0644);
        if (fd_ == -1) {
            throw std::runtime_error("Failed to open file: " + path);
        }

        struct stat st;
        if (fstat(fd_, &st) == -1) {
            close(fd_);
            throw std::runtime_error("Failed to stat file");
        }

        file_size_ = st.st_size;

        if (file_size_ == 0) {
            // New file, set initial size
            if (ftruncate(fd_, capacity_) == -1) {
                close(fd_);
                throw std::runtime_error("Failed to set initial file size");
            }
        } else {
            capacity_ = file_size_;
        }
#endif

        map();
        write_offset_ = file_size_;
    }

    ~MmapStore() {
        unmap();
#ifdef _WIN32
        if (file_handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(file_handle_);
        }
#else
        if (fd_ != -1) {
            close(fd_);
        }
#endif
    }

    // Replay WAL and rebuild in-memory map
    void replay(std::unordered_map<std::string, std::string>& store) {
        size_t offset = 0;

        while (offset < file_size_) {
            if (offset + 9 > file_size_) break; // Not enough for header

            char op = mapped_[offset];
            uint32_t key_len, val_len;
            memcpy(&key_len, mapped_ + offset + 1, 4);
            memcpy(&val_len, mapped_ + offset + 5, 4);

            if (offset + 9 + key_len + val_len > file_size_) break;

            std::string key(mapped_ + offset + 9, key_len);
            std::string value(mapped_ + offset + 9 + key_len, val_len);

            if (op == 'P') {
                store[key] = value;
                std::cout << "[WAL] Replayed PUT " << key << " = " << value << std::endl;
            } else if (op == 'D') {
                store.erase(key);
                std::cout << "[WAL] Replayed DEL " << key << std::endl;
            }

            offset += 9 + key_len + val_len;
        }

        std::cout << "[WAL] Replay complete, " << store.size() << " keys loaded" << std::endl;
    }

    // Append a record to the WAL
    void append(char op, const std::string& key, const std::string& value) {
        uint32_t key_len = key.size();
        uint32_t val_len = value.size();
        size_t record_size = 9 + key_len + val_len;

        ensureCapacity(record_size);

        // Write record
        mapped_[write_offset_] = op;
        memcpy(mapped_ + write_offset_ + 1, &key_len, 4);
        memcpy(mapped_ + write_offset_ + 5, &val_len, 4);
        memcpy(mapped_ + write_offset_ + 9, key.data(), key_len);
        memcpy(mapped_ + write_offset_ + 9 + key_len, value.data(), val_len);

        write_offset_ += record_size;
    }

    // Flush changes to disk
    void flush() {
#ifdef _WIN32
        FlushViewOfFile(mapped_, write_offset_);
        FlushFileBuffers(file_handle_);
#else
        msync(mapped_, write_offset_, MS_SYNC);
#endif
    }

    size_t bytesWritten() const {
        return write_offset_;
    }
};

} // namespace kvstore
