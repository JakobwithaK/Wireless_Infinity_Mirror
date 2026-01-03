#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/device.h>
#include "modes.h"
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
struct led_rgb mainColor; //TODO can be updated by bluetooth
uint8_t head = 0; //used to track current LED
#define DEFAULT_MODE 1
int currMode = DEFAULT_MODE;

#define STACKSIZE 1024 //RAM in bytes reserved for this threads local variables and function calls
#define PRIORITY 7
K_SEM_DEFINE(strip_ready_sem, 0, 1);


//converts a hue 0-255 into a region (0-5)
//hue 0-255
//saturation 0-255 (255 is fine?) less saturation just makes the color more white/smoother transitions
//maxBrightness 0-255
//in a standard color wheel, red is 0 degrees, green = 120, blue = 240.
// in here we use 0-255 instead of 0-359 to simplify math, so: green = 85, blue = 170

static void HSVToRGB(const uint8_t hue, const uint8_t saturation, const uint8_t brightness, struct led_rgb *rgb) {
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

static void modeRainbow(){
    // Phase 1: Red to Yellow (Green increases)
    int step = 1;
    int speed = 30; //ms delay
    static uint8_t hue = 0;
    struct led_rgb color;
    HSVToRGB(hue, 255, MAX_BRIGHT, &color);

    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        pixels[i] = color;
    }

    led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
    
    hue += step; //automatically resets after 255 (max hue value)
    k_sleep(K_MSEC(speed)); // speed
}

void modeComet() {
    //setting variables
    int speed = 100; // ms delay
    uint8_t fadeVal = 200; 

    // fade all pixels. * 200 / 256 ~= 0.78 - a good number for a smooth transition
    for (int i = 0; i < STRIP_NUM_PIXELS; i++) {
        pixels[i].r = (uint8_t)((pixels[i].r * fadeVal) >> 8);
        pixels[i].g = (uint8_t)((pixels[i].g * fadeVal) >> 8);
        pixels[i].b = (uint8_t)((pixels[i].b * fadeVal) >> 8);
    }

    // 2. Update the head position
    pixels[head] = mainColor;

    // 3. Push to the strip
    led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);

    // 4. Increment head and wrap around
    head++;
    if (head >= STRIP_NUM_PIXELS) {
        head = 0;
    }
    k_sleep(K_MSEC(speed));
}


void modeSmoothComet() {
    static uint8_t frameCount = 0;
    //setting variables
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
    if (frameCount % moveInterval == 0) {
        head++;
        if (head >= STRIP_NUM_PIXELS) {
            head = 0;
        }
        // Re-apply full brightness to the new head position
        pixels[head] = mainColor;
    }

    led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
    
    frameCount++; //fine for frame count to wrap at 255
    k_sleep(K_MSEC(speed));
}

void modeExec(){
    printk("Mode Exec waiting");
    k_sem_take(&strip_ready_sem, K_FOREVER); //block until main has initialized
    printk("Mode Exec going now");
    
	
    modeInit(currMode);

    while(1){
        switch (currMode){
            case 0:
                modeRainbow();
                break;
            case 1:
                modeSmoothComet();
                break;
            default:
            
            break;
        }
    }

}

//run at start of each mode
void modeInit(int mode){
    //reset array
    memset(pixels, 0x00, sizeof(pixels));


    switch (mode){
        case 0:
            //starts on red
            for (int i = 0; i < STRIP_NUM_PIXELS; i++) { 
				pixels[i].r = MAX_BRIGHT; 
			}
        case 1:
            //starts on red
            for (int i = 0; i < STRIP_NUM_PIXELS; i++) { 
				pixels[i].r = MAX_BRIGHT; 
			}
            
            break;
        default:
           
            break;
  }
}

void setMainColor(uint8_t red, uint8_t green, uint8_t blue){ 
    mainColor.r = red;
    mainColor.g = green;
    mainColor.b = blue;
}

/*int getMainColor(){ 
    mainColor.r = red;
    mainColor.g = green;
    mainColor.b = blue;
    return TODO;
}*/


void setMode(int mode){ //TODO check input
    currMode = mode;
    modeInit(currMode);
}

int getMode(){
    return currMode;
}

//run at startup of main
int ledStripInit(void){
    //initialize pixels array
	memset(pixels, 0x00, sizeof(pixels));
    setMainColor(MAX_BRIGHT, 0, 0); //default main color to red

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