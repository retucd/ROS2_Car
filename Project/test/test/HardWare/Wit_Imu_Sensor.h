#ifndef __WIT_SENSOR_H
#define __WIT_SENSOR_H

#include "main.h"

void WitSensor_Init(UART_HandleTypeDef *huart);
uint8_t WitSensor_GetData(float accel[3], float gyro[3], float angle[3]);

#endif
