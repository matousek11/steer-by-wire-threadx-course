/*
 * controller.h
 *
 *  Created on: Nov 26, 2026
 *      Author: Jirka
 */

#ifndef INC_CONTROLLER_H_
#define INC_CONTROLLER_H_

#include "tx_api.h"
#include <stdint.h>
#include <stdio.h> //TEMP!!

/***
 * @brief Initializes the PID controller, encoder and motor.
 *
 * @retval TX_SUCCESS  Driver was initialized.
 * @retval other	   Error of encoder or motor initialization.
 */
UINT controller_initialize();

/**
 * @brief  Entry function of the controller thread.
 *
 * Runs PID controller forever. Create it from App_ThreadX_Init() with tx_thread_create().
 * Ends when controller_initialize() was not successful before.
 *
 * @param[in] input  Not used.
 */
VOID controller_thread_entry(ULONG input);

/**
 * @brief Set parameters `p`, `i` and `d` of the PID controller.
 *
 * @param[in] p  Requested parameter value.
 * @param[in] i  Requested parameter value.
 * @param[in] d  Requested parameter value.
 *
 * @retval TX_SUCCESS  Parameters set successfully.
 */
UINT controller_set_parameters(float p, float i, float d);

/**
 * @brief Get value of parameters `p`, `i` and `d` of the PID controller.
 *
 * @param[out] p  Requested parameter value.
 * @param[out] i  Requested parameter value.
 * @param[out] d  Requested parameter value.
 *
 * @retval TX_PTR_ERROR  At least one parameter was null.
 * @retval TX_SUCCESS	 Parameters retrieved successfully.
 */
UINT controller_get_parameters(float* p, float* i, float* d);

/**
 * @brief Set commanded position of the regulator
 *
 * @param[in] commanded_position  Desired position in degrees.
 */
VOID set_commanded_position(int32_t commanded_position);

///**
// * @brief Terminate the driver and thread, if running.
// *
// * @retval TX_SUCCESS  Driver was terminated.
// */
//UINT controller_terminate();

#endif /* INC_CONTROLLER_H_ */
