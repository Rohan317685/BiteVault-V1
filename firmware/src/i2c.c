// CryptoAuthLib I2C HAL for the dedicated PB6/PB7 bus. Both outputs are
// open drain. R4/R3 pull them up to 3.3 V. All waits have a time limit.
#include "cryptoauthlib.h"
#include "ch32fun.h"

#define SCL PB6
#define SDA PB7
#define HALF() Delay_Us(5)
static bool reading;

void hal_delay_ms(uint32_t ms) { while (ms--) Delay_Ms(1); }
void hal_delay_us(uint32_t us) { while (us > 1000) { Delay_Ms(1); us -= 1000; } Delay_Us(us); }

static void release_bus(void)
{
    funDigitalWrite(SDA, 1);
    funDigitalWrite(SCL, 1);
    reading = false;
}

static bool high(void)
{
    funDigitalWrite(SCL, 1);
    uint32_t start = funSysTick32();
    while (!funDigitalRead(SCL)) {
        if ((uint32_t)(funSysTick32() - start) > Ticks_from_Ms(2)) {
            release_bus();
            return false;
        }
    }
    return true;
}

static bool stop(void)
{
    funDigitalWrite(SCL, 0);
    funDigitalWrite(SDA, 0);
    HALF();
    if (!high()) return false;
    HALF();
    funDigitalWrite(SDA, 1);
    HALF();
    reading = false;
    return funDigitalRead(SDA);
}

// Sample SDA while SCL is high. Return -1 on timeout.
static int pulse(int bit)
{
    funDigitalWrite(SDA, bit);
    HALF();
    if (!high()) return -1;
    HALF();
    int level = funDigitalRead(SDA);
    funDigitalWrite(SCL, 0);
    return level;
}

static bool send_byte(uint8_t byte)
{
    for (unsigned mask=128; mask; mask>>=1)
        if (pulse(!!(byte & mask)) < 0) return false;
    return pulse(1) == 0;
}

static bool start(uint8_t addr)
{
    funDigitalWrite(SDA, 1);
    if (!high()) return false;
    HALF();
    if (!funDigitalRead(SDA)) return false;
    funDigitalWrite(SDA, 0);
    HALF();
    funDigitalWrite(SCL, 0);
    return send_byte(addr);
}

ATCA_STATUS hal_i2c_init(ATCAIface iface, ATCAIfaceCfg *cfg)
{
    (void)iface;
    if (!cfg || cfg->atcai2c.address != 0xC0) return ATCA_BAD_PARAM;
    release_bus();
    funPinMode(SCL, GPIO_CFGLR_OUT_2Mhz_OD);
    funPinMode(SDA, GPIO_CFGLR_OUT_2Mhz_OD);
    HALF();
    for (unsigned i=0; !funDigitalRead(SDA) && i<9; ++i) {
        funDigitalWrite(SCL,0);
        if (pulse(1)<0) return ATCA_TIMEOUT;
    }
    return stop() ? ATCA_SUCCESS : ATCA_COMM_FAIL;
}
ATCA_STATUS hal_i2c_post_init(ATCAIface i) { (void)i; return ATCA_SUCCESS; }
ATCA_STATUS hal_i2c_release(void *p) { (void)p; release_bus(); return ATCA_SUCCESS; }

ATCA_STATUS hal_i2c_send(ATCAIface iface, uint8_t word, uint8_t *p, int len)
{
    if (!iface || len<0 || (len && !p)) return ATCA_BAD_PARAM;
    uint8_t addr = ATCA_IFACECFG_I2C_ADDRESS(iface->mIfaceCFG);
    if (!addr) {
        // CAL switches to address zero for the wake token. It verifies the
        // four-byte wake response after the configured wake delay.
        if (!high()) return ATCA_TIMEOUT;
        funDigitalWrite(SDA,0);
        Delay_Us(80);
        funDigitalWrite(SDA,1);
        HALF();
        return ATCA_SUCCESS;
    }
    if (!start(addr)) { stop(); return ATCA_RX_NO_RESPONSE; }
    bool ok = send_byte(word);
    for (int k=0; ok && k<len; ++k) ok = send_byte(p[k]);
    return stop() && ok ? ATCA_SUCCESS : ATCA_TX_FAIL;
}

ATCA_STATUS hal_i2c_receive(ATCAIface iface, uint8_t addr, uint8_t *p, uint16_t *n)
{
    if (!iface || !p || !n || !*n) return ATCA_BAD_PARAM;
    // CAL reads the count byte and body in two calls. Keep the device
    // addressed and ACK the count. Wake responses arrive in one call.
    bool count = !reading && *n == 1;
    if (!reading && !start(addr | 1)) { stop(); return ATCA_RX_NO_RESPONSE; }
    reading = true;
    for (unsigned k=0; k<*n; k++) {
        uint8_t byte = 0;
        for (unsigned b=0; b<8; b++) {
            int bit = pulse(1);
            if (bit<0) return ATCA_RX_TIMEOUT;
            byte = (byte<<1) | bit;
        }
        p[k] = byte;
        if (pulse(!count && k+1==*n) < 0) return ATCA_RX_TIMEOUT;
    }
    return count || stop() ? ATCA_SUCCESS : ATCA_RX_FAIL;
}

ATCA_STATUS hal_i2c_control(ATCAIface iface, uint8_t option, void *param, size_t len)
{
    (void)iface; (void)param; (void)len;
    if (option == ATCA_HAL_CONTROL_SELECT) return ATCA_SUCCESS;
    if (option != ATCA_HAL_CONTROL_DESELECT) return ATCA_UNIMPLEMENTED;
    if (reading) { pulse(1); stop(); }
    return ATCA_SUCCESS;
}
