#ifndef BITEVAULT_USB_CONFIG_H
#define BITEVAULT_USB_CONFIG_H

#include "ch32fun.h"
#include "usb_defines.h"

#define FUSB_BUFFERS_NUMBER   3
#define FUSB_EP1_MODE         USBFS_EP_MODE_BDIR
#define FUSB_HID_INTERFACES   1
#define FUSB_SUPPORTS_SLEEP   0
#define FUSB_CURSED_TURBO_DMA 0
#define FUSB_IO_PROFILE       0
#define FUSB_USE_HPE          FUNCONF_ENABLE_HPE
#define FUSB_USE_DMA7_COPY    0
#define FUSB_VDD_5V           FUNCONF_USE_5V_VDD
#define FUSB_FROM_RAM         0

// Use interrupt endpoint 1 for CTAPHID packets.
#define FUSB_HID_USER_REPORTS 0
#define FUSB_USER_HANDLERS    1

// Shared test IDs. Replace before manufacture, distribution or sale.
#define FUSB_USB_VID 0x1209
#define FUSB_USB_PID 0x0001
#define FUSB_USB_REV 0x0100
#define FUSB_STR_MANUFACTURER u"Rohan"
#define FUSB_STR_PRODUCT      u"BiteVault"
#define FUSB_STR_SERIAL       u"0001"

#define BV_LE16(x) ((x) & 0xff), (((x) >> 8) & 0xff)

static const uint8_t device_descriptor[] = {
    18, 1, 0x00, 0x02, 0, 0, 0, 64,
    BV_LE16(FUSB_USB_VID), BV_LE16(FUSB_USB_PID),
    BV_LE16(FUSB_USB_REV), 1, 2, 3, 1
};

// FIDO usage page 0xF1D0, usage 1, 64 bytes in each direction.
static const uint8_t HIDAPIRepDesc[] = {
    0x06, 0xD0, 0xF1, 0x09, 0x01, 0xA1, 0x01,
    0x09, 0x20, 0x15, 0x00, 0x26, 0xFF, 0x00,
    0x75, 0x08, 0x95, 0x40, 0x81, 0x02,
    0x09, 0x21, 0x15, 0x00, 0x26, 0xFF, 0x00,
    0x75, 0x08, 0x95, 0x40, 0x91, 0x02, 0xC0
};

static const uint8_t config_descriptor[] = {
    9, 2, 41, 0, 1, 1, 0, 0x80, 50,     // Bus powered, 100 mA
    9, 4, 0, 0, 2, 3, 0, 0, 0,           // HID interface 0
    9, 0x21, 0x11, 0x01, 0, 1, 0x22,
    BV_LE16(sizeof HIDAPIRepDesc),
    7, 5, 0x81, 3, 64, 0, 5,             // EP1 IN
    7, 5, 0x01, 3, 64, 0, 5              // EP1 OUT
};

static const uint8_t language[] = {4, 3, 0x09, 0x04};

// The USB length includes the two-byte header and excludes the UTF-16 NUL.
#define BV_STRING(name, value) \
    static const struct { uint8_t len, type; uint16_t text[sizeof(value)/2]; } \
    name = {sizeof(value), 3, value}

BV_STRING(maker, FUSB_STR_MANUFACTURER);
BV_STRING(product, FUSB_STR_PRODUCT);
BV_STRING(serial, FUSB_STR_SERIAL);

static const struct descriptor_list_struct {
    uint32_t lIndexValue;
    const uint8_t *addr;
    uint8_t length;
} descriptor_list[] = {
    {0x00000100, device_descriptor, sizeof device_descriptor},
    {0x00000200, config_descriptor, sizeof config_descriptor},
    {0x00002100, config_descriptor + 18, 9},
    {0x00002200, HIDAPIRepDesc, sizeof HIDAPIRepDesc},
    {0x00000300, language, sizeof language},
    {0x04090301, (const uint8_t *)&maker, sizeof FUSB_STR_MANUFACTURER},
    {0x04090302, (const uint8_t *)&product, sizeof FUSB_STR_PRODUCT},
    {0x04090303, (const uint8_t *)&serial, sizeof FUSB_STR_SERIAL}
};

#define DESCRIPTOR_LIST_ENTRIES (sizeof descriptor_list / sizeof descriptor_list[0])
#endif
