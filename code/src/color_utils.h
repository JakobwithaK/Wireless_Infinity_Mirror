#ifndef SRC_COLOR_UTILS_H_
#define SRC_COLOR_UTILS_H_


void HSVToRGB(const uint8_t hue, const uint8_t saturation, const uint8_t brightness, struct led_rgb *rgb);
uint8_t perfectRainbowHue(uint8_t ledNum);
#endif /* SRC_COLOR_UTILS_H_ */