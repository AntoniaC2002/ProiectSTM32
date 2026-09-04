/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include "adc.h"
#include "tim.h"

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
/* USER CODE BEGIN Variables */

extern osMutexId_t mtxStatsHandle;

/* USER CODE END Variables */
/* Definitions for TaskCanRx */
osThreadId_t TaskCanRxHandle;
const osThreadAttr_t TaskCanRx_attributes = {
  .name = "TaskCanRx",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityRealtime,
};
/* Definitions for TaskControl */
osThreadId_t TaskControlHandle;
const osThreadAttr_t TaskControl_attributes = {
  .name = "TaskControl",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* Definitions for TaskReport */
osThreadId_t TaskReportHandle;
const osThreadAttr_t TaskReport_attributes = {
  .name = "TaskReport",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for qRawFrames */
osMessageQueueId_t qRawFramesHandle;
const osMessageQueueAttr_t qRawFrames_attributes = {
  .name = "qRawFrames"
};
/* Definitions for qAlerts */
osMessageQueueId_t qAlertsHandle;
const osMessageQueueAttr_t qAlerts_attributes = {
  .name = "qAlerts"
};
/* Definitions for mtxStats */
osMutexId_t mtxStatsHandle;
const osMutexAttr_t mtxStats_attributes = {
  .name = "mtxStats"
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartTaskCanRx(void *argument);
void StartTaskControl(void *argument);
void StartTaskReport(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */
  /* Create the mutex(es) */
  /* creation of mtxStats */
  mtxStatsHandle = osMutexNew(&mtxStats_attributes);

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* creation of qRawFrames */
  qRawFramesHandle = osMessageQueueNew (32, sizeof(CanFrame_t), &qRawFrames_attributes);

  /* creation of qAlerts */
  qAlertsHandle = osMessageQueueNew (16, sizeof(Alert_t), &qAlerts_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of TaskCanRx */
  TaskCanRxHandle = osThreadNew(StartTaskCanRx, NULL, &TaskCanRx_attributes);

  /* creation of TaskControl */
  TaskControlHandle = osThreadNew(StartTaskControl, NULL, &TaskControl_attributes);

  /* creation of TaskReport */
  TaskReportHandle = osThreadNew(StartTaskReport, NULL, &TaskReport_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartTaskCanRx */
/**
  * @brief  Function implementing the TaskCanRx thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartTaskCanRx */
void StartTaskCanRx(void *argument)
{
  /* USER CODE BEGIN StartTaskCanRx */
  CanFrame_t frame;
  Alert_t    alert;

  typedef struct {
      uint32_t id;
      uint32_t min_period_ms;
      uint32_t last_seen_ms;
      uint32_t violations;
  } IdProfile_t;

  static IdProfile_t profiles[] = {
      { 0x100, 40, 0, 0 },
      { 0x123, 40, 0, 0 },
      { 0x200, 40, 0, 0 },
      { 0x301, 40, 0, 0 },
  };
  const int n_profiles = sizeof(profiles) / sizeof(profiles[0]);

  for(;;)
  {
      if (osMessageQueueGet(qRawFramesHandle, &frame, NULL, osWaitForever) == osOK)
      {
          uint8_t anomalie = 0;
          uint32_t lat = (__HAL_TIM_GET_COUNTER(&htim2) - frame.rx_us) & 0xFFFF;
          if (lat > 60000) lat = 0;

          int idx = -1;
          for (int i = 0; i < n_profiles; i++) {
              if (frame.id == profiles[i].id) { idx = i; break; }
          }

          if (idx < 0) {
              alert.type         = ALERT_UNKNOWN_ID;
              alert.id           = frame.id;
              alert.value        = 0;
              alert.timestamp_ms = frame.timestamp_ms;
              osMessageQueuePut(qAlertsHandle, &alert, 0, 0);
              anomalie = 1;
          }
          else {
              IdProfile_t *p = &profiles[idx];

              if (p->last_seen_ms != 0) {
                  uint32_t delta = frame.timestamp_ms - p->last_seen_ms;

                  if (delta < p->min_period_ms) {
                      p->violations++;
                      if (p->violations == 3) {
                          alert.type         = ALERT_RATE_HIGH;
                          alert.id           = frame.id;
                          alert.value        = delta;
                          alert.timestamp_ms = frame.timestamp_ms;
                          osMessageQueuePut(qAlertsHandle, &alert, 0, 0);
                          anomalie = 1;
                      }
                  } else {
                      p->violations = 0;
                  }
              }
              p->last_seen_ms = frame.timestamp_ms;
          }

          /* sectiune critica: actualizam starea partajata */
          if (osMutexAcquire(mtxStatsHandle, 10) == osOK) {
              g_stats.total_frames++;
              if (anomalie) {
                  g_stats.total_alerts++;
                  g_stats.alarma_activa    = 1;
                  g_stats.ultima_alerta_ms = frame.timestamp_ms;
                  g_stats.lat_suma_us += lat;
                  g_stats.lat_count++;
                  if (lat < g_stats.lat_min_us) g_stats.lat_min_us = lat;
                  if (lat > g_stats.lat_max_us) g_stats.lat_max_us = lat;
              }
              osMutexRelease(mtxStatsHandle);
          }

          if (anomalie) {
              HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);
          }
      }
  }
  /* USER CODE END StartTaskCanRx */
}

/* USER CODE BEGIN Header_StartTaskControl */
/**
* @brief Function implementing the TaskControl thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskControl */
void StartTaskControl(void *argument)
{
  /* USER CODE BEGIN StartTaskControl */
  extern void CAN_SendFrame(uint32_t id, uint8_t *data, uint8_t len);

  uint32_t filtrat = 0;
  uint8_t  primul  = 1;
  uint32_t tick    = 0;
  uint8_t  payload[8] = {0};

  for(;;)
  {
      /* --- 1. Citire temperatura (PWM oprit pentru acuratete) --- */
      uint32_t duty_curent = __HAL_TIM_GET_COMPARE(&htim3, TIM_CHANNEL_2);
      __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, 0);
      osDelay(20);

      uint32_t suma = 0;
      for (int i = 0; i < 16; i++) {
          HAL_ADC_Start(&hadc1);
          HAL_ADC_PollForConversion(&hadc1, 100);
          suma += HAL_ADC_GetValue(&hadc1);
          HAL_ADC_Stop(&hadc1);
      }
      __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, duty_curent);

      uint32_t mv = ((suma / 16) * 3300) / 4095;
      if (primul) { filtrat = mv; primul = 0; }
      else        { filtrat = (filtrat * 7 + mv) / 8; }

      int32_t temp10 = (filtrat * 59) / 100;

      /* --- 2. Verifica starea de alarma --- */
      uint8_t alarma = 0;
      if (osMutexAcquire(mtxStatsHandle, 10) == osOK) {
          g_stats.temperatura_x10 = temp10;
          alarma = g_stats.alarma_activa;
          osMutexRelease(mtxStatsHandle);
      }

      /* --- 3. Comanda ventilatorului --- */
      uint32_t duty;
      if (alarma) {
          duty = 999;
      } else if (temp10 < 250) {
          duty = 0;
      } else if (temp10 > 350) {
          duty = 999;
      } else {
          duty = ((temp10 - 250) * 999) / 100;
      }
      __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, duty);

      /* --- 4. Difuzeaza temperatura pe CAN --- */
      payload[0] = (temp10 >> 8) & 0xFF;
      payload[1] = temp10 & 0xFF;
      payload[2] = duty / 10;
      CAN_SendFrame(0x100, payload, 3);
      osDelay(50);
      CAN_SendFrame(0x200, payload, 3);

      printf("T=%ld.%ld C  PWM=%lu%%  %s\r\n",
             temp10 / 10, temp10 % 10, duty / 10,
             alarma ? "[ALARMA - fail-safe]" : "");

      /* --- 5. Raport latenta --- */
      if (tick % 10 == 5) {
          uint32_t mn = 0, mx = 0, med = 0, cnt = 0;
          if (osMutexAcquire(mtxStatsHandle, 10) == osOK) {
              cnt = g_stats.lat_count;
              if (cnt) {
                  mn  = g_stats.lat_min_us;
                  mx  = g_stats.lat_max_us;
                  med = g_stats.lat_suma_us / cnt;
              }
              osMutexRelease(mtxStatsHandle);
          }
          if (cnt) {
              printf("=== Latenta ISR->decizie (%lu masuratori): min=%lu us, max=%lu us, mediu=%lu us ===\r\n",
                     cnt, mn, mx, med);
          }
      }

      /* --- 6. Atacuri simulate --- */
      if (tick % 10 == 9) {
          uint8_t evil[8] = {0x66, 0x66, 0, 0, 0, 0, 0, 0};
          CAN_SendFrame(0x7FF, evil, 2);
      }

      if (tick % 20 == 19) {
          uint8_t flood[8] = {0xFF};
          for (int i = 0; i < 20; i++) {
              CAN_SendFrame(0x100, flood, 8);
              osDelay(2);
          }
      }

      /* --- 7. Butonul B1 reseteaza alarma --- */
      if (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET) {
          if (osMutexAcquire(mtxStatsHandle, 10) == osOK) {
              g_stats.alarma_activa = 0;
              osMutexRelease(mtxStatsHandle);
          }
          HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
          printf("--- Alarma resetata manual ---\r\n");
      }

      tick++;
      osDelay(1000);
  }
  /* USER CODE END StartTaskControl */
}

/* USER CODE BEGIN Header_StartTaskReport */
/**
* @brief Function implementing the TaskReport thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskReport */
void StartTaskReport(void *argument)
{
  /* USER CODE BEGIN StartTaskReport */
  Alert_t alert;

  for(;;)
  {
      if (osMessageQueueGet(qAlertsHandle, &alert, NULL, osWaitForever) == osOK)
      {
          uint32_t nf = 0, na = 0;
          if (osMutexAcquire(mtxStatsHandle, 10) == osOK) {
              nf = g_stats.total_frames;
              na = g_stats.total_alerts;
              osMutexRelease(mtxStatsHandle);
          }

          switch (alert.type) {
              case ALERT_UNKNOWN_ID:
                  printf(">>> [%lu ms] ATAC: ID neautorizat 0x%03lX  (frame-uri: %lu, alerte: %lu)\r\n",
                         alert.timestamp_ms, alert.id, nf, na);
                  break;
              case ALERT_RATE_HIGH:
                  printf(">>> [%lu ms] ATAC: flood pe 0x%03lX la %lu ms  (frame-uri: %lu, alerte: %lu)\r\n",
                         alert.timestamp_ms, alert.id, alert.value, nf, na);
                  break;
              default:
                  printf(">>> [%lu ms] Anomalie necunoscuta\r\n", alert.timestamp_ms);
                  break;
          }
      }
  }
  /* USER CODE END StartTaskReport */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

