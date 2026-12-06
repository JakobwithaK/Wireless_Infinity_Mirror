/*
    bt.h
    Functions for bluetooth setup and control of the device
*/

#ifndef SRC_BT_H_
#define SRC_BT_H_

#include <zephyr/kernel.h>

extern struct k_work btShutdownWork;

int btInit(void);
int btShutdown(void);


#endif /* SRC_BT_H_ */