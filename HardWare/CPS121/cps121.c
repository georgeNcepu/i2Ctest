#include "cps121.h"
#include "i2c.h"
#include <stdio.h>

/*
 * CPS121 大气压强传感器驱动
 * I2C地址: 0x6C (7位), 8位写地址 = 0xD8
 *
 * 测量命令: 寄存器0x30, 值0x0A
 * 数据寄存器: 0x06, 连续读取6字节
 *   前3字节 = 气压原始值
 *   后3字节 = 温度原始值
 *
 * 转换公式:
 *   pressure    = (raw / 64.0) / 1000.0, 单位kPa
 *   temperature = (raw / 64.0) / 100.0,  单位°C
 *
 * 【一次读取气压+温度】
 *   气压寄存器0x06和温度寄存器0x07地址连续,
 *   所以从0x06一次读6字节, 前3字节是气压, 后3字节是温度,
 *   只需一次I2C通信就能同时获取两个数据!
 */

#define CPS121_I2C_ADDR         (0x6C << 1)
#define CPS121_REG_MR_CMD       0x30
#define CPS121_VAL_MR_CMD       0x0A
#define CPS121_REG_DATA_START   0x06


HAL_StatusTypeDef CPS121_SendMRCommand(I2C_HandleTypeDef *hi2c)
{
    uint8_t cmd_data[2] = {CPS121_REG_MR_CMD, CPS121_VAL_MR_CMD};
    return HAL_I2C_Master_Transmit(hi2c, CPS121_I2C_ADDR, cmd_data, 2, 100);
}


/*
 * CPS121_ReadData: 一次读取气压和温度
 *
 * 从寄存器0x06连续读取6字节:
 *   data_buf[0~2]: 气压原始值 (3字节, 24位)
 *   data_buf[3~5]: 温度原始值 (3字节, 24位)
 *
 * 【为什么能一次读取?】
 *   I2C寄存器地址是连续递增的:
 *   0x06=气压高字节, 0x07=气压中字节, 0x08=气压低字节
 *   0x09=温度高字节, 0x0A=温度中字节, 0x0B=温度低字节
 *   所以从0x06读6字节就能拿到气压和温度的全部数据
 */
HAL_StatusTypeDef CPS121_ReadData(I2C_HandleTypeDef *hi2c, float *pressure, float *temperature)
{
    uint8_t data_buf[6];
    HAL_StatusTypeDef status;

    /* 从寄存器0x06连续读取6字节: 前3字节气压 + 后3字节温度 */
    status = HAL_I2C_Mem_Read(hi2c,
                              CPS121_I2C_ADDR,
                              CPS121_REG_DATA_START,
                              I2C_MEMADD_SIZE_8BIT,
                              data_buf,
                              6,
                              100);

    if (status != HAL_OK) return status;

    /* 前3字节: 气压原始值 */
    uint32_t raw_press = ((uint32_t)data_buf[0] << 16) |
                         ((uint32_t)data_buf[1] << 8) |
                         ((uint32_t)data_buf[2]);

    /* 后3字节: 温度原始值 */
    uint32_t raw_temp = ((uint32_t)data_buf[3] << 16) |
                        ((uint32_t)data_buf[4] << 8) |
                        ((uint32_t)data_buf[5]);

    /* 按公式转换 */
    *pressure    = ((float)raw_press / 64.0f) / 1000.0f;
    *temperature = ((float)raw_temp  / 64.0f) / 100.0f;

    return HAL_OK;
}
