#ifndef SRC_PM_H_
#define SRC_PM_H_

extern k_tid_t const pmThreadID; //only needed here if something wants to kill/ suspend the thread for some reason

int initMic(void);
void fullShutOff(void);


#endif /* SRC_PM_H_ */
