/*
 * battery.h
 *
 *  Created:	29-Oct-2026
 *  Author:		David Waskevich
 *
 */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __BATTERY_H
#define __BATTERY_H

#include <stdint.h>
#include "main.h"

typedef struct
{
    uint16_t millivolts;
    uint8_t percent;
    uint8_t bars;
} battery_status_t;

void battery_init(void);
GPIO_PinState battery_get_charging_state(void);
uint16_t battery_measure_voltage(void);
uint16_t battery_filter_ADC_value(uint16_t new_adc_raw);
battery_status_t battery_get_status(void);
void charging_exti_callback(void);

#endif