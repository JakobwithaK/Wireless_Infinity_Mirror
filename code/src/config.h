#ifndef SRC_CONFIG_H_
#define SRC_CONFIG_H_

#include <zephyr/kernel.h>

typedef enum{
    MODE_RAINBOW_FADE,
    //MODE_DEFAULT = MODE_RAINBOW_FADE,
    MODE_SMOOTH_COMET,
    MODE_RAINBOW_COMET,
    MODE_RAINBOW_SPARKLE,
    MODE_SMOOTH_COLOR_COMET,
    MODE_SPINNING_MARQUEE,
    MODE_BUG_RANDOM,
    MODE_COLOR_CRASH,
    MODE_VOLUME_LED,

    NUM_MODES
}   modesList;
#define DEFAULT_MODE MODE_RAINBOW_FADE

struct RainbowFade{
    uint8_t hue;
    uint8_t frameCount;
    uint8_t moveInterval;
};

struct SmoothComet{
    uint8_t head;
    uint8_t frameCount;
    uint8_t moveInterval;
    uint8_t fadeVal;
};

struct RainbowComet{
    uint8_t head;
    uint8_t frameCount;
    uint8_t moveInterval;
};

struct RainbowSparkle{
    uint8_t frameCount;
    uint8_t moveInterval;
};

struct SmoothColorComet{
    uint8_t head;
    uint8_t frameCount;
    struct led_rgb currColor; 
    uint8_t moveInterval;
    uint8_t fadeVal;
};

struct SpinningMarquee{
    uint8_t head;
    uint8_t frameCount;
    uint8_t moveInterval;
};

struct BugRandom{
    uint8_t head;
    uint8_t frameCount;
    uint8_t moveInterval;
    uint8_t fadeVal;
};

struct ColorCrash{
    uint8_t headA;
    uint8_t headB;
    uint8_t frameCount;
    uint8_t moveIntervalA;
    uint8_t moveIntervalB;
    uint8_t fadeVal;
};

struct VolumeLed{
    uint8_t frameCount;
    uint32_t rms_accumulator;
    uint16_t sample_count;
};

struct AnimationState {
    volatile uint8_t currMode;     
    //uint32_t frame;  
    volatile struct led_rgb mainColor; 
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
        struct VolumeLed volumeLed;
    } data;
};


#endif /* SRC_CONFIG_H_ */