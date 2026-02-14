/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/pm/pm.h>
#include <zephyr/pm/device.h>

//#include <zephyr/bluetooth/services/ias.h>
#include <zephyr/bluetooth/hci.h> //TODO why
#include <zephyr/logging/log.h>
#include "common.h"
LOG_MODULE_REGISTER(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

#include "modes.h"
#include "batt.h"
#include "bt.h"
#include "led_strip.h"
#include "pm.h"
#include "nvs_storage.h"
#include "mic.h"



/* 1000 msec = 1 sec */
#define SLEEP_TIME_MS   1000

/* The devicetree node identifier for the "led0" alias. */
#define LED0_NODE DT_ALIAS(led0)

/*
 * A build error on this line means your board is unsupported.
 * See the sample documentation for information on how to fix this.
 */
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED0_NODE, gpios);

//////////////// WS2812B//////////////////
uint8_t battery_level = 100;


int init_gpio(void){
	int ret;
	

	if (!gpio_is_ready_dt(&led)) {
		return -1;
	}

	ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
	if (ret < 0) {
		return -1;
	}
	return 0;
}



int main(void)
{
	LOG_DBG("starting...\n");
	if (init_gpio() != 0){ //TODO add red LED. blink for bluetooth or something?
		LOG_DBG("gpio init fail\n");
		return 0;
	}

	if(nvsStorageInit() != OK){ //needs to be early
		LOG_DBG("nvs Init failed\n");
		return 0;
	}

	if (btInit() != OK){
		LOG_DBG("bt init fail\n");
		return 0;
	}
	LOG_DBG("ledstripinit\n");
	if (ledStripInit() != OK){ 
		LOG_DBG("LED strip init fail\n");
		return 0;
	}
	LOG_DBG("starting bt\n");
	while(!isBtReady()){
		LOG_DBG("Bluetooth not ready\n");
		k_msleep(SLEEP_TIME_MS); //TODO?
	}

	if(btStartAdvertising() != OK){
		LOG_DBG("bt advertising fail\n");
		return 0;
	}
	LOG_DBG("started advertising Bluetooth\n");
	if (battVoltageInit() != OK){
		LOG_DBG("VDDH ADC init failed\n");
		return 0;
	}
	LOG_DBG("starting mic\n");
	if (micInit() != OK){
		LOG_DBG("Mic init failed\n");
		return 0;
	}

	//when adv_work is added to work queue, restart_adv_handler is called when time is available. 
	k_work_init(&adv_work, restart_adv_handler);
	k_work_init(&shutoff_work, setfullShutOff);


	// 3. Start the exec thread now that we are ready
    k_sem_give(&strip_ready_sem);
	LOG_DBG("started Mode thread\n");

	

	while (1) {
		k_sleep(K_MSEC(1000)); // I can just make everything threads and return if I want
	}
	return 0;
}
