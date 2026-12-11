#ifndef __MELODY_H
#define __MELODY_H

#include <stdint.h>

// Структура для описания одной ноты в мелодии
typedef struct {
    float frequency;   // Частота ноты в Гц (0.0f для паузы)
    uint32_t duration; // Длительность ноты в миллисекундах (мс)
} Note_t;

// Количество нот в нашей мелодии
#define MELODY_LENGTH 7

// Частоты нот первой октавы для удобства
#define NOTE_C4  261.63f // До
#define NOTE_D4  293.66f // Ре
#define NOTE_E4  329.63f // Ми
#define NOTE_F4  349.23f // Фа
#define NOTE_G4  392.00f // Соль
#define NOTE_A4  440.00f // Ля
#define NOTE_B4  493.88f // Си
#define NOTE_PAUSE 0.0f  // Пауза (тишина)

// Делаем массив доступным для других файлов
extern const Note_t MyMelody[MELODY_LENGTH];

#endif /* __MELODY_H */
