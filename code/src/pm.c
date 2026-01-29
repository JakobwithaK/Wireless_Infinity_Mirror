/*
    pm.c
    power management file. Contains functions to turn on and off certain components 
    and enable/disable low power modes.
*/

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/pm/pm.h>
#include <zephyr/sys/poweroff.h>
#include <zephyr/logging/log.h>
#include "pm.h"
#include "common.h"
#include "modes.h"
#include "bt.h"

LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

static const struct gpio_dt_spec reg3v3 = GPIO_DT_SPEC_GET(DT_ALIAS(ext_vcc), gpios); 
//TODO move this and LED strip things withim modes.c into led_strip.c
static const struct gpio_dt_spec mic_pwr = GPIO_DT_SPEC_GET(DT_ALIAS(mic_pwr), gpios);

/**
 * @brief Turn off external 3v3 regulator by setting EN to GND. This turns off WS2812b LEDs
 */
void ledStripOn(void) {
    
    gpio_pin_configure_dt(&reg3v3, GPIO_INPUT);
    //gpio_pin_configure_dt(&reg3v3, GPIO_DISCONNECTED);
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
int initReg3v3(void) {
    if(gpio_is_ready_dt(&reg3v3)){
        return OK;
    } else{
        return ERROR;
    }
}



/**
 * @brief Turn on external 3v3 regulator 
 * 
 */
void reg3v3On(void) {
    gpio_pin_configure_dt(&reg3v3, GPIO_DISCONNECTED);
}


/**
 * @brief Turn off microphone
 */
void micOff(void) {
    //TODO turn off PDM clocks etc first before turning off VCC
    gpio_pin_configure_dt(&mic_pwr, GPIO_OUTPUT_LOW);
}

/**
 * @brief Turn on microphone
 */
void micOn(void) {
    gpio_pin_configure_dt(&mic_pwr, GPIO_OUTPUT_HIGH);
    k_msleep(50); //wait for power to stabilize

    //TODO start PDM
}

/**
 * @brief Initialize external microphone GPIO
 * 
 * @return ERROR or OK
 */
int initMic(void) {
    if(gpio_is_ready_dt(&mic_pwr)){
        return OK;
    } else{
        return ERROR;
    }
}

/**
 * @brief put everything in the lowest power mode possible
 * 
 */
void fullShutOff(void){
    //turn off bluetooth
    btShutdown();

    //turn off mic
    micOff();

    //stop mode thread
    //k_thread_suspend(modeThreadID);
    k_thread_abort(modeThreadID);

    //turn off led strip
    k_sleep(K_MSEC(10)); //delay to allow last i2s send to stop
    ledStripOff();

    // Deep Sleep mode, Ram is lost, CPU does nothing. 
    sys_poweroff(); 
}


/**
 * @brief leave only mic on
 * 
 */
void enableListeningMode(void){
    //turn off bluetooth
    btShutdown();

    //stop mode thread
    //k_thread_suspend(modeThreadID);
    k_thread_abort(modeThreadID);

    //turn off led strip
    k_sleep(K_MSEC(10)); //delay to allow last send to stop
    ledStripOff();

    //TODO set mic to listening mode. start a thread that wakes up the device when certain sound is heard
}