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
#include <zephyr/bluetooth/services/bas.h>
//#include <zephyr/bluetooth/services/ias.h>
#include <zephyr/bluetooth/hci.h> //TODO why




#include "bt.h"
#include "modes.h"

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

	ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_ACTIVE);
	if (ret < 0) {
		return -1;
	}
	return 0;
}



int main(void)
{

	if (init_gpio() != 0){
		printk("gpio init fail\n");
		return 0;
	}
	
	if (btInit() != 0){
		printk("bt init fail\n");
		return 0;
	}

	if (ledStripInit() != 0){ //TODO can move this into the thread and get rid of sempahore
		printk("LED strip init fail\n");
		return 0;
	}

	while(!isBtReady()){
		printk("Bluetooth not ready\n");
		k_msleep(SLEEP_TIME_MS);
	}

	if(btStartAdvertising() != 0){
		printk("bt advertising fail\n");
		return 0;
	}
	printk("started advertising Bluetooth\n");

	
	

	// 3. Start the exec thread now that we are ready
    k_sem_give(&strip_ready_sem);
	printk("started Mode thread\n");

	int batteryLevel = 80;

	while (1) {
		if(batteryLevel < 25){
			batteryLevel = 100;
		}else{
			batteryLevel--;
		}
		bt_bas_set_battery_level(batteryLevel);
		k_sleep(K_MSEC(1000)); // I can just return here if I need
	}
	return 0;
}
