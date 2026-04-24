/*
    mic.h
    Functions to control the PDM microphone MP34DT01
*/
#ifndef SRC_MIC_H_
#define SRC_MIC_H_

#include <stdint.h>

extern k_tid_t const micThreadID;

int micInit(void);
int micOff(void);
int micOn(void);

int32_t getAmplitude(void);
//bool wasClapDetected(void);

#endif /* SRC_MIC_H_  */
