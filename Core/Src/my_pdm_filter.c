//AVKrobotics 2026 06 05

//AVKrobotics
#include "my_pdm_filter.h"

// Фільтр високих частот (зрізає інфразвуковий рокіт і гул мікрофона)
// В Core/Src/my_pdm_filter.c:
static int16_t Filter_HPF_AntiRumble(int16_t sample) {
    static int32_t x1 = 0, y1 = 0;
    static int32_t x2 = 0, y2 = 0;
    int32_t x0 = sample;

    // 1-й каскад ФВЧ (срез ~150 Гц)
    int32_t y0_1 = x0 - x1 + ((y1 * 248) >> 8);
    x1 = x0;
    y1 = y0_1;

    // 2-й каскад ФВЧ (полное подавление гула 50 Гц от USB-питания)
    int32_t y0_2 = y0_1 - x2 + ((y2 * 248) >> 8);
    x2 = y0_1;
    y2 = y0_2;

    return (int16_t)y0_2;
}


// ОНОВЛЕНО: Двокаскадний надлегкий ФНЧ (Low-Pass Filter) для повної ліквідації ВЧ-шипіння
static int16_t Filter_LPF_AntiHiss(int16_t sample) {
    static int32_t y1 = 0, y2 = 0;

    // Каскад 1: зріз ВЧ-шипіння PDM-потоку
    int32_t y0_1 = ((sample * 40) + (y1 * 216)) >> 8;
    y1 = y0_1;

    // Каскад 2: додаткове згладжування
    int32_t y0_2 = ((y0_1 * 40) + (y2 * 216)) >> 8;
    y2 = y0_2;

    return (int16_t)y0_2;
}


void My_PDM_To_PCM(uint16_t *pPdmBuf, int16_t *pPcmBuf, uint32_t pdm_samples) {
    uint32_t pcm_idx = 0;

    // Берем каждое 16-битное слово PDM без децимации на 4 слова (1 слово -> 1 PCM сэмпл)
    for (uint32_t i = 0; i < pdm_samples; i++) {
        uint16_t pdm_word = pPdmBuf[i];
        int32_t ones = 0;

        // Быстрый подсчет единичных бит в 16-битном слове (от 0 до 16, середина = 8)
        while (pdm_word) {
            pdm_word &= (pdm_word - 1);
            ones++;
        }

        // Размах (ones - 8) от -8 до +8. Умножаем на 1800 для громкого, чистого сигнала!
        int32_t pcm_val = (ones - 8) * 1800;

        // 1. Убираем постоянную составляющую и гул 50 Гц
        pcm_val = Filter_HPF_AntiRumble((int16_t)pcm_val);

        // 2. Сглаживаем ВЧ-шум 1-битного потока
        pcm_val = Filter_LPF_AntiHiss((int16_t)pcm_val);

        if (pcm_val > 32767)  pcm_val = 32767;
        if (pcm_val < -32768) pcm_val = -32768;

        pPcmBuf[pcm_idx++] = (int16_t)pcm_val;
    }
}

