/*
 * ui.h
 *
 *  Created:	2-Nov-2026
 *  Author:		David Waskevich
 *
 */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __UI_H
#define __UI_H

#include "scheduler.h"

typedef enum
{
	FAST = 110,
	MEDIUM = 220,
	SLOW = 440
} rotate_cycle_speed_t;

typedef enum
{
	PWM_NO_ANIMATION,
	PWM_BREATHE,
	PWM_FADE_UP,
	PWM_FADE_DOWN
} pwm_animation_style_t;

//typedef enum
//{
//	RGB_OFF,
//	RGB_RED,
//	RGB_GREEN,
//	RGB_BLUE,
//	RGB_YELLOW,
//	RGB_CYAN,
//	RGB_MAGENTA,
//	RGB_WHITE
//} rgb_color_t;

typedef enum
{
	RGB_RED = 0x01,
	RGB_GREEN = 0x02,
	RGB_BLUE = 0x04
} rgb_color_t;

extern taskId_t charging_status_task_id;

uint8_t ui_init(void);
void ui_configure_rgb_animation(rgb_color_t color, pwm_animation_style_t animation_type, uint8_t animation_speed, uint8_t duty_cycle_low, uint8_t duty_cycle_high);
void ui_enter_low_power(bool enable, bool fade_out);
void ui_wakeup(void);
void heartbeat(taskId_t id);
void slide_switch_process_events(taskId_t id);
void rgb_pwm_run_animation(taskId_t id);
void rotate_cycle_cw(taskId_t id);
void rotate_cycle_ccw(taskId_t id);
void rotate_cycle_alternate(taskId_t id);
void post_battery_status(taskId_t id);
void post_battery_voltage(taskId_t id);
void post_charging_status(taskId_t id);
void run_test_patterns(taskId_t id);


void run_debug_test(taskId_t id);

#endif