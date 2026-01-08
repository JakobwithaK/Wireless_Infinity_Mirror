#ifndef SRC_BT_H_
#define SRC_BT_H_

#include <zephyr/kernel.h>

int btInit(void);
int isBtReady(void);
int btStartAdvertising(void);

#endif /* SRC_BT_H_ */
