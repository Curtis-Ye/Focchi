#include "filter.h"

/* Ts为采样周期，tau为时间常数 */
float low_pass_filter(float Ts, float tau, float input)
{
    static float output = 0.0f;

    float alpha = Ts / tau;

    output = output + alpha * (input - output);

    return output;
}
