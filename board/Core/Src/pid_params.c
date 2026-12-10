#include "pid_params.h"
#include <math.h>
#include <stddef.h>

static pid_params_t pid_params =
{
    PID_PARAMS_DEFAULT_KP,
    PID_PARAMS_DEFAULT_KI,
    PID_PARAMS_DEFAULT_KD
};

static int pid_params_gain_valid(float gain)
{
    return isfinite(gain) && (gain >= 0.0f);
}

VOID pid_params_get(pid_params_t *params)
{
    TX_INTERRUPT_SAVE_AREA

    TX_DISABLE
    *params = pid_params;
    TX_RESTORE
}

/* Rounds a gain to 3 decimal places, -0.0004 becomes 0, not -0. */
static float pid_params_round(float gain)
{
    float rounded = roundf(gain * 1000.0f) / 1000.0f;

    return (rounded == 0.0f) ? 0.0f : rounded;
}

UINT pid_params_set(const pid_params_t *params)
{
    TX_INTERRUPT_SAVE_AREA
    pid_params_t rounded;

    if (params == NULL)
    {
        return TX_PTR_ERROR;
    }

    /* Round first, so a huge gain that overflows to infinity is rejected too. */
    rounded.kp = pid_params_round(params->kp);
    rounded.ki = pid_params_round(params->ki);
    rounded.kd = pid_params_round(params->kd);

    if (!pid_params_gain_valid(rounded.kp) || !pid_params_gain_valid(rounded.ki)
        || !pid_params_gain_valid(rounded.kd))
    {
        return TX_SIZE_ERROR;
    }

    TX_DISABLE
    pid_params = rounded;
    TX_RESTORE

    return TX_SUCCESS;
}
