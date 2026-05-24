#include "cps121.h"
#include "i2c.h"
#include <stdio.h>

/*
 * CPS121 大气压强传感器驱动
 * I2C地址: 0x6C (7位), 8位写地址 = 0xD8
 * 测量命令: 寄存器0x30, 值0x0A
 * 数据寄存器: 0x06, 读取3字节
 * 转换公式: pressure = (raw / 64.0) / 1000.0, 单位kPa
 */

#define CPS121_I2C_ADDR         (0x6C << 1)
#define CPS121_REG_MR_CMD       0x30
#define CPS121_VAL_MR_CMD       0x0A
#define CPS121_REG_PRESS_DATA   0x06


HAL_StatusTypeDef CPS121_SendMRCommand(I2C_HandleTypeDef *hi2c)
{
    uint8_t cmd_data[2] = {CPS121_REG_MR_CMD, CPS121_VAL_MR_CMD};
    return HAL_I2C_Master_Transmit(hi2c, CPS121_I2C_ADDR, cmd_data, 2, 100);
}


HAL_StatusTypeDef CPS121_ReadPressure(I2C_HandleTypeDef *hi2c, float *pressure)
{
    uint8_t data_buf[3];
    HAL_StatusTypeDef status;

    status = HAL_I2C_Mem_Read(hi2c,
                              CPS121_I2C_ADDR,
                              CPS121_REG_PRESS_DATA,
                              I2C_MEMADD_SIZE_8BIT,
                              data_buf,
                              3,
                              100);

    if (status != HAL_OK) return status;

    uint32_t raw_press = ((uint32_t)data_buf[0] << 16) |
                         ((uint32_t)data_buf[1] << 8) |
                         ((uint32_t)data_buf[2]);

    *pressure = ((float)raw_press / 64.0f) / 1000.0f;

    return HAL_OK;
}
