#ifndef SRC_MODES_H_
#define SRC_MODES_H_


extern struct k_sem strip_ready_sem;
extern k_tid_t const modeThreadID; //only needed here if something wants to kill/ suspend the thread for some reason

int ledStripInit(void);
void modeExec();
void modeInit(int mode);

void setMainColor(uint8_t red, uint8_t green, uint8_t blue);
uint8_t* getMainColor(void);

void setMode(int mode);
int getMode();
#endif /* SRC_BT_H_ */