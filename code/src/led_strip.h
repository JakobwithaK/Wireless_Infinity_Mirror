#ifndef SRC_LED_STRIP_H_
#define SRC_LED_STRIP_H_

#include <zephyr/drivers/led_strip.h>
#include <stdint.h>

/* LED Strip Configuration */
#define MAX_BRIGHT 50  /* 1 - 255 */
#define DEFAULT_SPEED 30  /* ms between frames, ~33fps */

/* Number of pixels in the LED strip (from devicetree) */
#define STRIP_NUM_PIXELS 12

/**
 * @brief Initialize the LED strip device
 *
 * @return 0 on success, -1 on failure
 */
int ledStripInit(void);

/**
 * @brief Update LED strip with pixel values
 */
void updateStrip(void);

/**
 * @brief Fade all pixels by a factor
 *
 * @param fadeVal Value from 1-255. Higher fadeVal means less fade. 
 *                200-240 is a typical range for trailing effects.
 */
void fadePixels(uint8_t fadeVal);

/**
 * @brief Get pointer to pixel array
 *
 * @return Pointer to the pixels array
 */
struct led_rgb* getPixels(void);

#endif /* SRC_LED_STRIP_H_ */
