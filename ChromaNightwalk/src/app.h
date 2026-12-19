/* ChromaNightwalk - game core entry points, shared by device and host backends. */
#ifndef CN_APP_H
#define CN_APP_H

#include <stdint.h>

#include "platform.h"

int cn_app_init(void);
void cn_app_frame(uint32_t now_ms);
/* `slot` identifies the finger (device touch slot, 0..3 on the host). */
void cn_app_touch(CnTouch phase, int slot, int x, int y, uint32_t now_ms);
void cn_app_pause(void);
void cn_app_resume(void);

#endif
