#include "ch32fun.h"
#include "fsusb.h"
#include "transport.h"
#include <string.h>

#define LED PA1
#define BUTTON PA0
static volatile uint8_t incoming[64], ready;

// USB interrupt. Pause OUT until the foreground has copied this report.
void HandleDataOut(struct _USBState *ctx, int ep, uint8_t *buf, int len) {
    (void)ctx;
    if (ep!=1 || len!=64 || ready) return;
    USBFS_SendNAK(1,0);
    for (unsigned i=0;i<64;i++) incoming[i]=buf[i];
    ready=1;
}
int HandleInRequest(struct _USBState *ctx,int ep,uint8_t *p,int n) {
    (void)ctx; (void)ep; (void)p; (void)n; return 0;
}
int HandleSetupCustom(struct _USBState *ctx,int code) {
    (void)ctx; (void)code; return 0;
}

int main(void) {
    SystemInit();
    funGpioInitAll();
    funPinMode(LED,GPIO_CFGLR_OUT_10Mhz_PP);
    funDigitalWrite(LED,FUN_HIGH);
    funPinMode(BUTTON,GPIO_CFGLR_IN_PUPD);
    funDigitalWrite(BUTTON,FUN_HIGH);
    bv_reset();
    USBFSSetup();
    const volatile struct _USBState *usb=&USBFSCTX;
    uint8_t in[64],out[64];
    int sending=0, online=0, blinking=0;
    uint32_t tick=funSysTick32(), ms=0, start=0;
    while (1) {
        uint32_t now=funSysTick32();
        while ((uint32_t)(now-tick)>=DELAY_MS_TIME) {
            tick+=DELAY_MS_TIME;
            ms++;
        }
        if (!usb->USBFS_DevEnumStatus) {
            if (online) {
                bv_reset(); ready=0; sending=0; blinking=0; online=0;
            }
        } else {
            online=1;
            if (!sending) bv_poll(ms);
            if (!sending && !bv_pending() && ready) {
                for (unsigned i=0;i<64;i++) in[i]=incoming[i];
                ready=0;
                USBFS_SendACK(1,0);
                bv_receive(in,ms);
            }
            if (!sending) sending=bv_read(out);
            if (sending) {
                uint8_t *buf=USBFS_GetEPBufferIfAvailable(1);
                if (buf) {
                    memcpy(buf,out,64);
                    if (USBFS_SendEndpoint(1,64)==0) sending=0;
                }
            }
            if (bv_take_wink()) { start=ms; blinking=1; }
        }
        uint32_t elapsed=ms-start;
        if (elapsed>=1200) blinking=0;
        // Button is a wiring check only. It never authorises a signature.
        int lit=blinking ? (elapsed%300)<150 : !funDigitalRead(BUTTON);
        funDigitalWrite(LED,lit ? FUN_LOW : FUN_HIGH);
    }
}
