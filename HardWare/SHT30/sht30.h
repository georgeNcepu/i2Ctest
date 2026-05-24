#ifndef _SHT30_H_
#define _SHT30_H_
#include "i2c.h"
#include <stdio.h>

/*
 * SHT30-DIS 温湿度传感器驱动
 * I2C地址: 0x44 (7位), ADDR引脚接低电平
 * 测量命令: 0x2C06 = 单次测量, 高重复性
 * 温度公式: T = -45 + 175 * (raw / 65535.0)
 * 湿度公式: RH = 100 * (raw / 65535.0)
 */

#define SHT30_I2C_ADDR       0x44
#define SHT30_CMD_MEASURE    0x2C06

HAL_StatusTypeDef SHT30_SendCmd(I2C_HandleTypeDef *hi2c, uint16_t cmd);
HAL_StatusTypeDef SHT30_ReadData(I2C_HandleTypeDef *hi2c, float *temperature, float *humidity);

#endif
