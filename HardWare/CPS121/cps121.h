#ifndef _CPS121_H_
#define _CPS121_H_
#include "i2c.h"
#include <stdio.h>

/*
 * CPS121 大气压强传感器驱动
 * I2C地址: 0x6C (7位)
 * 测量命令: 寄存器0x30, 值0x0A
 * 数据寄存器: 0x06, 读取3字节
 * 转换公式: pressure = (raw / 64.0) / 1000.0 (单位: kPa)
 */

HAL_StatusTypeDef CPS121_SendMRCommand(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef CPS121_ReadPressure(I2C_HandleTypeDef *hi2c, float *pressure);

#endif
