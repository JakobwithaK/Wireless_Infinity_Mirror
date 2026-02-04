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
#include <zephyr/bluetooth/services/bas.h>
#include "pm.h"
#include "common.h"
#include "config.h"
#include "led_strip.h"
#include "modes.h"
#include "bt.h"
#include "batt.h"

LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

struct k_work shutoff_work;


//TODO move this and LED mic.c
static const struct gpio_dt_spec mic_pwr = GPIO_DT_SPEC_GET(DT_ALIAS(mic_pwr), gpios);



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
static void fullShutOff(void){
    
    LOG_DBG("FULL SHUTDOWN");
    //turn off bluetooth
    btShutdown();

    //turn off mic
    micOff();

    //k_thread_suspend(modeThreadID);
    k_thread_abort(modeThreadID);
    k_thread_abort(pmThreadID);


    //turn off led strip
    k_sleep(K_MSEC(100)); //delay to allow last i2s send to stop
    ledStripOff();

    // Deep Sleep mode, Ram is lost, CPU does nothing. 
    sys_poweroff(); 
}

/**
 * @brief Callback to set full shutoff flag
 * 
 */
void setfullShutOff(struct k_work *work)
{
    fullShutOff();
    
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


/**
 * @brief Thread to do power management
 */
void pmThread(void){
    //TODO timer in here that times out when auto off time is hit

    LOG_DBG("Started power thread");
    while(1){
        k_sleep(K_MSEC(10000));
        //check VDDH/batt voltage. If < 3.3V, go into full shutoff mode.
        int32_t battVoltage = getBattVoltage();
        uint8_t batteryLevel = (battVoltage - 3300) / 9;
        if(batteryLevel > 100){ 
            batteryLevel = 100;
        }

        bt_bas_set_battery_level(batteryLevel); 
            
        //TODO error checking for getBattVoltage
        if(battVoltage < 3300 && battVoltage >= 0){
            LOG_DBG("batt voltage too low, shutdown %d.", battVoltage);
            fullShutOff();
        }
    }
}

// start modeThread thread

K_THREAD_DEFINE(pmThreadID, 1024, pmThread, NULL, NULL, NULL,
			    PM_THREAD_PRIORITY, 0, 0);