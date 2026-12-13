#include "storage.hpp"

#include <cstring>

#include "f_util.h"

namespace {
bool hasHexExtension(const char* name) noexcept
{
    const std::size_t length = std::strlen(name);
    if (length < 4) return false;
    const char* extension = name + length - 4;
    return extension[0] == '.' &&
           (extension[1] == 'h' || extension[1] == 'H') &&
           (extension[2] == 'e' || extension[2] == 'E') &&
           (extension[3] == 'x' || extension[3] == 'X');
}
}

Storage::~Storage() { unmount(); }

void Storage::unmount() noexcept
{
    close();
    if (mounted_) {
        (void)f_unmount("");
        mounted_ = false;
    }
    file_count_ = 0;
}

bool Storage::mount() noexcept
{
    unmount();
    fat_error_ = f_mount(&filesystem_, "", 1);
    mounted_ = fat_error_ == FR_OK;
    return mounted_;
}

bool Storage::scanDirectory(const char* path, const char* prefix) noexcept
{
    DIR directory = {};
    fat_error_ = f_opendir(&directory, path);
    if (fat_error_ == FR_NO_PATH || fat_error_ == FR_NO_FILE) {
        fat_error_ = FR_OK;
        return true;
    }
    if (fat_error_ != FR_OK) return false;

    const std::size_t prefix_length = std::strlen(prefix);
    for (;;) {
        FILINFO info = {};
        fat_error_ = f_readdir(&directory, &info);
        if (fat_error_ != FR_OK || info.fname[0] == '\0') break;
        if ((info.fattrib & AM_DIR) != 0 || !hasHexExtension(info.fname) ||
            info.fsize == 0 || info.fsize > 200000) continue;
        const std::size_t name_length = std::strlen(info.fname);
        if (prefix_length + name_length >= sizeof(files_[0].name)) continue;
        if (file_count_ < kMaxFiles) {
            FileEntry& entry = files_[file_count_++];
            std::memcpy(entry.name, prefix, prefix_length);
            std::memcpy(entry.name + prefix_length, info.fname, name_length + 1);
            entry.size = info.fsize;
        }
    }
    (void)f_closedir(&directory);
    if (fat_error_ != FR_OK) {
        file_count_ = 0;
        return false;
    }
    return true;
}

bool Storage::scan() noexcept
{
    file_count_ = 0;
    if (!mounted_) {
        fat_error_ = FR_NOT_READY;
        return false;
    }
    if (!scanDirectory("", "") || !scanDirectory("attiny", "attiny/")) return false;

    for (std::size_t i = 0; i < file_count_; ++i) {
        for (std::size_t j = i + 1; j < file_count_; ++j) {
            if (std::strcmp(files_[j].name, files_[i].name) < 0) {
                FileEntry temporary = files_[i];
                files_[i] = files_[j];
                files_[j] = temporary;
            }
        }
    }
    return true;
}

const FileEntry* Storage::file(std::size_t index) const noexcept
{
    return index < file_count_ ? &files_[index] : nullptr;
}

void Storage::close() noexcept
{
    if (open_) {
        (void)f_close(&input_);
        open_ = false;
    }
}

intel_hex::Error Storage::loadHex(std::size_t index, intel_hex::Image& image) noexcept
{
    close();
    image = intel_hex::Image();
    if (index >= file_count_) return intel_hex::Error::ReadError;
    fat_error_ = f_open(&input_, files_[index].name, FA_READ | FA_OPEN_EXISTING);
    open_ = fat_error_ == FR_OK;
    if (!open_) return intel_hex::Error::ReadError;

    intel_hex::Parser parser;
    char line[544];
    intel_hex::Error error = intel_hex::Error::Ok;
    while (f_gets(line, sizeof(line), &input_) != nullptr) {
        const std::size_t length = std::strlen(line);
        if (length == sizeof(line) - 1 && line[length - 1] != '\n') {
            error = intel_hex::Error::LineTooLong;
            break;
        }
        error = parser.acceptLine(line, image);
        if (error != intel_hex::Error::Ok) break;
    }
    if (error == intel_hex::Error::Ok && f_error(&input_)) {
        error = intel_hex::Error::ReadError;
    }
    if (error == intel_hex::Error::Ok) error = parser.finish(image);
    close();
    return error;
}
