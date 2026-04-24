#ifndef SRC_MODES_H_
#define SRC_MODES_H_


extern struct k_sem modeThreadSem;
extern k_tid_t const modeThreadID; //only needed here if something wants to kill/ suspend the thread for some reason
extern struct k_work incrementModeWork;

void setMainColor(uint8_t hsv, uint8_t hsv2, uint8_t speed, uint8_t brightness);
uint8_t getSpeed(void);
void incrementMode(struct k_work *work);
void setMode(uint8_t mode);
uint8_t getMode(void);
#endif /* SRC_BT_H_ */