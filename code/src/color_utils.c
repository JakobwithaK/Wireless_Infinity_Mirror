#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/logging/log.h>
#include "color_utils.h"
#include "common.h"

LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

//TODO combine into led_strip.c with things in mode.c and pm.c
//TODO put in a configure script or something
#define STRIP_NUM_PIXELS 7

//converts a hue 0-255 into a region (0-5)
//hue 0-255
//saturation 0-255 (255 is fine?) less saturation just makes the color more white/smoother transitions
//maxBrightness 0-255
//in a standard color wheel, red is 0 degrees, green = 120, blue = 240.
// in here we use 0-255 instead of 0-359 to simplify math, so: green = 85, blue = 170

void HSVToRGB(const uint8_t hue, const uint8_t saturation, const uint8_t brightness, struct led_rgb *rgb){
    uint8_t region, remainder, baseLevel, fading, rising;

    region = hue / 43; //convert hue to 0-5
    remainder = (hue - (region * 43)) * 6; 

    baseLevel = (brightness * (255 - saturation)) >> 8; //calculate base color
    fading = (brightness * (255 - ((saturation * remainder) >> 8))) >> 8; //calculate color fading out
    rising = (brightness * (255 - ((saturation * (255 - remainder)) >> 8))) >> 8; //calculate color fading in

    switch (region) {
        case 0: rgb->r = brightness; rgb->g = rising; rgb->b = baseLevel; break; //red -> yellow
        case 1: rgb->r = fading; rgb->g = brightness; rgb->b = baseLevel; break; //yellow -> green
        case 2: rgb->r = baseLevel; rgb->g = brightness; rgb->b = rising; break; //green -> cyan
        case 3: rgb->r = baseLevel; rgb->g = fading; rgb->b = brightness; break; //cyan -> blue
        case 4: rgb->r = rising; rgb->g = baseLevel; rgb->b = brightness; break; //blue -> purple
        default: rgb->r = brightness; rgb->g = baseLevel; rgb->b = fading; break; //purple -> red
    }
}


//converts a 0 -> (STRIP_NUM_PIXELS - 1) number into a hue
//This hue has been tuned to make a desired red, orange, yellow, green, cyan, blue, purple
//specifically tuned for 7 leds, might need to change for different numbers
uint8_t perfectRainbowHue(uint8_t ledNum){
    if(ledNum >= STRIP_NUM_PIXELS){
        LOG_DBG("perfectRainbowHue error number of pixels");
        return 0;
    }
    /*
    //square then divide by 256 to bring out noticeable orange and yellower yellow
    uint8_t hue = (((ledNum * 255) / (STRIP_NUM_PIXELS)) * ((ledNum * 255) / (STRIP_NUM_PIXELS)) >> 8);

    //get rid of gross green
    if (hue > 35){
        hue += 25;
    }
    return hue; */

    //Using a LUT instead since there are only 7
    static const uint8_t rainbowMap[7] = {
        0,   5,   20,  71,  107, 170, 220
    };
    return rainbowMap[ledNum];
}
