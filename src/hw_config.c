#include "hw_config.h"

static spi_t spi = {
    .hw_inst = spi1,
    .sck_gpio = 10,
    .mosi_gpio = 11,
    .miso_gpio = 8,
    .baud_rate = 125 * 1000 * 1000 / 10,
};

static sd_spi_if_t spi_if = {
    .spi = &spi,
    .ss_gpio = 6,
};

static sd_card_t sd_card = {
    .type = SD_IF_SPI,
    .spi_if_p = &spi_if,
    .use_card_detect = true,
    .card_detect_gpio = 7,
    .card_detected_true = 0,
    .card_detect_use_pull = true,
    .card_detect_pull_hi = true,
};

size_t sd_get_num()
{
    return 1;
}

sd_card_t* sd_get_by_num(size_t num)
{
    return num == 0 ? &sd_card : NULL;
}
