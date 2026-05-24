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

#include "dma.h"

#include "i2c.h"

#include "spi.h"

#include "tim.h"

#include "usart.h"

#include "gpio.h"



/* Private includes ----------------------------------------------------------*/

/* USER CODE BEGIN Includes */

#include "lcd.h"

#include "gui.h"

#include "cps121.h"

#include "sht30.h"

#include "sgp30.h"

#include "bh1750.h"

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

static uint32_t sensor_tick = 0;

/* USER CODE END PV */



/* Private function prototypes -----------------------------------------------*/

void SystemClock_Config(void);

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



  /* USER CODE BEGIN SysInit */



  /* USER CODE END SysInit */



  /* Initialize all configured peripherals */

  MX_GPIO_Init();

  MX_DMA_Init();

  MX_TIM6_Init();

  MX_SPI1_Init();

  MX_USART2_UART_Init();

  MX_I2C2_Init();

  /* USER CODE BEGIN 2 */

  

	LCD_Init();

	

	/* 在LCD上显示各传感器的标签(只显示一次,不会闪烁) */

	Show_Str(10, 70, BLACK, WHITE, (uint8_t*)"压强:", 16, 1);

	Show_Str(10, 90, BLACK, WHITE, (uint8_t*)"温度:", 16, 1);

	Show_Str(10, 110, BLACK, WHITE, (uint8_t*)"湿度:", 16, 1);

	Show_Str(10, 130, BLACK, WHITE, (uint8_t*)"CO2:", 16, 1);

	Show_Str(10, 150, BLACK, WHITE, (uint8_t*)"TVOC:", 16, 1);

	Show_Str(10, 170, BLACK, WHITE, (uint8_t*)"光强:", 16, 1);

	

	/* SGP30初始化: 上电后约15秒数据才有效 */

	SGP30_Init(&hi2c2);

	printf("SGP30 init done\r\n");

	

	/* BH1750初始化: 设置DVI(PD12)高电平 + 连续H分辨率模式 */

	BH1750_Init(&hi2c2);

	printf("BH1750 init done\r\n");

	

  /* USER CODE END 2 */



  /* Infinite loop */

  /* USER CODE BEGIN WHILE */

  while (1)

  {

		/*

		 * 传感器数据采集与显示流程(每1秒执行一次):

		 *

		 * 第1步: 读取所有传感器数据(约45ms)

		 *        此时屏幕仍显示上一次的数据, 不会闪烁

		 *

		 * 第2步: 清除数值显示区域(1次LCD_Fill)

		 *

		 * 第3步: 立即显示所有新数据(6次Show_Str)

		 *        清屏和显示之间间隔极短, 人眼几乎看不到闪烁

		 */

		if ((HAL_GetTick() - sensor_tick) >= 1000)

		{

			sensor_tick = HAL_GetTick();

			

			/* === 第1步: 读取所有传感器数据 === */

			float pressure = 0, temp = 0, hum = 0, lux = 0;

			uint16_t co2 = 0, tvoc = 0;

			

			/* 读取大气压强(发送命令+延时10ms+读取) */

			CPS121_SendMRCommand(&hi2c2);

			HAL_Delay(10);

			CPS121_ReadPressure(&hi2c2, &pressure);

			

			/* 读取温湿度(发送命令+延时20ms+读取) */

			SHT30_ReadData(&hi2c2, &temp, &hum);

			

			/* 读取CO2和TVOC(发送命令+延时15ms+读取) */

			SGP30_ReadData(&hi2c2, &co2, &tvoc);

			

			/* 读取光照强度(直接读取, 无需延时) */

			BH1750_ReadData(&hi2c2, &lux);

			

			/* === 第2步+第3步: 逐行清屏+立即显示, 避免刷屏 === */
			char str[30];
			
			sprintf(str, "%.2fkPa", pressure);
			LCD_Fill(55, 70, 235, 86, WHITE);
			Show_Str(55, 70, RED, WHITE, (uint8_t*)str, 16, 1);
			
			sprintf(str, "%.1fC", temp);
			LCD_Fill(55, 90, 235, 106, WHITE);
			Show_Str(55, 90, RED, WHITE, (uint8_t*)str, 16, 1);
			
			sprintf(str, "%.1f%%", hum);
			LCD_Fill(55, 110, 235, 126, WHITE);
			Show_Str(55, 110, BLUE, WHITE, (uint8_t*)str, 16, 1);
			
			sprintf(str, "%dppm", co2);
			LCD_Fill(55, 130, 235, 146, WHITE);
			Show_Str(55, 130, RED, WHITE, (uint8_t*)str, 16, 1);
			
			sprintf(str, "%dppb", tvoc);
			LCD_Fill(55, 150, 235, 166, WHITE);
			Show_Str(55, 150, BLUE, WHITE, (uint8_t*)str, 16, 1);
			
			sprintf(str, "%.1flx", lux);
			LCD_Fill(55, 170, 235, 186, WHITE);
			Show_Str(55, 170, RED, WHITE, (uint8_t*)str, 16, 1);

			

			/* 串口打印所有数据 */

			printf("P:%.2fkPa T:%.1fC H:%.1f%% CO2:%d TVOC:%d L:%.1flx\r\n",

					pressure, temp, hum, co2, tvoc, lux);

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



  /** Configure the main internal regulator output voltage

  */

  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)

  {

    Error_Handler();

  }



  /** Initializes the RCC Oscillators according to the specified parameters

  * in the RCC_OscInitTypeDef structure.

  */

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;

  RCC_OscInitStruct.HSEState = RCC_HSE_ON;

  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;

  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;

  RCC_OscInitStruct.PLL.PLLM = 1;

  RCC_OscInitStruct.PLL.PLLN = 20;

  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;

  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;

  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;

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

  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;

  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;



  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)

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

  * @param  line: assert_param error line number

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

