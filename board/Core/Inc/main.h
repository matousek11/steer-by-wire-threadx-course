/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32h7xx_hal.h"

#include "stm32h7xx_nucleo.h"
#include <stdio.h>

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "tx_api.h"

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */
/* ThreadX tick rate used by application code. Must match TX_TIMER_TICKS_PER_SECOND
   set in CubeMX (ThreadX settings), which also configures SysTick. */
#define APP_TICKS_PER_SECOND             1000U

#if !defined(TX_TIMER_TICKS_PER_SECOND) || (TX_TIMER_TICKS_PER_SECOND != APP_TICKS_PER_SECOND)
#error "APP_TICKS_PER_SECOND does not match TX_TIMER_TICKS_PER_SECOND (set the same value in CubeMX)"
#endif

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define LED1_R_Pin GPIO_PIN_2
#define LED1_R_GPIO_Port GPIOE
#define LED2_R_Pin GPIO_PIN_6
#define LED2_R_GPIO_Port GPIOE
#define LED2_G_Pin GPIO_PIN_0
#define LED2_G_GPIO_Port GPIOA
#define SD_PWR_Pin GPIO_PIN_3
#define SD_PWR_GPIO_Port GPIOA
#define LED3_G_Pin GPIO_PIN_0
#define LED3_G_GPIO_Port GPIOB
#define SW3_Pin GPIO_PIN_10
#define SW3_GPIO_Port GPIOE
#define SW3_EXTI_IRQn EXTI15_10_IRQn
#define LED1_G_Pin GPIO_PIN_12
#define LED1_G_GPIO_Port GPIOE
#define LED3_R_Pin GPIO_PIN_15
#define LED3_R_GPIO_Port GPIOE
#define SW2_Pin GPIO_PIN_11
#define SW2_GPIO_Port GPIOD
#define SW2_EXTI_IRQn EXTI15_10_IRQn
#define SD_WP_Pin GPIO_PIN_3
#define SD_WP_GPIO_Port GPIOG
#define SW1_Pin GPIO_PIN_7
#define SW1_GPIO_Port GPIOB
#define SW1_EXTI_IRQn EXTI9_5_IRQn

/* USER CODE BEGIN Private defines */
//use this define to set this board as sender,
// change it to 0 to set this board as receiver
#define IS_SENDER_BOARD 1

#ifndef IS_SENDER_BOARD
#error "IS_SENDER_BOARD is not defined, set it in main.h (1 = sender, 0 = receiver)"
#elif (IS_SENDER_BOARD != 0) && (IS_SENDER_BOARD != 1)
#error "IS_SENDER_BOARD must be 0 or 1"
#endif
/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
