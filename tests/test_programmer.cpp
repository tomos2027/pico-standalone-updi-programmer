#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "attiny1604_flasher.hpp"
#include "intel_hex.hpp"

namespace {
int failures = 0;

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        ++failures; \
    } \
} while (false)

char hexDigit(unsigned value)
{
    return "0123456789ABCDEF"[value & 0x0F];
}

std::string record(std::uint8_t type, std::uint16_t address,
                   const std::vector<std::uint8_t>& data = {})
{
    std::vector<std::uint8_t> bytes = {
        static_cast<std::uint8_t>(data.size()),
        static_cast<std::uint8_t>(address >> 8),
        static_cast<std::uint8_t>(address), type
    };
    bytes.insert(bytes.end(), data.begin(), data.end());
    std::uint8_t sum = 0;
    for (std::uint8_t value : bytes) sum += value;
    bytes.push_back(static_cast<std::uint8_t>(0U - sum));

    std::string text = ":";
    for (std::uint8_t value : bytes) {
        text += hexDigit(value >> 4);
        text += hexDigit(value);
    }
    return text;
}

intel_hex::Error parse(const std::vector<std::string>& lines, intel_hex::Image& image)
{
    intel_hex::Parser parser;
    for (const std::string& line : lines) {
        const intel_hex::Error error = parser.acceptLine(line.c_str(), image);
        if (error != intel_hex::Error::Ok) return error;
    }
    return parser.finish(image);
}

void testHex()
{
    {
        intel_hex::Image image;
        const auto error = parse({
            record(0, 0x0000, {0x0C, 0x94, 0x00, 0x00}) + "\r\n",
            "\r\n",
            record(0, 0x0040, {0xAA}) + " \t\r\n", record(1, 0) + "\n"
        }, image);
        CHECK(error == intel_hex::Error::Ok);
        CHECK(image.data_bytes == 5);
        CHECK(image.first_address == 0);
        CHECK(image.last_address == 0x40);
        CHECK(image.bytes[0] == 0x0C && image.bytes[3] == 0x00);
        CHECK(image.bytes[4] == 0xFF && image.bytes[0x3F] == 0xFF);
        CHECK(image.bytes[0x40] == 0xAA && image.bytes[0x41] == 0xFF);
    }
    {
        intel_hex::Image image;
        CHECK(parse({record(0, 0x3FFF, {0x55}), record(1, 0)}, image) == intel_hex::Error::Ok);
        CHECK(image.bytes.back() == 0x55);
    }
    {
        intel_hex::Image image;
        std::string bad = record(0, 0, {0x12});
        bad.back() = bad.back() == '0' ? '1' : '0';
        CHECK(parse({bad, record(1, 0)}, image) == intel_hex::Error::BadChecksum);
    }
    {
        intel_hex::Image image;
        CHECK(parse({record(0, 0, {1})}, image) == intel_hex::Error::MissingEof);
    }
    {
        intel_hex::Image image;
        intel_hex::Parser parser;
        CHECK(parser.acceptLine(record(1, 0).c_str(), image) == intel_hex::Error::Ok);
        CHECK(parser.acceptLine(record(0, 0, {1}).c_str(), image) == intel_hex::Error::DataAfterEof);
    }
    {
        intel_hex::Image image;
        CHECK(parse({"0010000"}, image) == intel_hex::Error::BadStart);
    }
    {
        intel_hex::Image image;
        CHECK(parse({":000", record(1, 0)}, image) == intel_hex::Error::BadLength);
    }
    {
        intel_hex::Image image;
        CHECK(parse({":01000000ZZ14", record(1, 0)}, image) == intel_hex::Error::BadHex);
    }
    {
        intel_hex::Image image;
        CHECK(parse({record(4, 0, {0, 0}), record(1, 0)}, image) == intel_hex::Error::UnsupportedRecord);
    }
    {
        intel_hex::Image image;
        CHECK(parse({record(0, 0x3FFF, {1, 2}), record(1, 0)}, image) == intel_hex::Error::AddressRange);
    }
    {
        intel_hex::Image image;
        CHECK(parse({record(1, 0)}, image) == intel_hex::Error::Empty);
    }
    {
        intel_hex::Image image;
        const std::string long_line = ":" + std::string(521, '0');
        intel_hex::Parser parser;
        CHECK(parser.acceptLine(long_line.c_str(), image) == intel_hex::Error::LineTooLong);
    }
}

class MockIo final : public UpdiIo {
public:
    std::array<std::uint8_t, intel_hex::kFlashSize> flash{};
    std::array<std::uint8_t, 3> signature{0x1E, 0x94, 0x25};
    std::uint8_t nvm_status = 0;
    bool connected_state = true;
    bool timeout_reads = false;
    bool fail_break = false;
    bool bad_ack = false;
    bool program_mode = false;
    int break_count = 0;
    int erase_count = 0;
    int write_count = 0;
    bool saw_repeat_32 = false;
    bool saw_ack_disable = false;
    bool saw_ack_enable = false;

    MockIo()
    {
        flash.fill(0x00);
        page_buffer_.fill(0xFF);
    }

    bool connected() const noexcept override { return connected_state; }

    bool write(const std::uint8_t* data, std::size_t length) noexcept override
    {
        if (!connected_state || data == nullptr || length == 0) return false;
        if (pending_page_data_) {
            if (length != page_buffer_.size()) return false;
            std::memcpy(page_buffer_.data(), data, length);
            pending_page_data_ = false;
            return true;
        }
        if (pending_store_) {
            if (length != 1) return false;
            handleStore(pending_store_address_, data[0]);
            pending_store_ = false;
            pushAck();
            return true;
        }
        if (pending_key_) {
            for (std::size_t i = 0; i < length; ++i) {
                if (key_length_ < 8) ++key_length_;
            }
            if (key_length_ == 8) {
                pending_key_ = false;
                key_received_ = true;
            }
            return true;
        }
        if (length < 2 || data[0] != 0x55) return false;

        if ((data[1] & 0xF0) == 0xC0 && length == 3) {
            const std::uint8_t reg = data[1] & 0x0F;
            if (reg == 2 && data[2] == 0x88) saw_ack_disable = true;
            if (reg == 2 && data[2] == 0x80) saw_ack_enable = true;
            if (reg == 8 && data[2] == 0 && key_received_) program_mode = true;
            if (reg == 3 && data[2] == 0x0C) program_mode = false;
            return true;
        }
        if ((data[1] & 0xF0) == 0x80 && length == 2) {
            const std::uint8_t reg = data[1] & 0x0F;
            std::uint8_t status = 0;
            if (reg == 0) status = 1;
            if (reg == 7) status = 0x10;
            if (reg == 11) status = program_mode ? 0x08 : 0;
            responses_.push_back(status);
            return true;
        }
        if (data[1] == 0xE6 && length == 2) {
            std::array<std::uint8_t, 32> sib{};
            sib.fill(' ');
            std::memcpy(sib.data(), "tinyAVR", 7);
            sib[8] = 'P'; sib[9] = ':'; sib[10] = '0';
            sib[11] = 'D'; sib[12] = ':'; sib[13] = '1';
            responses_.insert(responses_.end(), sib.begin(), sib.end());
            return true;
        }
        if (data[1] == 0x69 && length == 4) {
            pointer_ = static_cast<std::uint16_t>(data[2]) |
                       static_cast<std::uint16_t>(data[3]) << 8;
            pushAck();
            return true;
        }
        if (data[1] == 0xA0 && length == 3) {
            if (data[2] == 0x1F) saw_repeat_32 = true;
            return true;
        }
        if (data[1] == 0x24 && length == 2) {
            pointer_read_ = true;
            return true;
        }
        if (data[1] == 0x04 && length == 4) {
            const std::uint16_t address = static_cast<std::uint16_t>(data[2]) |
                                          static_cast<std::uint16_t>(data[3]) << 8;
            responses_.push_back(address == 0x1002 ? nvm_status : 0);
            return true;
        }
        if (data[1] == 0x44 && length == 4) {
            pending_store_address_ = static_cast<std::uint16_t>(data[2]) |
                                     static_cast<std::uint16_t>(data[3]) << 8;
            pending_store_ = true;
            pushAck();
            return true;
        }
        if (data[1] == 0x65 && length == 2) {
            pending_page_data_ = true;
            return true;
        }
        if (data[1] == 0xE0 && length == 2) {
            pending_key_ = true;
            key_length_ = 0;
            return true;
        }
        return false;
    }

    bool read(std::uint8_t* data, std::size_t length, std::uint32_t) noexcept override
    {
        if (!connected_state || timeout_reads) return false;
        if (pointer_read_) {
            pointer_read_ = false;
            if (pointer_ == 0x1100 || pointer_ == 0x1080) {
                if (length != signature.size()) return false;
                std::memcpy(data, signature.data(), length);
                return true;
            }
            if (pointer_ < 0x8000 || pointer_ + length > 0xC000) return false;
            std::memcpy(data, flash.data() + (pointer_ - 0x8000), length);
            return true;
        }
        if (responses_.size() < length) return false;
        std::memcpy(data, responses_.data(), length);
        responses_.erase(responses_.begin(), responses_.begin() + length);
        return true;
    }

    bool setBreak(bool active) noexcept override
    {
        if (active) ++break_count;
        return !fail_break;
    }

    void clearRx() noexcept override
    {
        responses_.clear();
        pointer_read_ = false;
    }

    void delayMs(std::uint32_t) noexcept override {}

private:
    void pushAck()
    {
        responses_.push_back(bad_ack ? 0x00 : 0x40);
    }

    void handleStore(std::uint16_t address, std::uint8_t value)
    {
        if (address >= 0x8000 && address < 0xC000) {
            last_flash_store_ = address;
            return;
        }
        if (address != 0x1000) return;
        if (value == 0x02) {
            const std::size_t offset = (last_flash_store_ - 0x8000) & ~std::size_t{0x3F};
            std::fill(flash.begin() + offset, flash.begin() + offset + 64, 0xFF);
            ++erase_count;
        } else if (value == 0x04) {
            page_buffer_.fill(0xFF);
        } else if (value == 0x01) {
            const std::size_t offset = pointer_ - 0x8000;
            std::copy(page_buffer_.begin(), page_buffer_.end(), flash.begin() + offset);
            ++write_count;
        }
    }

    std::vector<std::uint8_t> responses_;
    std::array<std::uint8_t, 64> page_buffer_{};
    std::uint16_t pointer_ = 0;
    std::uint16_t pending_store_address_ = 0;
    std::uint16_t last_flash_store_ = 0x8000;
    bool pointer_read_ = false;
    bool pending_store_ = false;
    bool pending_page_data_ = false;
    bool pending_key_ = false;
    bool key_received_ = false;
    std::size_t key_length_ = 0;
};

void progress(void*, std::uint32_t, std::uint32_t) {}

void testFlasherSuccess()
{
    MockIo io;
    Attiny1604Flasher flasher(io);
    intel_hex::Image image;
    image.bytes[0] = 0x0C;
    image.bytes[1] = 0x94;
    image.bytes[64] = 0xAA;
    image.bytes[65] = 0x55;

    CHECK(flasher.start());
    CHECK(io.break_count == 1);
    CHECK(flasher.eraseAll(progress));
    CHECK(io.erase_count == static_cast<int>(Attiny1604Flasher::kPageCount));
    CHECK(flasher.writeImage(image, progress));
    CHECK(io.write_count == 2);
    CHECK(io.saw_repeat_32 && io.saw_ack_disable && io.saw_ack_enable);
    CHECK(io.flash[0] == 0x0C && io.flash[64] == 0xAA && io.flash[65] == 0x55);
    CHECK(flasher.verifyImage(image, progress));
    CHECK(flasher.finish());
    CHECK(!io.program_mode);
}

void testVerifyMismatch()
{
    MockIo io;
    Attiny1604Flasher flasher(io);
    intel_hex::Image image;
    image.bytes[10] = 0x42;
    CHECK(flasher.start());
    CHECK(flasher.eraseAll());
    CHECK(flasher.writeImage(image));
    io.flash[10] ^= 0x01;
    CHECK(!flasher.verifyImage(image));
    CHECK(flasher.error() == Attiny1604Flasher::Error::VerifyMismatch);
    CHECK(flasher.verifyAddress() == 0x800A);
    CHECK(flasher.finish());
}

void testFlasherErrors()
{
    {
        MockIo io;
        io.signature = {0x1E, 0x94, 0x24};
        Attiny1604Flasher flasher(io);
        CHECK(!flasher.start());
        CHECK(flasher.error() == Attiny1604Flasher::Error::WrongDevice);
        CHECK(flasher.finish());
    }
    {
        MockIo io;
        io.bad_ack = true;
        Attiny1604Flasher flasher(io);
        CHECK(!flasher.start());
        CHECK(flasher.error() == Attiny1604Flasher::Error::AckExpected);
    }
    {
        MockIo io;
        io.timeout_reads = true;
        Attiny1604Flasher flasher(io);
        CHECK(!flasher.start());
        CHECK(flasher.error() == Attiny1604Flasher::Error::ReadTimeout);
    }
    {
        MockIo io;
        io.fail_break = true;
        Attiny1604Flasher flasher(io);
        CHECK(!flasher.start());
        CHECK(flasher.error() == Attiny1604Flasher::Error::BreakFailed);
    }
    {
        MockIo io;
        Attiny1604Flasher flasher(io);
        CHECK(flasher.start());
        io.nvm_status = 0x04;
        CHECK(!flasher.eraseAll());
        CHECK(flasher.error() == Attiny1604Flasher::Error::NvmError);
        CHECK(flasher.finish());
    }
    {
        MockIo io;
        Attiny1604Flasher flasher(io);
        intel_hex::Image image;
        CHECK(!flasher.eraseAll());
        CHECK(flasher.error() == Attiny1604Flasher::Error::NotStarted);
        (void)image;
    }
}
} // namespace

int main()
{
    testHex();
    testFlasherSuccess();
    testVerifyMismatch();
    testFlasherErrors();
    if (failures != 0) {
        std::fprintf(stderr, "%d checks failed\n", failures);
        return 1;
    }
    std::puts("All Intel HEX and UPDI checks passed");
    return 0;
}
