#include "bh1750.h"
#include "i2c.h"
#include <stdio.h>

/*
 * BH1750 光强传感器驱动
 * I2C地址: 0x23 (7位), 8位写地址 = 0x46
 * 连续H分辨率模式: 命令0x10, 分辨率1lx, 测量时间约120ms
 * 读取2字节: 高字节+低字节
 * 光强公式: lux = (high<<8 | low) / 1.2
 *
 * 硬件连接:
 *   SCL -> PB13 (I2C2_SCL)
 *   SDA -> PB14 (I2C2_SDA)
 *   DVI -> PD12 (必须拉高, 传感器才能工作!)
 *   ADDR-> GND   (地址选择, 接低=0x23)
 */

#define BH1750_I2C_ADDR_WR   (BH1750_I2C_ADDR << 1)


/*
 * BH1750_Init: 初始化BH1750光强传感器
 * 第1步: 将PD12(DVI)拉高, 使能传感器
 * 第2步: 发送0x10命令, 设置连续H分辨率模式
 */
HAL_StatusTypeDef BH1750_Init(I2C_HandleTypeDef *hi2c)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    uint8_t cmd = BH1750_CMD_CONT_H;

    /* 第1步: 初始化PD12(DVI引脚)并拉高 */
    __HAL_RCC_GPIOD_CLK_ENABLE();
    GPIO_InitStruct.Pin   = GPIO_PIN_12;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_SET);

    /* DVI拉高后等待传感器上电稳定 */
    HAL_Delay(10);

    /* 第2步: 发送连续H分辨率模式命令 */
    return HAL_I2C_Master_Transmit(hi2c, BH1750_I2C_ADDR_WR, &cmd, 1, 100);
}


HAL_StatusTypeDef BH1750_ReadData(I2C_HandleTypeDef *hi2c, float *lux)
{
    uint8_t data_buf[2];
    HAL_StatusTypeDef status;
    uint16_t raw_lux;

    status = HAL_I2C_Master_Receive(hi2c, BH1750_I2C_ADDR_WR | 0x01, data_buf, 2, 100);
    if (status != HAL_OK) return status;

    raw_lux = ((uint16_t)data_buf[0] << 8) | data_buf[1];
    *lux = (float)raw_lux / 1.2f;

    return HAL_OK;
}
