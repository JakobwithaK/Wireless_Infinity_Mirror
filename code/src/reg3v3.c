#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include "reg3v3.h"

static const struct gpio_dt_spec reg3v3 = GPIO_DT_SPEC_GET(DT_ALIAS(ext_vcc), gpios);

/**
 * @brief Turn off external 3v3 regulator by setting EN to GND. This turns off WS2812b LEDs
 */
void reg3v3Off(void) {
    // Configure as output and set to 0 (GND) 
    gpio_pin_configure_dt(&reg3v3, GPIO_OUTPUT_LOW);
}

/**
 * @brief Turn on external 3v3 regulator by setting EN to High Impedance Input. This enables WS2812b LEDs
 * also disconnected gpio driver to save power
 */
void reg3v3On(void) {
    // DISCONNECTED input is the lowest power state for nRF52
    gpio_pin_configure_dt(&reg3v3, GPIO_DISCONNECTED);
}

/**
 * @brief Initialize external 3v3 Regulator.
 * 
 * @return 1 upon success, 0 on failure
 */
int initReg3v3(void) {
    return gpio_is_ready_dt(&reg3v3);
}
