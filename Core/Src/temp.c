#include "temp.h"
#include "stm32f4xx_hal.h"
#include <stdint.h>
#include "main.h"

// ROM Commands
#define SEARCH_ROM      0xF0
#define READ_ROM        0x33
#define MATCH_ROM       0x55
#define SKIP_ROM        0xCC
#define ALARM_SEARCH    0xEC

// Function Commands
#define CONVERT_T       0x44
#define WRITE_SCRATCH   0x4E
#define READ_SCRATCH    0xBE
#define COPY_SCRATCH    0x48
#define RECALL_E2       0xB8
#define READ_SUPPLY     0xB4

extern TIM_HandleTypeDef htim7;

void delayMicroseconds(uint32_t us);

void delayMicroseconds(uint32_t us)
{
    __HAL_TIM_SET_COUNTER(&htim7, 0);     // reset timer
    while (__HAL_TIM_GET_COUNTER(&htim7) < us);
}

uint16_t owReset()
{
    uint16_t result;

    HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_RESET);
    delayMicroseconds(480);

    HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_SET);
    delayMicroseconds(70);

    result = Hal_GPIO_ReadPin(DQ_GPIO_Port, DQ_Pin);

    delayMicroseconds(410);
    return result;
}

uint16_t owWriteBit(uint16_t bit)
{
    if(bit == 0)
    {
        HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_RESET);
        delayMicroseconds(60);

        HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_SET);
        delayMicroseconds(10);
        return 0;
    }
    else if(bit == 1)
    {
        HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_RESET);
        delayMicroseconds(6);

        HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_SET);
        delayMicroseconds(64);
        return 0;
    }
    else 
    {
        return 1;
    }
}

uint16_t owReadBit()
{
    uint16_t result;

    HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_RESET);
    delayMicroseconds(6);

    HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_SET);
    delayMicroseconds(9);

    result = Hal_GPIO_ReadPin(DQ_GPIO_Port, DQ_Pin);
    delayMicroseconds(55);

    return result;
}

void owWriteByte(uint8_t data)
{
    // Send LSB first
    for(uint16_t loop = 0; loop < 8; loop++)
    {
        owWriteBit(data & 0x01);

        // Shift data for next bit
        data >>= 1;
    }
}

uint8_t owReadByte()
{
    uint8_t result;

    for(uint16_t loop = 0; loop < 8; loop++)
    {
        // Shift result for next bit
        result >>= 1;

        // If result is one, set MSB
        if(owReadBit())
        {
            result |= 0x80;
        }
    }

    return result;
}

// Write a one wire data byte and return the sampled result
// owTouchByte(0xFF) is equivalent to owReadByte() and owTouchByte(data) is equivalent to owWriteByte();
uint8_t owTouchByte(uint8_t data)
{
    uint8_t result;

    for(uint16_t loop = 0; loop < 8; loop++)
    {
        // Shift result for next bit
        result >>= 1;

        if(data & 0x01)
        {
            // Writing a '1' and reading a bit are the same physical operation
            if(owReadBit())
            {
                result |= 0x80;
            }
        }
        else
        {
            owWriteBit(0);
        }

        // Shift data for next bit
        data >>= 1;
    }

    return result;
}

// Write a block of one wire data bytes and return the sampled result in the same buffer
void owBlock(uint8_t *buffer, uint16_t length)
{
    for(uint16_t loop = 0; loop < length; loop++)
    {
        data[loop] = owTouchByte(data[loop]);
    }
}
