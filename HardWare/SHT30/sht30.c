#include "sht30.h"
#include "i2c.h"
#include <stdio.h>
#include "gui.h"
#include "lcd.h"
#include "usart.h"

/*
 * SHT30-DIS 温湿度传感器驱动
 * I2C地址: 0x44 (7位), 8位写地址 = 0x88
 * 测量命令: 0x2C06 (单次高重复性)
 *
 * 【读取流程】采用 Transmit + 延时 + Receive 两步法:
 *   第1步: HAL_I2C_Master_Transmit 发送测量命令 0x2C06
 *   第2步: HAL_Delay(20) 等待测量完成
 *   第3步: HAL_I2C_Master_Receive 读取6字节数据
 *
 * 【为什么不用 HAL_I2C_Mem_Read?】
 *   Mem_Read 是为"寄存器读取"设计的, 0x2C06是测量命令而非寄存器地址;
 *   STM32的I2C外设对时钟拉伸支持不完善, 容易超时或总线死锁;
 *   两步法显式延时更可控, 代码意图更清晰。
 *
 * 读取6字节: 温度高+低+CRC + 湿度高+低+CRC
 * 温度公式: T = -45 + 175 * (raw / 65535.0)
 * 湿度公式: RH = 100 * (raw / 65535.0)
 */

#define SHT30_I2C_ADDR_WR   (SHT30_I2C_ADDR << 1)


HAL_StatusTypeDef SHT30_ReadData(I2C_HandleTypeDef *hi2c, float *temperature, float *humidity)
{
    uint8_t cmd_buf[2];
    uint8_t data_buf[6];
    HAL_StatusTypeDef status;
    uint16_t raw_temp, raw_hum;

    /* 第1步: 发送测量命令 0x2C06 */
    cmd_buf[0] = 0x2C;
    cmd_buf[1] = 0x06;
    status = HAL_I2C_Master_Transmit(hi2c, SHT30_I2C_ADDR_WR, cmd_buf, 2, 100);
    if (status != HAL_OK) return status;

    /* 第2步: 等待测量完成, 高重复性约需15ms */
    HAL_Delay(20);

    /* 第3步: 读取6字节数据 */
    status = HAL_I2C_Master_Receive(hi2c, SHT30_I2C_ADDR_WR | 0x01, data_buf, 6, 100);
    if (status != HAL_OK) return status;

    /* 拼接原始值并转换 */
    raw_temp = ((uint16_t)data_buf[0] << 8) | data_buf[1];
    raw_hum  = ((uint16_t)data_buf[3] << 8) | data_buf[4];

    *temperature = -45.0f + 175.0f * ((float)raw_temp / 65535.0f);
    *humidity    = 100.0f * ((float)raw_hum / 65535.0f);

    return HAL_OK;
}


/*
 * 【参考代码】周期测量模式
 *
 * SHT30支持三种测量模式:
 *   单次模式: 每次发命令测量一次, 读一次 (当前使用的模式)
 *   周期模式: 启动后传感器自动按频率持续测量, 主机随时可读取最新数据
 *
 * 周期模式命令 (高重复性):
 *   0x2130 = 1次/秒  (1 mps, measurements per second)
 *   0x2132 = 2次/秒  (2 mps)
 *   0x2134 = 4次/秒  (4 mps)
 *   0x2136 = 10次/秒 (10 mps)
 *
 * 读取数据命令: 0xE000 (Fetch Data)
 * 停止周期模式: 0x3093 (Break Command)
 *
 * 【周期模式 vs 单次模式】
 *   单次模式: 每次读取都要发命令+等20ms+读数据, 流程简单但耗时
 *   周期模式: 启动一次后, 传感器后台持续测量,
 *             读取时只需发0xE000+读数据, 无需等待, 适合高频采集
 *
 * 【使用步骤】
 *   1. 上电后调用 SHT30_Periodic_Start() 启动周期测量
 *   2. 需要数据时调用 SHT30_Periodic_Read() 读取最新结果
 *   3. 不再需要时调用 SHT30_Periodic_Stop() 停止周期测量
 */

/* 周期模式: 启动自动测量 (1次/秒, 高重复性) */
HAL_StatusTypeDef SHT30_Periodic_Start(I2C_HandleTypeDef *hi2c)
{
    uint8_t cmd_buf[2] = {0x21, 0x30};
    return HAL_I2C_Master_Transmit(hi2c, SHT30_I2C_ADDR_WR, cmd_buf, 2, 100);
}

/* 周期模式: 读取最新测量数据 (无需等待, 传感器后台已测好) */
HAL_StatusTypeDef SHT30_Periodic_Read(I2C_HandleTypeDef *hi2c, float *temperature, float *humidity)
{
    uint8_t cmd_buf[2] = {0xE0, 0x00};
    uint8_t data_buf[6];
    HAL_StatusTypeDef status;
    uint16_t raw_temp, raw_hum;

    /* 发送 Fetch Data 命令, 获取最新一次测量结果 */
    status = HAL_I2C_Master_Transmit(hi2c, SHT30_I2C_ADDR_WR, cmd_buf, 2, 100);
    if (status != HAL_OK) return status;

    /* 读取6字节数据 (无需延时, 数据已就绪) */
    status = HAL_I2C_Master_Receive(hi2c, SHT30_I2C_ADDR_WR | 0x01, data_buf, 6, 100);
    if (status != HAL_OK) return status;

    raw_temp = ((uint16_t)data_buf[0] << 8) | data_buf[1];
    raw_hum  = ((uint16_t)data_buf[3] << 8) | data_buf[4];

    *temperature = -45.0f + 175.0f * ((float)raw_temp / 65535.0f);
    *humidity    = 100.0f * ((float)raw_hum / 65535.0f);

    return HAL_OK;
}

/* 周期模式: 停止自动测量 */
HAL_StatusTypeDef SHT30_Periodic_Stop(I2C_HandleTypeDef *hi2c)
{
    uint8_t cmd_buf[2] = {0x30, 0x93};
    return HAL_I2C_Master_Transmit(hi2c, SHT30_I2C_ADDR_WR, cmd_buf, 2, 100);
}


/*
 * 【参考代码】周期模式的使用示例
 *
 * 演示如何在main.c中调用周期模式的三个函数:
 *   SHT30_Periodic_Start()  在初始化时调用一次
 *   SHT30_Periodic_Read()   在主循环中周期性调用, 读取最新数据
 *   SHT30_Periodic_Stop()   不再需要时调用
 *
 * 对比当前使用的单次模式:
 *   单次模式: 每次都要 发命令→等20ms→读数据, 一次读取约需25ms
 *   周期模式: 启动一次后, 读取只需 发0xE000→读数据, 一次读取约需5ms
 *
 * 【main.c中的用法】
 *
 *   // ===== 初始化部分 =====
 *   SHT30_Periodic_Start(&hi2c2);   // 启动周期测量, 只需调用一次
 *
 *   // ===== 主循环部分 =====
 *   while (1) {
 *       if (HAL_GetTick() - tick >= 1000) {
 *           tick = HAL_GetTick();
 *           SHT30_Periodic_Read(&hi2c2, &temp, &hum);  // 直接读取, 无需等待
 *           printf("T:%.1f H:%.1f\r\n", temp, hum);
 *       }
 *   }
 */
void TempHum_Periodic_Handle(void)
{
    static uint32_t tickstart = 0;
    float temp_val, hum_val;

    /* 每1秒读取一次 */
    if ((HAL_GetTick() - tickstart) >= 1000)
    {
        tickstart = HAL_GetTick();

        /*
         * 直接读取最新数据, 无需等待!
         * 因为传感器在后台持续测量, 数据已经准备好了
         */
        if (SHT30_Periodic_Read(&hi2c2, &temp_val, &hum_val) == HAL_OK)
        {
            char str[30];
            sprintf(str, "%.1fC", temp_val);
            LCD_Fill(55, 90, 235, 106, WHITE);
            Show_Str(55, 90, RED, WHITE, (uint8_t*)str, 16, 1);

            sprintf(str, "%.1f%%", hum_val);
            LCD_Fill(55, 110, 235, 126, WHITE);
            Show_Str(55, 110, BLUE, WHITE, (uint8_t*)str, 16, 1);

            printf("Temp: %.1f C, Hum: %.1f %%RH\r\n", temp_val, hum_val);
        }
    }
}


/*
 * 【参考代码】禁止时钟拉伸模式的读取函数
 *
 * 命令 0x2400 = 单次高重复性, 禁止时钟拉伸
 *   0x24前缀 = Clock Stretching Disabled
 *
 * 禁止时钟拉伸时, 传感器测量期间不会拉住SCL,
 * 如果数据未就绪就发起读取, 传感器会返回NACK(不应答)。
 * 所以需要用循环轮询的方式, 反复尝试读取, 直到传感器ACK为止。
 *
 * 两种模式对比:
 *   0x2C 时钟拉伸启用: 传感器拉住SCL等测量完成, 代码简单但依赖硬件支持
 *   0x24 时钟拉伸禁用: 传感器不拉SCL, 主机需轮询等待, 代码稍复杂但更通用
 */
HAL_StatusTypeDef SHT30_ReadData_NoStretch(I2C_HandleTypeDef *hi2c, float *temperature, float *humidity)
{
    uint8_t cmd_buf[2];
    uint8_t data_buf[6];
    HAL_StatusTypeDef status;
    uint16_t raw_temp, raw_hum;
    uint8_t retry = 0;

    /* 第1步: 发送禁止时钟拉伸的测量命令 0x2400 */
    cmd_buf[0] = 0x24;
    cmd_buf[1] = 0x00;
    status = HAL_I2C_Master_Transmit(hi2c, SHT30_I2C_ADDR_WR, cmd_buf, 2, 100);
    if (status != HAL_OK) return status;

    /*
     * 第2步: 轮询等待测量完成
     * 禁止时钟拉伸时, 传感器测量未完成会返回NACK,
     * 所以需要反复尝试读取, 直到传感器ACK为止。
     * 高重复性测量约需15ms, 最多重试20次(约20ms)。
     */
    do {
        HAL_Delay(1);
        status = HAL_I2C_Master_Receive(hi2c, SHT30_I2C_ADDR_WR | 0x01, data_buf, 6, 100);
        retry++;
    } while (status != HAL_OK && retry < 20);

    if (status != HAL_OK) return status;

    /* 第3步: 拼接原始值并转换 */
    raw_temp = ((uint16_t)data_buf[0] << 8) | data_buf[1];
    raw_hum  = ((uint16_t)data_buf[3] << 8) | data_buf[4];

    *temperature = -45.0f + 175.0f * ((float)raw_temp / 65535.0f);
    *humidity    = 100.0f * ((float)raw_hum / 65535.0f);

    return HAL_OK;
}
