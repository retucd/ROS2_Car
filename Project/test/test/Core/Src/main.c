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
#include "adc.h"
#include "dma.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "oled.h"
#include "Test_Speed.h"
#include "Control_Motor.h"
#include "Wit_Imu_Sensor.h"
#include <stdio.h>
#include <string.h>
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
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#define PC_RX_BUF_SIZE 64

static uint8_t pc_rx_byte = 0;
static char pc_rx_buf[PC_RX_BUF_SIZE];
static volatile uint8_t pc_rx_index = 0;
static volatile uint8_t pc_rx_comma_count = 0;
static volatile uint8_t pc_cmd_ready = 0;

static float pc_motor_a_speed = 0.0f;
static float pc_motor_b_speed = 0.0f;
static uint8_t pc_motor_a_dir = 1;
static uint8_t pc_motor_b_dir = 1;

static void PC_Command_Process(void)
{
    float speed_a;
    float speed_b;
    int dir_a;
    int dir_b;
    char cmd_buf[PC_RX_BUF_SIZE];

    if (pc_cmd_ready == 0)
    {
        return;
    }

    __disable_irq();
    strncpy(cmd_buf, pc_rx_buf, PC_RX_BUF_SIZE);
    cmd_buf[PC_RX_BUF_SIZE - 1] = '\0';
    pc_cmd_ready = 0;
    __enable_irq();

    if (sscanf(cmd_buf, "%f,%f,%d,%d,", &speed_b, &speed_a, &dir_b, &dir_a) == 4)
    {
        if (dir_a != 0)
        {
            dir_a = 1;
        }

        if (dir_b != 0)
        {
            dir_b = 1;
        }

        pc_motor_a_speed = speed_a;
        pc_motor_b_speed = speed_b;
        pc_motor_a_dir = (uint8_t)dir_a;
        pc_motor_b_dir = (uint8_t)dir_b;
    }
}

void PC_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        if (pc_cmd_ready == 0)
        {
            if (pc_rx_byte == ',')
            {
                pc_rx_comma_count++;
            }

            if (pc_rx_index < (PC_RX_BUF_SIZE - 1))
            {
                pc_rx_buf[pc_rx_index++] = (char)pc_rx_byte;
            }
            else
            {
                pc_rx_index = 0;
                pc_rx_comma_count = 0;
            }

            if ((pc_rx_comma_count >= 4) || (pc_rx_byte == '\n') || (pc_rx_byte == '\r'))
            {
                pc_rx_buf[pc_rx_index] = '\0';
                pc_rx_index = 0;
                pc_rx_comma_count = 0;
                pc_cmd_ready = 1;
            }
        }

        HAL_UART_Receive_IT(&huart1, &pc_rx_byte, 1);
    }
}

int fputc(int ch, FILE *f)
{
  HAL_UART_Transmit(&huart3, (uint8_t *)&ch, 1, 0xFFFF);
  return ch;
}

void WitSensor_AngleZ_Zero(void)
{
    uint8_t cmd[3] = {0xFF, 0xAA, 0x52};

    HAL_UART_Transmit(&huart2, cmd, 3, 100);
}

void WitSensor_Accel_Calibrate(void)
{
    uint8_t cmd[3] = {0xFF, 0xAA, 0x67};

    HAL_UART_Transmit(&huart2, cmd, 3, 100);
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
	float motor1_speed = 0.0f;
	float motor2_speed = 0.0f;
	float battery1_voltage = 0.0f;
	float battery2_voltage = 0.0f;
	float accel[3] = {0};
	float gyro[3] = {0};
	float angle[3] = {0};
	uint16_t adc_buf[2] = {0};
	float linear_accel[3] = {0};
	float latest_motor1_distance = 0.0f;
	float latest_motor2_distance = 0.0f;
	char tx_buf[256];
	uint32_t motor_ctrl_tick = 0;
	uint32_t oled_tick = 0;
	uint32_t beep_tick = 0;
	GPIO_PinState beep_state = GPIO_PIN_RESET;
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_TIM3_Init();
  MX_TIM4_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_USART3_UART_Init();
  MX_ADC1_Init();
  MX_SPI1_Init();
  /* USER CODE BEGIN 2 */
	OLED_Init();
	if (HAL_UART_Receive_IT(&huart1, &pc_rx_byte, 1) != HAL_OK)
	{
			Error_Handler();
	}

	WitSensor_Init(&huart2);

	HAL_ADCEx_Calibration_Start(&hadc1);
	HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_buf, 2);

	HAL_Delay(1500);              // 等IMU启动稳定
	WitSensor_AngleZ_Zero();      // Z轴角度归零
	WitSensor_Accel_Calibrate();
	HAL_Delay(100);

	/* OLED固定文字只显示一次 */
	OLED_ShowString(0, 0,  (uint8_t *)"V1:", 12);
	OLED_ShowString(0, 16, (uint8_t *)"V2:", 12);
	OLED_ShowString(0, 32, (uint8_t *)"Sp_L:", 12);
	OLED_ShowString(0, 48, (uint8_t *)"Sp_R:", 12);
	OLED_ShowString(50, 0,  (uint8_t *)"Wz:", 12);
	OLED_ShowString(50, 16, (uint8_t *)"Yaw:", 12);

	/* 最后启动运动相关定时器/编码器/控制 */
	Motor_Control_Init();
	Encoder_Start();
	
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
		if (HAL_GetTick() - motor_ctrl_tick >= 2U)
		{
				motor_ctrl_tick = HAL_GetTick();
				motor1_speed = Encoder_Get_TIM4_Speed();
				motor2_speed = Encoder_Get_TIM3_Speed();
//				Motor_A_Control(0.6 ,1);
//				Motor_B_Control(0.6 ,1);
//				printf("car:%.3f,%.3f\n",motor1_speed,motor2_speed);
			
				PC_Command_Process();
				if( (pc_motor_a_speed != 0)  &&  (pc_motor_b_speed == 0) )
				{
					Motor_All_Stop();
					
				}else{
					Motor_A_Control(pc_motor_a_speed, pc_motor_a_dir);
					Motor_B_Control(pc_motor_b_speed, pc_motor_b_dir);
				}

		}
		
		battery1_voltage = (adc_buf[0] * 100.0f * 3.30f / 4095.0f) / 2.52f;
		battery1_voltage = battery1_voltage >= 100.0f ? 100.0f : battery1_voltage;
		battery2_voltage = (adc_buf[1] * 100.0f * 3.30f / 4095.0f) / 2.51f;
		battery2_voltage = battery2_voltage >= 100.0f ? 100.0f : battery2_voltage;
		
		if (battery1_voltage <= 65.0f || battery2_voltage <= 65.0f)
		{
				if (HAL_GetTick() - beep_tick >= 500U)
				{
						beep_tick = HAL_GetTick();
						beep_state = (beep_state == GPIO_PIN_SET) ? GPIO_PIN_RESET : GPIO_PIN_SET;
						HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, beep_state);
				}
		}
		else
		{
				beep_state = GPIO_PIN_RESET;
				HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_RESET);
		}

		if (WitSensor_GetData(accel, gyro, angle))
		{
				RemoveGravity(accel, angle, linear_accel);
		}

		if (send_data_flag)
		{
				int len;

				send_data_flag = 0;

				motor1_speed = Encoder_Get_TIM4_Speed();
				motor2_speed = Encoder_Get_TIM3_Speed();
				latest_motor1_distance = Encoder_Get_TIM4_Distance();
				latest_motor2_distance = Encoder_Get_TIM3_Distance();

				len = snprintf(
						tx_buf,
						sizeof(tx_buf),
						"IMU:%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f;"
						"Car_data:%.3f,%.3f,%.3f,%.3f\r\n",
						linear_accel[0], linear_accel[1], linear_accel[2],
						gyro[0], gyro[1], gyro[2],
						angle[0], angle[1], angle[2],
						motor1_speed,
						motor2_speed,
						latest_motor1_distance,
						latest_motor2_distance
				);

				if (len > 0)
				{
						if (len >= (int)sizeof(tx_buf))
						{
								len = sizeof(tx_buf) - 1;
						}

						HAL_UART_Transmit(&huart1, (uint8_t *)tx_buf, (uint16_t)len, 20);
				}
		}

		if (HAL_GetTick() - oled_tick >= 100U)
		{
				oled_tick = HAL_GetTick();

				OLED_ShowNum(20, 0, battery1_voltage, 3, 12);
				OLED_ShowNum(20, 16, battery2_voltage, 3, 12);
				OLED_ShowFloat(30, 32, motor1_speed, 1, 2, 12);
				OLED_ShowFloat(30, 48, motor2_speed, 1, 2, 12);
				OLED_ShowFloat(80, 0, gyro[2], 2, 2, 12);
				OLED_ShowFloat(80, 16, angle[2], 3, 2, 12);
		}
		
				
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
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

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
