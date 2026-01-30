#ifndef SRC_LED_STRIP_H_
#define SRC_LED_STRIP_H_

#include <zephyr/drivers/led_strip.h>
#include <stdint.h>

/* LED Strip Configuration */



#if DT_NODE_HAS_PROP(DT_ALIAS(led_strip), chain_length)
#define STRIP_NUM_PIXELS	DT_PROP(DT_ALIAS(led_strip), chain_length)
#else
#error Unable to determine length of LED strip
#endif

void ledStripOff(void);
void ledStripOn(void);

int ledStripInit(void);


void fadePixels(uint8_t fadeVal, struct led_rgb *pixels);
void updateStrip(struct led_rgb *pixelValues);

void HSVToRGB(const uint8_t hue, const uint8_t saturation, const uint8_t brightness, struct led_rgb *rgb);
uint8_t perfectRainbowHue(uint8_t ledNum);

#endif /* SRC_LED_STRIP_H_ */
