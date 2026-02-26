#include "temp.h"
#include "stm32f4xx_hal.h"
#include <stdint.h>
#include "main.h"

extern TIM_HandleTypeDef htim7;

void delayMicroseconds(uint32_t us);

void delayMicroseconds(uint32_t us)
{
    __HAL_TIM_SET_COUNTER(&htim7, 0);     // reset timer
    while (__HAL_TIM_GET_COUNTER(&htim7) < us);
}

void initTemp()
{
    delayMicroseconds(500);

    HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_RESET);

    delayMicroseconds(500);

    HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_SET);

    delayMicroseconds(65000);
}
