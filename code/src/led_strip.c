#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/device.h>
#include <zephyr/logging/log.h>
#include "led_strip.h"
#include "config.h"
#include "common.h"
#include "nvs_storage.h"

LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

static const struct gpio_dt_spec reg3v3 = GPIO_DT_SPEC_GET(DT_ALIAS(ext_vcc), gpios); 

static const struct device *const strip = DEVICE_DT_GET(DT_ALIAS(led_strip));


/**
 * @brief Turn off external 3v3 regulator by setting EN to GND. This turns off WS2812b LEDs
 */
void ledStripOn(void) {
    
    //gpio_pin_configure_dt(&reg3v3, GPIO_INPUT);
    gpio_pin_configure_dt(&reg3v3, GPIO_DISCONNECTED);
}

/**
 * @brief Turn off external 3v3 regulator and I2S
 */
void ledStripOff(void) {
    // Configure as output and set to 0 (GND) 
    gpio_pin_configure_dt(&reg3v3, GPIO_OUTPUT_LOW);
}

/**
 * @brief Initialize external 3v3 Regulator.
 * 
 * @return ERROR or OK
 */
static int initReg3v3(void) {
    if(gpio_is_ready_dt(&reg3v3)){
        return OK;
    } else{
        return ERROR;
    }
}

/**
 * @brief Initialize the LED strip 
 *
 * @return ERROR or OK
 */
int ledStripInit(void)
{
	if (device_is_ready(strip)) {
		LOG_DBG("Found LED strip device %s\n", strip->name);
	} else {
		LOG_DBG("LED strip device %s is not ready\n", strip->name);
		return ERROR;
	}
	if(initReg3v3() == OK){
		LOG_DBG("Found 3v3 regulator GPIO \n");
	}
	else {
		LOG_DBG("3v3 regulator GPIO not ready\n");
		return ERROR;
	}
	
	return OK;
}

///////////////////////////// strip utilities ////////////////////////////
/**
 * @brief Fade all pixels
 *
 * @param fadeVal value from 1-255 to fade by Higher fadeVal means less fade. 200-240 is a usual range
 */
 void fadePixels(uint8_t fadeVal, struct led_rgb *pixels) {
	if(pixels == NULL){
		LOG_DBG("Invalid pixels array\n");
		return;
	}
    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        pixels[i].r = (uint8_t)((pixels[i].r * fadeVal) >> 8);
        pixels[i].g = (uint8_t)((pixels[i].g * fadeVal) >> 8);
        pixels[i].b = (uint8_t)((pixels[i].b * fadeVal) >> 8);
    }
}

/**
 * @brief update led strip with values in the pixels[] array
 */
void updateStrip(struct led_rgb *pixelValues) {
    led_strip_update_rgb(strip, pixelValues, STRIP_NUM_PIXELS);
}

/**
 * @brief converts a hue 0-255 into an rgb value
 *  
 *        in a standard color wheel, red is 0 degrees, green = 120, blue = 240.
 *        in here we use 0-255 instead of 0-359 to simplify math, so: 
 *
 * @param hue 0-255. red = 0 green = 85, blue = 170
 * @param saturation 0-255. (255 is fine?) less saturation just makes the color more white/smoother transitions
 * @param brightness 0-255 brightness of LED
 * @param rgb. Pointer to rgb struct to return RGB values
 */
void HSVToRGB(const uint8_t hue, const uint8_t saturation, uint8_t brightness, struct led_rgb *rgb){
    uint8_t region, remainder, baseLevel, fading, rising;

    region = hue / 43; //convert hue to 0-5
    remainder = (hue - (region * 43)) * 6; 

    if(nvsSettings.enBrighterBright == 0){
        brightness = (brightness >> 2);
    }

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





/**
 * @brief converts a 0 -> (STRIP_NUM_PIXELS - 1) number into a hue
 *  This hue has been tuned to make a desired red, orange, yellow, green, cyan, blue, purple
 *  specifically tuned for 7 leds.
 *
 * @param ledNum number from 0-6
 * @return hue value from 0-255
 */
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
    const uint8_t rainbowMap[7] = { 0,   5,   20,  71,  107, 170, 220};
    return rainbowMap[ledNum];
}