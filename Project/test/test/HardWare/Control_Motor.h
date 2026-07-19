#ifndef __CONTROL_MOTOR_H
#define __CONTROL_MOTOR_H

#include "main.h"
#include "tim.h"
#include "gpio.h"
#include "Test_Speed.h"
#include <stdint.h>

void Motor_Control_Init(void);

void Motor_A_Control(float target_speed, uint8_t dir);
void Motor_B_Control(float target_speed, uint8_t dir);

void Motor_A_Stop(void);
void Motor_B_Stop(void);
void Motor_All_Stop(void);

#endif
