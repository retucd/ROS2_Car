#include "Control_Motor.h"
#include "Test_Speed.h"

#define MOTOR_A_KP       300
#define MOTOR_A_KI       12
#define MOTOR_A_KD       2

#define MOTOR_B_KP       300
#define MOTOR_B_KI       12
#define MOTOR_B_KD       2

#define PID_MAX_OUT      5000.0f
#define PID_MIN_OUT      0.0f

typedef struct
{
    float kp;
    float ki;
    float kd;

    float pwm;

    float error;
    float last_error;
    float last_last_error;

    uint8_t last_dir;
    uint8_t dir_inited;
} Motor_PID_t;

static Motor_PID_t motor_a_pid = {
    MOTOR_A_KP, MOTOR_A_KI, MOTOR_A_KD,
    0.0f, 0.0f, 0.0f, 0.0f,
    0, 0
};

static Motor_PID_t motor_b_pid = {
    MOTOR_B_KP, MOTOR_B_KI, MOTOR_B_KD,
    0.0f, 0.0f, 0.0f, 0.0f,
    0, 0
};

static void PID_Reset(Motor_PID_t *pid)
{
    pid->pwm = 0.0f;
    pid->error = 0.0f;
    pid->last_error = 0.0f;
    pid->last_last_error = 0.0f;
}

static float PID_Increment(Motor_PID_t *pid, float target_speed, float current_speed)
{
    float delta_pwm;

    pid->error = target_speed - current_speed;

    delta_pwm = pid->kp * (pid->error - pid->last_error)
              + pid->ki * pid->error
              + pid->kd * (pid->error - 2.0f * pid->last_error + pid->last_last_error);

    pid->pwm += delta_pwm;

    if (pid->pwm > PID_MAX_OUT)
    {
        pid->pwm = PID_MAX_OUT;
    }
    else if (pid->pwm < PID_MIN_OUT)
    {
        pid->pwm = PID_MIN_OUT;
    }

    pid->last_last_error = pid->last_error;
    pid->last_error = pid->error;

    return pid->pwm;
}

void Motor_Control_Init(void)
{
    Encoder_Start();

    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);

    HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);

    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 0);
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, 0);

    PID_Reset(&motor_a_pid);
    PID_Reset(&motor_b_pid);

    motor_a_pid.dir_inited = 0;
    motor_b_pid.dir_inited = 0;
}

void Motor_A_Control(float target_speed, uint8_t dir)
{
    float current_speed;
    float pwm;

    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);

    if (target_speed < 0.0f)
    {
        target_speed = -target_speed;
    }

    if (target_speed <= 0.0f)
    {
        Motor_A_Stop();
        return;
    }

    if ((motor_a_pid.dir_inited == 0) || (motor_a_pid.last_dir != dir))
    {
        PID_Reset(&motor_a_pid);
        motor_a_pid.last_dir = dir;
        motor_a_pid.dir_inited = 1;
    }

    current_speed = Encoder_Get_TIM3_Speed();

    if (current_speed < 0.0f)
    {
        current_speed = -current_speed;
    }

    pwm = PID_Increment(&motor_a_pid, target_speed, current_speed);

    if (dir == 1)
    {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_SET);			
    }
    else
    {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_SET);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_RESET);
    }

    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, (uint16_t)pwm);
}

void Motor_B_Control(float target_speed, uint8_t dir)
{
    float current_speed;
    float pwm;

    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);

    if (target_speed < 0.0f)
    {
        target_speed = -target_speed;
    }

    if (target_speed <= 0.0f)
    {
        Motor_B_Stop();
        return;
    }

    if ((motor_b_pid.dir_inited == 0) || (motor_b_pid.last_dir != dir))
    {
        PID_Reset(&motor_b_pid);
        motor_b_pid.last_dir = dir;
        motor_b_pid.dir_inited = 1;
    }

    current_speed = Encoder_Get_TIM4_Speed();

    if (current_speed < 0.0f)
    {
        current_speed = -current_speed;
    }

    pwm = PID_Increment(&motor_b_pid, target_speed, current_speed);

    if (dir == 1)
    {
			  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_SET);
    }
    else
    {
				HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_RESET);
    }

    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, (uint16_t)pwm);
}

void Motor_A_Stop(void)
{
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 0);

    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_SET);

    PID_Reset(&motor_a_pid);
    motor_a_pid.dir_inited = 0;
}

void Motor_B_Stop(void)
{
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, 0);

    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_SET);

    PID_Reset(&motor_b_pid);
    motor_b_pid.dir_inited = 0;
}

void Motor_All_Stop(void)
{
    Motor_A_Stop();
    Motor_B_Stop();
}
