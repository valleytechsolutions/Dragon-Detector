#pragma once
#include "sdkconfig.h"
// Keep the C5 radio's internal DMA/controller heap available while GATT profiles
// and the UI are open. The NimBLE host supports allocating its pools in PSRAM.
#ifdef BOARD_WAVESHARE_C5_169
#undef CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_INTERNAL
#undef CONFIG_NIMBLE_MEM_ALLOC_MODE_INTERNAL
#define CONFIG_BT_NIMBLE_MEM_ALLOC_MODE_EXTERNAL 1
#define CONFIG_NIMBLE_MEM_ALLOC_MODE_EXTERNAL 1
#endif
