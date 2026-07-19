#include "Wit_Imu_Sensor.h"
#include "wit_c_sdk.h"

#define ACCEL_UPDATE  0x01
#define GYRO_UPDATE   0x02
#define ANGLE_UPDATE  0x04

static UART_HandleTypeDef *g_sensor_uart = NULL;
static uint8_t g_rx_data = 0;
static volatile uint8_t g_data_update = 0;

static void WitSensor_UartSend(uint8_t *p_data, uint32_t uiSize);
static void WitSensor_DataCallback(uint32_t uiReg, uint32_t uiRegNum);
static void WitSensor_AutoScan(void);

void WitSensor_Init(UART_HandleTypeDef *huart)
{
    g_sensor_uart = huart;

    WitInit(WIT_PROTOCOL_NORMAL, 0x50);
    WitSerialWriteRegister(WitSensor_UartSend);
    WitRegisterCallBack(WitSensor_DataCallback);

    HAL_UART_Receive_IT(g_sensor_uart, &g_rx_data, 1);

    WitSensor_AutoScan();
}


uint8_t WitSensor_GetData(float accel[3], float gyro[3], float angle[3])
{
    int i;
    uint8_t update = g_data_update;

    if(update == 0)
    {
        return 0;
    }

    for(i = 0; i < 3; i++)
    {
        accel[i] = sReg[AX + i] / 32768.0f * 16.0f;    // 单位：g
        gyro[i]  = sReg[GX + i] / 32768.0f * 2000.0f;  // 单位：deg/s
        angle[i] = sReg[Roll + i] / 32768.0f * 180.0f; // 单位：deg
    }

    g_data_update = 0;

    return update;
}

static void WitSensor_UartSend(uint8_t *p_data, uint32_t uiSize)
{
    HAL_UART_Transmit(g_sensor_uart, p_data, uiSize, uiSize * 4);
}

static void WitSensor_DataCallback(uint32_t uiReg, uint32_t uiRegNum)
{
    uint32_t i;

    for(i = 0; i < uiRegNum; i++)
    {
        switch(uiReg)
        {
						case AZ:
								g_data_update |= ACCEL_UPDATE;
								break;
            case GZ:
                g_data_update |= GYRO_UPDATE;
                break;

            case Yaw:
                g_data_update |= ANGLE_UPDATE;
                break;

            default:
                break;
        }

        uiReg++;
    }
}

static void WitSensor_AutoScan(void)
{
    const uint32_t baud_list[9] = {
        4800, 9600, 19200, 38400, 57600,
        115200, 230400, 460800, 921600
    };

    int i;
    int retry;

    for(i = 0; i < 9; i++)
    {
        g_sensor_uart->Init.BaudRate = baud_list[i];

        if(HAL_UART_Init(g_sensor_uart) != HAL_OK)
        {
            continue;
        }

        HAL_UART_Receive_IT(g_sensor_uart, &g_rx_data, 1);

        retry = 2;

        do
        {
            g_data_update = 0;

            WitReadReg(GX, 3);
            HAL_Delay(100);

            if(g_data_update != 0)
            {
                return;
            }

            retry--;
        } while(retry);
    }
}



void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        PC_UART_RxCpltCallback(huart);
        return;
    }

    if(g_sensor_uart == NULL)
    {
        return;
    }

    if(huart->Instance == g_sensor_uart->Instance)
    {
        WitSerialDataIn(g_rx_data);
        HAL_UART_Receive_IT(g_sensor_uart, &g_rx_data, 1);
    }
}
