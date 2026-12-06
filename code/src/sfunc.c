/*
 * Copyright (c) 2024 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/logging/log.h>
#include "common.h"
LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

#include <string.h>
#include <zephyr/usb/usbd.h>
#include <zephyr/drivers/usb/udc.h>
#include <zephyr/sys/byteorder.h>
#include "nvs_storage.h"

/*
 * This file implements a simple USB function that answers commands from the
 * host using bulk endpoints.
 */

NET_BUF_POOL_FIXED_DEFINE(sfunc_pool,
			  1, 0, sizeof(struct udc_buf_info), NULL);

UDC_STATIC_BUF_DEFINE(sfunc_buf, 64);

struct sfunc_desc {
	struct usb_if_descriptor if0;
	struct usb_ep_descriptor if0_out_ep;
	struct usb_ep_descriptor if0_in_ep;
	struct usb_desc_header nil_desc;
};

#define SAMPLE_FUNCTION_ENABLED		0

struct sfunc_data {
	struct sfunc_desc *const desc;
	const struct usb_desc_header **const fs_desc;
	atomic_t state;
};

static uint8_t sfunc_get_bulk_out(struct usbd_class_data *const c_data)
{
	struct sfunc_data *data = usbd_class_get_private(c_data);
	struct sfunc_desc *desc = data->desc;

	return desc->if0_out_ep.bEndpointAddress;
}

static uint8_t sfunc_get_bulk_in(struct usbd_class_data *const c_data)
{
	struct sfunc_data *data = usbd_class_get_private(c_data);
	struct sfunc_desc *desc = data->desc;

	return desc->if0_in_ep.bEndpointAddress;
}

#define SFUNC_SETTINGS_SIZE	14
#define SFUNC_CMD_SET		'S'
#define SFUNC_CMD_GET		'G'

static void sfunc_handle_command(struct net_buf *buf)
{
	uint8_t reply[SFUNC_SETTINGS_SIZE];
	size_t reply_len;
	const uint8_t *data = &buf->data[1];

	if (buf->len == 1 + SFUNC_SETTINGS_SIZE && buf->data[0] == SFUNC_CMD_SET) {
		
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

		writeNVSSettings(&nvsSettings);
		LOG_INF("Settings saved");

		memcpy(reply, "OK", 2);
		reply_len = 2;
	} else if (buf->len == 1 && buf->data[0] == SFUNC_CMD_GET) {
		sys_put_be16(nvsSettings.autoOff0, &reply[0]);
		sys_put_be16(nvsSettings.autoOn0, &reply[2]);
		sys_put_be16(nvsSettings.autoOff1, &reply[4]);
		sys_put_be16(nvsSettings.autoOn1, &reply[6]);
		reply[8] = nvsSettings.audioSense;
		reply[9] = nvsSettings.defaultMode;
		reply[10] = nvsSettings.defaultColor;
		reply[11] = nvsSettings.defaultBrightness;
		reply[12] = nvsSettings.enBrighterBright;
		reply[13] = nvsSettings.enWakeFromSound;
		reply_len = SFUNC_SETTINGS_SIZE;
	} else {
		LOG_ERR("Unknown command, len %u", buf->len);
		memcpy(reply, "ERR", 3);
		reply_len = 3;
	}

	net_buf_reset(buf);
	net_buf_add_mem(buf, reply, reply_len);
}

static int sfunc_request_handler(struct usbd_class_data *c_data,
				  struct net_buf *buf, int err)
{
	struct usbd_context *uds_ctx = usbd_class_get_ctx(c_data);
	struct sfunc_data *data = usbd_class_get_private(c_data);
	struct udc_buf_info *bi = NULL;

	bi = (struct udc_buf_info *)net_buf_user_data(buf);
	LOG_INF("Transfer finished %p -> ep 0x%02x, len %u, err %d",
		(void *)c_data, bi->ep, buf->len, err);

	if (atomic_test_bit(&data->state, SAMPLE_FUNCTION_ENABLED) && err == 0) {
		uint8_t ep = bi->ep;

		memset(bi, 0, sizeof(struct udc_buf_info));

		if (ep == sfunc_get_bulk_in(c_data)) {
			bi->ep = sfunc_get_bulk_out(c_data);
			net_buf_reset(buf);
		} else {
			bi->ep = sfunc_get_bulk_in(c_data);
			sfunc_handle_command(buf);
		}

		if (usbd_ep_enqueue(c_data, buf)) {
			LOG_ERR("Failed to enqueue buffer");
			usbd_ep_buf_free(uds_ctx, buf);
		}
	} else {
		LOG_ERR("Function is disabled or transfer failed");
		usbd_ep_buf_free(uds_ctx, buf);
	}

	return 0;
}

static void *sfunc_get_desc(struct usbd_class_data *const c_data,
			     const enum usbd_speed speed)
{
	struct sfunc_data *data = usbd_class_get_private(c_data);

	return data->fs_desc;
}

struct net_buf *sfunc_buf_alloc(struct usbd_class_data *const c_data,
				const uint8_t ep)
{
	struct net_buf *buf = NULL;
	struct udc_buf_info *bi;
	size_t size = 64U;

	buf = net_buf_alloc_with_data(&sfunc_pool, sfunc_buf, size, K_NO_WAIT);
	if (!buf) {
		return NULL;
	}
	net_buf_reset(buf);

	bi = udc_get_buf_info(buf);
	bi->ep = ep;

	return buf;
}

static void sfunc_enable(struct usbd_class_data *const c_data)
{
	struct sfunc_data *data = usbd_class_get_private(c_data);
	struct usbd_context *uds_ctx = usbd_class_get_ctx(c_data);
	struct net_buf *buf;

	LOG_INF("Configuration enabled");

	if (!atomic_test_and_set_bit(&data->state, SAMPLE_FUNCTION_ENABLED)) {
		buf = sfunc_buf_alloc(c_data, sfunc_get_bulk_out(c_data));
		if (buf == NULL) {
			LOG_ERR("Failed to allocate buffer");
			return;
		}

		if (usbd_ep_enqueue(c_data, buf)) {
			LOG_ERR("Failed to enqueue buffer");
			usbd_ep_buf_free(uds_ctx, buf);
		}
	}
}

static void sfunc_disable(struct usbd_class_data *const c_data)
{
	struct sfunc_data *data = usbd_class_get_private(c_data);

	atomic_clear_bit(&data->state, SAMPLE_FUNCTION_ENABLED);
	LOG_INF("Configuration disabled");
}

static int sfunc_init(struct usbd_class_data *c_data)
{
	LOG_DBG("Init class instance %p", (void *)c_data);

	return 0;
}

struct usbd_class_api sfunc_api = {
	.request = sfunc_request_handler,
	.get_desc = sfunc_get_desc,
	.enable = sfunc_enable,
	.disable = sfunc_disable,
	.init = sfunc_init,
};

#define SFUNC_DESCRIPTOR_DEFINE(n, _)						\
static struct sfunc_desc sfunc_desc_##n = {					\
	/* Interface descriptor 0 */						\
	.if0 = {								\
		.bLength = sizeof(struct usb_if_descriptor),			\
		.bDescriptorType = USB_DESC_INTERFACE,				\
		.bInterfaceNumber = 0,						\
		.bAlternateSetting = 0,						\
		.bNumEndpoints = 2,						\
		.bInterfaceClass = USB_BCC_VENDOR,				\
		.bInterfaceSubClass = 0,					\
		.bInterfaceProtocol = 0,					\
		.iInterface = 0,						\
	},									\
										\
	/* Endpoint OUT */							\
	.if0_out_ep = {								\
		.bLength = sizeof(struct usb_ep_descriptor),			\
		.bDescriptorType = USB_DESC_ENDPOINT,				\
		.bEndpointAddress = 0x01,					\
		.bmAttributes = USB_EP_TYPE_BULK,				\
		.wMaxPacketSize = sys_cpu_to_le16(64U),				\
		.bInterval = 0x00,						\
	},									\
										\
	/* Endpoint IN */							\
	.if0_in_ep = {								\
		.bLength = sizeof(struct usb_ep_descriptor),			\
		.bDescriptorType = USB_DESC_ENDPOINT,				\
		.bEndpointAddress = 0x81,					\
		.bmAttributes = USB_EP_TYPE_BULK,				\
		.wMaxPacketSize = sys_cpu_to_le16(64U),				\
		.bInterval = 0x00,						\
	},									\
										\
	/* Termination descriptor */						\
	.nil_desc = {								\
		.bLength = 0,							\
		.bDescriptorType = 0,						\
	},									\
};										\
										\
const static struct usb_desc_header *sfunc_fs_desc_##n[] = {			\
	(struct usb_desc_header *) &sfunc_desc_##n.if0,				\
	(struct usb_desc_header *) &sfunc_desc_##n.if0_in_ep,			\
	(struct usb_desc_header *) &sfunc_desc_##n.if0_out_ep,			\
	(struct usb_desc_header *) &sfunc_desc_##n.nil_desc,			\
};


#define SFUNC_FUNCTION_DATA_DEFINE(n, _)					\
	static struct sfunc_data sfunc_data_##n = {				\
		.desc = &sfunc_desc_##n,					\
		.fs_desc = sfunc_fs_desc_##n,					\
	};									\
										\
	USBD_DEFINE_CLASS(sfunc_##n, &sfunc_api, &sfunc_data_##n, NULL);

LISTIFY(1, SFUNC_DESCRIPTOR_DEFINE, ())
LISTIFY(1, SFUNC_FUNCTION_DATA_DEFINE, ())
