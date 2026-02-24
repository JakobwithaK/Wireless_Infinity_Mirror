/*
    pm.c
    power management file. Contains functions to turn on and off certain components 
    and enable/disable low power modes.
*/

#include <zephyr/kernel.h>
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
#include "mic.h"
#include "nvs_storage.h"

LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);
K_SEM_DEFINE(pm_thread_sem, 0, 1);
struct k_work shutoff_work;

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
 * @brief full shutoff timer expiry callback
 */
void powerOffTimerExpired(struct k_timer *timer_id) {
    fullShutOff();
}



K_TIMER_DEFINE(powerOffTimer, powerOffTimerExpired, NULL);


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
 * @brief Power management thread
 */
void pmThread(void){
    uint8_t batteryLevel;
    int32_t battVoltage;
    k_sem_take(&pm_thread_sem, K_FOREVER); //block until main has initialized
    LOG_DBG("Started power thread");

    //auto shutoff timer
    if(nvsSettings.autoOff0 > 0){
        k_timer_start(&powerOffTimer, K_MINUTES(nvsSettings.autoOff0), K_NO_WAIT);
    }
    
    while(1){
        
        //check VDDH/batt voltage. If < 3.3V, go into full shutoff mode.
        battVoltage = getBattVoltage();
        if(battVoltage < 0){
            LOG_DBG("battery error %d.", battVoltage);
            batteryLevel = 0;
        }
        else if(battVoltage < 3300){
            batteryLevel = 0;
        }
        else{
            batteryLevel = (battVoltage - 3300) / 9;
        }

        if(batteryLevel > 100){ 
            batteryLevel = 100;
        }
        bt_bas_set_battery_level(batteryLevel); 

        if(battVoltage < 3300 && battVoltage >= 0){
            LOG_DBG("batt voltage too low, shutdown %d.", battVoltage);
            fullShutOff();
        }
        else if(battVoltage > 4500){ //we are charging
            //restart auto shutoff
            if(nvsSettings.autoOff0 > 0){
                k_timer_start(&powerOffTimer, K_MINUTES(nvsSettings.autoOff0), K_NO_WAIT);
            }
        }
        k_sleep(K_MSEC(10000));
    }
}

// start modeThread thread

K_THREAD_DEFINE(pmThreadID, 1024, pmThread, NULL, NULL, NULL,
			    PM_THREAD_PRIORITY, 0, 0);

