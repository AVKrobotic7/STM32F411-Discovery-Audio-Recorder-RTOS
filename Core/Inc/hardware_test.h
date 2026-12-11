/*
 * hardware_test.h
 *
 *  Created on: 13 серп. 2026 р.
 *      Author: Fujitsu_PC
 */

/* Header guard для запобігання повторного підключення */
#ifndef __HARDWARE_TEST_H
#define __HARDWARE_TEST_H

#ifdef __cplusplus
extern "C" {
#endif

/* Підключаємо базові бібліотеки HAL HAL_GPIO */
#include "stm32f4xx_hal.h"

/**
  * @brief  Функція покрокового автономного тесту заліза (кнопок та світлодіодів)
  * @note   Блокує виконання main до моменту, поки не будуть натиснуті всі кнопки.
  * @retval None
  */
void Run_Hardware_Self_Test(void);

#ifdef __cplusplus
}
#endif

#endif /* __HARDWARE_TEST_H */
