/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/pm/pm.h>
#include <zephyr/pm/device.h>
#include <zephyr/logging/log.h>
#include "common.h"
#include "modes.h"
#include "batt.h"
#include "bt.h"
#include "led_strip.h"
#include "pm.h"
#include "nvs_storage.h"
#include "mic.h"

LOG_MODULE_REGISTER(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

#define BT_SLEEP_TIME_MS   1000

int main(void){

	LOG_DBG("starting Infinity Mirror...\n");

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
		k_msleep(BT_SLEEP_TIME_MS); 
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

	//setup callbacks for work
	k_work_init(&btAdvertWork, restartAdvertCallback);
	k_work_init(&btShutdownWork, btShutdownCallback);
	k_work_init(&shutoff_work, fullShutOffWork);
	k_work_init(&incrementModeWork, incrementMode);

	// Start the mode thread and pm thread now that we are ready
    k_sem_give(&modeThreadSem);
	k_sem_give(&pmThreadSem);
	LOG_DBG("started Mode and Power thread\n");
	return 0;
}
