#ifndef _USB_CONFIG_H
#define _USB_CONFIG_H

#include "funconfig.h"
#include "ch32fun.h"

#define FUSB_BUFFERS_NUMBER   3
#define FUSB_EP1_MODE         USBFS_EP_MODE_BDIR
#define FUSB_SUPPORTS_SLEEP   0
#define FUSB_HID_INTERFACES   1
#define FUSB_CURSED_TURBO_DMA 0
#define FUSB_HID_USER_REPORTS 0
#define FUSB_IO_PROFILE       0
#define FUSB_USE_HPE          FUNCONF_ENABLE_HPE
#define FUSB_USER_HANDLERS    0
#define FUSB_USE_DMA7_COPY    0
#define FUSB_VDD_5V           FUNCONF_USE_5V_VDD
#define FUSB_FROM_RAM         0

#include "usb_defines.h"

// BiteVault USB identification
// Test VID/PID only. Replace before distribution.
#define FUSB_USB_VID          0x1209
#define FUSB_USB_PID          0x0001
#define FUSB_USB_REV          0x0007
#define FUSB_STR_MANUFACTURER u"Rohan"
#define FUSB_STR_PRODUCT      u"BiteVault"
#define FUSB_STR_SERIAL       u"0001"

// Device descriptor
static const uint8_t device_descriptor[] = {
    18,
    1,
    0x00, 0x02,
    0x00,
    0x00,
    0x00,
    64,
    (uint8_t)(FUSB_USB_VID),
    (uint8_t)(FUSB_USB_VID >> 8),
    (uint8_t)(FUSB_USB_PID),
    (uint8_t)(FUSB_USB_PID >> 8),
    (uint8_t)(FUSB_USB_REV),
    (uint8_t)(FUSB_USB_REV >> 8),
    1,
    2,
    3,
    1
};

// HID report descriptor
static const uint8_t HIDAPIRepDesc[] =
{
    0x06, 0xD0, 0xF1, 0x09, 0x01, 0xA1, 0x01,
    0x09, 0x20, 0x15, 0x00, 0x26, 0xFF, 0x00,
    0x75, 0x08, 0x95, 0x40, 0x81, 0x02,
    0x09, 0x21, 0x15, 0x00, 0x26, 0xFF, 0x00,
    0x75, 0x08, 0x95, 0x40, 0x91, 0x02, 0xC0
};

// Configuration descriptor
static const uint8_t config_descriptor[] =
{
    // Configuration
    0x09,
    0x02,
    0x29, 0x00,
    0x01,
    0x01,
    0x00,
    0xA0,
    0x32,

    // HID interface
    0x09,
    0x04,
    0x00,
    0x00,
    0x02,
    0x03,
    0x00,
    0x00,
    0x01,

    // HID descriptor
    0x09,
    0x21,
    0x10, 0x01,
    0x00,
    0x01,
    0x22,
    sizeof(HIDAPIRepDesc), 0x00,

    // Input endpoint
    0x07,
    0x05,
    0x81,
    0x03,
    0x40, 0x00,
    0x01,

    // Output endpoint
    0x07,
    0x05,
    0x01,
    0x03,
    0x40, 0x00,
    0x01
};

// USB string descriptors
struct usb_string_descriptor_struct {
    uint8_t bLength;
    uint8_t bDescriptorType;
    uint16_t wString[];
};

static const struct usb_string_descriptor_struct
string0 __attribute__((section(".rodata"))) = {
    4,
    3,
    {0x0409}
};

static const struct usb_string_descriptor_struct
string1 __attribute__((section(".rodata"))) = {
    sizeof(FUSB_STR_MANUFACTURER),
    3,
    FUSB_STR_MANUFACTURER
};

static const struct usb_string_descriptor_struct
string2 __attribute__((section(".rodata"))) = {
    sizeof(FUSB_STR_PRODUCT),
    3,
    FUSB_STR_PRODUCT
};

static const struct usb_string_descriptor_struct
string3 __attribute__((section(".rodata"))) = {
    sizeof(FUSB_STR_SERIAL),
    3,
    FUSB_STR_SERIAL
};

// Descriptor lookup table
static const struct descriptor_list_struct {
    uint32_t lIndexValue;
    const uint8_t *addr;
    uint8_t length;
} descriptor_list[] = {
    {0x00000100, device_descriptor, sizeof(device_descriptor)},
    {0x00000200, config_descriptor, sizeof(config_descriptor)},
    {0x00002200, HIDAPIRepDesc, sizeof(HIDAPIRepDesc)},
    {0x00002100, config_descriptor + 18, 9},
    {0x00000300, (const uint8_t *)&string0, 4},
    {0x04090301, (const uint8_t *)&string1, string1.bLength},
    {0x04090302, (const uint8_t *)&string2, string2.bLength},
    {0x04090303, (const uint8_t *)&string3, string3.bLength}
};

#define DESCRIPTOR_LIST_ENTRIES \
    (sizeof(descriptor_list) / sizeof(struct descriptor_list_struct))

#endif
