/*
    batt.c
    This file initializes battery measurement via ADC on VDDH
*/

#include <zephyr/kernel.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/logging/log.h>
#include "batt.h"
#include "common.h"

LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

static const struct adc_dt_spec vddh_chan = ADC_DT_SPEC_GET_BY_IDX(DT_PATH(zephyr_user), 0);


/**
 * @brief Initialize battery measurement ADC via VDDH
 * 
 * @return ERROR or OK
 */
int battVoltageInit(void){
    // Initialize ADC channel
    if(adc_channel_setup_dt(&vddh_chan) == 0){
        return OK;
    } else{
        return ERROR;
    }
}

/**
 * @brief get voltage on VDDH
 * 
 * @return voltage in mV or ERROR
 */
int32_t getBattVoltage(void){
    int16_t buf;
    int32_t mVoltage;
    struct adc_sequence sequence = {
        .buffer = &buf,
        .buffer_size = sizeof(buf),
    };
    adc_sequence_init_dt(&vddh_chan, &sequence);
    if(adc_read(vddh_chan.dev, &sequence)< 0){
        LOG_ERR("ADC read error");
        return ERROR;
    }

    // Convert raw ADC value to millivolts 
    mVoltage = buf;
    if(adc_raw_to_millivolts_dt(&vddh_chan, &mVoltage) < 0){
        LOG_ERR("ADC conversion error");
        return ERROR;
    }

    // internal 1/5 divider
    mVoltage = mVoltage * 5;

    LOG_DBG("VDDH: %d mV\n", mVoltage);
    return mVoltage;
}

/**
 * @brief checks the voltage on VDDH to see if we are charging
 * 
 * @return true or false
 */
bool isCharging(void){
    int32_t voltage = getBattVoltage();
    if(voltage > 4500){
        return true;
    }
    return false; 

}
