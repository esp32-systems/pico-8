// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_video.c
//      Purpose :   Putting the picture on the display, on core 1
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It is 128 x 128, shown 5 x 5, so 640 x 640 of the display's 1280 x 720. The picture is copied, and a task on core 1 draws the
//      lines that are different. The PC does it at once.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "display_module.h"
#include "p8_module.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

static uint8_t next[128 * 128],seen[128 * 128];                                     // To be drawn, and what is on the display
static bool drawsAll = true;

static void _Draw(void) {
    const bool all = drawsAll;
    drawsAll = false;
    for (int y = 0;y < 128;y++) {
        const uint8_t *from = next + y * 128;
        if (!all && memcmp(from,seen + y * 128,128) == 0) continue;
        memcpy(seen + y * 128,from,128);
        uint8_t *buffer = DSPRowBuffer(),*to = buffer + VID_LEFT * DSP_BYTES_PER_PIXEL;
        for (int x = 0;x < 128;x++) {
            const uint8_t *c = p8Colours[(from[x] & 15) | (from[x] >> 7 << 4)];
            for (int i = 0;i < VID_SCALE;i++) { *to++ = c[2];*to++ = c[1];*to++ = c[0]; }
        }
        DSPRowOutput(buffer,VID_LEFT * DSP_BYTES_PER_PIXEL,128 * VID_SCALE * DSP_BYTES_PER_PIXEL,VID_TOP + y * VID_SCALE,VID_SCALE);
    }
}

#ifdef RUNTIME

bool VIDInitialise(void) { return true; }
bool VIDReady(void) { return true; }
void VIDShow(bool all) { P8GetPicture(next);drawsAll = all;_Draw(); }

#else

#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

static TaskHandle_t task = NULL;
static bool isBusy = false;

static void _Task(void *arg) {
    while (true) {
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        if (!__atomic_load_n(&isBusy,__ATOMIC_ACQUIRE)) continue;
        _Draw();
        __atomic_store_n(&isBusy,false,__ATOMIC_RELEASE);
    }
}

bool VIDReady(void) { return !__atomic_load_n(&isBusy,__ATOMIC_ACQUIRE); }
static void _Wait(void) { if (xTaskGetCurrentTaskHandle() != task) while (!VIDReady()) vTaskDelay(1); }

void VIDShow(bool all) {
    _Wait();
    P8GetPicture(next);drawsAll = all;
    __atomic_store_n(&isBusy,true,__ATOMIC_RELEASE);
    xTaskNotifyGive(task);
}

bool VIDInitialise(void) {
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(_Wait);
    return task != NULL;
}

#endif
