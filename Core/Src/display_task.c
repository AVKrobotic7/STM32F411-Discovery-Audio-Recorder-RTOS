//AVKrobotics 20260603

//AVKrobotics 20260603

//AVKrobotics 20260603

// display_task.c
#include "display_task.h"
#include "st7735_rtos.h"
#include "audio_loopback.h" // Для доступу до g_audio_8bit_mode
#include "rtc.h"            // Для відображення годинника RTC (13:22)
#include "spi.h"
#include <stdio.h>

#define YELLOW  0xFFE0
#define CYAN    0x07FF

extern osThreadId_t DisplayTaskHandle;
osMessageQueueId_t displayQueueHandle = NULL;
extern char g_last_wav_filename[24]; // Ім'я поточного/останнього файлу із usb_record_task.c

/**
  * @brief  Малювання квадратика та напису 16b / 8b у правому верхньому куті (128x160)
  */
static void Draw_BitMode_Indicator(uint8_t is_8bit) {
    uint8_t box_x = 80;
    uint8_t box_y = 15;
    uint8_t box_size = 7;

    ST7735_DrawRectangle(box_x, box_y, box_size, box_size, BLACK);

    if (is_8bit == 0) {
        ST7735_DrawRectangle(box_x, box_y, box_size, 1, WHITE);
        ST7735_DrawRectangle(box_x, box_y + box_size - 1, box_size, 1, WHITE);
        ST7735_DrawRectangle(box_x, box_y, 1, box_size, WHITE);
        ST7735_DrawRectangle(box_x + box_size - 1, box_y, 1, box_size, WHITE);

        ST7735_WriteString(box_x + 10, box_y, "16b", WHITE, BLACK);
    } else {
        ST7735_DrawRectangle(box_x, box_y, box_size, box_size, GREEN);

        ST7735_WriteString(box_x + 10, box_y, "8b ", GREEN, BLACK);
    }
}

static void vDisplayTask(void *argument) {
    osDelay(100);

    ST7735_Init(&hspi4);
    ST7735_FillScreen(BLACK);
    
    // Верхній заголовок
    ST7735_WriteString(2,  15, "AUDIO SYSTEM", WHITE, BLACK);

    // Основні рядки параметрів
    ST7735_WriteString(10, 45, "STATUS  :", WHITE, BLACK);
    ST7735_WriteString(10, 70, "FREQ/IN :", WHITE, BLACK);
    ST7735_WriteString(10, 95, "PARAM   :", WHITE, BLACK);

    // Початкове малювання індикатора (16b)
    uint8_t last_8bit_mode = g_audio_8bit_mode;
    Draw_BitMode_Indicator(last_8bit_mode);

    // Статична біла рамка індикатора рівня внизу (y = 138..151)
    ST7735_DrawRectangle(12, 138, 104, 1, WHITE);
    ST7735_DrawRectangle(12, 151, 104, 1, WHITE);
    ST7735_DrawRectangle(12, 138, 1, 14, WHITE);
    ST7735_DrawRectangle(115, 138, 1, 14, WHITE);

    DisplayMsg_t msg;
    char textBuffer[20];
    uint8_t last_width = 2;
    uint8_t last_displayed_mode = 0;
    uint8_t last_shown_second = 255;

    while(1) {
        osStatus_t status = osMessageQueueGet(displayQueueHandle, &msg, NULL, osWaitForever);
        
        if (status == osOK) {
            // 1. Оновлення індикатора 16b / 8b у правому верхньому куті
            if (g_audio_8bit_mode != last_8bit_mode) {
                last_8bit_mode = g_audio_8bit_mode;
                Draw_BitMode_Indicator(last_8bit_mode);
            }

            // 2. Вивід часу RTC із секундами (TIME 13:00:05) під написом "AUDIO SYSTEM" (y = 27)
            RTC_TimeTypeDef sTime = {0};
            RTC_DateTypeDef sDate = {0};
            HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
            HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN); // Обов'язково після GetTime!

            if (sTime.Seconds != last_shown_second) {
                last_shown_second = sTime.Seconds;
                snprintf(textBuffer, sizeof(textBuffer), "TIME %02d:%02d:%02d", sTime.Hours, sTime.Minutes, sTime.Seconds);
                ST7735_WriteString(2, 27, textBuffer, YELLOW, BLACK);
            }

            // 3. Вивід імені файлу (AUD1301.WAV) під рядком "PARAM   :" (y = 108)
            snprintf(textBuffer, sizeof(textBuffer), "FILE:%-11s", g_last_wav_filename);
            ST7735_WriteString(10, 108, textBuffer, CYAN, BLACK);

            // --- РЕЖИМ А: АВТОМАТИЧНИЙ ГРАФІЧНИЙ ТЕСТ ---
            if (msg.noteIndex == 888) {
                ST7735_WriteString(70, 45, "TESTING ", YELLOW, BLACK);
                ST7735_WriteString(70, 70, "VUMETER ", BLUE, BLACK);
                ST7735_WriteString(70, 95, "WAIT... ", WHITE, BLACK);

                if (last_displayed_mode != 1) {
                    ST7735_WriteString(14, 125, "TEST  ", YELLOW, BLACK);
                    last_displayed_mode = 1;
                }

                uint8_t current_width = msg.volumeLevel;
                if (current_width < 2) current_width = 2;
                if (current_width > 100) current_width = 100;

                if (current_width > last_width) {
                    ST7735_DrawRectangle(14 + last_width, 140, current_width - last_width, 11, GREEN);
                } else if (current_width < last_width) {
                    ST7735_DrawRectangle(14 + current_width, 140, last_width - current_width, 11, BLACK);
                }
                last_width = current_width;
            }

            // --- РЕЖИМ Б2: ЗАПИС НА USB ФЛЕШКУ ---
            else if (msg.noteIndex == 777) {
                ST7735_WriteString(70, 45, "RECORD  ", RED, BLACK);
                ST7735_WriteString(70, 70, "USB REC ", RED, BLACK);
                ST7735_WriteString(70, 95, "WRITING ", WHITE, BLACK);

                if (last_displayed_mode != 3) {
                    ST7735_WriteString(14, 125, "RECORD", RED, BLACK);
                    last_displayed_mode = 3;
                }

                uint8_t current_width = msg.volumeLevel;
                if (current_width < 2) current_width = 2;
                if (current_width > 100) current_width = 100;

                if (current_width > last_width) {
                    ST7735_DrawRectangle(14 + last_width, 140, current_width - last_width, 11, RED);
                } else if (current_width < last_width) {
                    ST7735_DrawRectangle(14 + current_width, 140, last_width - current_width, 11, BLACK);
                }
                last_width = current_width;
            }

            // --- РЕЖИМ Б: РЕАЛЬНИЙ МІКРОФОН ---
            else if (msg.noteIndex == 999) {
                ST7735_WriteString(70, 45, "MIC IN  ", GREEN, BLACK);
                ST7735_WriteString(70, 70, "LIVE    ", BLUE, BLACK);
                ST7735_WriteString(70, 95, "LOOP    ", WHITE, BLACK);

                if (last_displayed_mode != 2) {
                    ST7735_WriteString(14, 125, "SOUND ", GREEN, BLACK);
                    last_displayed_mode = 2;
                }

                uint8_t current_width = msg.volumeLevel;
                if (current_width < 2) current_width = 2;
                if (current_width > 100) current_width = 100;

                if (current_width > last_width) {
                    ST7735_DrawRectangle(14 + last_width, 140, current_width - last_width, 11, GREEN);
                } else if (current_width < last_width) {
                    ST7735_DrawRectangle(14 + current_width, 140, last_width - current_width, 11, BLACK);
                }
                last_width = current_width;
            }

            // --- РЕЖИМ Б3: ВІДТВОРЕННЯ ФАЙЛУ (КОД 555) ---
            else if (msg.noteIndex == 555) {
                ST7735_WriteString(70, 45, "PLAYBACK", BLUE, BLACK);
                ST7735_WriteString(70, 70, "WAV FILE", GREEN, BLACK);
                ST7735_WriteString(70, 95, "READING ", WHITE, BLACK);

                if (last_displayed_mode != 5) {
                    ST7735_WriteString(14, 125, "PLAY  ", BLUE, BLACK);
                    last_displayed_mode = 5;
                }

                uint8_t current_width = msg.volumeLevel;
                if (current_width < 2) current_width = 2;
                if (current_width > 100) current_width = 100;

                if (current_width > last_width) {
                    ST7735_DrawRectangle(14 + last_width, 140, current_width - last_width, 11, BLUE);
                } else if (current_width < last_width) {
                    ST7735_DrawRectangle(14 + current_width, 140, last_width - current_width, 11, BLACK);
                }
                last_width = current_width;
            }

            // --- РЕЖИМ Б4: ПОМИЛКА ФАЙЛОВОЇ СИСТЕМИ (КОД 404) ---
            else if (msg.noteIndex == 404) {
                extern volatile uint8_t g_last_fs_error;
                snprintf(textBuffer, sizeof(textBuffer), "ERR:%02d  ", g_last_fs_error);

                ST7735_WriteString(70, 45, "ERROR!  ", RED, BLACK);
                ST7735_WriteString(70, 70, "FS ERROR", RED, BLACK);
                ST7735_WriteString(70, 95, textBuffer, WHITE, BLACK);

                if (last_displayed_mode != 4) {
                    ST7735_WriteString(14, 125, "FAIL  ", RED, BLACK);
                    ST7735_DrawRectangle(14, 140, 100, 11, BLACK);
                    last_displayed_mode = 4;
                    last_width = 2;
                }
            }

            // --- РЕЖИМ В: ПЛЕЄР МЕЛОДІЙ ---
            else {
                snprintf(textBuffer, sizeof(textBuffer), "NOTE %03lu", msg.noteIndex + 1);
                ST7735_WriteString(70, 45, textBuffer, GREEN, BLACK);

                if (msg.frequency > 0.0f) {
                    snprintf(textBuffer, sizeof(textBuffer), "%4.1f HZ", msg.frequency);
                    ST7735_WriteString(70, 70, textBuffer, BLUE, BLACK);
                } else {
                    ST7735_WriteString(70, 70, "PAUSE   ", RED, BLACK);
                }

                snprintf(textBuffer, sizeof(textBuffer), "%lu MS ", msg.duration);
                ST7735_WriteString(70, 95, textBuffer, WHITE, BLACK);

                if (last_displayed_mode != 0) {
                    ST7735_WriteString(14, 125, "      ", BLACK, BLACK);
                    ST7735_DrawRectangle(14, 140, 100, 11, BLACK);
                    last_displayed_mode = 0;
                    last_width = 2;
                }
            }
        }
    }
}


void DisplayTask_Register(void) {
    if (displayQueueHandle == NULL) {
        displayQueueHandle = osMessageQueueNew(4, sizeof(DisplayMsg_t), NULL);
    }
    const osThreadAttr_t displayTask_attributes = {
        .name = "DisplayTask",
        .stack_size = 512 * 4,
        .priority = (osPriority_t) osPriorityNormal,
    };
    DisplayTaskHandle = osThreadNew(vDisplayTask, NULL, &displayTask_attributes);
}
