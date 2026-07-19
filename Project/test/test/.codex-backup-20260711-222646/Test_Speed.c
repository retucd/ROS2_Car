#include "Test_Speed.h"
#include "Wit_Imu_Sensor.h"
#include "main.h"
#include <math.h>

#define ENCODER_PULSE_PER_ROUND   527.0f
#define WHEEL_DIAMETER_M          0.048f
#define PI_VALUE                  3.1415926f

#define SPEED_SAMPLE_TIME_S       0.1f
#define DEG_TO_RAD  0.017453292519943295f

static volatile int32_t encoder3_count = 0;
static volatile int32_t encoder4_count = 0;

static uint16_t encoder3_last = 0;
static uint16_t encoder4_last = 0;

static int32_t encoder3_speed_last = 0;
static int32_t encoder4_speed_last = 0;

static volatile float encoder3_speed = 0.0f;
static volatile float encoder4_speed = 0.0f;

static uint8_t print_cnt = 0;
volatile uint8_t send_data_flag = 0;


void Encoder_Start(void)
{
    __HAL_TIM_SET_COUNTER(&htim3, 0);
    __HAL_TIM_SET_COUNTER(&htim4, 0);

    encoder3_count = 0;
    encoder4_count = 0;

    encoder3_last = 0;
    encoder4_last = 0;

    encoder3_speed_last = 0;
    encoder4_speed_last = 0;

    encoder3_speed = 0.0f;
    encoder4_speed = 0.0f;

    HAL_TIM_Encoder_Start(&htim3, TIM_CHANNEL_ALL);
    HAL_TIM_Encoder_Start(&htim4, TIM_CHANNEL_ALL);

    HAL_TIM_Base_Start_IT(&htim1);
}

int32_t Encoder_Get_TIM3(void)
{
    uint16_t now = __HAL_TIM_GET_COUNTER(&htim3);
    int16_t diff = (int16_t)(now - encoder3_last);

    encoder3_count += (int32_t)diff;
    encoder3_last = now;

    return encoder3_count;
}

int32_t Encoder_Get_TIM4(void)
{
    uint16_t now = __HAL_TIM_GET_COUNTER(&htim4);
    int16_t diff = (int16_t)(now - encoder4_last);

    encoder4_count += (int32_t)diff;
    encoder4_last = now;

    return encoder4_count;
}

float Encoder_Get_TIM3_Distance(void)
{
    int32_t pulse = Encoder_Get_TIM3();

    return ((float)pulse / ENCODER_PULSE_PER_ROUND) * PI_VALUE * WHEEL_DIAMETER_M;
}

float Encoder_Get_TIM4_Distance(void)
{
    int32_t pulse = Encoder_Get_TIM4();

    return ((float)pulse / ENCODER_PULSE_PER_ROUND) * PI_VALUE * WHEEL_DIAMETER_M;
}

float Encoder_Get_TIM3_Speed(void)
{
    return encoder3_speed;
}

float Encoder_Get_TIM4_Speed(void)
{
    return encoder4_speed;
}

void Encoder_Reset_TIM3(void)
{
    __HAL_TIM_SET_COUNTER(&htim3, 0);

    encoder3_count = 0;
    encoder3_last = 0;
    encoder3_speed_last = 0;
    encoder3_speed = 0.0f;
}

void Encoder_Reset_TIM4(void)
{
    __HAL_TIM_SET_COUNTER(&htim4, 0);

    encoder4_count = 0;
    encoder4_last = 0;
    encoder4_speed_last = 0;
    encoder4_speed = 0.0f;
}

void Encoder_Reset_All(void)
{
    Encoder_Reset_TIM3();
    Encoder_Reset_TIM4();
}

void RemoveGravity(float accel[3], float angle[3], float linear_accel[3])
{
    float roll  = angle[0] * DEG_TO_RAD;
    float pitch = angle[1] * DEG_TO_RAD;

    float sin_roll  = sinf(roll);
    float cos_roll  = cosf(roll);
    float sin_pitch = sinf(pitch);
    float cos_pitch = cosf(pitch);

    // 重力在IMU三个轴上的分量，单位：g
    float gravity_x = -sin_pitch;
    float gravity_y =  sin_roll * cos_pitch;
    float gravity_z =  cos_roll * cos_pitch;

    // 去掉重力后的线加速度，单位仍然是 g
    linear_accel[0] = accel[0] - gravity_x;
    linear_accel[1] = accel[1] - gravity_y;
    linear_accel[2] = accel[2] - gravity_z;
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM1)
    {
        int32_t now3 = Encoder_Get_TIM3();
        int32_t now4 = Encoder_Get_TIM4();

        int32_t diff3 = now3 - encoder3_speed_last;
        int32_t diff4 = now4 - encoder4_speed_last;

        encoder3_speed_last = now3;
        encoder4_speed_last = now4;

        encoder3_speed =
            ((float)diff3 / ENCODER_PULSE_PER_ROUND) *
            PI_VALUE * WHEEL_DIAMETER_M / SPEED_SAMPLE_TIME_S;

        encoder4_speed =
            ((float)diff4 / ENCODER_PULSE_PER_ROUND) *
            PI_VALUE * WHEEL_DIAMETER_M / SPEED_SAMPLE_TIME_S;

        print_cnt++;

        if (print_cnt >= 5)  // 100Hz / 5 = 20Hz
        {
            print_cnt = 0;
            send_data_flag = 1;
        }
    }
}
