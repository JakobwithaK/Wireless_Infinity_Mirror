/*
    config.h
    configuration for modes and thread priority.
    Includes structs for each modes static variables. 
*/

#ifndef SRC_CONFIG_H_
#define SRC_CONFIG_H_

#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
//#include "led_strip.h"

#define CUSTOM_STRING "Infinity Mirror"

#define STRIP_NUM_PIXELS 7 //#TODO remove
#define    MODE_THREAD_PRIORITY 7
#define    PM_THREAD_PRIORITY 8
#define    MIC_THREAD_PRIORITY 6 //higher than mode thread/leds


typedef enum{
    MODE_RAINBOW_FADE,
    DEFAULT_MODE = MODE_RAINBOW_FADE,
    MODE_SMOOTH_COMET,
    MODE_RAINBOW_COMET,
    MODE_RAINBOW_SPARKLE,
    MODE_SMOOTH_COLOR_COMET,
    MODE_SPINNING_MARQUEE,
    MODE_BUG_RANDOM,
    MODE_COLOR_CRASH,
    MODE_RAIN_DROP,
    MODE_LAVA_LAMP,
    MODE_BATT_DISPLAY,
    MODE_VOLUME_DISPLAY,
    
    
    NUM_USER_MODES,
    MODE_BLUETOOTH_CONNECTED = NUM_USER_MODES,
    MODE_BLUETOOTH_DISCONNECTED,
    NUM_MODES

}   modesList;

struct RainbowFade{
    uint8_t hue;
    uint8_t frameCount;
};

struct SmoothComet{
    uint8_t head;
    uint8_t frameCount;
    uint8_t fadeVal;
};

struct RainbowComet{
    uint8_t head;
    uint8_t frameCount;
};

struct RainbowSparkle{
    uint8_t frameCount;
};

struct SmoothColorComet{
    uint8_t head;
    uint8_t frameCount;
    struct led_rgb currColor; 
    uint8_t fadeVal;
};

struct SpinningMarquee{
    uint8_t head;
    uint8_t frameCount;
};

struct BugRandom{
    uint8_t frameCount;
    uint8_t fadeVal;
};

struct ColorCrash{
    uint8_t headA;
    uint8_t headB;
    uint8_t frameCount;
    uint8_t moveIntervalB;
    uint8_t fadeVal;
};

struct BluetoothConnected{
    uint8_t head;
    uint8_t frameCount;
    uint8_t phase; 
};

struct BluetoothDisconnected{
    uint8_t head;
    uint8_t frameCount;
    uint8_t phase; 
};

struct VolumeDisplay{
    uint8_t frameCount;
    uint32_t rms_accumulator;
    uint16_t sample_count;
};

struct BattDisplay{
    uint8_t frameCount;
};

struct LavaLamp{
    uint8_t frameCount;
    uint8_t brightness[STRIP_NUM_PIXELS];
    uint8_t delta[STRIP_NUM_PIXELS];
};

struct RainDrop{
    uint8_t frameCount;
    uint8_t step;
    uint8_t side;
    uint8_t fadeVal;
};

struct AnimationState {
    uint8_t currMode; 
    uint8_t previousMode;     
    uint8_t moveInterval;
    uint8_t brightness;
    uint8_t speed;
    uint8_t hsv;
    struct led_rgb mainColor; 
    struct led_rgb secondaryColor; 
    
    union {
        struct RainbowFade rainbowFade;
        struct SmoothComet smoothComet;
        struct RainbowComet rainbowComet;
        struct RainbowSparkle rainbowSparkle;
        struct SmoothColorComet smoothColorComet;
        struct SpinningMarquee spinningMarquee;
        struct BugRandom bugRandom;
        struct ColorCrash colorCrash;
        struct BluetoothConnected bluetoothConnected;
        struct BluetoothDisconnected bluetoothDisconnected;
        struct VolumeDisplay volumeDisplay;
        struct BattDisplay battDisplay;
        struct LavaLamp lavaLamp;
        struct RainDrop rainDrop;
    } data;
};

#endif /* SRC_CONFIG_H_ */