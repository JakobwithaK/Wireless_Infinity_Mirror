#ifndef SRC_MODES_H_
#define SRC_MODES_H_


extern struct k_sem strip_ready_sem;
extern k_tid_t const modeThreadID; //only needed here if something wants to kill/ suspend the thread for some reason
extern struct k_work set_mode_work;

void setMainColor(uint8_t red, uint8_t green, uint8_t blue);
uint8_t getSpeed(void);
void incrementMode(struct k_work *work);
void setMode(int mode);
uint8_t getMode(void);
int micInit(void);
#endif /* SRC_BT_H_ */