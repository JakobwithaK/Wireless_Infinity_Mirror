/*
    nvs_storage.c
    Non-Volatile Storage driver for persisting configuration to flash
*/

#include <zephyr/kernel.h>
#include <zephyr/fs/nvs.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>
#include "common.h"
#include "nvs_storage.h"

LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

#define SECTOR_COUNT 5

struct user_settings nvsSettings;
/* NVS mount point */
static struct nvs_fs fs;

/**
 * @brief Write data to NVS
 * 
 * @param data. Struct to pass data into
 */
void writeNVSSettings(struct user_settings *data) {
    // nvs_write handles the erase then write logic and wear leveling
    int rc = nvs_write(&fs, SETTINGS_STRUCT_ID, data, sizeof(struct user_settings));
    if (rc < 0) {
        LOG_ERR("Error saving: %d\n", rc);
    } else {
        LOG_DBG("Saved %d bytes\n", rc);
    }
}

/**
 * @brief Read data from NVS
 * 
 * @param data. Struct return settings from
 */
static void readNVSSettings(struct user_settings *data) {
    int rc = nvs_read(&fs, SETTINGS_STRUCT_ID, data, sizeof(struct user_settings));
    
    if (rc == -ENOENT) {
        // This happens if the ID doesn't exist yet (first boot)
        LOG_DBG("No settings found, applying defaults...\n");
        data->autoOff0 = 30;              // 30 minutes
        data->autoOn0 = 0;                
        data->autoOff1 = 0;              
        data->autoOn1 = 0;               
        data->audioSense = 100;            
        data->defaultMode = 0;            // MODE_RAINBOW_FADE
        data->defaultColor = 0;           // Red 
        data->defaultBrightness = 200;     
        data->enBrighterBright = 0;       // Enable brightness boost
        data->enWakeFromSound = 0;        // Enable wake from sound
    } else if (rc > 0) {
        LOG_DBG("Settings loaded successfully!\n");
        unsigned char* byte_ptr = (unsigned char*)data;
        for(int i =0; i < sizeof(data); i++){
            LOG_DBG("%02X ", byte_ptr[i]);
        }
    }
    else{
        LOG_ERR("Settings load failed\n");
    }
    
}

/**
 * @brief Initialize NVS storage
 * 
 * @return ERROR or OK
 */
int nvsStorageInit(void)
{
    int ret;
    struct flash_pages_info info;
    
    // Get the storage partition from devicetree
    fs.flash_device = FIXED_PARTITION_DEVICE(storage_partition);
    fs.offset = FIXED_PARTITION_OFFSET(storage_partition);
    
    ret = flash_get_page_info_by_offs(fs.flash_device, fs.offset, &info);
    
    fs.sector_size = info.size;
    fs.sector_count = SECTOR_COUNT; 

    ret = nvs_mount(&fs);
    if (ret) {
        LOG_ERR("NVS mount failed: %d\n", ret);
        return ERROR;
    }
    readNVSSettings(&nvsSettings);
    return OK;
}
