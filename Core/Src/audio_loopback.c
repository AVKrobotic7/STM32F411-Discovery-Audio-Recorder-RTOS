//AVKrobotics 2026 06 05

//AVKrobotics 2026 06 05

//AVKrobotics
#include "audio_loopback.h"
#include "i2s.h"      // Підключаємо &hi2s2 (мікрофон) та &hi2s3 (кодек)
#include "i2c.h"      // Підключаємо &hi2c1 для налаштування кодека
#include "my_pdm_filter.h" // Підключаємо НАШ власний фільтр
#include <string.h>
#include "pdm2pcm.h"

// ВИПРАВЛЕНО: Додаємо інклуд ядра USB хоста, щоб компілятор знав тип ApplicationTypeDef
#include "usbh_core.h"
#include "usb_host.h"

// ДЛЯ ЗВ'ЯЗКУ З СТРУКТУРОЮ ДИСПЛЕЯ:
#include "display_task.h"

// ОБОВ'ЯЗКОВО ДЛЯ НА ТИВНИХ ФУНКЦІЙ FreeRTOS:
#include "FreeRTOS.h"
#include "task.h"

// ОБОВ'ЯЗКОВО ДЛЯ CMSIS-RTOS V2:
#include "cmsis_os2.h"

extern osMessageQueueId_t displayQueueHandle;
extern ApplicationTypeDef Appli_state;

#define PDM_BUFF_SIZE        2048  // Половина = 1024 слова PDM -> 256 сэмплов PCM
#define PCM_BUFF_SIZE        1024  // Половина = 512 полуслов (256 стерео-сэмплов L+R)

#define CS43L22_I2C_ADDR     0x94

static uint16_t PdmRxBuffer[PDM_BUFF_SIZE];
static uint16_t PcmTxBuffer[PCM_BUFF_SIZE];
static int16_t  MonoPcmBuffer[PCM_BUFF_SIZE / 4];

// Глобальні змінні обміну (реалізація для лінкера)
int16_t  UsbBufferForFile[FILE_BUFF_SIZE];
volatile uint32_t usb_file_buf_ready = 0;
static uint32_t internal_usb_idx = 0;

// ВИПРАВЛЕНО ПОМИЛКУ ЛІНКЕРА: Фізично створюємо змінну тут, щоб лінкер її бачив!
volatile uint8_t global_file_recording_active = 0;
extern volatile uint8_t system_audio_mode;
// 1. В начале файла рядом с global_file_recording_active:
volatile uint8_t g_audio_8bit_mode = 0; // 0 = 16 бит (пустой квадрат), 1 = 8 бит (полный квадрат)


osThreadId_t MicTaskHandle = NULL;

typedef enum {
    MIC_HALF,
    MIC_FULL,
    MIC_IDLE
} MicState_t;

static volatile MicState_t micState = MIC_IDLE;

// Ініціалізація регістрів звукового чипа CS43L22 через I2C
static void CS43L22_Local_Init(void) {
    // ВИПРАВЛЕНО: Повертаємо масив reg[2] для коректної передачі вказівника в HAL_I2C
    uint8_t reg[2];

    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_RESET);
    osDelay(10);
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_SET);
    osDelay(10);

    reg[0] = 0x02; reg[1] = 0x01; HAL_I2C_Master_Transmit(&hi2c1, CS43L22_I2C_ADDR, reg, 2, 100);
    reg[0] = 0x04; reg[1] = 0xAF; HAL_I2C_Master_Transmit(&hi2c1, CS43L22_I2C_ADDR, reg, 2, 100);
    reg[0] = 0x06; reg[1] = 0x07; HAL_I2C_Master_Transmit(&hi2c1, CS43L22_I2C_ADDR, reg, 2, 100);
    reg[0] = 0x20; reg[1] = 0x00; HAL_I2C_Master_Transmit(&hi2c1, CS43L22_I2C_ADDR, reg, 2, 100); // Было 0xF0 (-12dB), ставим 0x00 (0dB)
    reg[0] = 0x21; reg[1] = 0x00; HAL_I2C_Master_Transmit(&hi2c1, CS43L22_I2C_ADDR, reg, 2, 100); // Было 0xF0 (-12dB), ставим 0x00 (0dB)
    reg[0] = 0x02; reg[1] = 0x9E; HAL_I2C_Master_Transmit(&hi2c1, CS43L22_I2C_ADDR, reg, 2, 100);
    // Апаратне підсилення PCM-каналу кодека +12 dB (0x18 = +12 dB, 0x00 = 0 dB)
    reg[0] = 0x1A; reg[1] = 0x18; HAL_I2C_Master_Transmit(&hi2c1, CS43L22_I2C_ADDR, reg, 2, 100);
    reg[0] = 0x1B; reg[1] = 0x18; HAL_I2C_Master_Transmit(&hi2c1, CS43L22_I2C_ADDR, reg, 2, 100);
}

void HAL_I2S_RxHalfCpltCallback(I2S_HandleTypeDef *hi2s) {
    if (hi2s->Instance == SPI2) {
        micState = MIC_HALF;
        if (MicTaskHandle != NULL) vTaskNotifyGiveFromISR((TaskHandle_t)MicTaskHandle, NULL);
    }
}

void HAL_I2S_RxCpltCallback(I2S_HandleTypeDef *hi2s) {
    if (hi2s->Instance == SPI2) {
        micState = MIC_FULL;
        if (MicTaskHandle != NULL) vTaskNotifyGiveFromISR((TaskHandle_t)MicTaskHandle, NULL);
    }
}

// 2. Обновленная функция масштабирования и отправки на кодек:
static void Copy_Mono_To_Stereo_With_Gain(int16_t *pSrc, uint16_t *pDst, uint32_t samples_count) {
    uint32_t dstIdx = 0;
    uint8_t is_8bit = g_audio_8bit_mode;

    for (uint32_t i = 0; i < samples_count; i++) {
        // Зменшуємо підсилення з 4 до 2 (чистіший звук без пересичення)
        //int32_t sample = (int32_t)pSrc[i] * 4;
        int32_t sample = (int32_t)pSrc[i];

        // Шумоподавлювач (Noise Gate): приглушаємо фонове шипіння в паузах
        int32_t abs_val = (sample < 0) ? -sample : sample;
        if (abs_val < 1100) {
            sample = sample >> 2; // У тиші послаблюємо шум у 4 рази
        }

        if (sample > 30000)  sample = 30000;
        if (sample < -30000) sample = -30000;

        int16_t out_sample;
        if (is_8bit) {
            int8_t sample_8bit = (int8_t)(sample >> 8);
            out_sample = ((int16_t)sample_8bit) << 8;
        } else {
            out_sample = (int16_t)sample;
        }

        pSrc[i] = out_sample;
        pDst[dstIdx++] = (uint16_t)out_sample;
        pDst[dstIdx++] = (uint16_t)out_sample;
    }
}




void Generate_Fast_Tone(uint16_t *pDst, uint32_t note_index, uint32_t samples_count) {
    static uint32_t toggle_counter = 0;
    static uint16_t current_level = 0x1500;
    const uint32_t note_periods[] = {91, 81, 72, 68, 61, 54, 48};
    uint32_t period = note_periods[note_index % 7];
    uint32_t dstIdx = 0;
    for (uint32_t i = 0; i < samples_count; i++) {
        toggle_counter++;
        if (toggle_counter >= period) {
            toggle_counter = 0;
            current_level = (current_level == 0x1500) ? 0xEA00 : 0x1500;
        }
        pDst[dstIdx++] = current_level; pDst[dstIdx++] = current_level;
    }
}

void vMicTask(void *argument) {
    memset(PdmRxBuffer, 0, sizeof(PdmRxBuffer));
    memset(PcmTxBuffer, 0, sizeof(PcmTxBuffer));
    internal_usb_idx = 0;
    usb_file_buf_ready = 0;

    osDelay(10);
    CS43L22_Local_Init();

    HAL_I2S_Receive_DMA(&hi2s2, PdmRxBuffer, PDM_BUFF_SIZE);
    HAL_I2S_Transmit_DMA(&hi2s3, PcmTxBuffer, PCM_BUFF_SIZE);

    uint32_t display_update_counter = 0;
    uint32_t test_frame_ticks = 0;
    uint8_t test_volume = 2;
    int8_t test_direction = 2;

    // Лічильники для захисту від брязкання контактів (Debounce)
    static uint16_t debounce_rec = 0;
    static uint16_t debounce_stop = 0;
    static uint16_t debounce_play = 0;
    static uint16_t debounce_back = 0;
    static uint16_t debounce_pa0 = 0; // Лічильник для синьої кнопки PA0 (16 bit <-> 8 bit)

    extern volatile uint8_t system_audio_mode;
    system_audio_mode = 0; // Стартуємо в режимі LIVE мікрофона

    while(1) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        uint32_t current_note_idx = (test_frame_ticks / 40); // Вирівняно темп нот під I2S 96 кГц
        if (current_note_idx >= 7) current_note_idx = 6;
        uint32_t samples_to_process = PCM_BUFF_SIZE / 4; // 256 моно-семплів

        // --- ЕТАП 1: ГРАФІЧНИЙ ТА ЗВУКОВИЙ ТЕСТ ЗАСТАВКИ (5 СЕКУНД) ---
        if (test_frame_ticks <= 280) {
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET); // PB0 (TEST) горить
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET);
            system_audio_mode = 0;

            if (micState == MIC_HALF) {
                Generate_Fast_Tone(PcmTxBuffer, current_note_idx, samples_to_process);
                micState = MIC_IDLE;
            }
            else if (micState == MIC_FULL) {
                Generate_Fast_Tone(&PcmTxBuffer[PCM_BUFF_SIZE / 2], current_note_idx, samples_to_process);
                micState = MIC_IDLE;
            }
        }
        // --- ЕТАП 2: РЕЖИМ МІКРОФОНА ТА АПАРАТНОГО СКАНУВАННЯ ---
        else {
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET); // PB0 гасне після заставки

            if (micState == MIC_HALF) {
                // Фірмовий фільтр ST PDM2PCM: 16 блоків по 64 слова PDM -> 256 семплів PCM
                for (uint32_t offset = 0; offset < 16; offset++) {
                    MX_PDM2PCM_Process(&PdmRxBuffer[offset * 64], (uint16_t *)&MonoPcmBuffer[offset * 16]);
                }
                Copy_Mono_To_Stereo_With_Gain(MonoPcmBuffer, PcmTxBuffer, samples_to_process);
                micState = MIC_IDLE;
            }
            else if (micState == MIC_FULL) {
                uint16_t *pSecondHalfPdm = &PdmRxBuffer[PDM_BUFF_SIZE / 2];
                for (uint32_t offset = 0; offset < 16; offset++) {
                    MX_PDM2PCM_Process(&pSecondHalfPdm[offset * 64], (uint16_t *)&MonoPcmBuffer[offset * 16]);
                }
                Copy_Mono_To_Stereo_With_Gain(MonoPcmBuffer, &PcmTxBuffer[PCM_BUFF_SIZE / 2], samples_to_process);
                micState = MIC_IDLE;
            }

            // ШВИДКЕ КОПІЮВАННЯ СЕМПЛІВ У БУФЕР ФЛЕШКИ (16-біт або 8-біт упаковані байти)
            if (g_audio_8bit_mode == 0) {
                for (uint32_t i = 0; i < samples_to_process; i++) {
                    UsbBufferForFile[internal_usb_idx++] = MonoPcmBuffer[i];
                    if (internal_usb_idx == FILE_BUFF_SIZE / 2) {
                        usb_file_buf_ready = 1;
                    }
                    else if (internal_usb_idx >= FILE_BUFF_SIZE) {
                        usb_file_buf_ready = 2;
                        internal_usb_idx = 0;
                    }
                }
            } else {
                // Упаковуємо 8-бітні беззнакові WAV-семпли (0..255) по 2 байти в одне слово int16_t
                uint8_t *pUsbBytes = (uint8_t*)UsbBufferForFile;
                for (uint32_t i = 0; i < samples_to_process; i++) {
                    uint8_t sample_u8 = (uint8_t)((MonoPcmBuffer[i] >> 8) + 128);
                    pUsbBytes[internal_usb_idx++] = sample_u8;
                    if (internal_usb_idx == FILE_BUFF_SIZE / 2) {
                        usb_file_buf_ready = 1; // Готово 1024 байти (економія пам'яті x2)
                    }
                    else if (internal_usb_idx >= FILE_BUFF_SIZE) {
                        usb_file_buf_ready = 2; // Готові наступні 1024 байти
                        internal_usb_idx = 0;
                    }
                }
            }

            // --- ІНТЕЛЕКТУАЛЬНИЙ ЦИФРОВИЙ ДЕБЛАЙЗЕР КНОПОК (PD0-PD3 + PA0) ---

            // Кнопка 1: ЗАПИС (Пін PD0)
            if (HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_0) == GPIO_PIN_RESET) {
                debounce_rec++;
                if (debounce_rec >= 35) { // Кнопка стабільно натиснута ~45 мс
                    debounce_rec = 0;
                    if (system_audio_mode == 0) system_audio_mode = 1;
                }
            } else {
                debounce_rec = 0;
            }

            // Кнопка 2: СТОП (Пін PD1)
            if (HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_1) == GPIO_PIN_RESET) {
                debounce_stop++;
                if (debounce_stop >= 35) {
                    debounce_stop = 0;
                    if (system_audio_mode == 1) system_audio_mode = 0;
                }
            } else {
                debounce_stop = 0;
            }

            // Кнопка 3: ВІДТВОРЕННЯ (Пін PD2)
            if (HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_2) == GPIO_PIN_RESET) {
                debounce_play++;
                if (debounce_play >= 35) {
                    debounce_play = 0;
                    if (system_audio_mode == 0) system_audio_mode = 2;
                }
            } else {
                debounce_play = 0;
            }

            // Кнопка 4: НАЗАД (Пін PD3)
            if (HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_3) == GPIO_PIN_RESET) {
                debounce_back++;
                if (debounce_back >= 35) {
                    debounce_back = 0;
                    system_audio_mode = 0; // Примусовий скид у будь-якому стані
                }
            } else {
                debounce_back = 0;
            }

            // Кнопка 5: ПЕРЕМИКАННЯ 16 BIT <-> 8 BIT (Синя кнопка PA0)
            if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET) {
                if (debounce_pa0 < 40) {
                    debounce_pa0++;
                    if (debounce_pa0 == 35 && global_file_recording_active == 0) {
                        g_audio_8bit_mode = !g_audio_8bit_mode;
                        internal_usb_idx = 0;
                        usb_file_buf_ready = 0;
                    }
                }
            } else {
                debounce_pa0 = 0;
            }
        }

        // --- БЛОК ВІДОБРАЖЕННЯ НА ДИСПЛЕЙ ---
        display_update_counter++;

        if (test_frame_ticks <= 280) {
            if (display_update_counter >= 2) {
                display_update_counter = 0;
                test_frame_ticks += 2;
                uint8_t final_volume = test_volume;
                test_volume += test_direction;
                if (test_frame_ticks == 140) test_direction = -2;
                if (test_volume > 100) test_volume = 100;
                if (test_volume < 2)   test_volume = 2;
                final_volume = (final_volume / 2) * 2;

                if (displayQueueHandle != NULL) {
                    DisplayMsg_t msg = { .frequency = 0.0f, .duration = 0, .noteIndex = 888, .volumeLevel = final_volume };
                    osMessageQueuePut(displayQueueHandle, &msg, 0, 0);
                }
            }
        }
        else {
            if (display_update_counter >= 6) {
                display_update_counter = 0;

                int16_t peak_value = 0;
                for (uint32_t i = 0; i < samples_to_process; i++) {
                    int16_t sample = MonoPcmBuffer[i];
                    if (sample < 0) sample = -sample;
                    if (sample > peak_value) peak_value = sample;
                }

                // Нормалізація VU-метра під чистий сигнал PDM2PCM
                uint8_t final_volume = ((uint32_t)peak_value * 100) / 8000;
                if (final_volume > 100) final_volume = 100;
                final_volume = (final_volume / 2) * 2;

                uint32_t mode_to_send = 999;
                if (system_audio_mode == 1) mode_to_send = 777; // RECORD
                if (system_audio_mode == 2) mode_to_send = 555; // PLAYBACK
                if (system_audio_mode == 3) mode_to_send = 404; // ERROR

                if (displayQueueHandle != NULL) {
                    DisplayMsg_t msg = { .frequency = 0.0f, .duration = 0, .noteIndex = mode_to_send, .volumeLevel = final_volume };
                    osMessageQueuePut(displayQueueHandle, &msg, 0, 0);
                }
            }
        }
    }
}





void MicTask_Register(void) {
    const osThreadAttr_t micTask_attributes = {
        .name = "MicTask",
        .stack_size = 512 * 4,
        .priority = (osPriority_t) osPriorityHigh,
    };
    MicTaskHandle = osThreadNew(vMicTask, NULL, &micTask_attributes);
}
