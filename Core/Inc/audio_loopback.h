#ifndef __AUDIO_LOOPBACK_H
#define __AUDIO_LOOPBACK_H

#include "main.h"

// Прототип функції завдання мікрофона
void vMicTask(void *argument);
// Прапорці та буфери для безпечного зв'язку між MicTask та FileTask
#define FILE_BUFF_SIZE  2048
extern int16_t  UsbBufferForFile[FILE_BUFF_SIZE];
extern volatile uint32_t usb_file_buf_ready; // 1 - перша половина готова, 2 - друга половина готова, 0 - спит
extern volatile uint8_t g_audio_8bit_mode;

#endif // __AUDIO_LOOPBACK_H
