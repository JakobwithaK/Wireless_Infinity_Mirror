#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/device.h>
#include <zephyr/logging/log.h>
#include "led_strip.h"
#include "config.h"
#include "common.h"

LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

/* LED Strip Configuration */
#define STRIP_NODE DT_ALIAS(led_strip)

static const struct device *const strip = DEVICE_DT_GET(STRIP_NODE);
static struct led_rgb pixels[STRIP_NUM_PIXELS] = {0};

/**
 * @brief Fade all pixels
 *
 * @param fadeVal value from 1-255 to fade by. Higher fadeVal means less fade. 
 *                200-240 is a usual range for trailing effects.
 */
void fadePixels(uint8_t fadeVal)
{
	for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
		pixels[i].r = (uint8_t)((pixels[i].r * fadeVal) >> 8);
		pixels[i].g = (uint8_t)((pixels[i].g * fadeVal) >> 8);
		pixels[i].b = (uint8_t)((pixels[i].b * fadeVal) >> 8);
	}
}

/**
 * @brief Update LED strip with values in the pixels[] array
 */
void updateStrip(void)
{
	led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
}

/**
 * @brief Initialize the LED strip device
 *
 * @return 0 on success, -1 on failure
 */
int ledStripInit(void)
{
	if (device_is_ready(strip)) {
		LOG_DBG("Found LED strip device %s\n", strip->name);
		return 0;
	} else {
		LOG_DBG("LED strip device %s is not ready\n", strip->name);
		return -1;
	}
}

/**
 * @brief Get pointer to pixel array
 *
 * @return Pointer to the pixels array
 */
struct led_rgb* getPixels(void)
{
	return pixels;
}
