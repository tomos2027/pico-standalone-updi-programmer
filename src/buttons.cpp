#include "buttons.hpp"

#include <cstddef>

#include "pico/stdlib.h"

namespace {
constexpr unsigned int kGpios[] = {26, 27, 28, 9};
constexpr std::uint8_t kDebouncePolls = 3;
constexpr std::uint16_t kLongPressPolls = 150;
}

void Buttons::init() noexcept
{
    for (unsigned int gpio : kGpios) {
        gpio_init(gpio);
        gpio_set_dir(gpio, GPIO_IN);
        gpio_pull_up(gpio);
    }
}

ButtonEvent Buttons::poll() noexcept
{
    ButtonEvent event = ButtonEvent::None;
    for (std::size_t i = 0; i < 4; ++i) {
        State& state = states_[i];
        const bool pressed = gpio_get(kGpios[i]) == 0;
        if (pressed != state.sample) {
            state.sample = pressed;
            state.debounce = 0;
        } else if (state.stable != pressed) {
            if (++state.debounce >= kDebouncePolls) {
                state.stable = pressed;
                state.debounce = 0;
                state.held = 0;
                state.long_sent = false;
                if (pressed && i == 0) event = ButtonEvent::Previous;
                if (pressed && i == 1) event = ButtonEvent::Next;
                if (pressed && i == 3) event = ButtonEvent::Back;
            }
        }

        if (i == 2) {
            if (state.stable) {
                if (state.held < kLongPressPolls) ++state.held;
                if (state.held >= kLongPressPolls && !state.long_sent) {
                    state.long_sent = true;
                    event = ButtonEvent::WriteLong;
                }
            } else {
                state.held = 0;
                state.long_sent = false;
            }
        }
    }
    return event;
}
