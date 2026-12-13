#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace intel_hex {

constexpr std::size_t kFlashSize = 16 * 1024;

struct Image {
    std::array<std::uint8_t, kFlashSize> bytes{};
    std::uint32_t data_bytes = 0;
    std::uint16_t first_address = 0;
    std::uint16_t last_address = 0;

    Image();
};

enum class Error : std::uint8_t {
    Ok = 0,
    Empty,
    MissingEof,
    DataAfterEof,
    BadStart,
    BadLength,
    BadHex,
    BadChecksum,
    BadRecord,
    UnsupportedRecord,
    AddressRange,
    LineTooLong,
    ReadError,
};

class Parser {
public:
    Error acceptLine(const char* line, Image& image) noexcept;
    Error finish(const Image& image) const noexcept;

private:
    bool eof_ = false;
};

const char* toString(Error error) noexcept;

} // namespace intel_hex
