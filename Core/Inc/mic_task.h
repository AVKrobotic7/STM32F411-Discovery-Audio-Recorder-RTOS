// mic_task.h
#ifndef __MIC_TASK_H
#define __MIC_TASK_H

#include "cmsis_os2.h"

// Хендл нової задачі мікрофона
extern osThreadId_t MicTaskHandle;

// Функція реєстрації задачі в main.c
void MicTask_Register(void);

#endif // __MIC_TASK_H
