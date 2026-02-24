/*
    pm.c
    power management file. Contains functions to turn on and off certain components 
    and enable/disable low power modes.
*/
#ifndef SRC_PM_H_
#define SRC_PM_H_

#include <zephyr/kernel.h>

extern k_tid_t const pmThreadID; //TODO only needed here if something wants to kill/ suspend the thread for some reason
extern struct k_work shutoff_work;
extern struct k_sem pmThreadSem;

void fullShutOffWork(struct k_work *work);

#endif /* SRC_PM_H_ */