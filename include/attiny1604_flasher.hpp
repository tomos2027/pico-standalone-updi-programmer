#pragma once

#include <cstddef>
#include <cstdint>

#include "intel_hex.hpp"

class UpdiIo {
public:
    virtual ~UpdiIo() = default;
    virtual bool connected() const noexcept = 0;
    virtual bool write(const std::uint8_t* data, std::size_t length) noexcept = 0;
    virtual bool read(std::uint8_t* data, std::size_t length, std::uint32_t timeout_ms) noexcept = 0;
    virtual bool setBreak(bool active) noexcept = 0;
    virtual void clearRx() noexcept = 0;
    virtual void delayMs(std::uint32_t milliseconds) noexcept = 0;
};

class Attiny1604Flasher {
public:
    static constexpr std::uint16_t kFlashBase = 0x8000;
    static constexpr std::size_t kPageSize = 64;
    static constexpr std::size_t kPageCount = intel_hex::kFlashSize / kPageSize;

    enum class Error : std::uint8_t {
        None = 0,
        NotStarted,
        Disconnected,
        WriteFailed,
        ReadTimeout,
        BreakFailed,
        AckExpected,
        LinkInit,
        DeviceInfo,
        UnsupportedNvm,
        ProgramMode,
        WrongDevice,
        NvmTimeout,
        NvmError,
        VerifyMismatch,
    };

    using ProgressCallback = void (*)(void* context, std::uint32_t done, std::uint32_t total);

    explicit Attiny1604Flasher(UpdiIo& io) noexcept : io_(io) {}

    bool start() noexcept;
    bool eraseAll(ProgressCallback progress = nullptr, void* context = nullptr) noexcept;
    bool writeImage(const intel_hex::Image& image,
                    ProgressCallback progress = nullptr, void* context = nullptr) noexcept;
    bool verifyImage(const intel_hex::Image& image,
                     ProgressCallback progress = nullptr, void* context = nullptr) noexcept;
    bool finish() noexcept;

    Error error() const noexcept { return error_; }
    const char* errorString() const noexcept;
    std::uint16_t verifyAddress() const noexcept { return verify_address_; }

private:
    bool fail(Error error) noexcept;
    bool send(const std::uint8_t* data, std::size_t length) noexcept;
    bool receive(std::uint8_t* data, std::size_t length) noexcept;
    bool expectAck() noexcept;
    bool ldcs(std::uint8_t reg, std::uint8_t& value) noexcept;
    bool stcs(std::uint8_t reg, std::uint8_t value) noexcept;
    bool sendBreak() noexcept;
    bool initDataLink() noexcept;
    bool stPtr(std::uint16_t address) noexcept;
    bool repeat(std::uint16_t count) noexcept;
    bool readData(std::uint16_t address, std::uint8_t* data, std::size_t length) noexcept;
    bool readByte(std::uint16_t address, std::uint8_t& value) noexcept;
    bool writeByte(std::uint16_t address, std::uint8_t value) noexcept;
    bool reset(bool active) noexcept;
    bool enterProgramMode() noexcept;
    bool waitNvmReady() noexcept;
    bool erasePage(std::uint16_t address) noexcept;
    bool writePage(std::uint16_t address, const std::uint8_t* data) noexcept;
    bool operationReady() noexcept;

    UpdiIo& io_;
    Error error_ = Error::None;
    bool started_ = false;
    std::uint16_t verify_address_ = 0;
};
