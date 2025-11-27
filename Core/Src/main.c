/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Ethernet Cable Monitor (ADC + Timer 2)
  * @board          : STM32F4 Discovery (STM32F407VGT6)
  ******************************************************************************
  */
/* USER CODE END Header */

#include "stm32f4xx.h"

// Alarm voltage threshold (Suppose 3.3V corresponds to ADC max value 4095)
// Requirement: If < 3.3V then alarm.
// However, ADC can only measure up to 3.3V (Vref).
// For testing, we set the threshold to 2.5V.
// 2.5V corresponds to: (2.5 * 4095) / 3.3 ~= 3100
#define VOLTAGE_THRESHOLD_RAW  3100 

volatile uint8_t alarm_active = 0; // Alarm flag

/* ============================================================================
 * 1. GPIO Configuration
 * - PA1: Analog Input (ADC1 Channel 1)
 * - PD14: Output (Red LED)
 * ============================================================================ */
void GPIO_Init(void) {
    // Enable clock for GPIOA and GPIOD
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;

    // Configure PA1 as Analog (Mode 11)
    GPIOA->MODER |= (3 << (1 * 2));

    // Configure PD14 as Output (Mode 01) - Red LED
    GPIOD->MODER &= ~(3 << (14 * 2)); // Clear
    GPIOD->MODER |=  (1 << (14 * 2)); // Set Output
}

/* ============================================================================
 * 2. ADC1 Configuration (Single Conversion)
 * ============================================================================ */
void ADC1_Init(void) {
    // Enable clock for ADC1
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    // Turn off ADC for configuration
    ADC1->CR2 &= ~ADC_CR2_ADON;

    // Select channel 1 (PA1) for first conversion (SQ1)
    ADC1->SQR3 = 1;

    // Enable ADC
    ADC1->CR2 |= ADC_CR2_ADON;
}

/* ============================================================================
 * 3. ADC Read Function (Polling)
 * ============================================================================ */
uint16_t ADC_Read(void) {
    // Start conversion
    ADC1->CR2 |= ADC_CR2_SWSTART;

    // Wait for EOC (End of Conversion)
    while (!(ADC1->SR & ADC_SR_EOC));

    // Return result
    return ADC1->DR;
}

/* ============================================================================
 * 4. Timer 2 Configuration (Generate interrupt every 500ms)
 * ============================================================================ */
void TIM2_Init(void) {
    // Enable clock for TIM2 (APB1)
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    // Calculation:
    // Default APB1 clock is 16MHz (HSI).
    // Want 500ms (0.5s) => Interrupt frequency = 2Hz.
    // Formula: Update_Freq = F_clk / ((PSC+1)*(ARR+1))
    // 2 = 16,000,000 / ((15999+1) * (499+1))
    // => PSC = 15999, ARR = 499

    TIM2->PSC = 16000 - 1; // Prescaler: divide input clock to 1kHz (1ms)
    TIM2->ARR = 500 - 1;   // Auto-reload: count 500 ticks (500ms)

    // Enable update interrupt (UIE)
    TIM2->DIER |= TIM_DIER_UIE;

    // Enable Timer 2 interrupt in NVIC
    NVIC_EnableIRQ(TIM2_IRQn);

    // Start Timer
    TIM2->CR1 |= TIM_CR1_CEN;
}

/* ============================================================================
 * 5. Timer 2 Interrupt Handler (Runs every 500ms)
 * ============================================================================ */
void TIM2_IRQHandler(void) {
    // Check update interrupt flag (UIF)
    if (TIM2->SR & TIM_SR_UIF) {
        // Clear interrupt flag
        TIM2->SR &= ~TIM_SR_UIF;

        // --- Main task ---
        // 1. Read voltage value from input (simulate with potentiometer)
        uint16_t voltage_raw = ADC_Read();

        // 2. Check for voltage drop condition
        if (voltage_raw < VOLTAGE_THRESHOLD_RAW) {
            // Set alarm flag
            alarm_active = 1;
        } else {
            // Clear alarm, turn off LED
            alarm_active = 0;
            GPIOD->ODR &= ~(1 << 14); // Turn off Red LED
        }
    }
}

/* ============================================================================
 * MAIN FUNCTION
 * ============================================================================ */
int main(void) {
    GPIO_Init();
    ADC1_Init();
    TIM2_Init();

    while (1) {
        // Handle alarm in main loop
        if (alarm_active) {
            // Blink Red LED continuously for alarm
            GPIOD->ODR ^= (1 << 14); // Toggle LED state
            
            // Short delay to create strobe effect
            for (volatile int i = 0; i < 100000; i++); 
        }
        // If no alarm, CPU can do other tasks or sleep
    }
}