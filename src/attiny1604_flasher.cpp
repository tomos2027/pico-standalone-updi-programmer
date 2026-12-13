#include "attiny1604_flasher.hpp"

#include <algorithm>
#include <cstring>

namespace {
constexpr std::uint8_t kSync = 0x55;
constexpr std::uint8_t kAck = 0x40;
constexpr std::uint16_t kNvmCtrlA = 0x1000;
constexpr std::uint16_t kNvmStatus = 0x1002;
constexpr std::uint8_t kNvmWritePage = 0x01;
constexpr std::uint8_t kNvmErasePage = 0x02;
constexpr std::uint8_t kNvmPageBufferClear = 0x04;
constexpr std::uint32_t kReadTimeoutMs = 1000;
}

bool Attiny1604Flasher::fail(Error error) noexcept
{
    if (error_ == Error::None) error_ = error;
    return false;
}

bool Attiny1604Flasher::send(const std::uint8_t* data, std::size_t length) noexcept
{
    if (!io_.connected()) return fail(Error::Disconnected);
    if (!io_.write(data, length)) return fail(Error::WriteFailed);
    return true;
}

bool Attiny1604Flasher::receive(std::uint8_t* data, std::size_t length) noexcept
{
    if (!io_.connected()) return fail(Error::Disconnected);
    if (!io_.read(data, length, kReadTimeoutMs)) return fail(Error::ReadTimeout);
    return true;
}

bool Attiny1604Flasher::expectAck() noexcept
{
    std::uint8_t value = 0;
    if (!receive(&value, 1)) return false;
    if (value != kAck) return fail(Error::AckExpected);
    return true;
}

bool Attiny1604Flasher::ldcs(std::uint8_t reg, std::uint8_t& value) noexcept
{
    const std::uint8_t command[] = {kSync, static_cast<std::uint8_t>(0x80 | (reg & 0x0F))};
    return send(command, sizeof(command)) && receive(&value, 1);
}

bool Attiny1604Flasher::stcs(std::uint8_t reg, std::uint8_t value) noexcept
{
    const std::uint8_t command[] = {kSync, static_cast<std::uint8_t>(0xC0 | (reg & 0x0F)), value};
    return send(command, sizeof(command));
}

bool Attiny1604Flasher::sendBreak() noexcept
{
    if (!io_.setBreak(true)) return fail(Error::BreakFailed);
    io_.delayMs(25);
    const bool released = io_.setBreak(false);
    io_.delayMs(1);
    io_.clearRx();
    if (!released) return fail(Error::BreakFailed);
    return true;
}

bool Attiny1604Flasher::initDataLink() noexcept
{
    if (!stcs(3, 0x08) || !stcs(2, 0x80)) return false;
    std::uint8_t status = 0;
    if (!ldcs(0, status)) return false;
    if (status == 0) return fail(Error::LinkInit);
    return true;
}

bool Attiny1604Flasher::stPtr(std::uint16_t address) noexcept
{
    const std::uint8_t command[] = {
        kSync, 0x69, static_cast<std::uint8_t>(address), static_cast<std::uint8_t>(address >> 8)
    };
    return send(command, sizeof(command)) && expectAck();
}

bool Attiny1604Flasher::repeat(std::uint16_t count) noexcept
{
    if (count == 0 || count > 256) return fail(Error::WriteFailed);
    const std::uint8_t command[] = {kSync, 0xA0, static_cast<std::uint8_t>(count - 1)};
    return send(command, sizeof(command));
}

bool Attiny1604Flasher::readData(std::uint16_t address, std::uint8_t* data, std::size_t length) noexcept
{
    if (length == 0 || length > 256) return fail(Error::ReadTimeout);
    if (!stPtr(address)) return false;
    if (length > 1 && !repeat(static_cast<std::uint16_t>(length))) return false;
    const std::uint8_t command[] = {kSync, 0x24};
    return send(command, sizeof(command)) && receive(data, length);
}

bool Attiny1604Flasher::readByte(std::uint16_t address, std::uint8_t& value) noexcept
{
    const std::uint8_t command[] = {
        kSync, 0x04, static_cast<std::uint8_t>(address), static_cast<std::uint8_t>(address >> 8)
    };
    return send(command, sizeof(command)) && receive(&value, 1);
}

bool Attiny1604Flasher::writeByte(std::uint16_t address, std::uint8_t value) noexcept
{
    const std::uint8_t command[] = {
        kSync, 0x44, static_cast<std::uint8_t>(address), static_cast<std::uint8_t>(address >> 8)
    };
    return send(command, sizeof(command)) && expectAck() && send(&value, 1) && expectAck();
}

bool Attiny1604Flasher::reset(bool active) noexcept
{
    return stcs(8, active ? 0x59 : 0x00);
}

bool Attiny1604Flasher::enterProgramMode() noexcept
{
    std::uint8_t status = 0;
    if (!ldcs(11, status)) return false;
    if ((status & 0x08) != 0) return true;

    if (!reset(true)) return false;
    const std::uint8_t key_command[] = {kSync, 0xE0};
    static constexpr std::uint8_t key[] = "NVMProg ";
    if (!send(key_command, sizeof(key_command))) return false;
    for (std::size_t i = 0; i < 8; ++i) {
        const std::uint8_t value = key[7 - i];
        if (!send(&value, 1)) return false;
    }

    bool key_ok = false;
    for (int attempt = 0; attempt < 100 && !key_ok; ++attempt) {
        if (!ldcs(7, status)) return false;
        key_ok = (status & 0x10) != 0;
        if (!key_ok) io_.delayMs(1);
    }
    if (!key_ok) return fail(Error::ProgramMode);
    if (!reset(true) || !reset(false)) return false;

    for (int attempt = 0; attempt < 100; ++attempt) {
        if (!ldcs(11, status)) return false;
        if ((status & 0x01) == 0 && (status & 0x08) != 0) return true;
        io_.delayMs(1);
    }
    return fail(Error::ProgramMode);
}

bool Attiny1604Flasher::start() noexcept
{
    error_ = Error::None;
    started_ = false;
    verify_address_ = 0;

    bool initialized = false;
    for (int attempt = 0; attempt < 2 && !initialized; ++attempt) {
        error_ = Error::None;
        if (!sendBreak()) continue;
        if (attempt == 1 && !sendBreak()) continue;
        initialized = initDataLink();
    }
    if (!initialized) {
        if (error_ == Error::None) error_ = Error::LinkInit;
        return false;
    }

    std::uint8_t sib[32] = {};
    const std::uint8_t sib_command[] = {kSync, 0xE6};
    if (!send(sib_command, sizeof(sib_command)) || !receive(sib, sizeof(sib))) return false;
    if (std::memcmp(sib, "tinyAVR", 7) != 0) return fail(Error::DeviceInfo);
    if (sib[8] != 'P' || sib[9] != ':' || sib[10] != '0') return fail(Error::UnsupportedNvm);
    if (!initDataLink()) return false;
    started_ = true;
    if (!enterProgramMode()) return false;

    std::uint8_t signature[3] = {};
    bool identified = false;
    const std::uint16_t signature_addresses[] = {0x1100, 0x1080};
    for (std::uint16_t address : signature_addresses) {
        if (!readData(address, signature, sizeof(signature))) return false;
        if (signature[0] == 0x1E && signature[1] == 0x94 && signature[2] == 0x25) {
            identified = true;
            break;
        }
    }
    if (!identified) return fail(Error::WrongDevice);
    started_ = true;
    return true;
}

bool Attiny1604Flasher::operationReady() noexcept
{
    if (!started_) return fail(Error::NotStarted);
    error_ = Error::None;
    return true;
}

bool Attiny1604Flasher::waitNvmReady() noexcept
{
    for (int attempt = 0; attempt <= 100; ++attempt) {
        std::uint8_t status = 0;
        if (!readByte(kNvmStatus, status)) return false;
        if ((status & 0x04) != 0) return fail(Error::NvmError);
        if ((status & 0x03) == 0) return true;
        io_.delayMs(1);
    }
    return fail(Error::NvmTimeout);
}

bool Attiny1604Flasher::erasePage(std::uint16_t address) noexcept
{
    if (!waitNvmReady()) return false;
    if (!writeByte(address, 0xFF) || !writeByte(kNvmCtrlA, kNvmErasePage)) return false;
    return waitNvmReady();
}

bool Attiny1604Flasher::eraseAll(ProgressCallback progress, void* context) noexcept
{
    if (!operationReady()) return false;
    for (std::size_t page = 0; page < kPageCount; ++page) {
        if (!erasePage(static_cast<std::uint16_t>(kFlashBase + page * kPageSize))) return false;
        if (progress) progress(context, page + 1, kPageCount);
    }
    return true;
}

bool Attiny1604Flasher::writePage(std::uint16_t address, const std::uint8_t* data) noexcept
{
    if (!waitNvmReady() || !writeByte(kNvmCtrlA, kNvmPageBufferClear) || !waitNvmReady()) return false;
    if (!stPtr(address) || !repeat(kPageSize / 2)) return false;
    if (!stcs(2, 0x88)) return false;
    const std::uint8_t command[] = {kSync, 0x65};
    bool ok = send(command, sizeof(command)) && send(data, kPageSize);
    if (!stcs(2, 0x80)) return false;
    if (!ok || !writeByte(kNvmCtrlA, kNvmWritePage)) return false;
    return waitNvmReady();
}

bool Attiny1604Flasher::writeImage(const intel_hex::Image& image,
                                   ProgressCallback progress, void* context) noexcept
{
    if (!operationReady()) return false;
    for (std::size_t page = 0; page < kPageCount; ++page) {
        const std::uint8_t* data = image.bytes.data() + page * kPageSize;
        bool erased = true;
        for (std::size_t i = 0; i < kPageSize; ++i) {
            if (data[i] != 0xFF) {
                erased = false;
                break;
            }
        }
        if (!erased && !writePage(static_cast<std::uint16_t>(kFlashBase + page * kPageSize), data)) return false;
        if (progress) progress(context, page + 1, kPageCount);
    }
    return true;
}

bool Attiny1604Flasher::verifyImage(const intel_hex::Image& image,
                                    ProgressCallback progress, void* context) noexcept
{
    if (!operationReady()) return false;
    std::uint8_t actual[kPageSize] = {};
    for (std::size_t page = 0; page < kPageCount; ++page) {
        const std::uint16_t address = static_cast<std::uint16_t>(kFlashBase + page * kPageSize);
        if (!readData(address, actual, sizeof(actual))) return false;
        const std::uint8_t* expected = image.bytes.data() + page * kPageSize;
        for (std::size_t i = 0; i < kPageSize; ++i) {
            if (actual[i] != expected[i]) {
                verify_address_ = static_cast<std::uint16_t>(address + i);
                return fail(Error::VerifyMismatch);
            }
        }
        if (progress) progress(context, page + 1, kPageCount);
    }
    return true;
}

bool Attiny1604Flasher::finish() noexcept
{
    if (!started_) return true;
    const bool ok = reset(true) && reset(false) && stcs(3, 0x0C);
    started_ = false;
    return ok;
}

const char* Attiny1604Flasher::errorString() const noexcept
{
    switch (error_) {
    case Error::None: return "OK";
    case Error::NotStarted: return "NOT CONNECTED";
    case Error::Disconnected: return "CH340 DISCONNECTED";
    case Error::WriteFailed: return "UPDI WRITE ERROR";
    case Error::ReadTimeout: return "UPDI READ TIMEOUT";
    case Error::BreakFailed: return "CH340 BREAK ERROR";
    case Error::AckExpected: return "UPDI ACK ERROR";
    case Error::LinkInit: return "UPDI LINK ERROR";
    case Error::DeviceInfo: return "BAD DEVICE INFO";
    case Error::UnsupportedNvm: return "UNSUPPORTED NVM";
    case Error::ProgramMode: return "PROGRAM MODE ERROR";
    case Error::WrongDevice: return "NOT ATTINY1604";
    case Error::NvmTimeout: return "NVM TIMEOUT";
    case Error::NvmError: return "NVM WRITE ERROR";
    case Error::VerifyMismatch: return "VERIFY MISMATCH";
    }
    return "UPDI ERROR";
}
