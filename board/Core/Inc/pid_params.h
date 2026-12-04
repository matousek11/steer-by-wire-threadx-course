/**
 * @file   pid_params.h
 * @brief  PID gains shared between the web page (writer) and the control loop (reader).
 *
 * The web page sets the gains through POST /pid, the control loop reads them
 * with pid_params_get() once per period. All three gains always change
 * together, the reader never sees a mix of old and new values.
 *
 * Gains are rounded to 3 decimal places when set. They are kept in RAM only,
 * after a restart they are PID_PARAMS_DEFAULT_*.
 */

#ifndef PID_PARAMS_H
#define PID_PARAMS_H

#include "tx_api.h"

/* Gains after start, all zero keeps the motor still until someone tunes it. */
#define PID_PARAMS_DEFAULT_KP    0.0f
#define PID_PARAMS_DEFAULT_KI    0.0f
#define PID_PARAMS_DEFAULT_KD    0.0f

/**
 * Gains of the PID controller. It is also the wire format of /pid,
 * so it must stay three 32-bit floats.
 */
typedef struct
{
    float kp;
    float ki;
    float kd;
} pid_params_t;

/**
 * @brief  Copies the current gains to *params.
 *
 * Never blocks, safe to call from the control loop every period.
 *
 * @param[out] params  Current gains.
 */
VOID pid_params_get(pid_params_t *params);

/**
 * @brief  Replaces all three gains at once, each rounded to 3 decimal places.
 *
 * @param[in] params  New gains, each must be finite and >= 0 after rounding.
 *
 * @retval TX_SUCCESS    Gains were replaced.
 * @retval TX_PTR_ERROR  params is NULL.
 * @retval TX_SIZE_ERROR A gain is negative, NaN or infinite; nothing was changed.
 */
UINT pid_params_set(const pid_params_t *params);

#endif /* PID_PARAMS_H */
