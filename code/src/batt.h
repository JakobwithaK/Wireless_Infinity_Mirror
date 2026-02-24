/*
    batt.h
    This file initializes battery measurement via ADC on VDDH
*/

#ifndef SRC_BATT_H_
#define SRC_BATT_H_

#define MIN_LED_MVOLTAGE 3300
#define MAX_LED_MVOLTAGE 4200
#define MIN_CHARGING_MVOLTAGE 4500

int battVoltageInit(void);
int getBattVoltage(void);


#endif /* SRC_BATT_H_ */