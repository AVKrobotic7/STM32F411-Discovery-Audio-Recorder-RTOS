/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"
#include "crc.h"
#include "dma.h"
#include "fatfs.h"
#include "i2c.h"
#include "i2s.h"
#include "pdm2pcm.h"
#include "rtc.h"
#include "spi.h"
#include "tim.h"
#include "usb_host.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "st7735_rtos.h"
#include <stdio.h>
#include "display_task.h" //
#include "audio_task.h" // <-- Подключаем наш выделенный аудио-модуль
#include "mic_task.h" // якщо хендл MicTaskHandle лежить там
#include "audio_loopback.h"
#include "hardware_test.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void PeriphCommonClock_Config(void);
void MX_FREERTOS_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* Configure the peripherals common clocks */
  PeriphCommonClock_Config();

  /* USER CODE BEGIN SysInit */

  // Инициализируем объекты операционной системы и потоки
   // DisplayTask_Register(); // Сначала создаем дисплей и его очередь сообщений
    //AudioTask_Register();   // Затем запускаем аудио-плеер, который будет слать туда ноты


  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_I2C1_Init();
  MX_I2S2_Init();
  MX_I2S3_Init();
  MX_SPI1_Init();
  MX_SPI4_Init();
  MX_FATFS_Init();
  MX_CRC_Init();
  MX_PDM2PCM_Init();
  MX_TIM11_Init();
  MX_RTC_Init();
  /* USER CODE BEGIN 2 */
  // ====================================================================
      // 1. ЗНЯТТЯ ХИБНОГО БЛОКУВАННЯ ЗАХИСТУ OVERCURRENT (Пин PD5)
      // ====================================================================
      __HAL_RCC_GPIOD_CLK_ENABLE(); // Переконуємось, що порт D тактується

      GPIO_InitTypeDef GPIO_InitStructPD5 = {0};
      GPIO_InitStructPD5.Pin = GPIO_PIN_5;                  // Пін захисту OTG_FS_OverCurrent
      GPIO_InitStructPD5.Mode = GPIO_MODE_INPUT;             // Тільки на вхід
      GPIO_InitStructPD5.Pull = GPIO_PULLUP;                // ВИПРАВЛЕНО: Насильна підтяжка до +3.3V
      GPIO_InitStructPD5.Speed = GPIO_SPEED_FREQ_LOW;
      HAL_GPIO_Init(GPIOD, &GPIO_InitStructPD5);             // Запуск

      // ====================================================================
      // 2. ПРИМУСОВИЙ АПАРАТНИЙ СТАРТ ЖИВЛЕННЯ +5V НА USB-ХОСТ (Пин PC0)
      // ====================================================================
      __HAL_RCC_GPIOC_CLK_ENABLE(); // Переконуємось, що порт C тактується

      GPIO_InitTypeDef GPIO_InitStructPC0 = {0};
      GPIO_InitStructPC0.Pin = GPIO_PIN_0;                  // Наш пін OTG_FS_PowerSwitchOn
      GPIO_InitStructPC0.Mode = GPIO_MODE_OUTPUT_PP;         // Потужний вихід Push-Pull
      GPIO_InitStructPC0.Pull = GPIO_NOPULL;
      GPIO_InitStructPC0.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
      HAL_GPIO_Init(GPIOC, &GPIO_InitStructPC0);

      // Активний НИЗЬКИЙ рівень відмикає живлення на роз'єм USB Micro-AB
      HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0, GPIO_PIN_RESET);

      // Запалюємо перший світлодіод контролю старту силового ланцюга
      HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);

      // Даємо флешці стабільні 300 мс на запуск її власного контролера
      HAL_Delay(300);
     // ====================================================================

    // 1. АПАРАТНЕ НАЛАШТУВАННЯ КНОПОК PD0-PD3 ТА СВІТЛОДІОДІВ PB0-PB2, PE7-PE9
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStructPrivate = {0};

    // Налаштування кнопок PD0-PD3 (Вхід з підтяжкою до 3.3V)
    GPIO_InitStructPrivate.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3;
    GPIO_InitStructPrivate.Mode = GPIO_MODE_INPUT;
    GPIO_InitStructPrivate.Pull = GPIO_PULLUP;
    GPIO_InitStructPrivate.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStructPrivate);

    // Налаштування діагностичних світлодіодів PB0, PB1, PB2 (Вихід)
    GPIO_InitStructPrivate.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2;
    GPIO_InitStructPrivate.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStructPrivate.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStructPrivate);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2, GPIO_PIN_RESET); // Спочатку гасимо

    // Налаштування діагностичних світлодіодів PE7, PE8, PE9 (Виход)
    GPIO_InitStructPrivate.Pin = GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9;
    GPIO_InitStructPrivate.Mode = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(GPIOE, &GPIO_InitStructPrivate);
    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9, GPIO_PIN_RESET); // Гасимо

    HAL_Delay(10); // Стабілізація ліній

    // 2. Вмикаємо живлення аудіо-цепей на платі DISCO (Пин PD5)
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_5, GPIO_PIN_SET);
    HAL_Delay(10);

    // 3. Аппаратный сброс кодека CS43L22 (Пин PD4)
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_RESET);
    HAL_Delay(10);
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_SET);
    HAL_Delay(10);

    // Насильно вмикаємо апаратний ключ живлення +5V для USB флешки (Пин PC0)
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0, GPIO_PIN_SET);
    HAL_Delay(50);

    HAL_Delay(50); // Даємо стеку повністю завершити низькорівневу ініціалізацію

        // ====================================================================
        // 3. ТЕПЕР НАСИЛЬНО ПЕРЕХОПЛЮЄМО ЖИВЛЕННЯ ТА РЕГІСТРИ (ПІСЛЯ MX_USB_HOST_Init!)
        // ====================================================================
        __HAL_RCC_GPIOC_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();

        GPIO_InitTypeDef GPIO_InitStructInit = {0};
        GPIO_InitStructInit.Pin = GPIO_PIN_0;
        GPIO_InitStructInit.Mode = GPIO_MODE_OUTPUT_PP;
        GPIO_InitStructInit.Pull = GPIO_NOPULL;
        GPIO_InitStructInit.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
        HAL_GPIO_Init(GPIOC, &GPIO_InitStructInit);

        // ПРИМУСОВО ВМИКАЄМО ЖИВЛЕННЯ НА ФЛЕШКУ (Зелений світлодіод LD7 загориться)
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0, GPIO_PIN_RESET);
        HAL_Delay(100);

        // ЖОРСТКО ПРОПИСУЄМО ІГНОРУВАННЯ PA9 В РЕГІСТР ПІСЛЯ ТОГО, ЯК HAL ЙОГО ОБНУЛИВ!
        // Тепер це значення нікуди не зникне під час програвання мелодії заставки
        #define USB_OTG_FS_PERIPH_BASE 0x50000000UL
        #define USB_OTG_FS_GCCFG (*(__IO uint32_t *) (USB_OTG_FS_PERIPH_BASE + 0x38))
        USB_OTG_FS_GCCFG |= (1U << 21); // NOVBUSSENS = 1 (Ігнорувати апаратний стан PA9)
        // ============================


    // РЕЄСТРАЦІЯ ЗАДАЧ FREE RTOS ПІСЛЯ ІНІЦІАЛІЗАЦІЇ ПЕРИФЕРІЇ
    DisplayTask_Register();
    MicTask_Register();

    // === ДОДАНО: АВТОНОМНИЙ ТЕСТ ЗАЛІЗА ПЕРЕД СТАРТОМ RTOS ===
        // Якщо захочете вимкнути тест — просто закоментуйте рядок нижче!
       // extern void Run_Hardware_Self_Test(void);
        //Run_Hardware_Self_Test();
  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();  /* Call init function for freertos objects (in cmsis_os2.c) */
  MX_FREERTOS_Init();

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSI|RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 192;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 8;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief Peripherals Common Clock Configuration
  * @retval None
  */
void PeriphCommonClock_Config(void)
{
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

  /** Initializes the peripherals clock
  */
  PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_I2S;
  PeriphClkInitStruct.PLLI2S.PLLI2SN = 200;
  PeriphClkInitStruct.PLLI2S.PLLI2SM = 5;
  PeriphClkInitStruct.PLLI2S.PLLI2SR = 2;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM5 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM5)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
