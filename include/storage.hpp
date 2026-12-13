#pragma once

#include <cstddef>
#include <cstdint>

#include "ff.h"
#include "f_util.h"
#include "intel_hex.hpp"

struct FileEntry {
    char name[256] = {};
    std::uint32_t size = 0;
};

class Storage {
public:
    static constexpr std::size_t kMaxFiles = 32;
    ~Storage();

    bool mount() noexcept;
    void unmount() noexcept;
    bool scan() noexcept;
    std::size_t fileCount() const noexcept { return file_count_; }
    const FileEntry* file(std::size_t index) const noexcept;

    intel_hex::Error loadHex(std::size_t index, intel_hex::Image& image) noexcept;
    const char* fatErrorString() const noexcept { return FRESULT_str(fat_error_); }

private:
    bool scanDirectory(const char* path, const char* prefix) noexcept;
    void close() noexcept;

    FATFS filesystem_ = {};
    FIL input_ = {};
    FileEntry files_[kMaxFiles] = {};
    std::size_t file_count_ = 0;
    bool mounted_ = false;
    bool open_ = false;
    FRESULT fat_error_ = FR_OK;
};
