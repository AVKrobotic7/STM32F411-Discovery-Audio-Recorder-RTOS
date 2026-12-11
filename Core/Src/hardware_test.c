/*
 * hardware_test.c
 *
 *  Created on: 12 серп. 2026 р.
 *      Author: AVKrobotics 2026
 */

// hardware_test.c
// AVKrobotics 2026 - Автономний тест кнопок та світлодіодів

#include "main.h"

// Функція покрокового тесту заліза
void Run_Hardware_Self_Test(void) {

    // Вмикаємо тактування потрібних портів, якщо вони ще не ввімкнені
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();

    // --- КРОК 0: СВІТЛОВА ІНДИКАЦІЯ СТАРТУ ТЕСТУ ---
    // Тричі мигаємо всіма 6 діагностичними світлодіодами
    for (uint8_t i = 0; i < 3; i++) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2, GPIO_PIN_SET);
        HAL_GPIO_WritePin(GPIOE, GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9, GPIO_PIN_SET);
        HAL_Delay(150);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOE, GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9, GPIO_PIN_RESET);
        HAL_Delay(150);
    }

    // Прапорці, які фіксують, що кожна кнопка була натиснута хоча б раз
    uint8_t pressed_btn0 = 0;
    uint8_t pressed_btn1 = 0;
    uint8_t pressed_btn2 = 0;
    uint8_t pressed_btn3 = 0;

    // --- ГОЛОВНИЙ ЦИКЛ ТЕСТУ ---
    // Програма не вийде з цього циклу до FreeRTOS, поки ви не натиснете ВСІ 4 КНОПКИ
    while ((pressed_btn0 && pressed_btn1 && pressed_btn2 && pressed_btn3) == 0) {

        // 1. Перевірка Кнопки 1 (PD0) -> Світлодіод 1 (PB0)
        if (HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_0) == GPIO_PIN_RESET) {
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
            pressed_btn0 = 1; // Запам'ятовуємо натискання
        } else {
            // Гасимо тільки якщо кнопка ще жодного разу не успішно пройшла тест
            if (!pressed_btn0) HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
        }

        // 2. Перевірка Кнопки 2 (PD1) -> Світлодіод 2 (PB1)
        if (HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_1) == GPIO_PIN_RESET) {
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET);
            pressed_btn1 = 1;
        } else {
            if (!pressed_btn1) HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET);
        }

        // 3. Перевірка Кнопки 3 (PD2) -> Світлодіод 3 (PB2)
        if (HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_2) == GPIO_PIN_RESET) {
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET);
            pressed_btn2 = 1;
        } else {
            if (!pressed_btn2) HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);
        }

        // 4. Перевірка Кнопки 4 (PD3) -> Світлодіод 4 (PE7)
        if (HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_3) == GPIO_PIN_RESET) {
            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_7, GPIO_PIN_SET);
            pressed_btn3 = 1;
        } else {
            if (!pressed_btn3) HAL_GPIO_WritePin(GPIOE, GPIO_PIN_7, GPIO_PIN_RESET);
        }

        // Невеликий перепочинок для процесора, щоб лінії стабілізувалися
        HAL_Delay(10);
    }

    // --- ФІНАЛ ТЕСТУ: ВСІ КНОПКИ ПЕРЕВІРЕНО! ---
    // Вмикаємо залишок світлодіодів PE8 та PE9 як знак успіху
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_8|GPIO_PIN_9, GPIO_PIN_SET);
    HAL_Delay(1000); // Світимо всім щитом 1 секунду

    // Повністю все гасимо і виходимо в основну програму
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9, GPIO_PIN_RESET);
}

