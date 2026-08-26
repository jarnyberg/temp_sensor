#include "temp.h"
#include "stm32f4xx_hal.h"
#include <stdint.h>
#include "main.h"

#define FALSE   0
#define TRUE    1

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

/* ==================================================================== */
/* =================== LOCAL FUNCTION DECLARATIONS ==================== */
/* ==================================================================== */

void delayMicroseconds(uint32_t us);
int OWTouchReset(void);
void OWWriteBit(uint8_t bit);
uint8_t OWReadBit(void);
void OWWriteByte(uint8_t data);
uint8_t OWReadByte(void);

// method declarations
int OWFirst();
int OWNext();
// int OWVerify();
// void OWTargetSetup(unsigned char family_code);
// void OWFamilySkipSetup();
int OWSearch();
// unsigned char docrc8(unsigned char value);
// global search state
unsigned char ROM_NO[8];
int LastDiscrepancy;
int LastFamilyDiscrepancy;
int LastDeviceFlag;
unsigned char crc8;

/* ==================================================================== */
/* =================== LOCAL FUNCTION DEFINITIONS ===================== */
/* ==================================================================== */

void delayMicroseconds(uint32_t us)
{
    __HAL_TIM_SET_COUNTER(&htim7, 0);     // reset timer
    while (__HAL_TIM_GET_COUNTER(&htim7) < us);
}

int OWTouchReset(void)
{
    int result;

    HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_RESET);
    delayMicroseconds(480);
    HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_SET);
    delayMicroseconds(70);

    // Sample for presence pulse
    result = HAL_GPIO_ReadPin(DQ_GPIO_Port, DQ_Pin) & 0x01;

    // Complete the reset sequence recovery
    delayMicroseconds(410);
    return result;
}

// Send a one wire write bit
void OWWriteBit(uint8_t bit)
{
    if(bit == 1)
    {
        // Write '1' bit
        HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_RESET);
        delayMicroseconds(6);
        HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_SET);
        delayMicroseconds(64);
    }
    else if(bit == 0)
    {
        // Write '0' bit
        HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_RESET);
        delayMicroseconds(60);
        HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_SET);
        delayMicroseconds(10);
    }
}

// Read a bit from the one wire bus and return it
uint8_t OWReadBit(void)
{
    HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_RESET);
    delayMicroseconds(6);
    HAL_GPIO_WritePin(DQ_GPIO_Port, DQ_Pin, GPIO_PIN_SET);
    delayMicroseconds(9);

    uint8_t result = HAL_GPIO_ReadPin(DQ_GPIO_Port, DQ_Pin);

    delayMicroseconds(55);
    return result;
}

void OWWriteByte(uint8_t data)
{
    // Loop to write each bit in the byte, LSB first
    for(uint8_t loop = 0; loop < 8; loop++)
    {
        OWWriteBit(data & 0x01);
        // shift the data byte for the next bit
        data >>= 1;
    }
}

uint8_t OWReadByte(void)
{
    uint8_t result = 0;

    for(uint8_t loop = 0; loop < 8; loop++)
    {
        // shift the result to get it ready for the next bit
        result >>= 1;
        // if result is 1, set MSB
        if(OWReadBit())
        {
            result |= 0x80;
        }
    }

    return result;
}

//--------------------------------------------------------------------------
// Find the 'first' devices on the 1-Wire bus
// Return TRUE : device found, ROM number in ROM_NO buffer
// FALSE : no device present
//
int OWFirst()
{
 // reset the search state
 LastDiscrepancy = 0;
 LastDeviceFlag = FALSE;
 LastFamilyDiscrepancy = 0;
 return OWSearch();
}

//--------------------------------------------------------------------------
// Find the 'next' devices on the 1-Wire bus
// Return TRUE : device found, ROM number in ROM_NO buffer
// FALSE : device not found, end of search
//
int OWNext()
{
 // leave the search state alone
 return OWSearch();
}

//--------------------------------------------------------------------------
// Perform the 1-Wire Search Algorithm on the 1-Wire bus using the existing
// search state.
// Return TRUE : device found, ROM number in ROM_NO buffer
// FALSE : device not found, end of search
//
int OWSearch()
{
    int id_bit_number;
    int last_zero, rom_byte_number, search_result;
    int id_bit, cmp_id_bit;
    unsigned char rom_byte_mask, search_direction;
    // initialize for search
    id_bit_number = 1;
    last_zero = 0;
    rom_byte_number = 0;
    rom_byte_mask = 1;
    search_result = 0;
    crc8 = 0;
    // if the last call was not the last one
    if (!LastDeviceFlag)
    {
        // 1-Wire reset
        if (!OWTouchReset())
        {
            // reset the search
            LastDiscrepancy = 0;
            LastDeviceFlag = FALSE;
            LastFamilyDiscrepancy = 0;
            return FALSE;
        }
        // issue the search command
        OWWriteByte(0xF0);
        // loop to do the search
        do
        {
            // read a bit and its complement
            id_bit = OWReadBit();
            cmp_id_bit = OWReadBit();
            // check for no devices on 1-wire
            if ((id_bit == 1) && (cmp_id_bit == 1))
            break;
            else
            {
                // all devices coupled have 0 or 1
                if (id_bit != cmp_id_bit)
                    search_direction = id_bit; // bit write value for search
                else
                {
                    // if this discrepancy if before the Last Discrepancy
                    // on a previous next then pick the same as last time
                    if (id_bit_number < LastDiscrepancy)
                        search_direction = ((ROM_NO[rom_byte_number] & rom_byte_mask) > 0);
                    else
                        // if equal to last pick 1, if not then pick 0
                        search_direction = (id_bit_number == LastDiscrepancy);
                    // if 0 was picked then record its position in LastZero
                    if (search_direction == 0)
                    {
                        last_zero = id_bit_number;
                        // check for Last discrepancy in family
                        if (last_zero < 9)
                            LastFamilyDiscrepancy = last_zero;
                    }
                }
                // set or clear the bit in the ROM byte rom_byte_number
                // with mask rom_byte_mask
                if (search_direction == 1)
                    ROM_NO[rom_byte_number] |= rom_byte_mask;
                else
                    ROM_NO[rom_byte_number] &= ~rom_byte_mask;
                // serial number search direction write bit
                OWWriteBit(search_direction);
                // increment the byte counter id_bit_number
                // and shift the mask rom_byte_mask
                id_bit_number++;
                rom_byte_mask <<= 1;
                // if the mask is 0 then go to new SerialNum byte rom_byte_number and reset mask
                if (rom_byte_mask == 0)
                {
                    // docrc8(ROM_NO[rom_byte_number]); // accumulate the CRC
                    rom_byte_number++;
                    rom_byte_mask = 1;
                }
            }
        }
        while(rom_byte_number < 8); // loop until through all ROM bytes 0-7
        // if the search was successful then
        if (!((id_bit_number < 65) || (crc8 != 0)))
        {
            // search successful so set LastDiscrepancy,LastDeviceFlag,search_result
            LastDiscrepancy = last_zero;
            // check for last device
            if (LastDiscrepancy == 0)
                LastDeviceFlag = TRUE;
            // check for last family group
            if (LastFamilyDiscrepancy == LastDiscrepancy)
                LastFamilyDiscrepancy = 0;

            search_result = TRUE;
        }
    }
    // if no device found then reset counters so next 'search' will be like a first
    if (!search_result || !ROM_NO[0])
    {
        LastDiscrepancy = 0;
        LastDeviceFlag = FALSE;
        LastFamilyDiscrepancy = 0;
        search_result = FALSE;
    }
    return search_result;
}

void initTemp()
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
