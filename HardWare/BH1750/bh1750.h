#ifndef _BH1750_H_
#define _BH1750_H_
#include "i2c.h"
#include <stdio.h>

/*
 * BH1750 光强传感器驱动
 * I2C地址: 0x23 (7位, ADDR引脚接低电平)
 * 连续H分辨率模式命令: 0x10 (分辨率1lx)
 * 读取2字节: 高字节+低字节
 * 光强公式: lux = (high<<8 | low) / 1.2
 *
 * 重要: BH1750的DVI引脚接在MCU的PD12上,
 *        必须将PD12拉高传感器才能正常工作!
 */

#define BH1750_I2C_ADDR       0x23
#define BH1750_CMD_CONT_H     0x10

HAL_StatusTypeDef BH1750_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef BH1750_ReadData(I2C_HandleTypeDef *hi2c, float *lux);

#endif
