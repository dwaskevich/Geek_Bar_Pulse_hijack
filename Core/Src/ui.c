/*
 * ui.c
 *
 *  Created:	2-Nov-2026
 *  Author:		David Waskevich
 *
 *  Description: 
 *
 *	Update 2-Nov-2026:
 *			- created file
 *  
 */

#include <stdbool.h>
#include "main.h"
#include "gpio_defines.h"
#include "ui.h"
#include "display.h"
#include "leds.h"
#include "battery.h"
#include "slide_switch.h"
#include "low_power.h"
#include "scheduler.h"
#include "rgb_pwm.h"

#define DEBOUNCE_TIME_MS	50

#define PATTERN_DELAY				(50)
#define GROUP_DELAY					(100)

typedef struct
{
	rgb_color_t color;
	pwm_animation_style_t animation_type;
	uint8_t animation_speed;
	uint8_t duty_cycle_low;
	uint8_t duty_cycle_high;
} rgb_pwm_animation_config_t;

static rgb_pwm_animation_config_t animation;

battery_status_t battery_status;

/* extern needed to access inactivity timer in main.c */
extern uint32_t inactivity_timestamp;

/* declare task id's */
taskId_t heartbeat_task_id, slide_switch_task_id, rotate_cycle_cw_task_id, rotate_cycle_ccw_task_id, \
		rotate_cycle_alternate_task_id, battery_status_task_id, battery_voltage_task_id, run_test_patterns_task_id, \
		charging_status_task_id, rgb_pwm_animation_task_id;
		
taskId_t run_debug_test_task_id;

/* initialize ui ... register all tasks */
uint8_t ui_init(void)
{
	uint8_t task_count = 0;
	
	heartbeat_task_id = scheduler_register_task(heartbeat, 500, DEFAULT_PRIORITY);
	task_count++;
	slide_switch_task_id = scheduler_register_task(slide_switch_process_events, 2, DEFAULT_PRIORITY);
	task_count++;
	rotate_cycle_cw_task_id = scheduler_register_task(rotate_cycle_cw, MEDIUM, DEFAULT_PRIORITY);
	task_count++;
	rotate_cycle_ccw_task_id = scheduler_register_task(rotate_cycle_ccw, TASK_DISABLED, DEFAULT_PRIORITY);
	task_count++;
	rotate_cycle_alternate_task_id = scheduler_register_task(rotate_cycle_alternate, TASK_DISABLED, DEFAULT_PRIORITY);
	task_count++;
	battery_status_task_id = scheduler_register_task(post_battery_status, 1000, DEFAULT_PRIORITY);
	task_count++;
	battery_voltage_task_id = scheduler_register_task(post_battery_voltage, 1250, DEFAULT_PRIORITY);
	task_count++;
	charging_status_task_id = scheduler_register_task(post_charging_status, TASK_DISABLED, DEFAULT_PRIORITY);
	task_count++;
	run_test_patterns_task_id = scheduler_register_task(run_test_patterns, TASK_DISABLED, DEFAULT_PRIORITY);
	task_count++;
	run_debug_test_task_id = scheduler_register_task(run_debug_test, TASK_DISABLED, DEFAULT_PRIORITY);
	task_count++;
	rgb_pwm_animation_task_id = scheduler_register_task(rgb_pwm_run_animation, TASK_DISABLED, DEFAULT_PRIORITY);
	
	return task_count;
}

void ui_configure_rgb_animation(rgb_color_t color, pwm_animation_style_t animation_type, uint8_t animation_speed,\
	uint8_t duty_cycle_low, uint8_t duty_cycle_high)
{
	animation.color = color;
	animation.animation_type = animation_type;
	animation.animation_speed = animation_speed;
	animation.duty_cycle_low = duty_cycle_low;
	animation.duty_cycle_high = duty_cycle_high;
}

void ui_enter_low_power(bool enable, bool fade_out)
{		
	if(true == enable)
	{
		/* UI animation */		
		if(true == fade_out) /* slide switch "closed" fades-out, time-out just shuts down */
		{
			/* fill display then fade out */
			display_all();
			for(uint8_t i = slice_1; i <= slice_23; i++)
			{
				/* check for user cancellation */
				if(slide_switch_get_position() != SWITCH_CLOSED)
				{
					/* abandon time-out */
					rgb_pwm_set_duty(0, 0, PWM_IGNORE);
					return;
				}
				display_group(i, 0);
				uint16_t duty_cycle = 700 - (30 * (i - slice_1));
				rgb_pwm_set_duty(duty_cycle, duty_cycle, 0);
				HAL_Delay(100);			
			}
		}
		scheduler_suspend_all_tasks();
		enter_low_power();
		scheduler_resume_all_tasks();
	}
}

void ui_wakeup(void)
{
	scheduler_reschedule_task(rotate_cycle_cw_task_id, MEDIUM, DEFAULT_PRIORITY);
	scheduler_reschedule_task(rotate_cycle_alternate_task_id, TASK_DISABLED, DEFAULT_PRIORITY);
	scheduler_resume_all_tasks();
}

void heartbeat(taskId_t id)
{
	(void) id;
	display_led_toggle(rocket);
}

void slide_switch_process_events(taskId_t id)
{
	(void) id;
	static bool debounce_event = true;
	static slide_switch_position_t position, previous_position;
	
	if(previous_position != slide_switch_get_position()) /* only process if switch position has changed */
	{
		if(true == debounce_event) /* if this is a start event, record position and reschedule task for debounce time */
		{
			position = slide_switch_get_position(); /* record current position of slide switch for debounce */
			scheduler_reschedule_task(id, DEBOUNCE_TIME_MS, DEFAULT_PRIORITY); /* reschedule task */
			debounce_event = false;
			return;
		}
		else /* debounce window expired ... validate switch event */
		{
			if(position == slide_switch_get_position()) /* if true, position hasn't changed (position validated) */
			{
				inactivity_timestamp = HAL_GetTick(); /* reset inactivity timeout */
				previous_position = position; /* remember current position */
				switch (position)
				{
					case SWITCH_CLOSED:
						scheduler_reschedule_task(run_test_patterns_task_id, TASK_DISABLED, DEFAULT_PRIORITY);
						display_group_fill(arc_bottom, SWITCH_CLOSED + 1);
						ui_enter_low_power(low_power_enable_flag, true);
						break;
					case SWITCH_NORMAL:
						scheduler_reschedule_task(run_test_patterns_task_id, TASK_DISABLED, DEFAULT_PRIORITY);
						rgb_pwm_set_duty(0, 0, 0);
						display_clear();
						scheduler_resume_all_tasks();
						display_group_fill(arc_bottom, SWITCH_NORMAL + 1);
						break;
					case SWITCH_PULSE:
						rgb_pwm_set_duty(0, 0, 0);
						display_clear();
						display_group_fill(arc_bottom, SWITCH_PULSE + 1);
					
						/* prepare for and run test patterns */
						scheduler_suspend_task(heartbeat_task_id);
						scheduler_suspend_task(rotate_cycle_cw_task_id);
						scheduler_suspend_task(rotate_cycle_alternate_task_id);
						scheduler_suspend_task(battery_status_task_id);
						scheduler_suspend_task(battery_voltage_task_id);
						scheduler_reschedule_task(run_test_patterns_task_id, 10, DEFAULT_PRIORITY);
						scheduler_resume_task(run_test_patterns_task_id);
						break;
					
					default:
						break;
				}
				scheduler_reschedule_task(id, 2, DEFAULT_PRIORITY); /* re-que the task for quick response to next event */
			}
			debounce_event = true; /* reset the debounce (i.e. start-of-event) flag */
		}
	}
}

void rgb_pwm_run_animation(taskId_t id)
{
	(void) id;
	
	switch (animation.animation_type)
  {
  	case PWM_NO_ANIMATION:
			
  		break;
  	case PWM_BREATHE:
			
  		break;
  	case PWM_FADE_UP:
			
  		break;
  	case PWM_FADE_DOWN:
			
  		break;
  	default:
  		break;
  }	
}

void rotate_cycle_cw(taskId_t id)
{
	(void) id;
	static uint8_t cycle_segment = 0;
	display_group(cycle, 1 << (cycle_segment++ % led_group_array[cycle][0]));
}

void rotate_cycle_ccw(taskId_t id)
{
	(void) id;
	static uint8_t cycle_segment = 0;
	display_group(cycle, 8 >> (cycle_segment++ % led_group_array[cycle][0]));
}

void rotate_cycle_alternate(taskId_t id)
{
	(void) id;
	static uint8_t cycle_segment = 0x05;
	display_group(cycle, cycle_segment);
	cycle_segment = ~cycle_segment;
}

void post_battery_status(taskId_t id)
{
	(void) id;
	/* get battery status and update display */
	battery_status = battery_get_status();
	display_led(lightning_bolt, 1);
	display_decimal(display_top, battery_status.percent);		
	display_group_fill(arc_top, battery_status.bars);
}

void post_battery_voltage(taskId_t id)
{
	/* get battery voltage and update bottom display */
	static bool most_significant = true;
	
	if(most_significant)
	{
		display_led(bar_bot_right, 0);
		display_led(bar_bot_left, 1);
		display_decimal(display_bottom, battery_status.millivolts / 100);
		most_significant = false;
		scheduler_reschedule_task(id, 750, DEFAULT_PRIORITY);
		return;
	}
	else
	{
		display_led(bar_bot_left, 0);
		display_led(bar_bot_right, 1);
		if(battery_status.millivolts % 100 < 10)
		{
			display_seven_segment(digit_bot_left, 0);
			display_seven_segment(digit_bot_right, battery_status.millivolts % 100);
		}
		else
			display_decimal(display_bottom, battery_status.millivolts % 100);
		scheduler_reschedule_task(id, 1250, DEFAULT_PRIORITY);
		most_significant = true;
	}	
}

void post_charging_status(taskId_t id)
{
	static bool is_first_entry = true;
	
	if(true == is_first_entry)
	{
		/* first entry into scheduled task ... do these things once */
		rgb_pwm_set_duty(PWM_IGNORE, 1023, PWM_IGNORE);
		is_first_entry = false;
	}
	
	/* do these things on each scheduled run */
	display_group_toggle(bar_top);
	
	if(0 != battery_get_charging_state())
	{
		/* charging terminated, clean up and disable task */
		display_group(bar_top, 0);
		is_first_entry = true;
		rgb_pwm_set_duty(PWM_IGNORE, 0, PWM_IGNORE);
		scheduler_reschedule_task(id, TASK_DISABLED, DEFAULT_PRIORITY);
	}
}

void run_test_patterns(taskId_t id)
{
	static uint8_t sequence_id = 0;
	static uint16_t sub_sequence_id = 0;

	inactivity_timestamp = HAL_GetTick();
	
	switch (sequence_id)
  {
  	case 0:
			display_clear(); /* clear display */			
			scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
			sequence_id = 1;
  		break;
		
  	case 1:
			/* testing led array (set border color to red) ... */
			rgb_pwm_set_duty(PWM_MAX, PWM_IGNORE, PWM_IGNORE);
			scheduler_reschedule_task(id, PATTERN_DELAY, DEFAULT_PRIORITY);
			/* illuminate each display element and leave trail */
			display_led(sub_sequence_id++, 1);
			if(sub_sequence_id >= MAX_LEDS)
			{
				scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
				sub_sequence_id = 0;
				sequence_id = 2;
			}
  		break;
		
		/* pick up trail of display elements (in reverse order) */
  	case 2:
			scheduler_reschedule_task(id, PATTERN_DELAY, DEFAULT_PRIORITY);
			display_led(MAX_LEDS - 1 - sub_sequence_id++, 0);
			if(sub_sequence_id >= MAX_LEDS)
			{
				rgb_pwm_set_duty(0, PWM_IGNORE, PWM_IGNORE);
				scheduler_reschedule_task(id, 500, DEFAULT_PRIORITY);
				sub_sequence_id = 0;
				sequence_id = 3;
			}
  		break;
		
		/* change border color */
  	case 3:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_MAX, PWM_IGNORE);
			scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
			sequence_id = 4;
  		break;
		
		/* flash display 3 times */
  	case 4:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_MAX, PWM_IGNORE);
			display_all();
			scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
			sequence_id = 5;
  		break;
		
  	case 5:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_MAX, PWM_IGNORE);
			display_clear();
			scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
			sequence_id = 6;
  		break;
		
  	case 6:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_MAX, PWM_IGNORE);
			display_all();
			scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
			sequence_id = 7;
  		break;
		
  	case 7:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_MAX, PWM_IGNORE);
			display_clear();
			scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
			sequence_id = 8;
  		break;
		
  	case 8:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_MAX, PWM_IGNORE);
			display_all();
			scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
			sequence_id = 9;
  		break;
		
  	case 9:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_MAX, PWM_IGNORE);
			display_clear();
			scheduler_reschedule_task(id, 500, DEFAULT_PRIORITY);
			sequence_id = 10;
  		break;
		
		/* testing groups ... leave trail */
  	case 10:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_MAX, PWM_IGNORE);
			scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
			for(uint8_t j = 0; j < led_group_array[sub_sequence_id][0]; j++)
			{
				display_led(led_group_array[sub_sequence_id][j + 1], 1);
				HAL_Delay(PATTERN_DELAY);
			}
			if(sub_sequence_id++ >= bar_bottom)
			{
				scheduler_reschedule_task(id, 500, DEFAULT_PRIORITY);
				sub_sequence_id = 0;
				sequence_id = 11;
			}
  		break;
		
		/* testing groups ... pick up trail (in reverse order) */
  	case 11:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_MAX, PWM_IGNORE);
			scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
			for(uint8_t j = 0; j < led_group_array[bar_bottom - sub_sequence_id][0]; j++)
			{
				display_led(led_group_array[bar_bottom - sub_sequence_id][led_group_array[bar_bottom - sub_sequence_id][0] - 1 - j + 1], 0);
				HAL_Delay(PATTERN_DELAY);
			}
			if(sub_sequence_id++ >= bar_bottom)
			{
				scheduler_reschedule_task(id, 500, DEFAULT_PRIORITY);
				sub_sequence_id = 0;
				sequence_id = 12;
			}
  		break;
		
  	/* testing groups with display_group() */
  	case 12:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_MAX, PWM_IGNORE);
			scheduler_reschedule_task(id, GROUP_DELAY, DEFAULT_PRIORITY);
			display_group(sub_sequence_id, 0xff);
			if(sub_sequence_id++ >= bar_bottom)
			{
				scheduler_reschedule_task(id, 500, DEFAULT_PRIORITY);
				sub_sequence_id = 0;
				sequence_id = 13;
			}
  		break;
		
  	/* testing groups with display_group() */
  	case 13:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_MAX, PWM_IGNORE);
			scheduler_reschedule_task(id, GROUP_DELAY, DEFAULT_PRIORITY);
			display_group(sub_sequence_id, 0x00);
			if(sub_sequence_id++ >= bar_bottom)
			{
				scheduler_reschedule_task(id, 500, DEFAULT_PRIORITY);
				sub_sequence_id = 0;
				sequence_id = 14;
			}
  		break;
		
		/* testing decimal 7-segment displays */
  	case 14:
			scheduler_reschedule_task(id, GROUP_DELAY, DEFAULT_PRIORITY);
			rgb_pwm_set_duty(0, 0, sub_sequence_id * 5);
			display_decimal(display_top, sub_sequence_id);
			display_decimal(display_bottom, 199 - sub_sequence_id);
			if(sub_sequence_id++ > 199)
			{
				rgb_pwm_set_duty(PWM_IGNORE, PWM_IGNORE, PWM_MAX);
				scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
				inactivity_timestamp = HAL_GetTick();
				sub_sequence_id = 0;
				sequence_id = 15;
			}
  		break;
		
		case 15:
			rgb_pwm_set_duty(PWM_IGNORE, PWM_IGNORE, 0);
			display_clear();
			scheduler_reschedule_task(id, 250, DEFAULT_PRIORITY);
			sequence_id = 16;
  		break;
		
		case 16:
			scheduler_reschedule_task(id, TASK_DISABLED, DEFAULT_PRIORITY);
			scheduler_resume_all_tasks();
			sequence_id = 0;
  		break;
  	
  	default:
  		break;
  }	
}

void run_debug_test(taskId_t id)
{
	(void) id;	
	
}