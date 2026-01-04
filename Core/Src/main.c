/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "LiquidCrystal2.h"
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
// Screen types //
typedef enum {
  SCREEN_BOOT,
  SCREEN_HOME,
  SCREEN_MODE_SELECT,
  SCREEN_IMP_SUBMODE,
  SCREEN_NORMAL_IMP_MEASURE,
  SCREEN_NORMAL_IMP_RESULT,
  SCREEN_COMPLEX_IMP_MEASURE,
  SCREEN_COMPLEX_IMP_RESULT1,
  SCREEN_COMPLEX_IMP_RESULT2,
  SCREEN_COMPLEX_IMP_RESULT3,
  SCREEN_RES_RESULT,
  SCREEN_CAP_RESULT,
  SCREEN_ADC_LIVE
} Screen_t;

// Main modes //
typedef enum {
  MODE_R,
  MODE_C,
  MODE_IMP,
  MODE_ADC,
  MODE_COUNT
} ModeIndex_t;

// Impedance modes //
typedef enum {
  IMP_NORMAL,
  IMP_COMPLEX
} ImpMode_t;

// Button helper struct //
typedef struct {
  GPIO_TypeDef *port;
  uint16_t pin;
  uint8_t lastLevel;
} Button_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
// Button pins //
#define BTN_OK_PORT     GPIOB
#define BTN_OK_PIN      GPIO_PIN_0
#define BTN_UP_PORT     GPIOB
#define BTN_UP_PIN      GPIO_PIN_1
#define BTN_DOWN_PORT   GPIOB
#define BTN_DOWN_PIN    GPIO_PIN_3
#define BTN_MODE_PORT   GPIOB
#define BTN_MODE_PIN    GPIO_PIN_4
#define R_REF_OHMS      1000.0f

// Buffer Size //
#define BUFFER_SIZE     200
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim2;

/* USER CODE BEGIN PV */
uint16_t adcBuffer[BUFFER_SIZE];   // Increased buffer size for waveform capture

// Global state //
Screen_t currentScreen = SCREEN_BOOT;
ModeIndex_t currentMode = MODE_R;
ImpMode_t currentImpMode = IMP_NORMAL;
uint32_t screenStartMs = 0;

// Button objects //
Button_t btnOk   = { BTN_OK_PORT,   BTN_OK_PIN,   1 };
Button_t btnUp   = { BTN_UP_PORT,   BTN_UP_PIN,   1 };
Button_t btnDown = { BTN_DOWN_PORT, BTN_DOWN_PIN, 1 };
Button_t btnMode = { BTN_MODE_PORT, BTN_MODE_PIN, 1 };
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM2_Init(void);
/* USER CODE BEGIN PFP */
uint8_t ButtonPressed(Button_t *b);
void ShowBootScreen(void);
void ShowHomeScreen(void);
void ShowModeSelectScreen(void);
void ShowImpSubModeScreen(void);
void ShowNormalImpMeasureScreen(void);
void ShowNormalImpResultScreen(void);
void ShowComplexImpMeasureScreen(void);
void ShowComplexImpResult1(void);
void ShowComplexImpResult2(void);
void ShowComplexImpResult3(void);
void ShowADCscreen(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
// ==========================================
// OSCILLATOR MEASUREMENT VARIABLES
// ==========================================
volatile uint32_t frequency_res = 0; // Stores Hz from PA15
volatile uint32_t frequency_cap = 0; // Stores Hz from PA1

// This function runs automatically every time the signal goes HIGH
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2)
    {
        // CHANNEL 1: Resistor Oscillator (PA15)
        if (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1)
        {
            static uint16_t last_val_res = 0;
            uint16_t curr_val = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1);

            uint16_t diff;
            if (curr_val >= last_val_res) diff = curr_val - last_val_res;
            else diff = (0xFFFF - last_val_res) + curr_val + 1;

            if (diff > 0) frequency_res = 1000000 / diff; // Assuming 1MHz Timer
            last_val_res = curr_val;
        }

        // CHANNEL 2: Capacitor Oscillator (PA1)
        if (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_2)
        {
            static uint16_t last_val_cap = 0;
            uint16_t curr_val = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_2);

            uint16_t diff;
            if (curr_val >= last_val_cap) diff = curr_val - last_val_cap;
            else diff = (0xFFFF - last_val_cap) + curr_val + 1;

            if (diff > 0) frequency_cap = 1000000 / diff;
            last_val_cap = curr_val;
        }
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
  MX_TIM1_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */

  // 1. Initialize LCD
  LiquidCrystal(GPIOA,
                RS_Pin,
                255,      // RW not used
                EN_Pin,
                D4_Pin,
                D5_Pin,
                D6_Pin,
                D7_Pin);
  begin(16, 2);

  // 2. Start Hardware Engine (ADC + DMA + Timer)
  HAL_TIM_Base_Start(&htim1);

  // 3. Show Initial Screen
  currentScreen = SCREEN_BOOT;
  ShowBootScreen();
  screenStartMs = HAL_GetTick();
  // Start the Timers
  HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_1); // Resistor (PA15)
  HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_2); // Capacitor (PA1)

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    uint32_t now = HAL_GetTick();

    switch (currentScreen)
    {
      case SCREEN_BOOT:
        // Auto move to home after 1 second //
        if (now - screenStartMs > 1000) {
          currentScreen = SCREEN_HOME;
          ShowHomeScreen();
        }
        break;

      case SCREEN_HOME:
        // OK -> mode select //
        if (ButtonPressed(&btnOk)) {
          currentScreen = SCREEN_MODE_SELECT;
          currentMode = MODE_R;
          ShowModeSelectScreen();
        }
        break;

      case SCREEN_MODE_SELECT:
                    {
                      // 1. Read buttons ONCE
                      uint8_t ok   = ButtonPressed(&btnOk);
                      uint8_t up   = ButtonPressed(&btnUp);
                      uint8_t down = ButtonPressed(&btnDown);
                      uint8_t mode = ButtonPressed(&btnMode);

                      // 2. Navigation (UP/DOWN)
                      if (up) {
                         if (currentMode == 0) currentMode = MODE_COUNT - 1;
                         else currentMode--;
                         ShowModeSelectScreen();
                      }
                      if (down) {
                         currentMode++;
                         if (currentMode >= MODE_COUNT) currentMode = 0;
                         ShowModeSelectScreen();
                      }

                      // 3. Exit to Home
                      if (mode) {
                         currentScreen = SCREEN_HOME;
                         ShowHomeScreen();
                      }

                      // 4. Enter Selected Mode (This is the fixed part!)
                      if (ok) {
                         if (currentMode == MODE_R) {
                           currentScreen = SCREEN_RES_RESULT;
                         }
                         else if (currentMode == MODE_C) {
                           currentScreen = SCREEN_CAP_RESULT;
                         }
                         else if (currentMode == MODE_IMP) {
                           currentScreen = SCREEN_IMP_SUBMODE;
                           currentImpMode = IMP_NORMAL;
                           ShowImpSubModeScreen();
                         }
                         else if (currentMode == MODE_ADC) {  // <-- THIS WAS MISSING
                           currentScreen = SCREEN_ADC_LIVE;
                         }
                       }
                    }
                    break;
      case SCREEN_IMP_SUBMODE:
        // UP/DOWN toggle Normal/Complex //
        if (ButtonPressed(&btnUp) || ButtonPressed(&btnDown)) {
          currentImpMode = (currentImpMode == IMP_NORMAL) ? IMP_COMPLEX : IMP_NORMAL;
          ShowImpSubModeScreen();
        }
        // MODE -> back to mode list //
        if (ButtonPressed(&btnMode)) {
          currentScreen = SCREEN_MODE_SELECT;
          ShowModeSelectScreen();
        }
        // OK -> start measuring //
        if (ButtonPressed(&btnOk)) {
          screenStartMs = now;
          if (currentImpMode == IMP_NORMAL) {
            currentScreen = SCREEN_NORMAL_IMP_MEASURE;
            ShowNormalImpMeasureScreen();
          } else {
            currentScreen = SCREEN_COMPLEX_IMP_MEASURE;
            ShowComplexImpMeasureScreen();
          }
        }
        break;

      case SCREEN_NORMAL_IMP_MEASURE:
        // Simple fake delay then result //
        if (now - screenStartMs > 1000) {
          currentScreen = SCREEN_NORMAL_IMP_RESULT;
          ShowNormalImpResultScreen();
        }
        break;

      case SCREEN_NORMAL_IMP_RESULT:
        // MODE -> back to mode list //
        if (ButtonPressed(&btnMode)) {
          currentScreen = SCREEN_MODE_SELECT;
          ShowModeSelectScreen();
        }
        break;

      case SCREEN_COMPLEX_IMP_MEASURE:
        if (now - screenStartMs > 1000) {
          currentScreen = SCREEN_COMPLEX_IMP_RESULT1;
          ShowComplexImpResult1();
        }
        break;

      case SCREEN_COMPLEX_IMP_RESULT1:
        // OK -> next view, MODE -> back //
        if (ButtonPressed(&btnOk)) {
          currentScreen = SCREEN_COMPLEX_IMP_RESULT2;
          ShowComplexImpResult2();
        }
        if (ButtonPressed(&btnMode)) {
          currentScreen = SCREEN_MODE_SELECT;
          ShowModeSelectScreen();
        }
        break;

      case SCREEN_COMPLEX_IMP_RESULT2:
        if (ButtonPressed(&btnOk)) {
          currentScreen = SCREEN_COMPLEX_IMP_RESULT3;
          ShowComplexImpResult3();
        }
        if (ButtonPressed(&btnMode)) {
          currentScreen = SCREEN_MODE_SELECT;
          ShowModeSelectScreen();
        }
        break;

      case SCREEN_COMPLEX_IMP_RESULT3:
        if (ButtonPressed(&btnOk) || ButtonPressed(&btnMode)) {
          currentScreen = SCREEN_MODE_SELECT;
          ShowModeSelectScreen();
        }
        break;

      case SCREEN_RES_RESULT:
              {
                // 1. Check Buttons INSTANTLY (Non-blocking exit)
                // Allows PB4 (Mode) OR PB3 (Down) to go back
                if (ButtonPressed(&btnMode) || ButtonPressed(&btnDown)) {
                   currentScreen = SCREEN_MODE_SELECT;
                   ShowModeSelectScreen();
                   break;
                }

                // 2. Update Screen every 500ms
                static uint32_t last_res_update = 0;
                if (now - last_res_update > 500)
                {
                    last_res_update = now;

                    #ifndef K_RES_CONSTANT
                    #define K_RES_CONSTANT 44000000.0f
                    #endif

                    uint32_t freq = frequency_res;

                    setCursor(0,0);
                    print("R Mode (Osc)    ");

                    setCursor(0,1);
                    if (freq < 10) {
                        print("Connect R...    ");
                    }
                    else {
                        float resistance = K_RES_CONSTANT / (float)freq;

                        // FIX: Increased buffer size to 32 to prevent crash
                        char buffer[32];

                        if (resistance >= 1000.0f) {
                            int k_whole = (int)(resistance / 1000.0f);
                            int k_dec = (int)((resistance / 1000.0f - k_whole) * 100);
                            sprintf(buffer, "R=%d.%02dkOhm     ", k_whole, k_dec);
                        } else {
                            int r_whole = (int)resistance;
                            int r_dec = (int)((resistance - r_whole) * 10);
                            sprintf(buffer, "R=%d.%dOhm        ", r_whole, r_dec);
                        }
                        print(buffer);
                    }
                }
              }
              break;
      case SCREEN_CAP_RESULT:
              {
                // 1. Check Buttons INSTANTLY
                if (ButtonPressed(&btnMode) || ButtonPressed(&btnDown)) {
                   currentScreen = SCREEN_MODE_SELECT;
                   ShowModeSelectScreen();
                   break;
                }

                // 2. Update Screen every 500ms
                static uint32_t last_cap_update = 0;
                if (now - last_cap_update > 500)
                {
                    last_cap_update = now;

                    #ifndef K_CAP_CONSTANT
                    #define K_CAP_CONSTANT 1000000.0f
                    #endif

                    uint32_t freq = frequency_cap;

                    setCursor(0,0);
                    print("C Mode (Osc)    ");

                    setCursor(0,1);
                    if (freq < 10) {
                        print("C = Empty       ");
                    } else {
                        float capacitance_uF = K_CAP_CONSTANT / (float)freq;

                        // FIX: Increased buffer size to 32
                        char buffer[32];

                        sprintf(buffer, "C=%d uF         ", (int)capacitance_uF);
                        print(buffer);
                    }
                }
              }
              break;
      case SCREEN_ADC_LIVE:
              {
                // 1. Check BOTH Buttons INSTANTLY
                // We check 'btnMode' (PB4) AND 'btnDown' (PB3)
                if (ButtonPressed(&btnMode) || ButtonPressed(&btnDown)) {
                   currentScreen = SCREEN_MODE_SELECT;
                   ShowModeSelectScreen();
                   break; // Exit immediately
                }

                // 2. Update Screen text every 200ms
                static uint32_t last_adc_update = 0;
                if (now - last_adc_update > 200)
                {
                    last_adc_update = now;

                    uint32_t f_res = frequency_res;
                    uint32_t f_cap = frequency_cap;

                    // Line 1
                    char line1[32];
                    sprintf(line1, "R_Hz: %lu      ", f_res);
                    setCursor(0,0);
                    print(line1);

                    // Line 2
                    char line2[32];
                    sprintf(line2, "C_Hz: %lu      ", f_cap);
                    setCursor(0,1);
                    print(line2);
                }
              }
              break;
      default:
        currentScreen = SCREEN_HOME;
        ShowHomeScreen();
        break;
    }

    HAL_Delay(10); // Small delay //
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
                              |RCC_CLOCKTYPE_PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 0;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 119;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */

  /* USER CODE END TIM1_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_IC_InitTypeDef sConfigIC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 47;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 4294967295;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_IC_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
  sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
  sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
  sConfigIC.ICFilter = 0;
  if (HAL_TIM_IC_ConfigChannel(&htim2, &sConfigIC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_IC_ConfigChannel(&htim2, &sConfigIC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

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
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, D4_Pin|D5_Pin|D6_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : RS_Pin EN_Pin D7_Pin */
  GPIO_InitStruct.Pin = RS_Pin|EN_Pin|D7_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : D4_Pin D5_Pin D6_Pin */
  GPIO_InitStruct.Pin = D4_Pin|D5_Pin|D6_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PB0_Pin PB1_Pin PB2_Pin PB3_Pin */
  GPIO_InitStruct.Pin = PB0_Pin|PB1_Pin|PB2_Pin|PB3_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
// Read button with debounce, return 1 on new press //
uint8_t ButtonPressed(Button_t *b)
{
  uint8_t now = (uint8_t)HAL_GPIO_ReadPin(b->port, b->pin);  // 1=HIGH, 0=LOW
  uint8_t pressed = 0;

  if (b->lastLevel == GPIO_PIN_SET && now == GPIO_PIN_RESET) {
    HAL_Delay(20); // debounce
    now = (uint8_t)HAL_GPIO_ReadPin(b->port, b->pin);
    if (now == GPIO_PIN_RESET) pressed = 1;
  }

  b->lastLevel = now;
  return pressed;
}

// Boot screen //
void ShowBootScreen(void)
{
  clear();
  setCursor(0,0);
  print("Component Meter");
  setCursor(0,1);
  print("Initializing...");
}

// Home screen //
void ShowHomeScreen(void)
{
  clear();
  setCursor(0,0);
  print("Ready to Test");
  setCursor(0,1);
  print("Press OK to start");
}

// Mode select screen //
void ShowModeSelectScreen(void)
{
  clear();
  setCursor(0,0);
  print("Select Mode:");

  setCursor(0,1);
  switch (currentMode) {
    case MODE_R:      print("> R");            break;
    case MODE_C:      print("> C");            break;
    // case MODE_L:      print("> L");        <-- DELETE THIS LINE
    // case MODE_DIODE:  print("> Diode");    <-- DELETE THIS LINE
    case MODE_IMP:    print("> Impedance");    break;
    case MODE_ADC:    print("> Freq Mon");     break; // (Renamed from ADC Mode)
    default:          print("> ?");            break;
  }
}
// Impedance submode screen //
void ShowImpSubModeScreen(void)
{
  clear();
  setCursor(0,0);
  print("Impedance:");
  setCursor(0,1);
  if (currentImpMode == IMP_NORMAL) {
    print("> Normal");
  } else {
    print("> Complex");
  }
}

// Normal impedance measuring screen //
void ShowNormalImpMeasureScreen(void)
{
  clear();
  setCursor(0,0);
  print("Z@1.00kHz");
  setCursor(0,1);
  print("Measuring...");
}

// Normal impedance result screen //
void ShowNormalImpResultScreen(void)
{
  clear();
  setCursor(0,0);
  print("|Z|= 12.3 Ohm");
  setCursor(0,1);
  print("OK=Hold MODE<Bk");
}

// Complex impedance measuring screen //
void ShowComplexImpMeasureScreen(void)
{
  clear();
  setCursor(0,0);
  print("Z@1.00kHz");
  setCursor(0,1);
  print("Measuring...(IQ)");
}

// Complex result view 1 //
void ShowComplexImpResult1(void)
{
  clear();
  setCursor(0,0);
  print("|Z|= 12.3 Ohm");
  setCursor(0,1);
  print("ang = -34.0deg");
}

// Complex result view 2 //
void ShowComplexImpResult2(void)
{
  clear();
  setCursor(0,0);
  print("Rs= 10.2 Ohm");
  setCursor(0,1);
  print("Xs= -6.9 Ohm");
}

// Complex result view 3 //
void ShowComplexImpResult3(void)
{
  clear();
  setCursor(0,0);
  print("ESR= 0.82 Ohm");
  setCursor(0,1);
  print("Xc = -6.9 Ohm");
}

float GetAverageVoltage(uint8_t channelOffset) {
    uint32_t sum = 0;
    // We step by 2 because the buffer has [Ch2, Ch3, Ch2, Ch3...]
    // channelOffset 0 = Ch2 (DUT Voltage)
    // channelOffset 1 = Ch3 (Source Voltage)
    for(int i = channelOffset; i < BUFFER_SIZE; i += 2) {
        sum += adcBuffer[i];
    }

    // Calculate average raw value
    float averageRaw = (float)sum / (BUFFER_SIZE / 2);

    // Convert to Volts (Assuming 3.3V Vref)
    float voltage = (averageRaw / 4095.0f) * 3.3f;
    return voltage;
}
float CalculateResistance(void) {
    // 1. Measure DC Voltages
    float v_dut = GetAverageVoltage(0); // Channel 2 (Middle of divider)
    float v_src = GetAverageVoltage(1); // Channel 3 (Top of divider)

    // 2. Safety Check: If Source is too low (unplugged), return 0
    if(v_src < 0.1f) return 0.0f;

    // 3. Safety Check: If V_dut is almost equal to V_src, it's an OPEN circuit
    if((v_src - v_dut) < 0.05f) return 999999.0f; // Return huge value for "Infinity"

    // 4. Calculate Current (I = V_across_ref / R_ref)
    float voltage_across_ref = v_src - v_dut;
    float current = voltage_across_ref / R_REF_OHMS;

    // 5. Calculate Resistance (R = V / I)
    float r_dut = v_dut / current;

    return r_dut;
}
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
