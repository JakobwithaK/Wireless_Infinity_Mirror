#ifndef SRC_BT_H_
#define SRC_BT_H_

#include <zephyr/kernel.h>


int btInit(void);
int isBtReady(void);
int btStartAdvertising(void);
int btStopAdvertising(void);
int btShutdown(void);
int initRedPwm(void);

void restart_adv_handler(struct k_work *work);
extern struct k_work adv_work;

#endif /* SRC_BT_H_ */

