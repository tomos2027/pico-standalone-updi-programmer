#include <cstdio>
#include <cstring>

#include "pico/stdlib.h"

#include "attiny1604_flasher.hpp"
#include "buttons.hpp"
#include "ch340_host.hpp"
#include "oled.hpp"
#include "storage.hpp"

namespace {
Oled oled(i2c0);
Buttons buttons;
Storage storage;
Ch340Host usb;
Attiny1604Flasher flasher(usb);
intel_hex::Image image;
bool display_ok = false;
bool usb_ok = false;

void setLed(bool on) noexcept
{
    gpio_put(PICO_DEFAULT_LED_PIN, on);
}

void delayUsb(std::uint32_t milliseconds) noexcept
{
    const std::uint32_t start = to_ms_since_boot(get_absolute_time());
    while (to_ms_since_boot(get_absolute_time()) - start < milliseconds) {
        usb.task();
        sleep_ms(1);
    }
}

void showStage(const char* stage, std::uint8_t percent) noexcept
{
    if (!display_ok) return;
    char line[22];
    std::snprintf(line, sizeof(line), "%3u%%", static_cast<unsigned>(percent));
    oled.clear();
    oled.text(0, 0, stage);
    oled.text(0, 16, line);
    if (percent < 100) oled.text(0, 32, "DO NOT POWER OFF");
    oled.progress(0, 56, 128, percent);
    (void)oled.show();
}

void progressThunk(void* context, std::uint32_t done, std::uint32_t total) noexcept
{
    if (total == 0 || (done % 8 != 0 && done != total)) return;
    showStage(static_cast<const char*>(context), static_cast<std::uint8_t>(done * 100 / total));
}

void showError(const char* stage, const char* detail) noexcept
{
    setLed(false);
    if (display_ok) {
        oled.clear();
        oled.text(0, 0, "ERROR");
        oled.text(0, 16, stage);
        oled.text(0, 32, detail);
        oled.text(0, 48, "CHECK USB/TARGET");
        oled.text(0, 56, "BACK TO CONTINUE");
        (void)oled.show();
    }
}

void showFile(std::size_t selected) noexcept
{
    if (!display_ok) return;
    const FileEntry* file = storage.file(selected);
    if (file == nullptr) return;
    char line[48];
    oled.clear();
    oled.text(0, 0, "SELECT HEX");
    std::snprintf(line, sizeof(line), "%02u/%02u %5uB",
                  static_cast<unsigned>(selected + 1),
                  static_cast<unsigned>(storage.fileCount()),
                  static_cast<unsigned>(file->size));
    oled.text(0, 8, line);
    for (std::size_t row = 0; row < 3; ++row) {
        const std::size_t offset = row * 21;
        if (file->name[offset] == '\0') break;
        std::snprintf(line, sizeof(line), "%.21s", file->name + offset);
        oled.text(0, 16 + row * 8, line);
    }
    oled.text(0, 40, usb.connected() ? "CH340 READY" : "NO CH340");
    oled.text(0, 48, "PREV/NEXT BACK");
    oled.text(0, 56, buttons.writeHeld() ? "KEEP HOLDING WRITE" : "HOLD WRITE 1.5S");
    (void)oled.show();
}

void waitResult() noexcept
{
    for (int elapsed = 0; elapsed < 400; ++elapsed) {
        if (buttons.poll() == ButtonEvent::Back) break;
        delayUsb(10);
    }
}

void finishWithError(const char* stage, const char* detail) noexcept
{
    (void)flasher.finish();
    showError(stage, detail);
}

void programSelected(std::size_t selected) noexcept
{
    showStage("CHECK HEX", 0);
    const intel_hex::Error hex_error = storage.loadHex(selected, image);
    if (hex_error != intel_hex::Error::Ok) {
        showError("INVALID HEX", intel_hex::toString(hex_error));
        return;
    }

    showStage("CHECK CH340", 0);
    if (!usb_ok) {
        showError("USB HOST", usb.errorString());
        return;
    }
    usb.task();
    if (!usb.connected()) {
        showError("CH340", "CH340 NOT FOUND");
        return;
    }
    if (!usb.configure()) {
        showError("CH340", usb.errorString());
        return;
    }

    setLed(true);
    showStage("CONNECT TARGET", 0);
    if (!flasher.start()) {
        finishWithError("UPDI CONNECT", flasher.errorString());
        return;
    }

    showStage("ERASE", 0);
    if (!flasher.eraseAll(progressThunk, const_cast<char*>("ERASE"))) {
        finishWithError("ERASE", flasher.errorString());
        return;
    }

    showStage("WRITE", 0);
    if (!flasher.writeImage(image, progressThunk, const_cast<char*>("WRITE"))) {
        finishWithError("WRITE", flasher.errorString());
        return;
    }

    showStage("VERIFY", 0);
    if (!flasher.verifyImage(image, progressThunk, const_cast<char*>("VERIFY"))) {
        char detail[24];
        if (flasher.error() == Attiny1604Flasher::Error::VerifyMismatch) {
            std::snprintf(detail, sizeof(detail), "ADDR 0x%04X", flasher.verifyAddress());
            finishWithError("VERIFY FAILED", detail);
        } else {
            finishWithError("VERIFY", flasher.errorString());
        }
        return;
    }

    if (!flasher.finish()) {
        showError("TARGET RESET", flasher.errorString());
        return;
    }
    storage.unmount();

    setLed(false);
    if (display_ok) {
        oled.clear();
        oled.text(0, 0, "PASS");
        oled.text(0, 16, "WRITE + VERIFY OK");
        oled.text(0, 32, "TARGET RUNNING");
        oled.text(0, 48, "PC NOT REQUIRED");
        oled.text(0, 56, "BACK TO CONTINUE");
        (void)oled.show();
    }
    setLed(true);
    delayUsb(500);
    setLed(false);
}
} // namespace

int main()
{
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
    setLed(false);
    buttons.init();
    display_ok = oled.init(4, 5);
    if (!display_ok) {
        for (;;) {
            setLed(true);
            sleep_ms(100);
            setLed(false);
            sleep_ms(100);
        }
    }

    char boot_line[22];
    std::snprintf(boot_line, sizeof(boot_line), "OLED OK I2C 0X%02X", oled.address());
    oled.clear();
    oled.text(0, 0, "PICO UPDI WRITER");
    oled.text(0, 16, boot_line);
    oled.text(0, 32, "STARTING USB HOST");
    (void)oled.show();
    sleep_ms(500);

    usb_ok = usb.init();
    if (!usb_ok) {
        showError("USB HOST", usb.errorString());
        waitResult();
    }

    for (;;) {
        if (display_ok) {
            oled.clear();
            oled.text(0, 0, "PICO UPDI WRITER");
            oled.text(0, 16, "INSERT MICROSD");
            oled.text(0, 32, "ATTINY1604 HEX");
            oled.text(0, 48, "BACK TO RESCAN");
            (void)oled.show();
        }
        while (!storage.mount() || !storage.scan()) {
            usb.task();
            if (buttons.poll() == ButtonEvent::Back) {
                storage.unmount();
                delayUsb(200);
            }
            delayUsb(100);
        }

        if (storage.fileCount() == 0) {
            if (display_ok) {
                oled.clear();
                oled.text(0, 0, "NO HEX FILES");
                oled.text(0, 16, "ROOT OR ATTINY DIR");
                oled.text(0, 32, "FAT32 MAX 32 FILES");
                oled.text(0, 48, "BACK TO RESCAN");
                (void)oled.show();
            }
            delayUsb(1000);
            storage.unmount();
            continue;
        }

        std::size_t selected = 0;
        bool shown_usb = usb.connected();
        bool shown_write = buttons.writeHeld();
        showFile(selected);
        for (;;) {
            const ButtonEvent event = buttons.poll();
            if (event == ButtonEvent::Next && selected + 1 < storage.fileCount()) {
                showFile(++selected);
            } else if (event == ButtonEvent::Previous && selected > 0) {
                showFile(--selected);
            } else if (event == ButtonEvent::WriteLong) {
                programSelected(selected);
                waitResult();
                break;
            } else if (event == ButtonEvent::Back) {
                break;
            }

            const bool current_usb = usb.connected();
            const bool current_write = buttons.writeHeld();
            if (current_usb != shown_usb || current_write != shown_write) {
                shown_usb = current_usb;
                shown_write = current_write;
                showFile(selected);
            }
            delayUsb(10);
        }
        storage.unmount();
        delayUsb(300);
    }
}
