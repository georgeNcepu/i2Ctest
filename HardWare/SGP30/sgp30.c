#include "sgp30.h"
#include "i2c.h"
#include <stdio.h>

/*
 * SGP30 二氧化碳/TVOC传感器驱动
 * I2C地址: 0x58 (7位), 8位写地址 = 0xB0
 * 初始化命令: 0x2003 (iaq_init)
 * 测量命令: 0x2008 (measure_iaq)
 * 读取6字节: CO2高+低+CRC + TVOC高+低+CRC
 * 上电后约15秒初始化, 期间CO2=400ppm, TVOC=0ppb
 */

#define SGP30_I2C_ADDR_WR   (SGP30_I2C_ADDR << 1)


static HAL_StatusTypeDef SGP30_SendCmd(I2C_HandleTypeDef *hi2c, uint16_t cmd)
{
    uint8_t cmd_buf[2];
    cmd_buf[0] = (uint8_t)(cmd >> 8);
    cmd_buf[1] = (uint8_t)(cmd & 0xFF);
    return HAL_I2C_Master_Transmit(hi2c, SGP30_I2C_ADDR_WR, cmd_buf, 2, 100);
}


HAL_StatusTypeDef SGP30_Init(I2C_HandleTypeDef *hi2c)
{
    return SGP30_SendCmd(hi2c, SGP30_CMD_INIT);
}


HAL_StatusTypeDef SGP30_ReadData(I2C_HandleTypeDef *hi2c, uint16_t *co2, uint16_t *tvoc)
{
    uint8_t data_buf[6];
    HAL_StatusTypeDef status;

    status = SGP30_SendCmd(hi2c, SGP30_CMD_MEASURE);
    if (status != HAL_OK) return status;

    HAL_Delay(15);

    status = HAL_I2C_Master_Receive(hi2c, SGP30_I2C_ADDR_WR | 0x01, data_buf, 6, 100);
    if (status != HAL_OK) return status;

    *co2  = ((uint16_t)data_buf[0] << 8) | data_buf[1];
    *tvoc = ((uint16_t)data_buf[3] << 8) | data_buf[4];

    return HAL_OK;
}
