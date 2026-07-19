#include "Test_Speed.h"
#include "main.h"
#include <math.h>

#define ENCODER_PULSE_PER_ROUND   527.0f
#define WHEEL_DIAMETER_M          0.048f
#define PI_VALUE                  3.1415926f
#define DEG_TO_RAD                0.017453292519943295f

#define ENCODER_SAMPLE_TIME_S     0.01f
#define SEND_DATA_DIVIDER         5U

#define SPEED_FILTER_ALPHA        0.50f
#define SPEED_OUTPUT_DEADBAND_MPS 0.005f
#define ENCODER_ZERO_SAMPLE_COUNT 5U

#define ENCODER_TIM3_DIRECTION    1
#define ENCODER_TIM4_DIRECTION   -1

static volatile int32_t encoder3_count = 0;
static volatile int32_t encoder4_count = 0;

static uint16_t encoder3_last = 0;
static uint16_t encoder4_last = 0;

static volatile float encoder3_speed = 0.0f;
static volatile float encoder4_speed = 0.0f;

static volatile float encoder3_distance = 0.0f;
static volatile float encoder4_distance = 0.0f;

static uint8_t encoder3_zero_count = 0;
static uint8_t encoder4_zero_count = 0;

static uint8_t send_data_cnt = 0;
volatile uint8_t send_data_flag = 0;

static float Encoder_Pulse_To_Distance(int32_t pulse)
{
    return ((float)pulse / ENCODER_PULSE_PER_ROUND) * PI_VALUE * WHEEL_DIAMETER_M;
}

static float Speed_First_Order_Filter(float last_value, float new_value)
{
    return last_value + SPEED_FILTER_ALPHA * (new_value - last_value);
}

static float Speed_Apply_Output_Deadband(float speed)
{
    if (fabsf(speed) <= SPEED_OUTPUT_DEADBAND_MPS)
    {
        return 0.0f;
    }

    return speed;
}

void Encoder_Start(void)
{
    __HAL_TIM_SET_COUNTER(&htim3, 0);
    __HAL_TIM_SET_COUNTER(&htim4, 0);

    encoder3_count = 0;
    encoder4_count = 0;

    encoder3_last = 0;
    encoder4_last = 0;

    encoder3_speed = 0.0f;
    encoder4_speed = 0.0f;

    encoder3_distance = 0.0f;
    encoder4_distance = 0.0f;

    encoder3_zero_count = 0;
    encoder4_zero_count = 0;

    send_data_cnt = 0;
    send_data_flag = 0;

    HAL_TIM_Encoder_Start(&htim3, TIM_CHANNEL_ALL);
    HAL_TIM_Encoder_Start(&htim4, TIM_CHANNEL_ALL);

    HAL_TIM_Base_Start_IT(&htim1);
}

int32_t Encoder_Get_TIM3(void)
{
    int32_t count;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    count = encoder3_count;

    if (primask == 0U)
    {
        __enable_irq();
    }

    return count;
}

int32_t Encoder_Get_TIM4(void)
{
    int32_t count;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    count = encoder4_count;

    if (primask == 0U)
    {
        __enable_irq();
    }

    return count;
}

float Encoder_Get_TIM3_Distance(void)
{
    float distance;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    distance = encoder3_distance;

    if (primask == 0U)
    {
        __enable_irq();
    }

    return distance;
}

float Encoder_Get_TIM4_Distance(void)
{
    float distance;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    distance = encoder4_distance;

    if (primask == 0U)
    {
        __enable_irq();
    }

    return distance;
}

float Encoder_Get_TIM3_Speed(void)
{
    float speed;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    speed = Speed_Apply_Output_Deadband(encoder3_speed);

    if (primask == 0U)
    {
        __enable_irq();
    }

    return speed;
}

float Encoder_Get_TIM4_Speed(void)
{
    float speed;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    speed = Speed_Apply_Output_Deadband(encoder4_speed);

    if (primask == 0U)
    {
        __enable_irq();
    }

    return speed;
}

void Encoder_Reset_TIM3(void)
{
    uint32_t primask = __get_PRIMASK();

    __disable_irq();

    __HAL_TIM_SET_COUNTER(&htim3, 0);

    encoder3_count = 0;
    encoder3_last = 0;
    encoder3_speed = 0.0f;
    encoder3_distance = 0.0f;
    encoder3_zero_count = 0;

    if (primask == 0U)
    {
        __enable_irq();
    }
}

void Encoder_Reset_TIM4(void)
{
    uint32_t primask = __get_PRIMASK();

    __disable_irq();

    __HAL_TIM_SET_COUNTER(&htim4, 0);

    encoder4_count = 0;
    encoder4_last = 0;
    encoder4_speed = 0.0f;
    encoder4_distance = 0.0f;
    encoder4_zero_count = 0;

    if (primask == 0U)
    {
        __enable_irq();
    }
}

void Encoder_Reset_All(void)
{
    Encoder_Reset_TIM3();
    Encoder_Reset_TIM4();
}

void RemoveGravity(float accel[3], float angle[3], float linear_accel[3])
{
    float roll = angle[0] * DEG_TO_RAD;
    float pitch = angle[1] * DEG_TO_RAD;

    float sin_roll = sinf(roll);
    float cos_roll = cosf(roll);
    float sin_pitch = sinf(pitch);
    float cos_pitch = cosf(pitch);

    float gravity_x = -sin_pitch;
    float gravity_y = sin_roll * cos_pitch;
    float gravity_z = cos_roll * cos_pitch;

    linear_accel[0] = accel[0] - gravity_x;
    linear_accel[1] = accel[1] - gravity_y;
    linear_accel[2] = accel[2] - gravity_z;
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM1)
    {
        uint16_t now3 = __HAL_TIM_GET_COUNTER(&htim3);
        uint16_t now4 = __HAL_TIM_GET_COUNTER(&htim4);

        int32_t diff3 = (int32_t)(int16_t)(now3 - encoder3_last)
                      * ENCODER_TIM3_DIRECTION;
        int32_t diff4 = (int32_t)(int16_t)(now4 - encoder4_last)
                      * ENCODER_TIM4_DIRECTION;

        float instant_speed3;
        float instant_speed4;

        encoder3_last = now3;
        encoder4_last = now4;

        encoder3_count += diff3;
        encoder4_count += diff4;

        encoder3_distance = Encoder_Pulse_To_Distance(encoder3_count);
        encoder4_distance = Encoder_Pulse_To_Distance(encoder4_count);

        instant_speed3 = Encoder_Pulse_To_Distance(diff3) / ENCODER_SAMPLE_TIME_S;
        instant_speed4 = Encoder_Pulse_To_Distance(diff4) / ENCODER_SAMPLE_TIME_S;

        encoder3_speed = Speed_First_Order_Filter(encoder3_speed, instant_speed3);
        encoder4_speed = Speed_First_Order_Filter(encoder4_speed, instant_speed4);

        if (diff3 == 0)
        {
            if (encoder3_zero_count < ENCODER_ZERO_SAMPLE_COUNT)
            {
                encoder3_zero_count++;
            }
        }
        else
        {
            encoder3_zero_count = 0;
        }

        if (diff4 == 0)
        {
            if (encoder4_zero_count < ENCODER_ZERO_SAMPLE_COUNT)
            {
                encoder4_zero_count++;
            }
        }
        else
        {
            encoder4_zero_count = 0;
        }

        if (encoder3_zero_count >= ENCODER_ZERO_SAMPLE_COUNT)
        {
            encoder3_speed = 0.0f;
        }

        if (encoder4_zero_count >= ENCODER_ZERO_SAMPLE_COUNT)
        {
            encoder4_speed = 0.0f;
        }

        send_data_cnt++;

        if (send_data_cnt >= SEND_DATA_DIVIDER)
        {
            send_data_cnt = 0;
            send_data_flag = 1;
        }
    }
}
