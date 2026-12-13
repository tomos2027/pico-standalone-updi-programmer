#pragma once

#include <cstdint>

#include "attiny1604_flasher.hpp"
#include "tusb.h"

class Ch340Host final : public UpdiIo {
public:
    enum class Error : std::uint8_t {
        None = 0,
        UsbInit,
        NotMounted,
        ControlTransfer,
        LineCoding,
        WriteTimeout,
        ReadTimeout,
        Disconnected,
    };

    Ch340Host() noexcept = default;

    bool init() noexcept;
    void task() noexcept;
    bool waitForDevice(std::uint32_t timeout_ms) noexcept;
    bool configure() noexcept;

    bool connected() const noexcept override;
    bool write(const std::uint8_t* data, std::size_t length) noexcept override;
    bool read(std::uint8_t* data, std::size_t length, std::uint32_t timeout_ms) noexcept override;
    bool setBreak(bool active) noexcept override;
    void clearRx() noexcept override;
    void delayMs(std::uint32_t milliseconds) noexcept override;

    void handleMount(std::uint8_t index) noexcept;
    void handleUnmount(std::uint8_t index) noexcept;
    Error error() const noexcept { return error_; }
    const char* errorString() const noexcept;

private:
    struct TransferWait {
        volatile bool done = false;
        xfer_result_t result = XFER_RESULT_INVALID;
        std::uint32_t actual_length = 0;
    };

    static void transferComplete(tuh_xfer_t* transfer) noexcept;
    bool waitTransfer(TransferWait& wait, std::uint32_t timeout_ms) noexcept;
    bool control(std::uint8_t direction, std::uint8_t request, std::uint16_t value,
                 std::uint16_t index, std::uint8_t* buffer, std::uint16_t length) noexcept;
    bool fail(Error error) noexcept;

    int index_ = -1;
    std::uint8_t device_address_ = 0;
    Error error_ = Error::None;
};
