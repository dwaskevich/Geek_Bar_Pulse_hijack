/*
 * rgb_pwm.h
 *
 *  Created:	21-Nov-2026
 *  Author:		David Waskevich
 *
 */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __RGB_PWM_H
#define __RGB_PWM_H

#include <stdint.h>

#define PWM_IGNORE 	0xffff
#define PWM_MAX			1023


void rgb_pwm_init(void);
void rgb_pwm_set_duty(uint16_t red, uint16_t green, uint16_t blue);

#endif