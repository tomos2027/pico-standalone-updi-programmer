#include "ch340_host.hpp"

#include <algorithm>
#include <cstddef>

#include "pico/stdlib.h"

namespace {
Ch340Host* g_host = nullptr;
constexpr std::uint8_t kReqReadReg = 0x95;
constexpr std::uint8_t kReqWriteReg = 0x9A;
constexpr std::uint16_t kBreakLcrReg = 0x1805;
constexpr std::uint8_t kBreakBit = 0x01;
constexpr std::uint8_t kEnableTx = 0x40;
constexpr std::uint32_t kControlTimeoutMs = 1500;

std::uint32_t millis() noexcept
{
    return to_ms_since_boot(get_absolute_time());
}

bool isCh34xVendor(std::uint16_t vid) noexcept
{
    return vid == 0x1A86 || vid == 0x4348 || vid == 0x2184 || vid == 0x9986;
}
}

bool Ch340Host::fail(Error error) noexcept
{
    if (error_ == Error::None) error_ = error;
    return false;
}

bool Ch340Host::init() noexcept
{
    g_host = this;
    tusb_rhport_init_t host_init = {};
    host_init.role = TUSB_ROLE_HOST;
    host_init.speed = TUSB_SPEED_AUTO;
    error_ = Error::None;
    if (!tusb_init(0, &host_init)) return fail(Error::UsbInit);
    return true;
}

void Ch340Host::task() noexcept
{
    tuh_task();
}

void Ch340Host::handleMount(std::uint8_t index) noexcept
{
    tuh_itf_info_t info = {};
    if (!tuh_cdc_itf_get_info(index, &info)) return;
    std::uint16_t vid = 0;
    std::uint16_t pid = 0;
    if (!tuh_vid_pid_get(info.daddr, &vid, &pid) || !isCh34xVendor(vid)) return;
    (void)pid;
    index_ = index;
    device_address_ = info.daddr;
    error_ = Error::None;
}

void Ch340Host::handleUnmount(std::uint8_t index) noexcept
{
    if (index_ == static_cast<int>(index)) {
        index_ = -1;
        device_address_ = 0;
    }
}

bool Ch340Host::connected() const noexcept
{
    return index_ >= 0 && tuh_cdc_mounted(static_cast<std::uint8_t>(index_));
}

bool Ch340Host::waitForDevice(std::uint32_t timeout_ms) noexcept
{
    error_ = Error::None;
    const std::uint32_t start = millis();
    do {
        task();
        if (connected()) return true;
        sleep_ms(1);
    } while (millis() - start < timeout_ms);
    return fail(Error::NotMounted);
}

void Ch340Host::transferComplete(tuh_xfer_t* transfer) noexcept
{
    TransferWait* wait = reinterpret_cast<TransferWait*>(transfer->user_data);
    if (wait != nullptr) {
        wait->result = transfer->result;
        wait->actual_length = transfer->actual_len;
        wait->done = true;
    }
}

bool Ch340Host::waitTransfer(TransferWait& wait, std::uint32_t timeout_ms) noexcept
{
    const std::uint32_t start = millis();
    while (!wait.done) {
        if (!connected()) return fail(Error::Disconnected);
        if (millis() - start >= timeout_ms) return fail(Error::ControlTransfer);
        task();
        sleep_us(100);
    }
    if (wait.result != XFER_RESULT_SUCCESS) return fail(Error::ControlTransfer);
    return true;
}

bool Ch340Host::configure() noexcept
{
    if (!connected()) return fail(Error::NotMounted);
    error_ = Error::None;
    cdc_line_coding_t coding = {};
    coding.bit_rate = 230400;
    coding.stop_bits = CDC_LINE_CODING_STOP_BITS_2;
    coding.parity = CDC_LINE_CODING_PARITY_EVEN;
    coding.data_bits = 8;

    TransferWait wait;
    if (!tuh_cdc_set_line_coding(static_cast<std::uint8_t>(index_), &coding,
                                 transferComplete, reinterpret_cast<std::uintptr_t>(&wait))) {
        return fail(Error::LineCoding);
    }
    if (!waitTransfer(wait, kControlTimeoutMs)) {
        if (error_ == Error::ControlTransfer) error_ = Error::LineCoding;
        return false;
    }
    clearRx();
    return true;
}

bool Ch340Host::control(std::uint8_t direction, std::uint8_t request, std::uint16_t value,
                        std::uint16_t index, std::uint8_t* buffer, std::uint16_t length) noexcept
{
    if (!connected()) return fail(Error::Disconnected);
    tusb_control_request_t setup = {};
    setup.bmRequestType_bit.recipient = TUSB_REQ_RCPT_DEVICE;
    setup.bmRequestType_bit.type = TUSB_REQ_TYPE_VENDOR;
    setup.bmRequestType_bit.direction = direction;
    setup.bRequest = request;
    setup.wValue = tu_htole16(value);
    setup.wIndex = tu_htole16(index);
    setup.wLength = tu_htole16(length);

    TransferWait wait;
    tuh_xfer_t transfer = {};
    transfer.daddr = device_address_;
    transfer.ep_addr = 0;
    transfer.setup = &setup;
    transfer.buffer = buffer;
    transfer.complete_cb = transferComplete;
    transfer.user_data = reinterpret_cast<std::uintptr_t>(&wait);
    if (!tuh_control_xfer(&transfer)) return fail(Error::ControlTransfer);
    if (!waitTransfer(wait, kControlTimeoutMs)) return false;
    if (length != 0 && wait.actual_length != length) return fail(Error::ControlTransfer);
    return true;
}

bool Ch340Host::setBreak(bool active) noexcept
{
    std::uint8_t registers[2] = {};
    if (!control(TUSB_DIR_IN, kReqReadReg, kBreakLcrReg, 0, registers, sizeof(registers))) {
        return fail(Error::ControlTransfer);
    }
    if (active) {
        registers[0] &= static_cast<std::uint8_t>(~kBreakBit);
        registers[1] &= static_cast<std::uint8_t>(~kEnableTx);
    } else {
        registers[0] |= kBreakBit;
        registers[1] |= kEnableTx;
    }
    const std::uint16_t contents = static_cast<std::uint16_t>(registers[0]) |
                                   static_cast<std::uint16_t>(registers[1]) << 8;
    if (!control(TUSB_DIR_OUT, kReqWriteReg, kBreakLcrReg, contents, nullptr, 0)) {
        return fail(Error::ControlTransfer);
    }
    return true;
}

bool Ch340Host::write(const std::uint8_t* data, std::size_t length) noexcept
{
    if (!connected()) return fail(Error::Disconnected);
    const std::uint32_t start = millis();
    std::size_t offset = 0;
    while (offset < length) {
        const std::uint32_t count = tuh_cdc_write(static_cast<std::uint8_t>(index_),
                                                  data + offset, length - offset);
        offset += count;
        if (count == 0) {
            if (millis() - start >= kControlTimeoutMs) return fail(Error::WriteTimeout);
            task();
            sleep_us(100);
        }
    }
    (void)tuh_cdc_write_flush(static_cast<std::uint8_t>(index_));

    std::uint8_t echo[32];
    std::size_t remaining = length;
    while (remaining > 0) {
        const std::size_t chunk = std::min(remaining, sizeof(echo));
        if (!read(echo, chunk, kControlTimeoutMs)) {
            if (error_ == Error::ReadTimeout) error_ = Error::WriteTimeout;
            return false;
        }
        remaining -= chunk;
    }
    return true;
}

bool Ch340Host::read(std::uint8_t* data, std::size_t length, std::uint32_t timeout_ms) noexcept
{
    if (!connected()) return fail(Error::Disconnected);
    const std::uint32_t start = millis();
    std::size_t offset = 0;
    while (offset < length) {
        const std::uint32_t count = tuh_cdc_read(static_cast<std::uint8_t>(index_),
                                                 data + offset, length - offset);
        offset += count;
        if (count == 0) {
            if (!connected()) return fail(Error::Disconnected);
            if (millis() - start >= timeout_ms) return fail(Error::ReadTimeout);
            task();
            sleep_us(100);
        }
    }
    return true;
}

void Ch340Host::clearRx() noexcept
{
    if (index_ >= 0) (void)tuh_cdc_read_clear(static_cast<std::uint8_t>(index_));
}

void Ch340Host::delayMs(std::uint32_t milliseconds) noexcept
{
    const std::uint32_t start = millis();
    while (millis() - start < milliseconds) {
        task();
        sleep_ms(1);
    }
}

const char* Ch340Host::errorString() const noexcept
{
    switch (error_) {
    case Error::None: return "OK";
    case Error::UsbInit: return "USB HOST INIT ERROR";
    case Error::NotMounted: return "CH340 NOT FOUND";
    case Error::ControlTransfer: return "CH340 CONTROL ERROR";
    case Error::LineCoding: return "CH340 8E2 ERROR";
    case Error::WriteTimeout: return "CH340 ECHO TIMEOUT";
    case Error::ReadTimeout: return "CH340 READ TIMEOUT";
    case Error::Disconnected: return "CH340 DISCONNECTED";
    }
    return "CH340 ERROR";
}

extern "C" void tuh_cdc_mount_cb(std::uint8_t index)
{
    if (g_host != nullptr) g_host->handleMount(index);
}

extern "C" void tuh_cdc_umount_cb(std::uint8_t index)
{
    if (g_host != nullptr) g_host->handleUnmount(index);
}

extern "C" void tuh_cdc_rx_cb(std::uint8_t index)
{
    (void)index;
}

extern "C" void tuh_cdc_tx_complete_cb(std::uint8_t index)
{
    (void)index;
}
