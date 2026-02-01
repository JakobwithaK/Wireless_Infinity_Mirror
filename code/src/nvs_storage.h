#ifndef SRC_NVS_STORAGE_H_
#define SRC_NVS_STORAGE_H_

#include <zephyr/kernel.h>
#include <stdint.h>

extern struct user_settings nvs_settings;

struct user_settings {
    uint8_t autoOff0;  //minutes
    uint8_t autoOn0; //minutes
    uint8_t autoOff1; //minutes
    uint8_t autoOn1; //minutes
    uint8_t audioSense;
    uint8_t defaultMode;
    uint8_t defaultColor;
    uint8_t defaultBrightness;
    uint8_t enBirghterBright;
    uint8_t enWakeFromSound;
};
#define SETTINGS_STRUCT_ID 1

int nvsStorageInit(void);
void writeNVSSettings(struct user_settings *data);

#endif /* SRC_NVS_STORAGE_H_ */
