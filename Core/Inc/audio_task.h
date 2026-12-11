#ifndef __AUDIO_TASK_H
#define __AUDIO_TASK_H

#include "cmsis_os.h"

// Объявляем дескриптор задачи, чтобы другие задачи могли отправлять ей уведомления при необходимости
extern osThreadId_t AudioTaskHandle;

// Функция для создания аудио-задачи (вызывается в freertos.c)
void AudioTask_Register(void);

#endif /* __AUDIO_TASK_H */
