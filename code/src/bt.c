/*
    bt.c
    Functions for bluetooth setup and control of the device
*/

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/services/bas.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/logging/log.h>

#include "bt.h"
#include "modes.h"
#include "common.h"
#include "config.h"
#include "pm.h"
#include "led_strip.h"
#include "nvs_storage.h"
#include <zephyr/drivers/gpio.h>

LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

#define BT_COLOR_CONFIG_SIZE 4
#define BT_MODE_SIZE 1
#define BT_POWER_SIZE 1
#define BT_SETTINGS_SIZE 14
#define BT_OFF_TIMER_MINS 5
#define RED_LED_PERIOD_MS 1000

#define BT_UUID_CUSTOM_SERVICE_VAL BT_UUID_128_ENCODE(0xb4e1ba00, 0x7c45, 0x422c, 0x8060, 0x48b6f1640c6a)
#define BT_UUID_MY_CUSTOM_SERVICE BT_UUID_DECLARE_128(BT_UUID_CUSTOM_SERVICE_VAL)

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

static struct k_timer blinkTimer;
struct k_timer btOffTimer;
static struct k_work btAdvertWork;
struct k_work btShutdownWork;

static volatile bool shouldBleBeOn = true;

/**
 * @brief Check that GATTT params are correct
 *
 * @param len number of bytes
 * @param offset write offset
 * @param expected size the characteristic
 *
 * @return 0 if the write is valid, otherwise a BT_GATT_ERR() code to return
 */
static ssize_t checkWriteLen(uint16_t len, uint16_t offset, uint16_t expected)
{
	if (offset != 0) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}
	if (len != expected) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
	}
	return 0;
}

/**
 * @brief callback to toggle LED
 */
static void blinkCallback(struct k_timer *timer_id) {
    static bool ledIsOn = false;
    ledIsOn = !ledIsOn;
    gpio_pin_set_dt(&led, ledIsOn);
}

/**
 * @brief Turn on the blinking Red LED at Period RED_LED_PERIOD
 */
static void redPwmOn(void) {
	if (!device_is_ready(led.port)) {
		return;
	}
    gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
	k_timer_init(&blinkTimer, blinkCallback, NULL);
    k_timer_start(&blinkTimer, K_MSEC(RED_LED_PERIOD_MS / 2), K_MSEC(RED_LED_PERIOD_MS / 2));
}

/**
 * @brief Turn off the blinking Red LED
 */
static void redPwmOff(void) {
	k_timer_stop(&blinkTimer);
    gpio_pin_set_dt(&led, 0);
}

/**
 * @brief GATT write callback for color characteristic
 */
static ssize_t writeColor(struct bt_conn *conn,
				     const struct bt_gatt_attr *attr,
				     const void *buf, uint16_t len, uint16_t offset,
				     uint8_t flags)
{
	const uint8_t *data = buf;

	if (!(flags & BT_GATT_WRITE_FLAG_CMD)) {
		/* Write Request received. Reject it since this Characteristic
		 * only accepts Write Without Response.
		 */
		return BT_GATT_ERR(BT_ATT_ERR_WRITE_REQ_REJECTED);
	}

	ssize_t lenErr = checkWriteLen(len, offset, BT_COLOR_CONFIG_SIZE);
	if (lenErr) {
		return lenErr;
	}
    LOG_DBG("main color set to HSV: %d, HSV2: %d, speed: %d, Brightness: %d\n", data[0], data[1], data[2], data[3]);
    setMainColor(data[0], data[1], data[2], data[3]);

	return len;
}

/**
 * @brief GATT read callback for color characteristic
 */
static ssize_t readColor(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			   void *buf, uint16_t len, uint16_t offset)
{
	//speed changes between modes so it is the only thing that needs to be sent back. 
	// main color and brightness stay
	uint8_t speed = getSpeed();
	uint8_t data[BT_COLOR_CONFIG_SIZE] = {0, 0, speed, 0};

	return bt_gatt_attr_read(conn, attr, buf, len, offset, data,
				 sizeof(data));
}

/**
 * @brief GATT write callback for mode characteristic
 */
static ssize_t writeMode(struct bt_conn *conn,
				     const struct bt_gatt_attr *attr,
				     const void *buf, uint16_t len, uint16_t offset,
				     uint8_t flags)
{
	const uint8_t *data = buf;

	if (!(flags & BT_GATT_WRITE_FLAG_CMD)) {
		/* Write Request received. Reject it since this Characteristic
		 * only accepts Write Without Response.
		 */
		return BT_GATT_ERR(BT_ATT_ERR_WRITE_REQ_REJECTED);
	}

	ssize_t lenErr = checkWriteLen(len, offset, BT_MODE_SIZE);
	if (lenErr) {
		return lenErr;
	}

    LOG_DBG("set mode to : %d\n", data[0]);
    setMode(data[0]);

	return len;
}

/**
 * @brief GATT read callback for mode characteristic
 */
static ssize_t readMode(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			   void *buf, uint16_t len, uint16_t offset)
{
	uint8_t currentMode = getMode();

	return bt_gatt_attr_read(conn, attr, buf, len, offset, &currentMode,
				 sizeof(currentMode));
}


/**
 * @brief GATT write callback for mode characteristic
 */
static ssize_t writePower(struct bt_conn *conn,
				     const struct bt_gatt_attr *attr,
				     const void *buf, uint16_t len, uint16_t offset,
				     uint8_t flags)
{
	const uint8_t *data = buf;

	if (!(flags & BT_GATT_WRITE_FLAG_CMD)) {
		/* Write Request received. Reject it since this Characteristic
		 * only accepts Write Without Response.
		 */
		return BT_GATT_ERR(BT_ATT_ERR_WRITE_REQ_REJECTED);
	}

	ssize_t lenErr = checkWriteLen(len, offset, BT_POWER_SIZE);
	if (lenErr) {
		return lenErr;
	}

    LOG_DBG("set power mode to : %d\n", data[0]);
	switch(data[0]){
		case 1:
			ledStripOff();
			break;
		case 2:
			ledStripOn();
			break;
		case 3:
			k_work_submit(&shutoffWork); //need to call a flag because cant exit bluetooth until this ends
			break;
		default:
			LOG_ERR("error unspecified power mode: %d\n", data[0]);
			break;
	}

	return len;
}

/**
 * @brief GATT read callback for mode characteristic
 */
static ssize_t readPower(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			   void *buf, uint16_t len, uint16_t offset)
{
	uint8_t power = 0;

	return bt_gatt_attr_read(conn, attr, buf, len, offset, &power,
				 sizeof(power));
}

/**
 * @brief GATT write callback for mode characteristic
 */
static ssize_t writeSettings(struct bt_conn *conn,
				     const struct bt_gatt_attr *attr,
				     const void *buf, uint16_t len, uint16_t offset,
				     uint8_t flags)
{
	const uint8_t *data = buf;
	
	if (!(flags & BT_GATT_WRITE_FLAG_CMD)) {
		/* Write Request received. Reject it since this Characteristic
		 * only accepts Write Without Response.
		 */
		return BT_GATT_ERR(BT_ATT_ERR_WRITE_REQ_REJECTED);
	}

	ssize_t lenErr = checkWriteLen(len, offset, BT_SETTINGS_SIZE);
	if (lenErr) {
		return lenErr;
	}

    LOG_DBG("setting 0: %d\n", data[0]);
	LOG_DBG("setting 1: %d\n", data[1]);
	LOG_DBG("setting 2: %d\n", data[2]);
	LOG_DBG("setting 3: %d\n", data[3]);
	LOG_DBG("setting 4: %d\n", data[4]);
	LOG_DBG("setting 5: %d\n", data[5]);
	LOG_DBG("setting 6: %d\n", data[6]);
	LOG_DBG("setting 7: %d\n", data[7]);
	LOG_DBG("setting 8: %d\n", data[8]);
	LOG_DBG("setting 9: %d\n", data[9]);
	LOG_DBG("setting 10: %d\n", data[10]);
	LOG_DBG("setting 11: %d\n", data[11]);
	LOG_DBG("setting 12: %d\n", data[12]);
	LOG_DBG("setting 13: %d\n", data[13]);


	nvsSettings.autoOff0 = ((uint16_t)data[0] << 8) | data[1];
	nvsSettings.autoOn0 = ((uint16_t)data[2] << 8) | data[3];
	nvsSettings.autoOff1 = ((uint16_t)data[4] << 8) | data[5];
	nvsSettings.autoOn1 = ((uint16_t)data[6] << 8) | data[7];
	nvsSettings.audioSense = data[8];
	nvsSettings.defaultMode = data[9];
	nvsSettings.defaultColor = data[10];
	nvsSettings.defaultBrightness = data[11];
	nvsSettings.enBrighterBright = data[12];
	nvsSettings.enWakeFromSound = data[13];

	// Write the populated struct to NVS
	writeNVSSettings(&nvsSettings);

	return len;
}

/**
 * @brief GATT read callback for mode characteristic
 */
static ssize_t readSettings(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			   void *buf, uint16_t len, uint16_t offset)
{
	
	return bt_gatt_attr_read(conn, attr, buf, len, offset, &nvsSettings,
				 sizeof(nvsSettings)); 
}

/**
 * @brief GATT read callback for custom string descriptor
 */
static ssize_t readString(struct bt_conn *conn,
                                     const struct bt_gatt_attr *attr,
                                     void *buf, uint16_t len, uint16_t offset)
{
    const char *description = attr->user_data;

    return bt_gatt_attr_read(conn, attr, buf, len, offset, 
                             description, strlen(description));
}

//advertising struct
static const struct bt_data ad[] = {
	//general advertisment with bluetooth "low energy"
	BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	//list of services advertised
	//Battery level, custom service
	//CTRL click "BT_UUID_BAS_VAL" to see list of services
	BT_DATA_BYTES(BT_DATA_UUID16_ALL, BT_UUID_16_ENCODE(BT_UUID_BAS_VAL)), 
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_CUSTOM_SERVICE_VAL)
};

static const struct bt_data sd[] = {
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};


static const struct bt_uuid_128 color_write_cmd_uuid = BT_UUID_INIT_128(
	BT_UUID_128_ENCODE(0xb4e1ba01,0x7c45,0x422c,0x8060,0x48b6f1640c6a));

static const struct bt_uuid_128 mode_write_cmd_uuid = BT_UUID_INIT_128(
	BT_UUID_128_ENCODE(0xb4e1ba02,0x7c45,0x422c,0x8060,0x48b6f1640c6a));

static const struct bt_uuid_128 settings_cmd_uuid = BT_UUID_INIT_128(
	BT_UUID_128_ENCODE(0xb4e1ba03,0x7c45,0x422c,0x8060,0x48b6f1640c6a)); 

static const struct bt_uuid_128 custom_string_uuid = BT_UUID_INIT_128(
	BT_UUID_128_ENCODE(0xb4e1ba04,0x7c45,0x422c,0x8060,0x48b6f1640c6a));

static const struct bt_uuid_128 power_mode_uuid = BT_UUID_INIT_128(
	BT_UUID_128_ENCODE(0xb4e1ba05,0x7c45,0x422c,0x8060,0x48b6f1640c6a));

/* Primary Service Declaration */
BT_GATT_SERVICE_DEFINE(custom_srv,
	BT_GATT_PRIMARY_SERVICE(BT_UUID_MY_CUSTOM_SERVICE),
	BT_GATT_CHARACTERISTIC(&color_write_cmd_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
			       BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
			       readColor, writeColor, NULL),
    BT_GATT_CHARACTERISTIC(&mode_write_cmd_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
			       BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
			       readMode, writeMode, NULL),
	BT_GATT_CHARACTERISTIC(&settings_cmd_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
			       BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
			       readSettings, writeSettings, NULL), 
    BT_GATT_CHARACTERISTIC(&custom_string_uuid.uuid,
                           BT_GATT_CHRC_READ,
                           BT_GATT_PERM_READ,
                           readString, NULL, CUSTOM_STRING),
	BT_GATT_CHARACTERISTIC(&power_mode_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
			       BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
			       readPower, writePower, NULL), 
);

/**
 * @brief bluetooth shutoff timer expiry callback
 */
static void btOffTimerExpired(struct k_timer *timer_id) {
    k_work_submit(&btShutdownWork);
}


/**
 * @brief Start Bluetooth LE advertising
 *
 * @return ERROR or OK
 */
static int btStartAdvertising(void){
	struct bt_le_adv_param adv_param = BT_LE_ADV_PARAM_INIT(BT_LE_ADV_OPT_CONN | BT_LE_ADV_OPT_SCANNABLE,
		BT_GAP_MS_TO_ADV_INTERVAL(500), BT_GAP_MS_TO_ADV_INTERVAL(1000), NULL);
	int ret = bt_le_adv_start(&adv_param, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
	if (ret == -EALREADY) {
		return OK;
	}
	if(ret) {
		LOG_ERR("advertising failed to start (ret %d)\n", ret);
		return ERROR;
	}
	redPwmOn();
	return OK;
}

/**
 * @brief Callback when BLE connection is established
 */
static void connected(struct bt_conn *conn, uint8_t err)
{
	shouldBleBeOn = true;
	if (err) {
		LOG_ERR("Connection failed, err 0x%02x %s\n", err, bt_hci_err_to_str(err));
	} else {
		LOG_DBG("Connected\n");
		setMode(MODE_BLUETOOTH_CONNECTED);
	}
	redPwmOff();
	//restart disconnect timeout
	k_timer_start(&btOffTimer, K_MINUTES(BT_OFF_TIMER_MINS), K_NO_WAIT);
}

/**
 * @brief Callback when BLE connection is lost
 */
static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	LOG_ERR("Disconnected, reason 0x%02x %s\n", reason, bt_hci_err_to_str(reason));
	/* advertising is restarted from connectionRecycled() once the connection object is freed */
	if(shouldBleBeOn){
		setMode(MODE_BLUETOOTH_DISCONNECTED);
	}
}

/**
 * @brief Callback when a connection object has been returned to the pool
 *
 */
static void connectionRecycled(void)
{
	if(shouldBleBeOn){
		k_work_submit(&btAdvertWork);
	}
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
	.recycled = connectionRecycled,
};


/**
 * @brief Callback when Bluetooth is ready. Starts advertising.
 *
 * @param err 0 on success, negative errno if bt_enable failed
 */
static void btReady(int err){
	if (err) {
		LOG_ERR("Bluetooth init failed (err %d)\n", err);
		return;
	}
	LOG_DBG("Bluetooth ready\n");

	if (btStartAdvertising() != OK) {
		LOG_ERR("bt advertising fail\n");
		return;
	}
	LOG_DBG("started advertising Bluetooth\n");
}

/**
 * @brief Stop Bluetooth LE advertising
 *
 * @return ERROR or OK
 */
static int btStopAdvertising(void){
	int ret = bt_le_adv_stop();
    if (ret) {
        LOG_ERR("advertising failed to stop (ret %d)\n", ret);
		return ERROR;
    }
	redPwmOff();
	return OK;
}

/**
 * @brief fully power off bluetooth
 *
 * @return ERROR or OK
 */
int btShutdown(void){
	shouldBleBeOn = false;
	k_work_cancel(&btAdvertWork);
	btStopAdvertising();
	int ret = bt_disable();
    if (ret) {
        LOG_ERR("bt shutdown failed (ret %d)\n", ret);
		return ERROR;
    }
	return OK;
}

/**
 * @brief Callback when BLE connection is lost
 *
 * @param work unused
 */
static void restartAdvertCallback(struct k_work *work)
{
	if (!shouldBleBeOn) {
		return;
	}
	if (btStartAdvertising() == OK) {
		LOG_DBG("Advertising restarted \n");
	}
}

/**
 * @brief Callback to fully shutoff bluetooth
 */
static void btShutdownCallback(struct k_work *work)
{
	btShutdown();
}

/**
 * @brief Initialize Bluetooth stack. Advertising starts from btReady() once the stack is up.
 *
 * @return ERROR or OK
 */
int btInit(void){
	LOG_DBG("Bluetooth init\n");
	int err;
	
	//err = bt_enable(NULL); //make NULL to block until ready

	/* init callbacks */
	k_work_init(&btAdvertWork, restartAdvertCallback);
	k_work_init(&btShutdownWork, btShutdownCallback);

	err = bt_enable(btReady);

	//shutoff bluetooth after BT_OFF_TIMER_MINS
	k_timer_start(&btOffTimer, K_MINUTES(BT_OFF_TIMER_MINS), K_NO_WAIT);
	if (err) {
		LOG_ERR("Bluetooth init failed (err %d)\n", err);
		return err;
	}
	return OK;
}

K_TIMER_DEFINE(btOffTimer, btOffTimerExpired, NULL);