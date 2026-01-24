#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/services/bas.h>
//#include <zephyr/bluetooth/services/ias.h>
#include <zephyr/bluetooth/hci.h> //TODO why
#include "bt.h"
#include "modes.h"

#define BT_COLOR_SIZE 3 //TODO name
volatile bool bleReady = false;
#define BT_MODE_SIZE 1

//TODO make this actually correct
#define BT_UUID_CUSTOM_SERVICE_VAL BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef0)
#define BT_UUID_MY_CUSTOM_SERVICE BT_UUID_DECLARE_128(BT_UUID_CUSTOM_SERVICE_VAL)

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

	if (offset + len > BT_COLOR_SIZE) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}
    printk("main color set to R: %d, G: %d, B: %d\n", data[0], data[1], data[2]);
    setMainColor(data[0], data[1], data[2]);

	return len;
}

/**
 * @brief GATT read callback for color characteristic
 */
static ssize_t readColor(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			   void *buf, uint16_t len, uint16_t offset)
{
	uint8_t *color = getMainColor();

	return bt_gatt_attr_read(conn, attr, buf, len, offset, color,
				 BT_COLOR_SIZE);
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

	if (offset + len > BT_MODE_SIZE) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}

    printk("set mode to : %d\n", data[0]);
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
	//TODO CTRL click to see list of services
	BT_DATA_BYTES(BT_DATA_UUID16_ALL, BT_UUID_16_ENCODE(BT_UUID_BAS_VAL)), 
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_CUSTOM_SERVICE_VAL)
};

//TODO make this actually correct
static const struct bt_uuid_128 color_write_cmd_uuid = BT_UUID_INIT_128(
	//BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef4));
	BT_UUID_128_ENCODE(0x00000001,0x1212,0xEFDE,0x1523,0x785FEABCD123));

static const struct bt_uuid_128 mode_write_cmd_uuid = BT_UUID_INIT_128(
	//BT_UUID_128_ENCODE(0x12345678, 0x1234, 0x5678, 0x1234, 0x56789abcdef4));
	BT_UUID_128_ENCODE(0x00000002,0x1212,0xEFDE,0x1523,0x785FEABCD123));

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

    //BT send string
	BT_GATT_DESCRIPTOR(BT_UUID_GATT_CUD, BT_GATT_PERM_READ, 
                       readString, NULL, "LED Array"),
);

/**
 * @brief Callback when BLE connection is established
 */
static void connected(struct bt_conn *conn, uint8_t err)
{
	if (err) {
		printk("Connection failed, err 0x%02x %s\n", err, bt_hci_err_to_str(err));
	} else {
		printk("Connected\n");
	}
}


/* 1. Define the work structure */
struct k_work adv_work;

/* 2. Define the function that actually starts advertising */
void restart_adv_handler(struct k_work *work)
{
    // A small delay to let the stack breathe
    k_sleep(K_MSEC(10)); 
    
    bt_le_adv_stop();
	struct bt_le_adv_param adv_param = BT_LE_ADV_PARAM_INIT(BT_LE_ADV_OPT_CONN | BT_LE_ADV_OPT_USE_NAME, 0x0640, 0x0C80, NULL); // 1 to 2 second advertising interval
    int err = bt_le_adv_start(&adv_param, ad, ARRAY_SIZE(ad), NULL, 0);
    if (err) {
        printk("Restart failed: %d\n", err);
    } else {
        printk("Advertising restarted successfully\n");
    }
}

/**
 * @brief Callback when BLE connection is lost
 */
static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	printk("Disconnected, reason 0x%02x %s\n", reason, bt_hci_err_to_str(reason));
	// start advertising again
	k_work_submit(&adv_work);
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
};


/**
 * @brief Callback when Bluetooth is ready
 */
static void btReady(int err){
	if (err) {
		printk("Bluetooth en return (err %d)\n", err);
	}
	printk("Bluetooth ready\n");
	bleReady=true;
}


/**
 * @brief Initialize Bluetooth stack
 *
 * @return 0 on success, negative error code on failure
 */
int btInit(void){
	printk("Bluetooth init\n");
	int err;
	err = bt_enable(btReady); 
    //err = bt_enable(NULL); //make NULL to block until ready
	if (err) {
		printk("Bluetooth init failed (err %d)\n", err);
		return err;
	}
	return 0;
}

/**
 * @brief Check if Bluetooth is ready
 *
 * @return 1 if ready, 0 otherwise
 */
int isBtReady(void){
	return bleReady;
}

/**
 * @brief Start Bluetooth LE advertising
 *
 * @return 0 on success, -1 on failure
 */
int btStartAdvertising(void){
	//start advertising											// v area for second advertising array
    //int ret = bt_le_adv_start(BT_LE_ADV_CONN_NAME, ad, ARRAY_SIZE(ad), NULL, 0);
	struct bt_le_adv_param adv_param = BT_LE_ADV_PARAM_INIT(BT_LE_ADV_OPT_CONN | BT_LE_ADV_OPT_USE_NAME, 0x0640, 0x0C80, NULL); // 1 to 2 second advertising interval
    int ret = bt_le_adv_start(&adv_param, ad, ARRAY_SIZE(ad), NULL, 0);
	if(ret) {
		printk("advertising failed to start (ret %d)\n", ret);
		return -1;
	}
    return 0;
}