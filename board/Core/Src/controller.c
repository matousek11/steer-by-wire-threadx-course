/*
 * controller.c
 *
 *  Created on: Nov 26, 2026
 *      Author: Jirka
 */

#include "controller.h"

#include <stdint.h>
#include <math.h>

#include "encoder_driver.h"
#include "motor_driver.h"

#define CONTROLLER_FREQ 			(200) //in Hz
//#define CONTROLLER_FREQ 			(2) //in Hz; DEBUG value
#define CONTROLLER_PERIOD_RAW		(APP_TICKS_PER_SECOND/CONTROLLER_FREQ)
#define CONTROLLER_PERIOD_TICKS		(CONTROLLER_PERIOD_RAW > 0 ? CONTROLLER_PERIOD_RAW : 1)

// PID parameters
#define DEFAULT_PARAM_P 0.5f//10.0f
#define DEFAULT_PARAM_I  0.0f//0.1f
#define DEFAULT_PARAM_D  0.0f//1.0f

float param_p;
float param_i;
float param_d;

//stats and variables of controller
INT motor_power = 0; //in range +-500	; same as motor_driver_status(*pwm)

int32_t commanded_position = 0; //in degrees
int32_t current_position = 0; //in degrees

int32_t current_error = 0;
float integral_term = 0.0f; //already multiplied by param_i, limited to prevent windup
int32_t last_error = 0;

//time
ULONG next_wakeup;
ULONG now;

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
	ret = controller_set_parameters(DEFAULT_PARAM_P, DEFAULT_PARAM_I, DEFAULT_PARAM_D);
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
		//DEBUG print:
//		printf("motor=%d, error: curr=%ld, integral=%f; current_pos=%ld\n", motor_power, current_error, integral_term, current_position);

		//update current position
		/*ret =*/ encoder_driver_get_degrees(&current_position);

		//update commanded position
		;//TODO

		//calculate power
		last_error = current_error;
		current_error = commanded_position - current_position;
		integral_term += param_i*(float)current_error;
		integral_term = integral_term > MOTOR_PWM_MAX/10 ? MOTOR_PWM_MAX/10 : integral_term;
		integral_term = integral_term < -MOTOR_PWM_MAX/10 ? -MOTOR_PWM_MAX/10 : integral_term;
		float power = param_p*(float)current_error + integral_term + param_d*(float)(current_error - last_error);

		//limit before conversion to INT, too big float would overflow it
		power = power > MOTOR_PWM_MAX/10 ? MOTOR_PWM_MAX/10 : power;
		power = power < -MOTOR_PWM_MAX/10 ? -MOTOR_PWM_MAX/10 : power;
		motor_power = (INT)roundf(power);

		//run motor
		motor_driver_output(motor_power);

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

UINT controller_set_parameters(float p, float i, float d)
{
	param_p = p;
	param_i = i;
	param_d = d;
	return TX_SUCCESS;
}

//TODO Just skip NULL parameters (make them optional?)?
/*ThreadX uses: Note: Supplying a TX_NULL for any parameter indicates that the
parameter is not required.*/
UINT controller_get_parameters(float* p, float* i, float* d)
{
	if (p == TX_NULL || i == TX_NULL || d == TX_NULL)
	{
		return TX_PTR_ERROR;
	}
	*p = param_p;
	*i = param_i;
	*d = param_d;
	return TX_SUCCESS;
}

VOID set_commanded_position(int32_t position) {
	commanded_position = position;
}

//TODO status
/*
INT motor_power = 0; //in range +-500	; same as motor_driver_status(*pwm)

uint32_t commanded_position = 0;
uint32_t current_position = 0;	//NOTE: now signed

int32_t current_error = 0;
INT cummulative_error = 0;
uint32_t last_error = 0;
*/

//UINT controller_terminate()
//{
//	//encoder driver doesn't have a termination function
//	motor_power = 0;
//	motor_driver_terminate();
//	return TX_SUCCESS;
//}
