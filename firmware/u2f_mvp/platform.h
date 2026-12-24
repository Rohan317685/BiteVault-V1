#ifdef BV_HOST_TEST
#define BV_CRED 1
#define BV_ATTEST 0
#define BV_COUNTER 0
#else
#include "board_slots.h"
#endif
int bv_slot_available(void);
int bv_store(uint8_t *,uint8_t *);
int bv_matches(uint8_t *,uint8_t *);
