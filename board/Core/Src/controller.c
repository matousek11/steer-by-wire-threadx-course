/*
 * controller.c
 *
 *  Created on: Nov 26, 2026
 *      Author: Jirka
 */

#include "controller.h"

#include <stdint.h>
#include <stdio.h>
#include <math.h>

#include "encoder_driver.h"
#include "motor_driver.h"
#include "pid_params.h"
#include "telemetry.h"

#define CONTROLLER_FREQ 			(200) //in Hz
#define CONTROLLER_PERIOD_RAW		(APP_TICKS_PER_SECOND/CONTROLLER_FREQ)
#define CONTROLLER_PERIOD_TICKS		(CONTROLLER_PERIOD_RAW > 0 ? CONTROLLER_PERIOD_RAW : 1)
#define CONTROLLER_DEADBAND_DEG		(1) //motor is stopped when error is within +- this value

//web page graphs expect one telemetry sample per TELEMETRY_SAMPLE_PERIOD_MS
#if (1000 / CONTROLLER_FREQ) != TELEMETRY_SAMPLE_PERIOD_MS
#error "CONTROLLER_FREQ does not match TELEMETRY_SAMPLE_PERIOD_MS"
#endif

//stats and variables of controller
static INT motor_power = 0; //in range +-500	; same as motor_driver_status(*pwm)

static int32_t commanded_position = 0; //in degrees
static int32_t current_position = 0; //in degrees

static int32_t current_error = 0;
static float integral_term = 0.0f; //already multiplied by ki, limited to prevent windup
static int32_t last_error = 0;

//time
static ULONG next_wakeup;
static ULONG now;

static UINT controller_initialized = TX_FALSE;

UINT controller_initialize()
{
	UINT ret;
	ret = encoder_driver_initialize();
	if (ret != TX_SUCCESS) {
		return ret;
	}
	ret = motor_driver_initialize();
	if (ret != TX_SUCCESS) {
		return ret;
	}
	controller_initialized = TX_TRUE;
	return TX_SUCCESS;
}


VOID controller_thread_entry(ULONG input)
{
	TX_PARAMETER_NOT_USED(input);
	if (controller_initialized != TX_TRUE) {
		printf("Controller not initialized\n");
		return;
	}
	//setup
	next_wakeup = tx_time_get();
	while (1)
	{
		ULONG loop_start = tx_time_get(); //used only for debugging loop execution time
		pid_params_t params;
		pid_params_get(&params); //gains set from the web page
		//DEBUG print:
//		printf("motor=%d, error: curr=%ld, integral=%f; current_pos=%ld\n", motor_power, current_error, integral_term, current_position);

		//update current position
		/*ret =*/ encoder_driver_get_degrees(&current_position);

		//commanded position is set by comm manager through set_commanded_position()

		//calculate power
		last_error = current_error;
		current_error = commanded_position - current_position;
		//encoder counter overflow on one board: take the shorter way, do not rotate whole range back
		if (current_error > ENCODER_RANGE_DEG/2) {
			current_error -= ENCODER_RANGE_DEG;
		}
		if (current_error < -ENCODER_RANGE_DEG/2) {
			current_error += ENCODER_RANGE_DEG;
		}
		integral_term += params.ki*(float)current_error;
		integral_term = integral_term > MOTOR_PWM_MAX/10 ? MOTOR_PWM_MAX/10 : integral_term;
		integral_term = integral_term < -MOTOR_PWM_MAX/10 ? -MOTOR_PWM_MAX/10 : integral_term;
		float power = params.kp*(float)current_error + integral_term + params.kd*(float)(current_error - last_error);

		//limit before conversion to INT, too big float would overflow it
		power = power > MOTOR_PWM_MAX/10 ? MOTOR_PWM_MAX/10 : power;
		power = power < -MOTOR_PWM_MAX/10 ? -MOTOR_PWM_MAX/10 : power;
		motor_power = (INT)roundf(power);

		//close enough to target: stop motor and drop integral, so it does not kick when error grows again
		if (current_error >= -CONTROLLER_DEADBAND_DEG && current_error <= CONTROLLER_DEADBAND_DEG) {
			integral_term = 0.0f;
			motor_power = 0;
		}

		//run motor
		motor_driver_output(motor_power);
		telemetry_push(current_position, commanded_position, motor_power);

		//wait
		next_wakeup += CONTROLLER_PERIOD_TICKS;
		now = tx_time_get();
        if ((LONG)(next_wakeup - now) > 0)
        {
            tx_thread_sleep(next_wakeup - now);
        }
        else
        {
            /* The work took longer than one period: start counting again from now. */
            printf("Work in controller loop took longer than expected: %lu ticks\n", now - loop_start);
            next_wakeup = now;
        }
	}
}

VOID set_commanded_position(int32_t position) {
	commanded_position = position;
}
