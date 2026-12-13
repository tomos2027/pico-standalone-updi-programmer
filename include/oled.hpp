#pragma once

#include <cstdint>

#include "hardware/i2c.h"

class Oled {
public:
    static constexpr std::uint8_t kWidth = 128;
    static constexpr std::uint8_t kHeight = 64;

    explicit Oled(i2c_inst_t* i2c = i2c0, std::uint8_t address = 0x3C) noexcept
        : i2c_(i2c), address_(address) {}

    bool init(unsigned int sda_gpio = 4, unsigned int scl_gpio = 5) noexcept;
    std::uint8_t address() const noexcept { return address_; }
    void clear() noexcept;
    bool show() noexcept;
    void text(std::uint8_t x, std::uint8_t y, const char* text) noexcept;
    void progress(std::uint8_t x, std::uint8_t y, std::uint8_t width,
                  std::uint8_t percent) noexcept;

private:
    bool command(std::uint8_t value) noexcept;
    void pixel(std::uint8_t x, std::uint8_t y, bool on) noexcept;

    i2c_inst_t* i2c_;
    std::uint8_t address_;
    std::uint8_t framebuffer_[kWidth * kHeight / 8] = {};
};
