#ifndef SRC_BT_H_
#define SRC_BT_H_

#include <zephyr/kernel.h>


int btInit(void);
int isBtReady(void);
int btStartAdvertising(void);
int btStopAdvertising(void);
int btShutdown(void);

void restart_adv_handler(struct k_work *work);
void btShutdownCallback(struct k_work *work);
extern struct k_work bt_adv_work;
extern struct k_work bt_shutdown_work;

#endif /* SRC_BT_H_ */

