#include "backend.h"
#include "ch32fun.h"
#include "fsusb.h"
#include "transport.h"
#include <string.h>

#define LED PA1
#define BUTTON PA0
static volatile uint8_t incoming[64], ready;

static struct {
    uint8_t request[128];
    unsigned len;
    uint32_t cid, since;
    bool armed, approved;
} touch;
static uint32_t ms;

void bv_cancel(void) { memset(&touch,0,sizeof touch); }

bool bv_confirm(uint32_t cid, const uint8_t *request, unsigned len)
{
    if (!len || len>sizeof touch.request) return false;
    if (touch.cid!=cid || touch.len!=len || memcmp(request,touch.request,len)) {
        bv_cancel();
        touch.cid=cid;
        touch.len=len;
        touch.since=ms;
        memcpy(touch.request,request,len);
        return false;
    }
    if (!touch.approved) return false;
    bv_cancel();
    return true;
}

// Require stable release after the prompt, then one debounced falling edge.
// Holding the button across two commands cannot approve the second one.
static void poll_button(void)
{
    static uint32_t changed;
    static bool down;
    bool pressed=!funDigitalRead(BUTTON);
    if (pressed!=down) { changed=ms; down=pressed; }
    if (!touch.len) return;
    if (ms-touch.since>=10000) { bv_cancel(); return; }
    if (ms-changed<20 || ms-touch.since<20) return;
    if (!down) touch.armed=true;
    else if (touch.armed) touch.approved=true;
}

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
    Delay_Ms(25); // Allow U4 to complete its power-on self-test.
    chip_init();
    USBFSSetup();
    const volatile struct _USBState *usb=&USBFSCTX;
    uint8_t in[64],out[64];
    int sending=0, online=0, blinking=0;
    uint32_t tick=funSysTick32(), start=0;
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
            poll_button();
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
        int lit=touch.len ? (ms%400)<200 :
                blinking ? (elapsed%300)<150 :
                !chip_ready() && (ms%2000)<100;
        funDigitalWrite(LED,lit ? FUN_LOW : FUN_HIGH);
    }
}
