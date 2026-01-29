/*
    modes.c
    This file controls the LED strip with several mode options. 
*/

#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/device.h>
#include <zephyr/audio/codec.h>
#include <zephyr/drivers/i2s.h>
#include "modes.h"
#include "color_utils.h"
#include "config.h"
#include "common.h"

#include <zephyr/random/random.h>
#include <math.h>
#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

/* ==================== LED Strip Configuration ==================== */
#define STRIP_NODE		DT_ALIAS(led_strip)
#define MAX_BRIGHT 50 //1 - 255
#define DEFAULT_SPEED 30 //ms between frames 30ms ~= 33fps

#if DT_NODE_HAS_PROP(DT_ALIAS(led_strip), chain_length)
#define STRIP_NUM_PIXELS	DT_PROP(DT_ALIAS(led_strip), chain_length)
#else
#error Unable to determine length of LED strip
#endif

static const struct device *const strip = DEVICE_DT_GET(STRIP_NODE);
static struct led_rgb pixels[STRIP_NUM_PIXELS];



/* ==================== Thread Configuration ==================== */
#define STACKSIZE 1024  /* RAM in bytes reserved for thread stack */
#define PRIORITY 7
K_SEM_DEFINE(strip_ready_sem, 0, 1);


/* ==================== Global State ==================== */
struct AnimationState animationState = {0};

/**
 * @brief Fade all pixels
 *
 * @param fadeVal value from 1-255 to fade by Higher fadeVal means less fade. 200-240 is a usual range
 */
static inline void fadePixels(uint8_t fadeVal) {
    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        pixels[i].r = (uint8_t)((pixels[i].r * fadeVal) >> 8);
        pixels[i].g = (uint8_t)((pixels[i].g * fadeVal) >> 8);
        pixels[i].b = (uint8_t)((pixels[i].b * fadeVal) >> 8);
    }
}

/**
 * @brief update led strip with values in the pixels[] array
 */
static inline void updateStrip(struct led_rgb *pixelValues) {
    led_strip_update_rgb(strip, pixelValues, STRIP_NUM_PIXELS);
}


/**
 * @brief All LEDs fade smoothly through the rainbow color spectrum
 *
 * @param state pointer to struct containing static variables
 */
static void modeRainbowFade(struct RainbowFade *state) {
    const uint8_t step = 1;

    if (state->frameCount % state->moveInterval == 0) {
    // Set all pixels to current hue
        for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
            HSVToRGB(state->hue, 255, MAX_BRIGHT, &pixels[i]);
        }

        updateStrip(pixels);
        state->hue += step; //automatically resets after 255 (max hue value)
    }
    state->frameCount++;

}

/**
 * @brief comet that moves around the strip with a fading trail
 *
 * @param mainColor The RGB color for the comet
 * @param state pointer to struct containing static variables
 */
void modeSmoothComet(struct led_rgb mainColor, struct SmoothComet *state) {

    // Fade all pixels to create trailing effect
    fadePixels(state->fadeVal);

    // Comet only moves when interval is met
    if (state->frameCount % state->moveInterval == 0) {
        state->head = (state->head + 1) % STRIP_NUM_PIXELS;
        pixels[state->head] = mainColor;
    }

    updateStrip(pixels);
    state->frameCount++;
}

/**
 * @brief Comet with rainbow-colored trail that fades as it moves around the strip
 *
 * @param state pointer to struct containing static variables
 */
static void modeRainbowComet(struct RainbowComet *state) {
    uint8_t brightness;
    uint8_t hue;
    int index;

    //set colors
    for(int i = 0; i < STRIP_NUM_PIXELS; i++){
        index = (state->head - i + STRIP_NUM_PIXELS) % STRIP_NUM_PIXELS;
        hue = perfectRainbowHue(i);
        brightness = MAX_BRIGHT >> ((i * 3) >> 2);
        HSVToRGB(hue, 255, brightness, &pixels[index]);
    }

    // Move comet head
    if (state->frameCount % state->moveInterval == 0) {
        state->head = (state->head + 1) % STRIP_NUM_PIXELS;
    }

    updateStrip(pixels);
    state->frameCount++;
}

/**
 * @brief Rainbow pattern with random twinkling/sparkling effect on each LED
 *
 * @param state pointer to struct containing static variables
 */
void modeRainbowSparkle(struct RainbowSparkle *state) {
    
    const uint8_t baseBrightness = MAX_BRIGHT - 20;
    const uint8_t midBrightness = MAX_BRIGHT - 10;
    
    uint8_t hue;
    uint8_t brightness;
    uint8_t randPercent;

    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        hue = perfectRainbowHue(i);
        brightness = baseBrightness;

        // Apply random brightness variation
        if (state->frameCount % state->moveInterval == 0) {
            randPercent = sys_rand32_get() % 100;

            if (randPercent > 95) {
                brightness = MAX_BRIGHT;  // Bright sparkle
            } else if (randPercent > 80) {
                brightness = midBrightness;  // Mid-level twinkle
            }
        }
        // set pixel
        HSVToRGB(hue, 255, brightness, &pixels[i]);
    }

    updateStrip(pixels);
    state->frameCount++;
}

/**
 * @brief Comet that changes to a random color each time it completes a loop
 *
 * @param state pointer to struct containing static variables
 */
void modeSmoothColorComet(struct SmoothColorComet *state) {
    

    // Fade all pixels to create trailing effect
    fadePixels(state->fadeVal);

    // Comet only moves when interval is met
    if (state->frameCount % state->moveInterval == 0) {
        state->head = (state->head + 1) % STRIP_NUM_PIXELS;
        
        // Generate new color when comet completes a full loop
        if (state->head == 0) {
            uint8_t hue = sys_rand32_get() % 256;
            HSVToRGB(hue, 255, MAX_BRIGHT, &state->currColor);
        }
        // Re-apply full brightness to the new state->head position
        pixels[state->head] = state->currColor;
    }

    updateStrip(pixels);
    state->frameCount++;
}

/**
 * @brief Alternating pattern of lit and dim LEDs that spins around the strip
 *
 * @param mainColor   The RGB color to apply to the lit LEDs.
 * @param state pointer to struct containing static variables
 */
void modeSpinningMarquee(struct led_rgb mainColor, struct SpinningMarquee *state) {
    const uint8_t dimLevel = 2;  

    // 2. Draw the pattern
    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        int offset = (i + state->head) % STRIP_NUM_PIXELS;
        
        if (STRIP_NUM_PIXELS % 2 == 0) {
            // Even number of pixels: simple alternating pattern
            if (offset % 2 == 0) {
                pixels[i] = mainColor;
            } else {
                pixels[i].r = dimLevel;
                pixels[i].g = dimLevel;
                pixels[i].b = dimLevel;
            }
        } else {
            // Odd number of pixels: create gap of 2 at the end for proper rotation
            if (offset >= STRIP_NUM_PIXELS - 2) {
                pixels[i].r = dimLevel;
                pixels[i].g = dimLevel;
                pixels[i].b = dimLevel;
            } else if (offset % 2 == 0) {
                pixels[i] = mainColor;
            } else {
                pixels[i].r = dimLevel;
                pixels[i].g = dimLevel;
                pixels[i].b = dimLevel;
            }
        }
    }
        
    if (state->frameCount % state->moveInterval == 0) {
        state->head = (state->head + 1) % STRIP_NUM_PIXELS;
    }

    updateStrip(pixels);
    state->frameCount++;
}

//TODO add rainbow setting


/**
 * @brief Random led gets selected to light up and fade
 *
 * @param mainColor   The RGB color to apply to the randomly chosen LED.
 * @param state pointer to struct containing static variables
 */
void modeBugRandom(struct led_rgb mainColor, struct BugRandom *state) {        
    

    

    // Fade all pixels to give trails/effects
    fadePixels(state->fadeVal);

    // On interval, pick a random LED to "bug"
    if (state->frameCount % state->moveInterval == 0) {
        uint8_t led = sys_rand32_get() % STRIP_NUM_PIXELS;
        pixels[led] = mainColor;
    }

    updateStrip(pixels);
    state->frameCount++;
}


//TODO add direction swapper and double speed changer. maybe just direction swapper
/**
 * @brief Two comets of different colors moving at different speeds. Colors mix 
 * 
 * @param mainColor RGB color for the first comet
 * @param secondaryColor RGB color for the second comet 
 * @param state pointer to struct containing static variables
 */
void modeColorCrash(struct led_rgb mainColor, struct led_rgb secondaryColor, struct ColorCrash *state) {
               

    // Fade all pixels to create trailing effect
    fadePixels(state->fadeVal);
    
    // Apply full RGB colors to both comet heads, max of MAX_BRIGHT
    pixels[state->headA].r = (pixels[state->headA].r + mainColor.r > MAX_BRIGHT) ? MAX_BRIGHT : (pixels[state->headA].r + mainColor.r);
    pixels[state->headA].g = (pixels[state->headA].g + mainColor.g > MAX_BRIGHT) ? MAX_BRIGHT : (pixels[state->headA].g + mainColor.g);
    pixels[state->headA].b = (pixels[state->headA].b + mainColor.b > MAX_BRIGHT) ? MAX_BRIGHT : (pixels[state->headA].b + mainColor.b);

    pixels[state->headB].r = (pixels[state->headB].r + secondaryColor.r > MAX_BRIGHT) ? MAX_BRIGHT : (pixels[state->headB].r + secondaryColor.r);
    pixels[state->headB].g = (pixels[state->headB].g + secondaryColor.g > MAX_BRIGHT) ? MAX_BRIGHT : (pixels[state->headB].g + secondaryColor.g);
    pixels[state->headB].b = (pixels[state->headB].b + secondaryColor.b > MAX_BRIGHT) ? MAX_BRIGHT : (pixels[state->headB].b + secondaryColor.b);

    // Update head positions
    if (state->frameCount % state->moveIntervalA == 0) {
        state->headA = (state->headA + 1) % STRIP_NUM_PIXELS;
    }
    if (state->frameCount % state->moveIntervalB == 0) {
        state->headB = (state->headB + 1) % STRIP_NUM_PIXELS;
    }

    updateStrip(pixels);
    state->frameCount++;
}



//run at start of each mode
/**
 * @brief Initialize the animation state for a specific mode
 *
 * @param mode The mode to initialize
 */
static void modeInit(uint8_t mode){

    if (mode >= NUM_MODES) {
        LOG_DBG("Invalid mode: %d, using default\n", mode);
        mode = DEFAULT_MODE;
    }

    //reset pixel array
    memset(pixels, 0x00, sizeof(pixels));

    // set the current mode to the given mode
    animationState.currMode = mode;

    //set data union to 0 in animationState using memset
    memset(&animationState.data, 0, sizeof(animationState.data));

    //Initialize per mode defaults
    switch (mode){
        case MODE_RAINBOW_FADE:
            animationState.data.rainbowFade.moveInterval = 1;
            break;
        case MODE_SMOOTH_COMET:
            animationState.data.smoothComet.moveInterval = 5;
            animationState.data.smoothComet.fadeVal = 240;
            break;
        case MODE_RAINBOW_COMET:
            animationState.data.rainbowComet.moveInterval = 5;
            break;
        case MODE_RAINBOW_SPARKLE:
            animationState.data.rainbowSparkle.moveInterval = 5;
            break;
        case MODE_SMOOTH_COLOR_COMET:
            animationState.data.smoothColorComet.moveInterval = 5;
            animationState.data.smoothColorComet.fadeVal = 240;
            break;
        case MODE_SPINNING_MARQUEE:
            animationState.data.spinningMarquee.moveInterval = 2;
            break;
        case MODE_BUG_RANDOM:
            animationState.data.bugRandom.moveInterval = 5;
            animationState.data.bugRandom.fadeVal = 230;
            break;
        case MODE_COLOR_CRASH:
            animationState.data.colorCrash.moveIntervalA = 10;
            animationState.data.colorCrash.moveIntervalB = 7;
            animationState.data.colorCrash.fadeVal = 220;
            break;
        default:
            animationState.data.rainbowFade.moveInterval = 1;
            break;
    }
}

/**
 * @brief Main animation thread that runs the current mode in a loop
 */
void modeThread(void){

    LOG_DBG("Mode Exec waiting\n");
    k_sem_take(&strip_ready_sem, K_FOREVER); //block until main has initialized
    LOG_DBG("Mode Exec going now\n");
    
    
    //TODO get from EEPROM
    animationState.currMode = DEFAULT_MODE;  
    
    //set default color TODO get from virt EEPROM
    animationState.mainColor.r = MAX_BRIGHT; 
    animationState.secondaryColor.b = MAX_BRIGHT; 


    //Initialize the default mode
    modeInit(animationState.currMode);

    while(1){
        switch (animationState.currMode){

            case MODE_RAINBOW_FADE:
                modeRainbowFade(&animationState.data.rainbowFade);
                break;
            case MODE_SMOOTH_COMET:
                modeSmoothComet(animationState.mainColor, &animationState.data.smoothComet);
                break;
            case MODE_RAINBOW_COMET:
                modeRainbowComet(&animationState.data.rainbowComet);
                break;
            case MODE_RAINBOW_SPARKLE:
                modeRainbowSparkle(&animationState.data.rainbowSparkle);
                break;
            case MODE_SMOOTH_COLOR_COMET:
                modeSmoothColorComet(&animationState.data.smoothColorComet);
                break;
            case MODE_SPINNING_MARQUEE:
                modeSpinningMarquee(animationState.mainColor, &animationState.data.spinningMarquee);
                break;
            case MODE_BUG_RANDOM:
                modeBugRandom(animationState.mainColor, &animationState.data.bugRandom);
                break;
            case MODE_COLOR_CRASH:
                modeColorCrash(animationState.mainColor, animationState.secondaryColor, &animationState.data.colorCrash);
                break;
            default:
                modeRainbowFade(&animationState.data.rainbowFade);
                LOG_DBG("Unknown mode: %d\n", animationState.currMode);
            break;
        }
        k_sleep(K_MSEC(DEFAULT_SPEED));
    }

}




/**
 * @brief Set the main color for animations
 *
 * @param red Red component (0-255)
 * @param green Green component (0-255)
 * @param blue Blue component (0-255)
 */
void setMainColor(uint8_t red, uint8_t green, uint8_t blue){ 
    animationState.mainColor.r = red;
    animationState.mainColor.g = green;
    animationState.mainColor.b = blue;
}

/**
 * @brief Get the current main color
 *
 * @return Pointer to the main color led_rgb values
 */
uint8_t* getMainColor(void) {
    // We cast the struct pointer to a uint8_t pointer
    return (uint8_t *)&animationState.mainColor; 
}

/**
 * @brief Set the current animation mode
 *
 * @param mode The mode to switch to
 */
void setMode(int mode){ 
    if (mode >= NUM_MODES){
        LOG_DBG("Invalid mode: %d\n", mode);
        return;
    }
    modeInit(mode);
}

/**
 * @brief Get the current animation mode
 *
 * @return The current mode
 */
uint8_t getMode(void){
    return animationState.currMode;
}

//run at startup of main
/**
 * @brief Initialize the LED strip device
 *
 * @return ERROR or OK
 */
int ledStripInit(void){

    if (device_is_ready(strip)) {
		LOG_DBG("Found LED strip device %s\n", strip->name);
        return OK;
	} else {
		LOG_DBG("LED strip device %s is not ready\n", strip->name);
		return ERROR;
	}
}




// start modeThread thread
// 3 NULL = optional parameter to pass into thread function
// 0 = options
// 0 = delay after boot before starting thread
K_THREAD_DEFINE(modeThreadID, STACKSIZE, modeThread, NULL, NULL, NULL,
			    PRIORITY, 0, 0);