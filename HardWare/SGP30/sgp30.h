#ifndef _SGP30_H_
#define _SGP30_H_
#include "i2c.h"
#include <stdio.h>

/*
 * SGP30 二氧化碳/TVOC传感器驱动
 * I2C地址: 0x58 (7位)
 * 初始化命令: 0x2003 (iaq_init)
 * 测量命令: 0x2008 (measure_iaq)
 * CO2范围: 400~60000 ppm
 * TVOC范围: 0~60000 ppb
 * 注意: 上电后约15秒初始化, 期间CO2=400, TVOC=0
 */

#define SGP30_I2C_ADDR       0x58
#define SGP30_CMD_INIT       0x2003
#define SGP30_CMD_MEASURE    0x2008

HAL_StatusTypeDef SGP30_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef SGP30_ReadData(I2C_HandleTypeDef *hi2c, uint16_t *co2, uint16_t *tvoc);

#endif
