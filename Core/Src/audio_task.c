// audio_task.c
// audio_task.c
// audio_task.c
// AVKrobotics 2026 - Combined Hardware Tone Test & WAV Player
#include "audio_task.h"
#include "i2s.h"
#include "i2c.h"
#include "display_task.h"
#include "cmsis_os2.h"
#include "fatfs.h"
#include "usb_host.h"
#include "usbh_core.h"
#include <string.h>
#include <stdio.h>
#include <math.h> // ОБОВ'ЯЗКОВО ДЛЯ sinf()

#define PLAY_BUFF_SIZE 4096
static int16_t PlayBuffer[PLAY_BUFF_SIZE];

typedef enum { PLAY_HALF, PLAY_FULL, PLAY_IDLE } PlayState_t;
static volatile PlayState_t playState = PLAY_IDLE;
extern volatile uint8_t system_audio_mode; //
extern osThreadId_t AudioTaskHandle;

// Локальні прототипи
static void Fill_Buffer_With_Sine(uint16_t *pBuffer, uint32_t size, float frequency);

// Переривання ТХ шини I2S3 для відтворення
// В начале audio_task.c (исправленные прерывания TX):
void HAL_I2S_TxHalfCpltCallback(I2S_HandleTypeDef *hi2s) {
    if (hi2s->Instance == SPI3 && system_audio_mode == 2) {
        playState = PLAY_HALF;
        if (AudioTaskHandle != NULL) vTaskNotifyGiveFromISR((TaskHandle_t)AudioTaskHandle, NULL);
    }
}

void HAL_I2S_TxCpltCallback(I2S_HandleTypeDef *hi2s) {
    if (hi2s->Instance == SPI3 && system_audio_mode == 2) {
        playState = PLAY_FULL;
        if (AudioTaskHandle != NULL) vTaskNotifyGiveFromISR((TaskHandle_t)AudioTaskHandle, NULL);
    }
}


static void vAudioTask(void *argument) {
    FIL file;
    FRESULT res;
    UINT br;
    uint8_t wav_header[44];

    // Даємо системі 2 секунди на спокійний запуск периферії при старті
    osDelay(2000);

    for(;;) {
        osDelay(100); // Опитуємо кнопки кожні 100 мс

        extern volatile uint8_t system_audio_mode;
        extern volatile uint8_t global_file_recording_active;
        extern ApplicationTypeDef Appli_state;

        // СЮДИ ЗАХОДИТЬ ПРИ НАТИСКАННІ КНОПКИ 3 (PD2)
        if (Appli_state == APPLICATION_READY && system_audio_mode == 2 && global_file_recording_active == 0) {

            // ====================================================================
            // ЕТАП А: СИНТЕЗ ТЕСТОВОГО СИНУСУ ДЛЯ ПЕРЕВІРКИ КОЛОНОК (2 СЕКУНДИ)
            // ====================================================================
            // Тимчасово зупиняємо мікрофон, щоб забрати DMA під тест
            HAL_I2S_DMAStop(&hi2s3);
            osDelay(5);

            // Заповнюємо весь буфер чистим синусом 440 ГЦ (Нота Ля)
            Fill_Buffer_With_Sine((uint16_t*)PlayBuffer, PLAY_BUFF_SIZE, 440.0f);

            playState = PLAY_HALF;
            HAL_I2S_Transmit_DMA(&hi2s3, (uint16_t*)PlayBuffer, PLAY_BUFF_SIZE);

            uint32_t tone_start_tick = osKernelGetTickCount();

            // Крутимо синус рівно 2000 мілісекунд (2 секунди)
            while ((osKernelGetTickCount() - tone_start_tick) < 2000) {
                ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

                // Просто перемикаємо стани, буфер зациклений і вже заповнений синусом
                if (playState == PLAY_HALF)  playState = PLAY_IDLE;
                if (playState == PLAY_FULL)  playState = PLAY_IDLE;

                // Перериваємо тест, якщо користувач натиснув СТОП (PD1) або НАЗАД (PD3)
                if (system_audio_mode != 2) break;
            }

            // Якщо під час тесту натиснули кнопку СТОП — виходимо
            if (system_audio_mode != 2) {
                HAL_I2S_DMAStop(&hi2s3);
                playState = PLAY_IDLE;
                osDelay(5);
                extern uint16_t PcmTxBuffer[];
                HAL_I2S_Transmit_DMA(&hi2s3, PcmTxBuffer, 1024);
                continue;
            }

            // ====================================================================
            // ЕТАП Б: ПЕРЕХІД ДО ДЕКОДУВАННЯ WAV ФАЙЛУ З ФЛЕШКИ (16-BIT ТА 8-BIT)
            // ====================================================================
            extern char g_last_wav_filename[24];
            extern volatile uint8_t g_last_fs_error;
            static FATFS PlayFatFs;
            static uint8_t raw_8bit_buf[PLAY_BUFF_SIZE / 2];
            char playPath[32];

            snprintf(playPath, sizeof(playPath), "%s%s", USBHPath, g_last_wav_filename);

            // Монтируем диск с проверкой (как при записи)
            res = FR_NOT_READY;
            for (uint8_t attempt = 0; attempt < 5; attempt++) {
                osDelay(100);
                res = f_mount(&PlayFatFs, (TCHAR const*)USBHPath, 1);
                if (res == FR_OK) {
                    res = f_open(&file, playPath, FA_READ);
                    if (res == FR_OK) break;
                }
            }

            if (res == FR_OK) {
                f_read(&file, wav_header, 44, &br);

                if (memcmp(&wav_header[0], "RIFF", 4) != 0 || memcmp(&wav_header[8], "WAVE", 4) != 0) {
                    g_last_fs_error = 99; // Файл поврежден
                    system_audio_mode = 3;
                    HAL_I2S_DMAStop(&hi2s3);
                    f_close(&file);
                    f_mount(NULL, (TCHAR const*)USBHPath, 0);
                    continue;
                }

                uint16_t bits_per_sample = wav_header[34] | (wav_header[35] << 8);

                memset(PlayBuffer, 0, sizeof(PlayBuffer));
                if (bits_per_sample == 8) {
                    f_read(&file, raw_8bit_buf, PLAY_BUFF_SIZE / 2, &br);
                    for (UINT i = 0; i < br; i++) {
                        int16_t s16 = ((int16_t)raw_8bit_buf[i] - 128) << 8;
                        PlayBuffer[i * 2]     = s16;
                        PlayBuffer[i * 2 + 1] = s16;
                    }
                } else {
                    int16_t *pMono16 = (int16_t*)raw_8bit_buf;
                    f_read(&file, pMono16, PLAY_BUFF_SIZE, &br);
                    UINT samples_read = br / 2;
                    for (UINT i = 0; i < samples_read; i++) {
                        PlayBuffer[i * 2]     = pMono16[i];
                        PlayBuffer[i * 2 + 1] = pMono16[i];
                    }
                }

                HAL_I2S_DMAStop(&hi2s3);
                osDelay(5);

                // ВАЖНО: ставим playState != PLAY_IDLE ДО запуска DMA, чтобы прерывания сразу сработали!
                playState = PLAY_HALF;
                HAL_I2S_Transmit_DMA(&hi2s3, (uint16_t*)PlayBuffer, PLAY_BUFF_SIZE);

                while (br > 0 && system_audio_mode == 2 && global_file_recording_active == 0) {
                    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(500));

                    if (playState == PLAY_HALF) {
                        if (bits_per_sample == 8) {
                            f_read(&file, raw_8bit_buf, PLAY_BUFF_SIZE / 4, &br);
                            for (UINT i = 0; i < br; i++) {
                                int16_t s16 = ((int16_t)raw_8bit_buf[i] - 128) << 8;
                                PlayBuffer[i * 2]     = s16;
                                PlayBuffer[i * 2 + 1] = s16;
                            }
                        } else {
                            int16_t *pMono16 = (int16_t*)raw_8bit_buf;
                            f_read(&file, pMono16, PLAY_BUFF_SIZE / 2, &br);
                            UINT samples_read = br / 2;
                            for (UINT i = 0; i < samples_read; i++) {
                                PlayBuffer[i * 2]     = pMono16[i];
                                PlayBuffer[i * 2 + 1] = pMono16[i];
                            }
                        }
                        playState = PLAY_IDLE;
                    }
                    else if (playState == PLAY_FULL) {
                        uint32_t half_offset = PLAY_BUFF_SIZE / 2;
                        if (bits_per_sample == 8) {
                            f_read(&file, raw_8bit_buf, PLAY_BUFF_SIZE / 4, &br);
                            for (UINT i = 0; i < br; i++) {
                                int16_t s16 = ((int16_t)raw_8bit_buf[i] - 128) << 8;
                                PlayBuffer[half_offset + i * 2]     = s16;
                                PlayBuffer[half_offset + i * 2 + 1] = s16;
                            }
                        } else {
                            int16_t *pMono16 = (int16_t*)raw_8bit_buf;
                            f_read(&file, pMono16, PLAY_BUFF_SIZE / 2, &br);
                            UINT samples_read = br / 2;
                            for (UINT i = 0; i < samples_read; i++) {
                                PlayBuffer[half_offset + i * 2]     = pMono16[i];
                                PlayBuffer[half_offset + i * 2 + 1] = pMono16[i];
                            }
                        }
                        playState = PLAY_IDLE;
                    }
                }

                HAL_I2S_DMAStop(&hi2s3);
                playState = PLAY_IDLE;
                f_close(&file);
                f_mount(NULL, (TCHAR const*)USBHPath, 0);

                osDelay(5);
                if (system_audio_mode == 2) system_audio_mode = 0;

                extern uint16_t PcmTxBuffer[];
                HAL_I2S_Transmit_DMA(&hi2s3, PcmTxBuffer, 1024);
            }
            else {
                g_last_fs_error = (uint8_t)res; // Покажет код ошибки на экране, если файл не найден
                system_audio_mode = 3;
                f_mount(NULL, (TCHAR const*)USBHPath, 0);
                HAL_I2S_DMAStop(&hi2s3);
                osDelay(5);
                extern uint16_t PcmTxBuffer[];
                HAL_I2S_Transmit_DMA(&hi2s3, PcmTxBuffer, 1024);
            }

        }
    }
}


// Математичний генератор чинусоїди для заповнення буфера тесту
static void Fill_Buffer_With_Sine(uint16_t *pBuffer, uint32_t size, float frequency) {
    const float sample_rate = 48000.0f;
    for (uint32_t i = 0; i < size; i += 2) {
        // Генеруємо гармонійний сигнал 440 Гц
        int16_t sample = (int16_t)(12000.0f * sinf(2.0f * 3.14159265f * frequency * (float)i / sample_rate));
        pBuffer[i]     = (uint16_t)sample; // Лівий канал
        pBuffer[i + 1] = (uint16_t)sample; // Правий канал
    }
}

void AudioTask_Register(void) {
    const osThreadAttr_t audioTask_attributes = {
        .name = "AudioTask",
        .stack_size = 1024 * 4,
        .priority = (osPriority_t) osPriorityNormal,
    };
    AudioTaskHandle = osThreadNew(vAudioTask, NULL, &audioTask_attributes);
}
