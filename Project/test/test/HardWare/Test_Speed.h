#ifndef __TEST_SPEED_H
#define __TEST_SPEED_H

#include "main.h"
#include "tim.h"
#include <stdint.h>

extern volatile uint8_t send_data_flag;

void Encoder_Start(void);

int32_t Encoder_Get_TIM3(void);
int32_t Encoder_Get_TIM4(void);

float Encoder_Get_TIM3_Distance(void);
float Encoder_Get_TIM4_Distance(void);

float Encoder_Get_TIM3_Speed(void);
float Encoder_Get_TIM4_Speed(void);

void Encoder_Reset_TIM3(void);
void Encoder_Reset_TIM4(void);
void Encoder_Reset_All(void);

void RemoveGravity(float accel[3], float angle[3], float linear_accel[3]);

#endif

