#ifndef _CPS121_H_
#define _CPS121_H_
#include "i2c.h"
#include <stdio.h>

/*
 * CPS121 大气压强传感器驱动
 * I2C地址: 0x6C (7位)
 * 测量命令: 寄存器0x30, 值0x0A
 * 数据寄存器: 0x06, 连续读6字节(气压3字节+温度3字节)
 * 气压公式: (raw/64)/1000 kPa
 * 温度公式: (raw/64)/100 °C
 */

HAL_StatusTypeDef CPS121_SendMRCommand(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef CPS121_ReadData(I2C_HandleTypeDef *hi2c, float *pressure, float *temperature);

#endif
