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
    struct adc_sequence sequence = {
        .buffer = &buf,
        .buffer_size = sizeof(buf),
    };
    adc_sequence_init_dt(&vddh_chan, &sequence);
    if(adc_read(vddh_chan.dev, &sequence)< 0){
        LOG_DBG("ADC read error");
        return ERROR;
    }

    // Convert raw ADC value to millivolts 
    int32_t val_mv = buf;
    if(adc_raw_to_millivolts_dt(&vddh_chan, &val_mv) < 0){
        LOG_DBG("ADC conversion error");
        return ERROR;
    }

    // internal 1/5 divider
    int32_t vddh_actual = val_mv * 5;

    LOG_DBG("VDDH: %d mV\n", vddh_actual);
    return vddh_actual;
}

/**
 * @brief checks the voltage on VDDH to see if we are charging
 * 
 * @return true or false
 */
bool isCharging(){
    int32_t voltage = getBattVoltage();
    if(voltage > 4500){
        return true;
    }
    return false; 

}
