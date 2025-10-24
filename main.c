/* USER CODE BEGIN Header
 EEE3095S Dongle Lock Project
 Authors: Ntsika Ntshebe, Jesse Adams
 Group number: 15
 */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program bod
  ******************************************************************************
  * @attention
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  * This software is provided AS IS.
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>   // For strcmp, strncmp, strcpy
#include <stdint.h>   // For types like uint8_t, uint32_t
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
#define MAX_CODE_LENGTH 32
#define RX_BUFFER_SIZE  64

typedef struct {
    char value[MAX_CODE_LENGTH];
    uint8_t is_stored;
} CodeSlot;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define CODE_SLOTS_COUNT    3


#define CMD_CONNECT         "CONNECT"
#define CMD_DISCONNECT      "DISCONNECT"
#define CMD_GET_CODE        "GET_CODE_"
#define CMD_STORE_CODE      "STORE_CODE_"
#define RSP_OK              "OK\r\n"
#define RSP_NOT_STORED      "NOT_STORED\r\n"
#define RSP_CODE_PREFIX     "CODE:"
#define RSP_UNKNOWN_CMD     "UNKNOWN_COMMAND\r\n"


#define STATUS_LED_Pin      GPIO_PIN_4
#define STATUS_LED_GPIO_Port GPIOB
/* USER CODE END PD */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
CodeSlot dongle_codes[CODE_SLOTS_COUNT];

char rx_buffer[RX_BUFFER_SIZE]; // Buffer to store the received command
volatile uint8_t rx_i = 0;  // Current position in the buffer
volatile uint8_t command_ready_flag = 0;
char rx_c;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART1_UART_Init(void);
/* USER CODE BEGIN PFP */
void initialize_codes(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/**
 * @brief Initializes the code storage slots (RAM) with dummy data.
 */
void initialize_codes() {
    for (int i = 0; i < CODE_SLOTS_COUNT; i++) {
        dongle_codes[i].is_stored = 0;
    }

    strncpy(dongle_codes[0].value, "EXISTING_ACCESS_CODE", MAX_CODE_LENGTH - 1);
    dongle_codes[0].value[MAX_CODE_LENGTH - 1] = '\0';
    dongle_codes[0].is_stored = 1;

    strncpy(dongle_codes[2].value, "CODE_TO_DESTROY", MAX_CODE_LENGTH - 1);
    dongle_codes[2].value[MAX_CODE_LENGTH - 1] = '\0';
    dongle_codes[2].is_stored = 1;
}

/**
 * @brief Transmits a string over UART (Blocking).
 */
void UART_Transmit(char *data) {
    HAL_UART_Transmit(&huart1, (uint8_t*)data, strlen(data), HAL_MAX_DELAY);
}

/**
 * @brief Fetches a code from storage and sends it via UART.
 */
void fetch_and_send_code(int index) {
    if (index < 0 || index >= CODE_SLOTS_COUNT){
    	return;
    }

    CodeSlot* slot = &dongle_codes[index];

    if (slot->is_stored) {
        char response_buffer[MAX_CODE_LENGTH + strlen(RSP_CODE_PREFIX) + 3];

        snprintf(response_buffer, sizeof(response_buffer), "%s%s\r\n", RSP_CODE_PREFIX, slot->value);

        UART_Transmit(response_buffer);

    } else {
        UART_Transmit(RSP_NOT_STORED);
    }
}

/**
 * @brief Stores a new code.
 */
void store_code(int index, char* new_code) {
    if (index < 0 || index >= CODE_SLOTS_COUNT) {
    	return;
    }

    strncpy(dongle_codes[index].value, new_code, MAX_CODE_LENGTH - 1);

    dongle_codes[index].value[MAX_CODE_LENGTH - 1] = '\0';
    dongle_codes[index].is_stored = 1;

    UART_Transmit(RSP_OK);
}

/**
 * @brief Handles received serial commands.
 */
void process_command(char* command) {
    //Connection/Disconnection
    if (strcmp(command, CMD_CONNECT) == 0 || strcmp(command, CMD_DISCONNECT) == 0) {
        UART_Transmit(RSP_OK);
        return;
    }

    //"GET_CODE_X"
    if (strncmp(command, CMD_GET_CODE, strlen(CMD_GET_CODE)) == 0) {
        int code_index = command[strlen(CMD_GET_CODE)] - '1';
        fetch_and_send_code(code_index);
        return;
    }

    //"STORE_CODE_X:VALUE"
    if (strncmp(command, CMD_STORE_CODE, strlen(CMD_STORE_CODE)) == 0) {
        int code_index = command[strlen(CMD_STORE_CODE)] - '1';
        char* new_value = strchr(command, ':');

        if (new_value != NULL) {
            store_code(code_index, new_value + 1);
        } else {
            UART_Transmit("ERROR:BAD_FORMAT\r\n");
        }
        return;
    }

    //unrecognized command
    UART_Transmit(RSP_UNKNOWN_CMD);
}

/**
 * @brief UART Rx Transfer completed callback (Called by HAL_UART_IRQHandler).
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) // Use USART1 instance
    {
        // Check for line ending
        if (rx_c == '\r' || rx_c == '\n')
        {
            rx_buffer[rx_i] = '\0';

            if (rx_i > 0) {
                 command_ready_flag = 1;
            }
            rx_i = 0; // Reset index for next command
        }
        else
        {
            // Store the received character
            if (rx_i < (RX_BUFFER_SIZE - 1))
            {
                rx_buffer[rx_i++] = rx_c;
            }
        }

        // Re-enable interrupt for the next single character reception
        HAL_UART_Receive_IT(&huart1, (uint8_t*)&rx_c, 1);
    }
}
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
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */

  initialize_codes();

  // LED Check for debugging
  HAL_GPIO_TogglePin(STATUS_LED_GPIO_Port, STATUS_LED_Pin); // Toggle LED (PB4)
  HAL_Delay(500);

  // Start Communication
  UART_Transmit("Welcome!\r\n");

  // Start the interrupt-based receiver for the first character
  HAL_UART_Receive_IT(&huart1, (uint8_t*)&rx_c, 1);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */
	  if (command_ready_flag) {
		  process_command(rx_buffer);
	      command_ready_flag = 0;
	  }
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
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3
                          |GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7, GPIO_PIN_RESET);

  /*Configure GPIO pins : PB0 PB1 PB2 PB3
                           PB4 PB5 PB6 PB7 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3
                          |GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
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

