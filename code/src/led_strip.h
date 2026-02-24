
/*
    led_strip.h
    Functions to control the LED strip and its pixels
*/

#ifndef SRC_LED_STRIP_H_
#define SRC_LED_STRIP_H_

#include <zephyr/drivers/led_strip.h>
#include <stdint.h>


#if DT_NODE_HAS_PROP(DT_ALIAS(led_strip), chain_length)
#define STRIP_NUM_PIXELS	DT_PROP(DT_ALIAS(led_strip), chain_length)
#else
#error Unable to determine length of LED strip
#endif

int ledStripInit(void);
void ledStripOff(void);
void ledStripOn(void);

void fadePixels(uint8_t fadeVal, struct led_rgb *pixels);
void HSVToRGB(const uint8_t hue, const uint8_t saturation, const uint8_t brightness, struct led_rgb *rgb);
uint8_t perfectRainbowHue(uint8_t ledNum);

void updateStrip(struct led_rgb *pixelValues);

#endif /* SRC_LED_STRIP_H_ */
