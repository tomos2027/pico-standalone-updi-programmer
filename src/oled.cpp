#include "oled.hpp"

#include <cstring>

#include "pico/stdlib.h"

namespace {
constexpr std::uint8_t kAlphabetDigits[][5] = {
    {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},
    {0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},
    {0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},
    {0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},
    {0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},
    {0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},
    {0x3E,0x41,0x41,0x41,0x3E},{0x7F,0x09,0x09,0x09,0x06},
    {0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},
    {0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},
    {0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},
};

const std::uint8_t* glyph(char character) noexcept
{
    static constexpr std::uint8_t blank[5] = {};
    static constexpr std::uint8_t question[5] = {0x02,0x01,0x51,0x09,0x06};
    static constexpr std::uint8_t dot[5] = {0x00,0x60,0x60,0x00,0x00};
    static constexpr std::uint8_t dash[5] = {0x08,0x08,0x08,0x08,0x08};
    static constexpr std::uint8_t underscore[5] = {0x40,0x40,0x40,0x40,0x40};
    static constexpr std::uint8_t slash[5] = {0x20,0x10,0x08,0x04,0x02};
    static constexpr std::uint8_t colon[5] = {0x00,0x36,0x36,0x00,0x00};
    static constexpr std::uint8_t percent[5] = {0x23,0x13,0x08,0x64,0x62};
    static constexpr std::uint8_t left_paren[5] = {0x00,0x1C,0x22,0x41,0x00};
    static constexpr std::uint8_t right_paren[5] = {0x00,0x41,0x22,0x1C,0x00};
    static constexpr std::uint8_t plus[5] = {0x08,0x08,0x3E,0x08,0x08};
    static constexpr std::uint8_t equal[5] = {0x14,0x14,0x14,0x14,0x14};
    static constexpr std::uint8_t exclamation[5] = {0x00,0x00,0x5F,0x00,0x00};
    static constexpr std::uint8_t greater[5] = {0x00,0x41,0x22,0x14,0x08};
    static constexpr std::uint8_t comma[5] = {0x00,0x50,0x30,0x00,0x00};

    const unsigned char c = static_cast<unsigned char>(character);
    if (c >= 'a' && c <= 'z') character = static_cast<char>(c - 'a' + 'A');
    if (character >= 'A' && character <= 'Z') return kAlphabetDigits[character - 'A'];
    if (character >= '0' && character <= '9') return kAlphabetDigits[26 + character - '0'];
    switch (character) {
    case ' ': return blank; case '.': return dot; case '-': return dash;
    case '_': return underscore; case '/': return slash; case ':': return colon;
    case '%': return percent; case '(': return left_paren; case ')': return right_paren;
    case '+': return plus; case '=': return equal; case '!': return exclamation;
    case '>': return greater; case ',': return comma; default: return question;
    }
}
} // namespace

bool Oled::command(std::uint8_t value) noexcept
{
    const std::uint8_t data[] = {0x00, value};
    return i2c_write_timeout_us(i2c_, address_, data, sizeof(data), false, 100000) == sizeof(data);
}

bool Oled::init(unsigned int sda_gpio, unsigned int scl_gpio) noexcept
{
    i2c_init(i2c_, 100 * 1000);
    gpio_set_function(sda_gpio, GPIO_FUNC_I2C);
    gpio_set_function(scl_gpio, GPIO_FUNC_I2C);
    gpio_pull_up(sda_gpio);
    gpio_pull_up(scl_gpio);
    sleep_ms(100);

    const std::uint8_t preferred_address = address_;
    const std::uint8_t candidates[] = {
        preferred_address, static_cast<std::uint8_t>(preferred_address == 0x3C ? 0x3D : 0x3C)
    };
    bool detected = false;
    for (std::uint8_t candidate : candidates) {
        address_ = candidate;
        if (command(0xAE)) {
            detected = true;
            break;
        }
    }
    if (!detected) {
        address_ = preferred_address;
        return false;
    }

    const std::uint8_t commands[] = {
        0xD5,0x80,0xA8,0x3F,0xD3,0x00,0x40,
        0x8D,0x14,0x20,0x02,0xA1,0xC8,0xDA,0x12,
        0x81,0xCF,0xD9,0xF1,0xDB,0x40,0xA4,0xA6,0xAF,
    };
    for (std::uint8_t value : commands) if (!command(value)) return false;
    clear();
    return show();
}

void Oled::clear() noexcept { std::memset(framebuffer_, 0, sizeof(framebuffer_)); }

void Oled::pixel(std::uint8_t x, std::uint8_t y, bool on) noexcept
{
    if (x >= kWidth || y >= kHeight) return;
    const std::size_t index = x + (y / 8) * kWidth;
    const std::uint8_t mask = static_cast<std::uint8_t>(1u << (y & 7));
    if (on) framebuffer_[index] |= mask;
    else framebuffer_[index] &= static_cast<std::uint8_t>(~mask);
}

void Oled::text(std::uint8_t x, std::uint8_t y, const char* value) noexcept
{
    if (value == nullptr || y >= kHeight) return;
    const std::uint8_t page = y / 8;
    while (*value != '\0' && x + 5 < kWidth) {
        const std::uint8_t* columns = glyph(*value++);
        for (std::uint8_t column = 0; column < 5; ++column)
            framebuffer_[page * kWidth + x + column] = columns[column];
        framebuffer_[page * kWidth + x + 5] = 0;
        x += 6;
    }
}

void Oled::progress(std::uint8_t x, std::uint8_t y, std::uint8_t width,
                    std::uint8_t percent) noexcept
{
    if (width < 3 || x + width > kWidth || y + 6 >= kHeight) return;
    if (percent > 100) percent = 100;
    for (std::uint8_t dx = 0; dx < width; ++dx) {
        pixel(x + dx, y, true); pixel(x + dx, y + 5, true);
    }
    for (std::uint8_t dy = 0; dy < 6; ++dy) {
        pixel(x, y + dy, true); pixel(x + width - 1, y + dy, true);
    }
    const std::uint16_t fill = static_cast<std::uint16_t>(width - 2) * percent / 100;
    for (std::uint16_t dx = 0; dx < fill; ++dx)
        for (std::uint8_t dy = 1; dy < 5; ++dy) pixel(x + 1 + dx, y + dy, true);
}

bool Oled::show() noexcept
{
    for (std::uint8_t page = 0; page < 8; ++page) {
        if (!command(static_cast<std::uint8_t>(0xB0 + page)) || !command(0x00) || !command(0x10)) return false;
        std::uint8_t data[kWidth + 1];
        data[0] = 0x40;
        std::memcpy(data + 1, framebuffer_ + page * kWidth, kWidth);
        if (i2c_write_timeout_us(i2c_, address_, data, sizeof(data), false, 100000) != sizeof(data)) return false;
    }
    return true;
}
