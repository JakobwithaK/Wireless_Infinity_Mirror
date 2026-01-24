#include <zephyr/kernel.h>
#include <zephyr/drivers/adc.h>
#include "batt.h"

/* Get ADC configuration from devicetree */
static const struct adc_dt_spec vddh_chan = ADC_DT_SPEC_GET_BY_IDX(DT_PATH(zephyr_user), 0);


//Initialize battery measurement
//return 0 on success, negative for failure
int battVoltageInit(void){
    // Initialize ADC channel
    return adc_channel_setup_dt(&vddh_chan);
    
}

// get the voltage on VDDH pin
// return voltage in mV
int32_t getBattVoltage(void){
    int16_t buf;
    struct adc_sequence sequence = {
        .buffer = &buf,
        .buffer_size = sizeof(buf),
    };
    adc_sequence_init_dt(&vddh_chan, &sequence);
    adc_read(vddh_chan.dev, &sequence);

    // Convert raw ADC value to millivolts 
    int32_t val_mv = buf;
    adc_raw_to_millivolts_dt(&vddh_chan, &val_mv);

    // internal 1/5 divider
    int32_t vddh_actual = val_mv * 5;

    printk("VDDH: %d mV\n", vddh_actual);
    return vddh_actual;
}