#include "intel_hex.hpp"

#include <cstring>

namespace intel_hex {
namespace {

int hexDigit(char c) noexcept
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool byteAt(const char* text, std::uint8_t& value) noexcept
{
    const int high = hexDigit(text[0]);
    const int low = hexDigit(text[1]);
    if (high < 0 || low < 0) return false;
    value = static_cast<std::uint8_t>((high << 4) | low);
    return true;
}

} // namespace

Image::Image()
{
    bytes.fill(0xFF);
}

Error Parser::acceptLine(const char* line, Image& image) noexcept
{
    if (line == nullptr) return Error::ReadError;
    while (*line == ' ' || *line == '\t' || *line == '\r' || *line == '\n') ++line;
    const char* end = line + std::strlen(line);
    while (end > line &&
           (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) {
        --end;
    }
    const std::size_t length = static_cast<std::size_t>(end - line);
    if (length == 0) return Error::Ok;
    if (eof_) return Error::DataAfterEof;
    if (*line != ':') return Error::BadStart;
    if (length > 521) return Error::LineTooLong;
    if (length < 11 || ((length - 1) & 1U) != 0) return Error::BadLength;

    const std::size_t byte_count = (length - 1) / 2;
    std::uint8_t record[260] = {};
    for (std::size_t i = 0; i < byte_count; ++i) {
        if (!byteAt(line + 1 + i * 2, record[i])) return Error::BadHex;
    }
    if (byte_count < 5 || record[0] + 5U != byte_count) return Error::BadLength;

    std::uint8_t sum = 0;
    for (std::size_t i = 0; i < byte_count; ++i) sum += record[i];
    if (sum != 0) return Error::BadChecksum;

    const std::uint8_t count = record[0];
    const std::uint16_t offset = static_cast<std::uint16_t>(record[1]) << 8 | record[2];
    const std::uint8_t type = record[3];
    const std::uint8_t* data = record + 4;

    if (type == 0x00) {
        if (count == 0) return Error::BadRecord;
        const std::uint32_t end = static_cast<std::uint32_t>(offset) + count;
        if (end > image.bytes.size()) return Error::AddressRange;
        if (image.data_bytes == 0) {
            image.first_address = offset;
            image.last_address = static_cast<std::uint16_t>(end - 1);
        } else {
            if (offset < image.first_address) image.first_address = offset;
            if (end - 1 > image.last_address) image.last_address = static_cast<std::uint16_t>(end - 1);
        }
        std::memcpy(image.bytes.data() + offset, data, count);
        image.data_bytes += count;
        return Error::Ok;
    }

    if (type == 0x01) {
        if (count != 0 || offset != 0) return Error::BadRecord;
        eof_ = true;
        return Error::Ok;
    }

    return Error::UnsupportedRecord;
}

Error Parser::finish(const Image& image) const noexcept
{
    if (!eof_) return Error::MissingEof;
    if (image.data_bytes == 0) return Error::Empty;
    return Error::Ok;
}

const char* toString(Error error) noexcept
{
    switch (error) {
    case Error::Ok: return "OK";
    case Error::Empty: return "NO DATA";
    case Error::MissingEof: return "MISSING EOF";
    case Error::DataAfterEof: return "DATA AFTER EOF";
    case Error::BadStart: return "BAD RECORD START";
    case Error::BadLength: return "BAD RECORD LENGTH";
    case Error::BadHex: return "BAD HEX DIGIT";
    case Error::BadChecksum: return "BAD CHECKSUM";
    case Error::BadRecord: return "BAD RECORD";
    case Error::UnsupportedRecord: return "UNSUPPORTED RECORD";
    case Error::AddressRange: return "OVER 16KB FLASH";
    case Error::LineTooLong: return "LINE TOO LONG";
    case Error::ReadError: return "HEX READ ERROR";
    }
    return "INVALID HEX";
}

} // namespace intel_hex
