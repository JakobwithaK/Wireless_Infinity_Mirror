/*
    bt.h
    Functions for bluetooth setup and control of the device
*/

#ifndef SRC_BT_H_
#define SRC_BT_H_

#include <zephyr/kernel.h>

extern struct k_work btAdvertWork;
extern struct k_work btShutdownWork;

int btInit(void);
int isBtReady(void);
int btStartAdvertising(void);
//int btStopAdvertising(void);
int btShutdown(void);

void restartAdvertCallback(struct k_work *work);
void btShutdownCallback(struct k_work *work);


#endif /* SRC_BT_H_ */