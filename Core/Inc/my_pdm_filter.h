#ifndef __MY_PDM_FILTER_H
#define __MY_PDM_FILTER_H

#include "main.h"

// Функція перетворення пачки PDM-бітів у 16-бітний PCM звук
// pPdmBuf - вхідний буфер сирих бітів, pPcmBuf - вихідний буфер моно-звуку
// pdm_samples - кількість 16-бітних слів у PDM буфері
void My_PDM_To_PCM(uint16_t *pPdmBuf, int16_t *pPcmBuf, uint32_t pdm_samples);

#endif // __MY_PDM_FILTER_H
