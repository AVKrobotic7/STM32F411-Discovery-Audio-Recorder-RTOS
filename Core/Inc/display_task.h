//AVKrobotics 20260603

// display_task.h
#ifndef __DISPLAY_TASK_H
#define __DISPLAY_TASK_H

#include "cmsis_os2.h"

// Фінальна структура обміну даними між потоками аудіо/мікрофона та дисплея
typedef struct {
    float    frequency;     // Частота ноти
    uint32_t duration;      // Тривалість в мс
    uint32_t noteIndex;     // Номер ноти або режим (999 - мікрофон)
    uint8_t  volumeLevel;   // Рівень гучності звуку (0..100) для прямокутника
} DisplayMsg_t;

extern osMessageQueueId_t displayQueueHandle;
extern osThreadId_t DisplayTaskHandle;

void DisplayTask_Register(void);

#endif // __DISPLAY_TASK_H
