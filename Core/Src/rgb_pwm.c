/*
 * rgb_pwm.c
 *
 *  Created:	21-Nov-2026
 *  Author:		David Waskevich
 *
 *  Description: 
 *
 *	Update 21-Nov-2026:
 *			- created file
 *  
 */

#include "main.h"
#include "gpio_defines.h"
#include "rgb_pwm.h"

/* Handle for the TIM3 Timer ... will be used for RGB LED PWM */
TIM_HandleTypeDef htim3 = {0};


void rgb_pwm_set_duty(uint16_t red, uint16_t green, uint16_t blue)
{
	if(PWM_IGNORE != red)
		__HAL_TIM_SET_COMPARE(&htim3, RED_CHANNEL, red);
	if(PWM_IGNORE != green)
		__HAL_TIM_SET_COMPARE(&htim3, GREEN_CHANNEL, green);
	if(PWM_IGNORE != blue)
		__HAL_TIM_SET_COMPARE(&htim3, BLUE_CHANNEL, blue);
}
 
 void rgb_pwm_init(void)
 {
	 /* djjw - note -> RGB PWM pins configured in py32f0xx_hal_msp.c ... see Puya code example */
	 /**
  * @brief  TIM3 Config
  * @param  None
  * @retval None
	*
	*	djjw ... PWM control for RGB LEDs (976 Hz frequency, 10-bit resolution)
	*
	*	copied from PUYA SDK example
	*
  */
	 
	TIM_OC_InitTypeDef sConfig;
		
	htim3.Instance = TIM3;																					/* Select TIM3 */
	htim3.Init.Period            = 1024 - 1;												/* Auto-reload value (976 Hz PWM freq) */
	htim3.Init.Prescaler         = 24 - 1;													/* Prescaler of 24-1 (1MHz) */
	htim3.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;					/* No clock division */
	htim3.Init.CounterMode       = TIM_COUNTERMODE_UP;							/* Up counting */
	htim3.Init.RepetitionCounter = 1 - 1;														/* No repetition counting */
	htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;	/* Auto-reload register not buffered */

	/* Initialize timer base */
	if (HAL_TIM_PWM_Init(&htim3) != HAL_OK)
	{
		APP_ErrorHandler();
	}

	sConfig.OCMode       = TIM_OCMODE_PWM1;							/* Configure as PWM1 output */
	sConfig.OCPolarity   = TIM_OCPOLARITY_HIGH;					/* OC channel output is active high level */
	sConfig.OCFastMode   = TIM_OCFAST_DISABLE;					/* Fast output mode is disabled */
	sConfig.OCNPolarity  = TIM_OCNPOLARITY_HIGH;				/* OCN channel output is active high level */
	sConfig.OCNIdleState = TIM_OCNIDLESTATE_RESET;			/* OC1N output is low in idle state */
	sConfig.OCIdleState  = TIM_OCIDLESTATE_RESET;				/* OC1 output is low in idle state */
	sConfig.Pulse				 = 0;														/* initial value */

	if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfig, TIM_CHANNEL_1) != HAL_OK)
	{
		APP_ErrorHandler();
	}

	if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfig, TIM_CHANNEL_2) != HAL_OK)
	{
		APP_ErrorHandler();
	}

	if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfig, TIM_CHANNEL_3) != HAL_OK)
	{
		APP_ErrorHandler();
	}
	
	HAL_TIM_PWM_Start(&htim3, RED_CHANNEL);
	HAL_TIM_PWM_Start(&htim3, GREEN_CHANNEL);
	HAL_TIM_PWM_Start(&htim3, BLUE_CHANNEL);
	
}
 

