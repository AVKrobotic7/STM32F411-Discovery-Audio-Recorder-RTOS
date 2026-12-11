//AVKrobotics 2026
// usb_record_task.c
//AVKrobotics 2026
// usb_record_task.c
// usb_record_task.c
// AVKrobotics 2026 - Monolithic USB Mass Storage Audio Recorder

#include "usb_record_task.h"
#include "fatfs.h"
#include "usb_host.h"
#include "usbh_core.h"
#include "audio_loopback.h"
#include "cmsis_os2.h"
#include <string.h>
#include "rtc.h"
#include <stdio.h>


// Глобальна змінна керування режимами всього проєкту (керується кнопками PD0-PD3)
volatile uint8_t system_audio_mode = 0; // 0-Live, 1-Record, 2-Playback, 3-Error

// Зв'язуємо змінні з файлу audio_loopback.c
extern volatile uint8_t global_file_recording_active;
extern int16_t UsbBufferForFile[FILE_BUFF_SIZE];
extern volatile uint32_t usb_file_buf_ready;
extern ApplicationTypeDef Appli_state;
// Имя последнего записанного файла (доступно для воспроизведения в audio_task.c)
char g_last_wav_filename[24] = "AUDIO.WAV";
// Добавьте вверху usb_record_task.c рядом с g_last_wav_filename:
//volatile uint8_t g_last_fs_error = 0;

//char g_last_wav_filename[24] = "REC001.WAV";
volatile uint8_t g_last_fs_error = 0;


// Локальна функція формування WAV-заголовка (44 байти) з підтримкою 16-біт та 8-біт
static void Write_Wav_Header_Local(FIL* file, uint32_t pcm_data_size, uint8_t is_8bit) {
    uint8_t header[44];
    uint32_t total_file_size = pcm_data_size + 36;
    uint16_t bits_per_sample = is_8bit ? 8 : 16;
    uint16_t block_align     = is_8bit ? 1 : 2;
    uint32_t byte_rate       = 48000 * 1 * block_align; // 48кГц, моно, 1 або 2 байти на семпл

    memcpy(&header[0], "RIFF", 4);
    memcpy(&header[4], &total_file_size, 4);
    memcpy(&header[8], "WAVE", 4);
    memcpy(&header[12], "fmt ", 4);
    
    uint32_t subchunk1_size = 16;
    uint16_t audio_format = 1;  // PCM формат
    uint16_t num_channels = 1;  // Моно мікрофон
    uint32_t sample_rate = 48000;

    memcpy(&header[16], &subchunk1_size, 4);
    memcpy(&header[20], &audio_format, 2);
    memcpy(&header[22], &num_channels, 2);
    memcpy(&header[24], &sample_rate, 4);
    memcpy(&header[28], &byte_rate, 4);
    memcpy(&header[32], &block_align, 2);
    memcpy(&header[34], &bits_per_sample, 2);
    
    memcpy(&header[36], "data", 4);
    memcpy(&header[40], &pcm_data_size, 4);

    UINT bw;
    f_lseek(file, 0); // Повертаємось на самий початок файлу
    f_write(file, header, 44, &bw); // Записуємо метадані
}


void vFileRecordTask(void *argument) {
    static FATFS UsbFatFs;
    static FIL UsbFile;
    char filePath[32];
    uint32_t total_written_bytes = 0;
    uint8_t file_is_open = 0;
    uint8_t rec_is_8bit = 0;
    UINT bw = 0;
    FRESULT res = FR_OK;

    global_file_recording_active = 0;

    for(;;) {
        // Світлодіод помилки PE9
        if (system_audio_mode == 3) {
            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_9, GPIO_PIN_SET);
        } else {
            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_9, GPIO_PIN_RESET);
        }

        // 1. АВТОМАТИЧНИЙ СТАРТ ЗАПИСУ (КНОПКА 1 - PD0)
        if (file_is_open == 0 && system_audio_mode == 1) {

            // Якщо флешка не розпізнана USB-хостом — одразу видаємо помилку
            if (Appli_state != APPLICATION_READY) {
                g_last_fs_error = 99; // Код 99 = USB флешка не готова (перевірте живлення PC0 / OTG)
                system_audio_mode = 3;
                osDelay(10);
                continue;
            }

            // Зчитуємо час із RTC (якщо RTC не налаштовано, використаємо лічильник тіків)
            RTC_TimeTypeDef sTime = {0};
            RTC_DateTypeDef sDate = {0};
            HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
            HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);

            if (sTime.Hours == 0 && sTime.Minutes == 0 && sTime.Seconds == 0) {
                // Резервне ім'я, якщо годинник RTC ще не запущений у CubeMX
                uint32_t sec_up = osKernelGetTickCount() / 1000;
                snprintf(g_last_wav_filename, sizeof(g_last_wav_filename), "REC%04lu.WAV", (sec_up % 9999));
            } else {
                snprintf(g_last_wav_filename, sizeof(g_last_wav_filename), "AUD%02d%02d.WAV", sTime.Hours, sTime.Minutes);
            }
            snprintf(filePath, sizeof(filePath), "%s%s", USBHPath, g_last_wav_filename);

            // Монтуємо том і відкриваємо файл (до 5 спроб)
            for (uint8_t attempt = 0; attempt < 5; attempt++) {
                osDelay(150);
                res = f_mount(&UsbFatFs, (TCHAR const*)USBHPath, 1);
                if (res == FR_OK) {
                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET); // PB2: Том прив'язано
                    res = f_open(&UsbFile, filePath, FA_CREATE_ALWAYS | FA_WRITE);
                    if (res == FR_OK) break;
                }
            }

            if (res == FR_OK) {
                f_lseek(&UsbFile, 44);
                f_sync(&UsbFile); // Фіксуємо створення файлу в таблиці FAT одразу
                total_written_bytes = 0;
                rec_is_8bit = g_audio_8bit_mode;
                usb_file_buf_ready = 0; // Скидаємо старий прапорець буфера
                file_is_open = 1;
                global_file_recording_active = 1;
                g_last_fs_error = 0;

                HAL_GPIO_WritePin(GPIOE, GPIO_PIN_7, GPIO_PIN_SET); // PE7: Запис пішов!
            } else {
                g_last_fs_error = (uint8_t)res;
                system_audio_mode = 3;
                HAL_GPIO_WritePin(GPIOE, GPIO_PIN_7, GPIO_PIN_RESET);
                HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);
            }
        }

        // 2. ФОНОВИЙ ЗАПИС PCM СЕМПЛІВ
        if (file_is_open == 1 && system_audio_mode == 1) {
            // Розмір половини UsbBufferForFile у байтах:
            // FILE_BUFF_SIZE елементів int16_t = FILE_BUFF_SIZE * 2 байт. Половина = FILE_BUFF_SIZE байт!
            // Для 8-біт записуємо рівно половину від цього (FILE_BUFF_SIZE / 2 байт).
            uint32_t half_bytes_16bit = FILE_BUFF_SIZE;
            uint32_t chunk_bytes = rec_is_8bit ? (half_bytes_16bit / 2) : half_bytes_16bit;
            uint8_t *pBase = (uint8_t*)UsbBufferForFile;

            if (usb_file_buf_ready == 1) {
                res = f_write(&UsbFile, pBase, chunk_bytes, &bw);
                total_written_bytes += bw;
                usb_file_buf_ready = 0;
                if (res != FR_OK) {
                    g_last_fs_error = (uint8_t)res;
                    system_audio_mode = 3;
                }
            }
            else if (usb_file_buf_ready == 2) {
                res = f_write(&UsbFile, &pBase[chunk_bytes], chunk_bytes, &bw);
                total_written_bytes += bw;
                usb_file_buf_ready = 0;
                if (res != FR_OK) {
                    g_last_fs_error = (uint8_t)res;
                    system_audio_mode = 3;
                }
            }
        }

        // 3. ЗУПИНКА ЗАПИСУ (КНОПКА 2 - PD1 або НАЗАД - PD3)
        if (file_is_open == 1 && (system_audio_mode != 1 || Appli_state == APPLICATION_DISCONNECT)) {
            if (Appli_state == APPLICATION_READY) {
                Write_Wav_Header_Local(&UsbFile, total_written_bytes, rec_is_8bit);
                f_sync(&UsbFile); // Примусово скидаємо кеш на флешку перед закриттям
            }
            f_close(&UsbFile);
            osDelay(50);
            f_mount(NULL, (TCHAR const*)USBHPath, 0);
            file_is_open = 0;
            global_file_recording_active = 0;

            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_7, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);
            if (system_audio_mode == 1) system_audio_mode = 0;
        }

        osDelay(1);
    }
}

