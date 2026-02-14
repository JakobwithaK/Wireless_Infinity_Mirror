#ifndef SRC_PM_H_
#define SRC_PM_H_

#include <zephyr/kernel.h>


extern k_tid_t const pmThreadID; //only needed here if something wants to kill/ suspend the thread for some reason
extern struct k_work shutoff_work;

int initMic(void);
int micoff();
void setfullShutOff(struct k_work *work);


#endif /* SRC_PM_H_ */
