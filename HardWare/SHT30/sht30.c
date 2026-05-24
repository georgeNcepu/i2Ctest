#include "sht30.h"
#include "i2c.h"
#include <stdio.h>

/*
 * SHT30-DIS 温湿度传感器驱动
 * I2C地址: 0x44 (7位), 8位写地址 = 0x88
 * 测量命令: 0x2C06 (单次高重复性, 禁止时钟拉伸)
 * 读取6字节: 温度高+低+CRC + 湿度高+低+CRC
 * 温度公式: T = -45 + 175 * (raw / 65535.0)
 * 湿度公式: RH = 100 * (raw / 65535.0)
 */

#define SHT30_I2C_ADDR_WR   (SHT30_I2C_ADDR << 1)


HAL_StatusTypeDef SHT30_SendCmd(I2C_HandleTypeDef *hi2c, uint16_t cmd)
{
    uint8_t cmd_buf[2];
    cmd_buf[0] = (uint8_t)(cmd >> 8);
    cmd_buf[1] = (uint8_t)(cmd & 0xFF);
    return HAL_I2C_Master_Transmit(hi2c, SHT30_I2C_ADDR_WR, cmd_buf, 2, 100);
}


HAL_StatusTypeDef SHT30_ReadData(I2C_HandleTypeDef *hi2c, float *temperature, float *humidity)
{
    uint8_t data_buf[6];
    HAL_StatusTypeDef status;
    uint16_t raw_temp, raw_hum;

    status = SHT30_SendCmd(hi2c, SHT30_CMD_MEASURE);
    if (status != HAL_OK) return status;

    HAL_Delay(20);

    status = HAL_I2C_Master_Receive(hi2c, SHT30_I2C_ADDR_WR | 0x01, data_buf, 6, 100);
    if (status != HAL_OK) return status;

    raw_temp = ((uint16_t)data_buf[0] << 8) | data_buf[1];
    raw_hum  = ((uint16_t)data_buf[3] << 8) | data_buf[4];

    *temperature = -45.0f + 175.0f * ((float)raw_temp / 65535.0f);
    *humidity    = 100.0f * ((float)raw_hum / 65535.0f);

    return HAL_OK;
}
