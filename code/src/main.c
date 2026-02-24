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

int main(void)
{
	LOG_DBG("starting...\n");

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
	k_work_init(&bt_adv_work, restart_adv_handler);
	k_work_init(&bt_shutdown_work, btShutdownCallback);
	k_work_init(&shutoff_work, setfullShutOff);
	k_work_init(&set_mode_work, incrementMode);


	// Start the mode thread and pm thread now that we are ready
    k_sem_give(&strip_ready_sem);
	k_sem_give(&pm_thread_sem);
	LOG_DBG("started Mode thread\n");

	

	while (1) {
		k_sleep(K_MSEC(1000)); // I can just make everything threads and return if I want
	}
	return 0;
}
