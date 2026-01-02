/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/services/bas.h>
//#include <zephyr/bluetooth/services/ias.h>
#include <zephyr/bluetooth/hci.h> //TODO why

#include <zephyr/drivers/led_strip.h>

#include <zephyr/device.h>

/* 1000 msec = 1 sec */
#define SLEEP_TIME_MS   1000

/* The devicetree node identifier for the "led0" alias. */
#define LED0_NODE DT_ALIAS(led0)

/*
 * A build error on this line means your board is unsupported.
 * See the sample documentation for information on how to fix this.
 */
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED0_NODE, gpios);
//////////////// WS2812B//////////////// 
#define STRIP_NODE		DT_ALIAS(led_strip)
#define LED_UPDATE_DELAY 50 //delay between LED updates in ms
#define DELAY_TIME K_MSEC(LED_UPDATE_DELAY)

#define LED_BRIGHTNESS 20 //1 - 255

#if DT_NODE_HAS_PROP(DT_ALIAS(led_strip), chain_length)
#define STRIP_NUM_PIXELS	DT_PROP(DT_ALIAS(led_strip), chain_length)
#else
#error Unable to determine length of LED strip
#endif

static const struct device *const strip = DEVICE_DT_GET(STRIP_NODE);

struct led_rgb pixels[STRIP_NUM_PIXELS];

#define RGB(_r, _g, _b) { .r = (_r), .g = (_g), .b = (_b) }

//example list of colors
/*static const struct led_rgb colors[] = {
	RGB(LED_BRIGHTNESS, 0x00, 0x00), // red 
	RGB(0x00, LED_BRIGHTNESS, 0x00), // green 
	RGB(0x00, 0x00, LED_BRIGHTNESS), // blue 
}; */

//////////////// WS2812B//////////////////


volatile bool ble_ready = false;
uint8_t battery_level = 100;
static uint8_t bt_rgb_array[3] = { 50, 0, 0 };

/* Custom Service Variables */
#define BT_UUID_CUSTOM_SERVICE_VAL BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef0)
#define BT_UUID_MY_CUSTOM_SERVICE BT_UUID_DECLARE_128(BT_UUID_CUSTOM_SERVICE_VAL)

//advertising struct
static const struct bt_data ad[] = {
	//general advertisment with bluetooth "low energy"
	BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	//list of services advertised
	//Battery level, custom service
	//TODO CTRL click to see list of services
	BT_DATA_BYTES(BT_DATA_UUID16_ALL, BT_UUID_16_ENCODE(BT_UUID_BAS_VAL)), 
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_CUSTOM_SERVICE_VAL)
};

static ssize_t write_without_rsp_vnd(struct bt_conn *conn,
				     const struct bt_gatt_attr *attr,
				     const void *buf, uint16_t len, uint16_t offset,
				     uint8_t flags)
{
	uint8_t *value = attr->user_data;

	if (!(flags & BT_GATT_WRITE_FLAG_CMD)) {
		/* Write Request received. Reject it since this Characteristic
		 * only accepts Write Without Response.
		 */
		return BT_GATT_ERR(BT_ATT_ERR_WRITE_REQ_REJECTED);
	}

	if (offset + len > 3) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}

	memcpy(value + offset, buf, len);
	value[offset + len] = 0;

	//TODO good practice to set pixels in here?
	//Clear all pixels 
	memset(pixels, 0x00, sizeof(pixels));
	for (int i = 1; i < STRIP_NUM_PIXELS; i++) { //skip 0
		// Set current pixel to custom color
		pixels[i].r = bt_rgb_array[0]; 
		pixels[i].g = bt_rgb_array[1];
		pixels[i].b = bt_rgb_array[2];
		
	}
	led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);

	return len;
}
static ssize_t read_signed(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			   void *buf, uint16_t len, uint16_t offset)
{
	const char *value = attr->user_data;

	return bt_gatt_attr_read(conn, attr, buf, len, offset, value,
				 sizeof(bt_rgb_array));
}

static ssize_t read_user_description(struct bt_conn *conn,
                                     const struct bt_gatt_attr *attr,
                                     void *buf, uint16_t len, uint16_t offset)
{
    // The 'user_data' contains the string defined in the macro below
    const char *description = attr->user_data;

    return bt_gatt_attr_read(conn, attr, buf, len, offset, 
                             description, strlen(description));
}

static const struct bt_uuid_128 vnd_write_cmd_uuid = BT_UUID_INIT_128(
	//BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef4));
	BT_UUID_128_ENCODE(0x000000001,0x1212,0xEFDE,0x1523,0x785FEABCD123));

/* Vendor Primary Service Declaration */
BT_GATT_SERVICE_DEFINE(custom_srv,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_MY_CUSTOM_SERVICE),
	BT_GATT_CHARACTERISTIC(&vnd_write_cmd_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
			       BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
			       read_signed, write_without_rsp_vnd, &bt_rgb_array),
	BT_GATT_DESCRIPTOR(BT_UUID_GATT_CUD, BT_GATT_PERM_READ, 
                       read_user_description, NULL, "LED Array"),
);




void bt_ready(int err){
	if (err) {
		printk("Bluetooth en return (err %d)\n", err);
	}
	printk("Bluetooth ready\n");
	ble_ready=true;
}

int init_ble(void){
	printk("Bluetooth init\n");
	int err;
	err = bt_enable(bt_ready);
	if (err) {
		printk("Bluetooth init failed (err %d)\n", err);
		return err;
	}
	return 0;
}

int init_gpio(void){
	int ret;
	

	if (!gpio_is_ready_dt(&led)) {
		return -1;
	}

	ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_ACTIVE);
	if (ret < 0) {
		return -1;
	}
	return 0;
}
static void connected(struct bt_conn *conn, uint8_t err)
{
	if (err) {
		printk("Connection failed, err 0x%02x %s\n", err, bt_hci_err_to_str(err));
	} else {
		printk("Connected\n");
	}
}
static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	printk("Disconnected, reason 0x%02x %s\n", reason, bt_hci_err_to_str(reason));
}

/*static void alert_stop(void)
{
	printk("Alert stopped\n");
}

static void alert_start(void)
{
	printk("Mild alert started\n");
}

static void alert_high_start(void)
{
	printk("High alert started\n");
}*/

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
};

/*BT_IAS_CB_DEFINE(ias_callbacks) = {
	.no_alert = alert_stop,
	.mild_alert = alert_start,
	.high_alert = alert_high_start,
};*/





int main(void)
{
	int ret;
	//bool led_state = true;

	if (init_gpio() != 0){
		printk("gpio init fail\n");
		return 0;
	}
	init_ble();
	while(!ble_ready){
		printk("Bluetooth not ready\n");
		k_msleep(SLEEP_TIME_MS);
	}

	//start advertising											// v area for second advertising array
	ret = bt_le_adv_start(BT_LE_ADV_CONN_NAME, ad, ARRAY_SIZE(ad), NULL, 0);
	if(ret) {
		printk("advertising failed to start (ret %d)\n", ret);
		return 0;
	}


	if (device_is_ready(strip)) {
		printf("Found LED strip device %s", strip->name);
	} else {
		printf("LED strip device %s is not ready", strip->name);
		return 0;
	}

	//set LED strip to default color
	memset(pixels, 0x00, sizeof(pixels));
	for (int i = 1; i < STRIP_NUM_PIXELS; i++) { //skip 0
		// Set current pixel to custom color
		pixels[i].r = bt_rgb_array[0]; 
		pixels[i].g = bt_rgb_array[1];
		pixels[i].b = bt_rgb_array[2];
		
	}
	led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
	//rainbowmode
	int step = 5;
	int max_bright =50;
	int i;
	int rainbowDelay = 100;

	while (1) {
		/*ret = gpio_pin_toggle_dt(&led);
		if (ret < 0) {
			return 0;
		}

		led_state = !led_state;
		printf("LED state: %s\n", led_state ? "ON" : "OFF");*/

		/*if(battery_level < 25){
			battery_level = 100;
		}else{
			battery_level--;
		}
		bt_bas_set_battery_level(battery_level);*/
		//k_msleep(SLEEP_TIME_MS);

		//Clear all pixels 
		/*memset(pixels, 0x00, sizeof(pixels));
		for (int i = 1; i < STRIP_NUM_PIXELS; i++) { //skip 0
			// Set current pixel to custom color
			pixels[i].r = bt_rgb_array[0]; 
			pixels[i].g = bt_rgb_array[1];
			pixels[i].b = bt_rgb_array[2];
			
		}
		led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
		k_sleep(DELAY_TIME);*/

		
		//Rainbow mode
		
		//Clear all pixels 
		memset(pixels, 0x00, sizeof(pixels));
		// Phase 1: Red to Yellow (Green increases)
        for(i = 0; i <= max_bright; i += step) {
			bt_rgb_array[1] = i;
            for (int i = 1; i < STRIP_NUM_PIXELS; i++) { //skip 0
				// Set current pixel to custom color
				pixels[i].r = bt_rgb_array[0]; 
				pixels[i].g = bt_rgb_array[1];
				pixels[i].b = bt_rgb_array[2];
			}
			led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
            k_sleep(K_MSEC(rainbowDelay));
        }

        // Phase 2: Yellow to Green (Red decreases)
        for(i = max_bright; i >= 0; i -= step) {
            bt_rgb_array[0] = i;
            for (int i = 1; i < STRIP_NUM_PIXELS; i++) { //skip 0
				// Set current pixel to custom color
				pixels[i].r = bt_rgb_array[0]; 
				pixels[i].g = bt_rgb_array[1];
				pixels[i].b = bt_rgb_array[2];
			}
			led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
            k_sleep(K_MSEC(rainbowDelay));
        }

        // Phase 3: Green to Cyan (Blue increases)
        for(i = 0; i <= max_bright; i += step) {
            bt_rgb_array[2] = i;
            for (int i = 1; i < STRIP_NUM_PIXELS; i++) { //skip 0
				// Set current pixel to custom color
				pixels[i].r = bt_rgb_array[0]; 
				pixels[i].g = bt_rgb_array[1];
				pixels[i].b = bt_rgb_array[2];
			}
			led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
            k_sleep(K_MSEC(rainbowDelay));
        }

        // Phase 4: Cyan to Blue (Green decreases)
        for(i =max_bright; i >= 0; i -= step) {
            bt_rgb_array[1] = i;
            for (int i = 1; i < STRIP_NUM_PIXELS; i++) { //skip 0
				// Set current pixel to custom color
				pixels[i].r = bt_rgb_array[0]; 
				pixels[i].g = bt_rgb_array[1];
				pixels[i].b = bt_rgb_array[2];
			}
			led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
            k_sleep(K_MSEC(rainbowDelay));
        }

        // Phase 5: Blue to Magenta (Red increases)
        for(i = 0; i <= max_bright; i += step) {
            bt_rgb_array[0] = i;
            for (int i = 1; i < STRIP_NUM_PIXELS; i++) { //skip 0
				// Set current pixel to custom color
				pixels[i].r = bt_rgb_array[0]; 
				pixels[i].g = bt_rgb_array[1];
				pixels[i].b = bt_rgb_array[2];
			}
			led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
            k_sleep(K_MSEC(rainbowDelay));
        }

        // Phase 6: Magenta to Red (Blue decreases)
        for(i = max_bright; i >= 0; i -= step) {
            bt_rgb_array[2] = i;
            for (int i = 1; i < STRIP_NUM_PIXELS; i++) { //skip 0
				// Set current pixel to custom color
				pixels[i].r = bt_rgb_array[0]; 
				pixels[i].g = bt_rgb_array[1];
				pixels[i].b = bt_rgb_array[2];
			}
			led_strip_update_rgb(strip, pixels, STRIP_NUM_PIXELS);
            k_sleep(K_MSEC(rainbowDelay));
        }

	}
	return 0;
}
