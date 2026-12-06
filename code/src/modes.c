/*
    modes.c
    This file controls the LED strip with several mode options. 
*/

#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/device.h>
#include <zephyr/audio/codec.h>
#include <zephyr/drivers/i2s.h>
#include <zephyr/random/random.h>
#include <math.h>
#include <zephyr/logging/log.h>
#include <zephyr/bluetooth/services/bas.h>

#include "modes.h"
#include "config.h"
#include "common.h"
#include "led_strip.h"
#include "nvs_storage.h"
#include "mic.h"



LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);
static struct led_rgb pixels[STRIP_NUM_PIXELS];

#define DEFAULT_FPS 30  /* ms between frames, ~33fps */

/* ==================== Thread Configuration ==================== */
#define STACKSIZE 1024  /* RAM in bytes reserved for thread stack */
#define MODE_EXEC_PRIORITY 7
K_SEM_DEFINE(modeThreadSem, 0, 1);


/* ==================== Global State ==================== */
struct AnimationState animationState = {0};
struct k_timer modeTimer;
struct k_work incrementModeWork;
/**
 * @brief Initialize the animation state for a specific mode, run at start of each mode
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
            animationState.moveInterval = 1;
            break;
        case MODE_SMOOTH_COMET:
            animationState.moveInterval = 5;
            animationState.data.smoothComet.fadeVal = 240;
            break;
        case MODE_RAINBOW_COMET:
            animationState.moveInterval = 5;
            break;
        case MODE_RAINBOW_SPARKLE:
            animationState.moveInterval = 5;
            break;
        case MODE_SMOOTH_COLOR_COMET:
            animationState.moveInterval = 5;
            animationState.data.smoothColorComet.fadeVal = 240;
            break;
        case MODE_SPINNING_MARQUEE:
            animationState.moveInterval = 2;
            break;
        case MODE_BUG_RANDOM:
            animationState.moveInterval = 5;
            animationState.data.bugRandom.fadeVal = 230;
            break;
        case MODE_COLOR_CRASH:
            animationState.moveInterval = 10;
            animationState.data.colorCrash.moveIntervalB = 7;
            animationState.data.colorCrash.fadeVal = 220;
            animationState.secondaryColor.b = 50; //TODO set this/have a default
            break;
        case MODE_VOLUME_DISPLAY:
            animationState.moveInterval = 1;
            animationState.data.volumeDisplay.frameCount = 0;
            animationState.data.volumeDisplay.rms_accumulator = 0;
            animationState.data.volumeDisplay.sample_count = 0;
            micOn();
            break;
        case MODE_BATT_DISPLAY:
            animationState.moveInterval = 5;
            break;
        case MODE_LAVA_LAMP:
            animationState.moveInterval = 5;
            for(int i = 0; i < STRIP_NUM_PIXELS; i++){ //initialize to all on
                pixels[i] = animationState.mainColor;
            }
            break;
        case MODE_RAIN_DROP:
            animationState.moveInterval = 5;
            animationState.data.rainDrop.fadeVal = 240;
            break;
        case MODE_BLUETOOTH_CONNECTED:
            animationState.moveInterval = 5;
            break;
        case MODE_BLUETOOTH_DISCONNECTED:
            animationState.moveInterval = 5;
            break;
        default:
            animationState.moveInterval = 1;
            break;
    }
}


/**
 * @brief All LEDs fade smoothly through the rainbow color spectrum
 *
 * @param state pointer to struct containing static variables
 */
static void modeRainbowFade(struct RainbowFade *state) {
    const uint8_t step = 1;

    if (state->frameCount % animationState.moveInterval == 0) {
    // Set all pixels to current hue
     
    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        HSVToRGB(state->hue, 255, animationState.brightness, &pixels[i]);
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
    fadePixels(state->fadeVal, pixels);

    // Comet only moves when interval is met
    if (state->frameCount % animationState.moveInterval == 0) {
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
        brightness = animationState.brightness >> ((i * 3) >> 2);
        HSVToRGB(hue, 255, brightness, &pixels[index]); // brightness is double shifted here. Nobody will notice
    }

    // Move comet head
    if (state->frameCount % animationState.moveInterval == 0) {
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
    uint8_t hue;
    uint8_t brightness;
    uint8_t randPercent;

    if(animationState.brightness < 225){
        brightness = animationState.brightness + 30;
    }
    else{
        animationState.brightness = 225;
        brightness = animationState.brightness + 30;
    }
    


    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        hue = perfectRainbowHue(i);
        
        // Apply random brightness variation
        if (state->frameCount % animationState.moveInterval == 0) {
            randPercent = sys_rand32_get() % 100;

            if (randPercent < 95) { //95% chance to not sparkle
                brightness = animationState.brightness; 
            } 
        }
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
    fadePixels(state->fadeVal, pixels);

    // Comet only moves when interval is met
    if (state->frameCount % animationState.moveInterval == 0) {
        state->head = (state->head + 1) % STRIP_NUM_PIXELS;
        
        // Generate new color when comet completes a full loop
        if (state->head == 0) {
            uint8_t hue = sys_rand32_get() % 256;
            HSVToRGB(hue, 255, animationState.brightness, &state->currColor);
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
        
    if (state->frameCount % animationState.moveInterval == 0) {
        state->head = (state->head + 1) % STRIP_NUM_PIXELS;
    }

    updateStrip(pixels);
    state->frameCount++;
}


/**
 * @brief Random led gets selected to light up and fade
 *
 * @param mainColor   The RGB color to apply to the randomly chosen LED.
 * @param state pointer to struct containing static variables
 */
void modeBugRandom(struct led_rgb mainColor, struct BugRandom *state) {        
    
    // Fade all pixels to give trails/effects
    fadePixels(state->fadeVal, pixels);

    // On interval, pick a random LED to "bug"
    if (state->frameCount % animationState.moveInterval == 0) {
        uint8_t led = sys_rand32_get() % STRIP_NUM_PIXELS;
        pixels[led] = mainColor;
    }

    updateStrip(pixels);
    state->frameCount++;
}


//TODO add direction swapper
/**
 * @brief Two comets of different colors moving at different speeds. Colors mix 
 * 
 * @param mainColor RGB color for the first comet
 * @param secondaryColor RGB color for the second comet 
 * @param state pointer to struct containing static variables
 */
void modeColorCrash(struct led_rgb mainColor, struct led_rgb secondaryColor, struct ColorCrash *state) {
               

    // Fade all pixels to create trailing effect
    fadePixels(state->fadeVal, pixels);
    
    // Apply full RGB colors to both comet heads, capped at configured brightness
    pixels[state->headA].r = (pixels[state->headA].r + mainColor.r > animationState.brightness) ? animationState.brightness : (pixels[state->headA].r + mainColor.r);
    pixels[state->headA].g = (pixels[state->headA].g + mainColor.g > animationState.brightness) ? animationState.brightness : (pixels[state->headA].g + mainColor.g);
    pixels[state->headA].b = (pixels[state->headA].b + mainColor.b > animationState.brightness) ? animationState.brightness : (pixels[state->headA].b + mainColor.b);

    pixels[state->headB].r = (pixels[state->headB].r + secondaryColor.r > animationState.brightness) ? animationState.brightness : (pixels[state->headB].r + secondaryColor.r);
    pixels[state->headB].g = (pixels[state->headB].g + secondaryColor.g > animationState.brightness) ? animationState.brightness : (pixels[state->headB].g + secondaryColor.g);
    pixels[state->headB].b = (pixels[state->headB].b + secondaryColor.b > animationState.brightness) ? animationState.brightness : (pixels[state->headB].b + secondaryColor.b);

    // Update head positions
    if (state->frameCount % animationState.moveInterval == 0) {
        state->headA = (state->headA + 1) % STRIP_NUM_PIXELS;
    }
    if (state->frameCount % state->moveIntervalB == 0) {
        state->headB = (state->headB + 1) % STRIP_NUM_PIXELS;
    }

    updateStrip(pixels);
    state->frameCount++;
}


/**
 * @brief Volume-based brightness. Reads amplitude from the mic and maps
 * it to brightness, smoothing the result and applying it to all LEDs.
 *
 * @param state pointer to struct containing static variables
 */
static void modeVolumeDisplay(struct VolumeDisplay *state) {
    //TODO many magic number
    if(state->frameCount % animationState.moveInterval == 0){
        int32_t scaled;
        uint8_t rawScaled;
        uint8_t brightness;
        uint8_t oldWeight;
        uint8_t newWeight;


        int32_t amp = getAmplitude();
        if (amp < 0) {
            amp = 0;
        } else if (amp > 65535) {
            amp = 65535;
        }

        
        // scale by the mic sensitivity setting (0-255). Full brightness is reached at amp = 261120 / audioSense
        scaled = (amp * nvsSettings.audioSense) >> 10;
        if (scaled > 255) scaled = 255;
        rawScaled = (uint8_t)scaled;

        // use animationState.moveInterval as a smoothing variable (1-32)
        oldWeight = 32 - animationState.moveInterval;
        newWeight = animationState.moveInterval;
        
        //TODO high moveInterval makes the animation very choppy. add fading or limit how fast it can drop
        //TODO yeah fix this id looks like garbage without smoothing
        // IIR smoothing method. ((accum * (N-1)) + new_reading) / N. Lower N makes more smoothing
        state->rms_accumulator = ((state->rms_accumulator * oldWeight) + (rawScaled * newWeight)) >> 5;
        brightness = (uint8_t)state->rms_accumulator;

        for (int i = 0; i < STRIP_NUM_PIXELS; i++) {   
            HSVToRGB(animationState.hsv, 255, brightness, &pixels[i]); 
        }

        //if(wasClapDetected()){
        //    setMode(MODE_RAINBOW_FADE);
        //}
        
        updateStrip(pixels);
    }
    state->frameCount++;
}

/**
 * @brief Display battery level: slowly dim then turn off each LED according to battery percentage
 *
 * @param state pointer to struct containing static variables
 */
static void modeBattDisplay(struct BattDisplay *state) {

    if (state->frameCount % animationState.moveInterval == 0){
        //use bt_bas since pm_thread already sets the battery level
        uint16_t scaledBatt = (uint16_t)(bt_bas_get_battery_level() * STRIP_NUM_PIXELS);
        uint8_t fullLeds = scaledBatt / 100;
        uint8_t remainder = scaledBatt % 100;
        uint8_t temp = (remainder * 255) / 100;
        uint8_t brightness = (temp * temp) >> 8; //make lower values last longer

        for (int i = 0; i < STRIP_NUM_PIXELS; i++) {   
            if (i < fullLeds){
                //set to max brightness
                HSVToRGB(animationState.hsv, 255, 255, &pixels[i]); 
            }
            else if (i == fullLeds){
                //dim
                HSVToRGB(animationState.hsv, 255, brightness, &pixels[i]); 
            }
            else{
                //off
                HSVToRGB(animationState.hsv, 255, 0, &pixels[i]); 
            }
        }
        updateStrip(pixels);
    }
    state->frameCount++;
}

/**
 * @brief Random led fades, then lights back up. Opposite of bug random
 *
 * @param mainColor   The RGB color to apply to the randomly chosen LED.
 * @param state pointer to struct containing static variables
 */
void modeLavaLamp(struct led_rgb mainColor, struct LavaLamp *state) {        
    
   for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        if (state->delta[i] != 0) {
            state->brightness[i] += state->delta[i];

            if (state->brightness[i] <= 2) { //minimum
                state->delta[i] = 1; 
            }

            // If it hits the ceiling (full brightness), stop 
            if (state->brightness[i] >= 255) {
                state->brightness[i] = 255;
                state->delta[i] = 0;
            }
        }

        // Apply the color with current brightness
        pixels[i].r = (mainColor.r * state->brightness[i]) >> 8;
        pixels[i].g = (mainColor.g * state->brightness[i]) >> 8;
        pixels[i].b = (mainColor.b * state->brightness[i]) >> 8;
    }

    if (state->frameCount % animationState.moveInterval == 0) {
        uint8_t led = sys_rand32_get() % STRIP_NUM_PIXELS;
        
        if (state->delta[led] == 0) {
            state->delta[led] = -2; 
        }
    }

    updateStrip(pixels);
    state->frameCount++;
}

/**
 * @brief rain drops slide from top to bottmom
 *
 * @param mainColor   The RGB color to apply to the randomly chosen LED.
 * @param state pointer to struct containing static variables
 */
void modeRainDrop(struct led_rgb mainColor, struct RainDrop *state) {

    // Fade all pixels
    fadePixels(state->fadeVal, pixels);
    
    if (state->frameCount % animationState.moveInterval == 0) {
        if (state->step == 255) {
            state->step = 0;                  
            state->side = sys_rand32_get() % 4; // 0 = Left, 1 = Right, 2+ = nothing
        }
        else {
            // Define the two possible paths down the circle
            const uint8_t leftPath[]  = {3, 4, 5, 6};
            const uint8_t rightPath[] = {3, 2, 1, 0};
            
            if(state->side == 0){
                pixels[leftPath[state->step]] = mainColor;
            }
            else if (state->side == 1){
                pixels[rightPath[state->step]] = mainColor;
            }
            
            

            // Move the drop based on your moveInterval
        
            state->step++;
            if (state->step >= 4) {
                state->step = 255; // Reset to Idle
            }
        }
    }

    updateStrip(pixels);
    state->frameCount++;
}

/**
 * @brief Bluetooth Connected animation
 * 
 * @param state pointer to struct containing static variables
 */
void modeBluetoothConnected(struct BluetoothConnected *state) {
    struct led_rgb connectColor;
    
    connectColor.r = 0;
    connectColor.g = 0;
    connectColor.b = 64;

    // timing
    if (state->frameCount % animationState.moveInterval != 0) {
        state->frameCount++;
        return;
    }
    state->frameCount++;

    switch (state->phase) {
        case 0: // Turn on LEDs one at a time
            if (state->head < STRIP_NUM_PIXELS) {
                pixels[state->head] = connectColor;
                updateStrip(pixels);
                state->head++;
            } else {
                state->head = 0;
                state->phase = 1;
                state->frameCount = 1;
                animationState.moveInterval = 10;
            }
            break;

        case 1: // blink all off 
            memset(pixels, 0x00, sizeof(pixels));
            updateStrip(pixels);
            state->phase = 2;
            state->frameCount = 1;
            break;

        case 2: // blink all on 
            for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
                pixels[i] = connectColor;
            }
            updateStrip(pixels);
            state->phase = 3;
            state->frameCount = 1;
            break;

        case 3: 
            modeInit(animationState.previousMode);
            break;

        default: 
            state->phase = 0;
            state->frameCount = 1;
            break;
    }
}

/**
 * @brief Bluetooth Disconnected animation
 * 
 * @param state pointer to struct containing static variables
 */
void modeBluetoothDisconnected(struct BluetoothDisconnected *state) {
    struct led_rgb disconnectColor = { .r = 64, .g = 0, .b = 0 }; // Dim Red

    // Timing gate: skip frames based on moveInterval
    if (state->frameCount % animationState.moveInterval != 0) {
        state->frameCount++;
        return;
    }
    state->frameCount++;

    switch (state->phase) {
        case 0: // Turn all on
            for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
                pixels[i] = disconnectColor;
            }
            updateStrip(pixels);
            state->phase = 1;
            state->frameCount = 1;
            break;

        case 1: // Blink all off
            memset(pixels, 0x00, sizeof(pixels));
            updateStrip(pixels);
            state->phase = 2; 
            state->frameCount = 1;
            break;

        case 2: // Turn all on
            for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
                pixels[i] = disconnectColor;
            }
            updateStrip(pixels);
            state->phase = 3;
            state->frameCount = 1;
            break;

        case 3: // Blink all off
            memset(pixels, 0x00, sizeof(pixels));
            updateStrip(pixels);
            state->phase = 4; 
            state->frameCount = 1;
            break;
        case 4: // Turn all on
            for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
                pixels[i] = disconnectColor;
            }
            updateStrip(pixels);
            state->phase = 5;
            state->frameCount = 1;
            break;

        case 5: // Turn off one at a time 
            if (state->head < STRIP_NUM_PIXELS) {
                pixels[state->head].r = 0;
                pixels[state->head].g = 0;
                pixels[state->head].b = 0;
                updateStrip(pixels);
                state->head++;
            } else {
                state->phase = 6;
            }
            state->frameCount = 1;
            break;

        case 6:
            modeInit(animationState.previousMode);
            break;

        default:
            state->phase = 0;
            state->head = 0;
            break;
    }
}

/**
 * @brief Main animation thread that runs the current mode in a loop
 */
void modeThread(void){

    LOG_DBG("Mode Exec waiting\n");
    k_sem_take(&modeThreadSem, K_FOREVER); //block until main has initialized
    LOG_DBG("Mode Exec going now\n");
    
    //set default settings from non volatile storage
    animationState.currMode = nvsSettings.defaultMode;  
    HSVToRGB(nvsSettings.defaultColor, 255, nvsSettings.defaultBrightness, &animationState.mainColor);
    animationState.hsv = nvsSettings.defaultColor;
    if(nvsSettings.enBrighterBright){
        animationState.brightness = nvsSettings.defaultBrightness;
    }else{
        animationState.brightness = (nvsSettings.defaultBrightness >> 2);
    }

    //init previous mode
    animationState.previousMode = DEFAULT_MODE;
    if(nvsSettings.autoOff1 > 0){
        LOG_DBG("started timer for %d minutes", nvsSettings.autoOff1);
        k_timer_start(&modeTimer, K_MINUTES(nvsSettings.autoOff1), K_NO_WAIT);
    }

    //Initialize the default mode
    LOG_DBG("Mode thread setting mode to: %d", nvsSettings.defaultMode);
    modeInit(nvsSettings.defaultMode);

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
            case MODE_VOLUME_DISPLAY:
                modeVolumeDisplay(&animationState.data.volumeDisplay);
                break;
            case MODE_BATT_DISPLAY:
                modeBattDisplay(&animationState.data.battDisplay);
                break;
            case MODE_LAVA_LAMP:
                modeLavaLamp(animationState.mainColor, &animationState.data.lavaLamp);
                break;
            case MODE_RAIN_DROP:
                modeRainDrop(animationState.mainColor, &animationState.data.rainDrop);
                break;
            case MODE_BLUETOOTH_CONNECTED:
                modeBluetoothConnected(&animationState.data.bluetoothConnected);
                break;
            case MODE_BLUETOOTH_DISCONNECTED:
                modeBluetoothDisconnected(&animationState.data.bluetoothDisconnected);
                break;
            default:
                modeRainbowFade(&animationState.data.rainbowFade);
                LOG_DBG("Unknown mode: %d\n", animationState.currMode);
            break;
        }
        k_sleep(K_MSEC(DEFAULT_FPS));
    }

}

/**
 * @brief Increment mode by 1 and reset timer
 */
void incrementMode(struct k_work *work) {
    uint8_t mode = getMode();

    if(mode >= NUM_USER_MODES){
        mode = 0;
    }
    else{
        mode++;
    }
    setMode(mode);
    if(nvsSettings.autoOff1 > 0){
        k_timer_start(&modeTimer, K_MINUTES(nvsSettings.autoOff1), K_NO_WAIT); 
    }
    LOG_DBG("reset timer: %d", nvsSettings.autoOff1);
}

/**
 * @brief bluetooth shutoff timer expiry callback
 */
void modeTimerExpired(struct k_timer *timer_id) {
    k_work_submit(&incrementModeWork);

}

/**
 * @brief Set the animation speed/interval for the current mode. move interval becomes 1 - 32
 *
 * @param speed (0-255), where 255 is fastest and 0 is slowest
 */
void setSpeed(uint8_t speed){
    animationState.moveInterval = 1 + ((255 - speed) >> 4);
    LOG_DBG("move Intvl: %d\n", animationState.moveInterval);
    animationState.speed = speed;
}

/**
 * @brief Get the animation speed/interval for the current mode. 
 *
 * @return speed (0-255), where 255 is fastest and 0 is slowest
 */
uint8_t getSpeed(void) {
    // We cast the struct pointer to a uint8_t pointer
    return animationState.speed;
}

/**
 * @brief Set the main color, speed, and brightness for the modes
 *
 * @param hsv color (0-255)
 * @param speed (0-255)
 * @param brightness (0-255)
 */
void setMainColor(uint8_t hsv, uint8_t hsv2, uint8_t speed, uint8_t brightness){ 
    HSVToRGB(hsv, 255, brightness, &animationState.mainColor);
    HSVToRGB(hsv2, 255, brightness, &animationState.secondaryColor);
    animationState.hsv = hsv;
    if(nvsSettings.enBrighterBright){
        animationState.brightness = brightness;
    }
    else{
        animationState.brightness = (brightness >> 2);
    }
    setSpeed(speed);
        

}

/**
 * @brief Set the current animation mode
 *
 * @param mode The mode to switch to
 */
void setMode(uint8_t mode){ 
    if (mode >= NUM_MODES){
        LOG_DBG("Invalid mode: %d\n", mode);
        mode = DEFAULT_MODE;
    }
    animationState.previousMode = getMode();
    //stop from getting stuck in the connected mode if sudden disconnect happens after connection.
    if(animationState.previousMode == MODE_BLUETOOTH_CONNECTED || animationState.previousMode == MODE_BLUETOOTH_DISCONNECTED){
        mode = DEFAULT_MODE;
    }
    //Turn off mic if it was on
    else if(animationState.previousMode == MODE_VOLUME_DISPLAY){
        micOff();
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





// start modeThread thread
// 3 NULL = optional parameter to pass into thread function
// 0 = options
// 0 = delay after boot before starting thread
K_THREAD_DEFINE(modeThreadID, STACKSIZE, modeThread, NULL, NULL, NULL,
			    MODE_EXEC_PRIORITY, 0, 0);

K_TIMER_DEFINE(modeTimer, modeTimerExpired, NULL);