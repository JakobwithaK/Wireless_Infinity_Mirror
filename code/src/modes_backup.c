#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/device.h>
#include "modes.h"
#include "color_utils.h"
#include "config.h"
#include <zephyr/random/random.h>


// mode ideas

//comet - 1 color comet
//rainbowfade - fades between each color
//rainbow comet - comet with each trail a different color
//rainbow sparkle
//color comet - comet is 1 color, each cycle changes color //TODO random colors/rainbow be a setting for all these similar mode
// Every other LED is on with them all spinning - //TODO add color random/rainbow
//bug random //TODO add rainbow mode
//dual comets - different speed/ directions so they have overlap

//eye of agamoto
//breathing 1 color
//breathing rainbow


//random / lava lamp
// bounce "higher" and "higher" till it reaches the end of the circle, then bounce lower and lower
// comet that ends.
// battery level
// fire/ember
// bounce from beginning to end and back
// radial rain - drops from the top down the side
// swirl speeds up and slows down


// some ideas + diffuser
// https://www.youtube.com/watch?v=FA7a-n7o_Mg

//////////////// WS2812B//////////////// 
#define STRIP_NODE		DT_ALIAS(led_strip)
#define LED_UPDATE_DELAY 50 //delay between LED updates in ms
#define DELAY_TIME K_MSEC(LED_UPDATE_DELAY)

#define LED_BRIGHTNESS 20 //1 - 255
#define MAX_BRIGHT 50 //1 - 255

#if DT_NODE_HAS_PROP(DT_ALIAS(led_strip), chain_length)
#define STRIP_NUM_PIXELS	DT_PROP(DT_ALIAS(led_strip), chain_length)
#else
#error Unable to determine length of LED strip
#endif

static const struct device *const strip = DEVICE_DT_GET(STRIP_NODE);

struct led_rgb pixels[STRIP_NUM_PIXELS];

#define STACKSIZE 1024 //RAM in bytes reserved for this threads local variables and function calls
#define PRIORITY 7
K_SEM_DEFINE(strip_ready_sem, 0, 1);





struct AnimationState animationState = {0};


static void modeRainbowFade(struct RainbowFade *state){
    // Phase 1: Red to Yellow (Green increases)
    int step = 1;
    int speed = 30; //ms delay

    uint8_t moveInterval = 1;

    if (state->frameCount % moveInterval == 0) {
      
        for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
            HSVToRGB(state->hue, 255, MAX_BRIGHT, &pixels[i]);
        }

        led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
        state->hue += step; //automatically resets after 255 (max hue value)
    }
    state->frameCount++;
    k_sleep(K_MSEC(speed)); // speed
}

void modeSmoothComet(struct led_rgb mainColor, struct SmoothComet *state) {
    int speed = 50; // ms delay
    uint8_t fadeVal = 240; 
    uint8_t moveInterval = 5; // Move head every n frames
    
    //fade happens every frame
    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        pixels[i].r = (uint8_t)((pixels[i].r * fadeVal) >> 8);
        pixels[i].g = (uint8_t)((pixels[i].g * fadeVal) >> 8);
        pixels[i].b = (uint8_t)((pixels[i].b * fadeVal) >> 8);
    }

    // Comet only moves when interval is met
    if (state->frameCount % moveInterval == 0) {
        state->head++;
        if (state->head >= STRIP_NUM_PIXELS) {
            state->head = 0;
        }
        // Re-apply full brightness to the new state->head position
        pixels[state->head] = mainColor;
    }

    led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
    
    state->frameCount++; //fine for frame count to wrap at 255
    k_sleep(K_MSEC(speed));
}

static void modeRainbowComet(struct RainbowComet *state) {
    uint8_t brightness;
    uint8_t hue;

    // Settings
    int speed = 20; // ms delay TODO use fps instead of speed, make it configruable variable         
    uint8_t moveInterval = 5;  // Adjust this to change speed (Higher = Slower)
    int index;

    //set colors
    for(int i = 0; i < STRIP_NUM_PIXELS; i++){
        index = (state->head - i + STRIP_NUM_PIXELS) % STRIP_NUM_PIXELS;

    
        hue = perfectRainbowHue(i);

        brightness = MAX_BRIGHT >> ((i * 3) >> 2);

        HSVToRGB(hue, 255, brightness, &pixels[index]);
    }

   //move state->head
    if (state->frameCount % moveInterval == 0) {
        state->head = (state->head + 1) % STRIP_NUM_PIXELS;
    }

    led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
    
    state->frameCount++;
    k_sleep(K_MSEC(speed));
}

void modeRainbowSparkle(struct RainbowSparkle *state) {
    int speed = 50; 

    uint8_t hue;
    uint8_t sparkle;
    uint8_t brightness;
    uint8_t moveInterval = 5;

    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        // 1. Keep the hue fixed in a rainbow pattern
        hue = perfectRainbowHue(i);
        brightness = MAX_BRIGHT - 20;
        if(state->frameCount % moveInterval == 0){
            // 2. Generate a "Sparkle" brightness
            // We start with your max brightness and subtract a random amount
            sparkle = sys_rand32_get() % 60; 

            // Only "dim" the pixel occasionally to create a twinkle effect
            if ((sys_rand32_get() % 100) > 95) {
                brightness = MAX_BRIGHT; 
            } else if ((sys_rand32_get() % 100) > 80) {
                // Add a mid-level simmer so it's not just "on or off"
                brightness = MAX_BRIGHT - 10;
            }
        }
        // 3. Apply the color
        HSVToRGB(hue, 255, brightness, &pixels[i]);
    }

    led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
    k_sleep(K_MSEC(speed));
    state->frameCount++;
}

void modeSmoothColorComet(struct SmoothColorComet *state) {
    //setting variables
    int speed = 50; // ms delay
    uint8_t fadeVal = 240; 
    uint8_t moveInterval = 5; // Move state->head every n frames
    uint8_t hue;
    
    //fade happens every frame
    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        pixels[i].r = (uint8_t)((pixels[i].r * fadeVal) >> 8);
        pixels[i].g = (uint8_t)((pixels[i].g * fadeVal) >> 8);
        pixels[i].b = (uint8_t)((pixels[i].b * fadeVal) >> 8);
    }

    // Comet only moves when interval is met
    if (state->frameCount % moveInterval == 0) {
        state->head++;
        if (state->head >= STRIP_NUM_PIXELS) {
            state->head = 0;
            hue = (sys_rand32_get() % 256);
            HSVToRGB(hue, 255, MAX_BRIGHT, &state->currColor);
        }
        // Re-apply full brightness to the new state->head position
        pixels[state->head] = state->currColor;
    }

    led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
    
    state->frameCount++; //fine for frame count to wrap at 255
    k_sleep(K_MSEC(speed));
}

void modeSpinningMarquee(struct led_rgb mainColor, struct SpinningMarquee *state) {
    // Settings
    int speed = 100;           // Slower speed for a classic "chase" look
    uint8_t moveInterval = 2;  // Speed of rotation

    // 2. Draw the pattern
    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        //if even light every other
        if(STRIP_NUM_PIXELS % 2 == 0){
            if ((i + state->head) % 2 == 0) {
                pixels[i] = mainColor;
            } else {
                pixels[i].r = 2;
                pixels[i].g = 2;
                pixels[i].b = 2;
            }
        } else{ //if odd we need 1 gap of 2
            if (((i + STRIP_NUM_PIXELS - state->head) % STRIP_NUM_PIXELS) >= (STRIP_NUM_PIXELS - 2)) {
                pixels[i].r = 2;
                pixels[i].g = 2;
                pixels[i].b = 2;
                
            } 
            else if (((i + STRIP_NUM_PIXELS - state->head) % STRIP_NUM_PIXELS) %2 == 0){
                pixels[i] = mainColor;
            } else {
                pixels[i].r = 2;
                pixels[i].g = 2;
                pixels[i].b = 2;
            }
        }
    }
        
    if (state->frameCount % moveInterval == 0) {
        state->head++;
        if (state->head >= STRIP_NUM_PIXELS) {
            state->head = 0;
        }
    }

    led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
    
    state->frameCount++;
    k_sleep(K_MSEC(speed));
}

//TODO add rainbow setting
void modeBugRandom(struct led_rgb mainColor, struct BugRandom *state) {
    //setting variables
    int speed = 50; // ms delay
    uint8_t fadeVal = 230; 
    uint8_t moveInterval = 5; // Move state->head every n frames
    uint8_t led;
    
    
    //fade happens every frame
    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        pixels[i].r = (uint8_t)((pixels[i].r * fadeVal) >> 8);
        pixels[i].g = (uint8_t)((pixels[i].g * fadeVal) >> 8);
        pixels[i].b = (uint8_t)((pixels[i].b * fadeVal) >> 8);
    }

    // Comet only moves when interval is met
    if (state->frameCount % moveInterval == 0) {
        led = (sys_rand32_get() % STRIP_NUM_PIXELS);
        pixels[led] = mainColor;
        // Re-apply full brightness to the new head position
    }

    led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
    
    state->frameCount++; //fine for frame count to wrap at 255
    k_sleep(K_MSEC(speed));
}

//TODO add direction swapper and double speed changer. maybe just direction swapper
void modeColorCrash(struct led_rgb mainColor, struct led_rgb secondaryColor, struct ColorCrash *state) {
    int speed = 30;
    uint8_t moveInterval = 10; //red
    int8_t moveInterval2 = 7; //blue
    uint8_t fadeVal = 220;

    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        pixels[i].r = (uint8_t)((pixels[i].r * fadeVal) >> 8);
        pixels[i].g = (uint8_t)((pixels[i].g * fadeVal) >> 8);
        pixels[i].b = (uint8_t)((pixels[i].b * fadeVal) >> 8);
    }
    
    //TODO add instead of set so colors can be generic
    pixels[state->headA].r = mainColor.r;
    pixels[state->headB].b = secondaryColor.b;


    if (state->frameCount % moveInterval == 0) {
        state->headA = (state->headA + 1) % STRIP_NUM_PIXELS;
        //state->headB = (state->headB == 0) ? (STRIP_NUM_PIXELS - 1) : (state->headB - 1);
        //state->headB = (state->headB + 1) % STRIP_NUM_PIXELS;
    }

    if (state->frameCount % moveInterval2 == 0) {
        state->headB = (state->headB + 1) % STRIP_NUM_PIXELS;
    }

    led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
    state->frameCount++;
    k_sleep(K_MSEC(speed));
}

void modeExec(){

    printk("Mode Exec waiting\n");
    k_sem_take(&strip_ready_sem, K_FOREVER); //block until main has initialized
    printk("Mode Exec going now\n");
    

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
            break;
        }
    }

}



//run at start of each mode
void modeInit(int mode){

    //reset pixel array
    memset(pixels, 0x00, sizeof(pixels));
    // set the current mode to the given mode
    animationState.currMode = mode;

    //set data union to 0 in animationState using memset
    memset(&animationState.data, 0, sizeof(animationState.data));

    

    //TODO this might be used to set fps or moveInterval or fadeVal
    switch (mode){
        case 0:
        case 1:
            break;
        default:
            break;
  }
}

void setMainColor(uint8_t red, uint8_t green, uint8_t blue){ 
    animationState.mainColor.r = red;
    animationState.mainColor.g = green;
    animationState.mainColor.b = blue;
}

uint8_t* getMainColor(void) {
    // We cast the struct pointer to a uint8_t pointer
    return (uint8_t *)&animationState.mainColor; 
}

void setMode(int mode){ //TODO check input
    modeInit(mode);
}

int getMode(){
    return animationState.currMode;
}

//run at startup of main
int ledStripInit(void){
    
    //setMainColor(MAX_BRIGHT, 0, 0); //default main color to red TODO rm

    if (device_is_ready(strip)) {
		printk("Found LED strip device %s", strip->name);
        return 0;
	} else {
		printk("LED strip device %s is not ready", strip->name);
		return -1;
	}
}



// start modeExec thread
// 3 NULL = optional parameter to pass into thread function
// 0 = options
// 0 = delay after boot before starting thread
K_THREAD_DEFINE(modeThreadID, STACKSIZE, modeExec, NULL, NULL, NULL,
			PRIORITY, 0, 0);