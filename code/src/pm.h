#ifndef SRC_PM_H_
#define SRC_PM_H_

#include <zephyr/kernel.h>


extern k_tid_t const pmThreadID; //TODO only needed here if something wants to kill/ suspend the thread for some reason
extern struct k_work shutoff_work;
extern struct k_sem pm_thread_sem;

int initMic(void);
int micoff();
void setfullShutOff(struct k_work *work);


#endif /* SRC_PM_H_ */
