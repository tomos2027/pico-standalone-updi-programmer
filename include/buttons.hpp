#pragma once

#include <cstdint>

enum class ButtonEvent : std::uint8_t {
    None = 0,
    Previous,
    Next,
    WriteLong,
    Back,
};

class Buttons {
public:
    void init() noexcept;
    ButtonEvent poll() noexcept;
    bool writeHeld() const noexcept { return states_[2].stable; }

private:
    struct State {
        bool stable = false;
        bool sample = false;
        std::uint8_t debounce = 0;
        std::uint16_t held = 0;
        bool long_sent = false;
    };

    State states_[4] = {};
};
