# STM32 I2C多传感器驱动代码参考

## 一、传感器总览

| 传感器 | 型号 | I2C地址 | 测量内容 | 通信方式 |
|--------|------|---------|----------|----------|
| 大气压强 | CPS121 | 0x6C | 气压(kPa) + 芯片温度(°C) | Mem_Read |
| 温湿度 | SHT30-DIS | 0x44 | 温度(°C) + 湿度(%RH) | Transmit+延时+Receive |
| 二氧化碳/TVOC | SGP30 | 0x58 | CO2(ppm) + TVOC(ppb) | Transmit+延时+Receive |
| 光强 | BH1750 | 0x23 | 光照强度(lx) | Master_Receive |

**硬件连接**: 所有传感器共用I2C2总线 (PB13=SCL, PB14=SDA)，BH1750的DVI引脚接PD12。

---

## 二、CPS121 大气压强传感器

### cps121.h

```c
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
```

### cps121.c

```c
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
```

---

## 三、SHT30 温湿度传感器

### sht30.h

```c
#ifndef _SHT30_H_
#define _SHT30_H_
#include "i2c.h"
#include <stdio.h>

/*
 * SHT30-DIS 温湿度传感器驱动
 * I2C地址: 0x44 (7位), ADDR引脚接低电平
 * 测量命令: 0x2C06 = 单次高重复性
 * 温度公式: T = -45 + 175 * (raw / 65535.0)
 * 湿度公式: RH = 100 * (raw / 65535.0)
 */

#define SHT30_I2C_ADDR       0x44
#define SHT30_CMD_MEASURE    0x2C06

HAL_StatusTypeDef SHT30_ReadData(I2C_HandleTypeDef *hi2c, float *temperature, float *humidity);

#endif
```

### sht30.c

```c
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
```

---

## 四、SGP30 二氧化碳/TVOC传感器

### sgp30.h

```c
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
```

### sgp30.c

```c
#include "sgp30.h"
#include "i2c.h"
#include <stdio.h>

/*
 * SGP30 二氧化碳/TVOC传感器驱动
 * I2C地址: 0x58 (7位), 8位写地址 = 0xB0
 * 初始化命令: 0x2003 (iaq_init)
 * 测量命令: 0x2008 (measure_iaq)
 * 读取6字节: CO2高+低+CRC + TVOC高+低+CRC
 * 上电后约15秒初始化, 期间CO2=400ppm, TVOC=0ppb
 */

#define SGP30_I2C_ADDR_WR   (SGP30_I2C_ADDR << 1)


/*
 * SGP30_SendCmd: 向SGP30发送16位命令
 *
 * SGP30的命令都是16位的, I2C协议要求大端序(高字节先发),
 * 所以需要将16位命令拆成高8位和低8位依次发送。
 */
static HAL_StatusTypeDef SGP30_SendCmd(I2C_HandleTypeDef *hi2c, uint16_t cmd)
{
    uint8_t cmd_buf[2];
    cmd_buf[0] = (uint8_t)(cmd >> 8);   /* 命令高8位, 先发 */
    cmd_buf[1] = (uint8_t)(cmd & 0xFF); /* 命令低8位, 后发 */
    return HAL_I2C_Master_Transmit(hi2c, SGP30_I2C_ADDR_WR, cmd_buf, 2, 100);
}


HAL_StatusTypeDef SGP30_Init(I2C_HandleTypeDef *hi2c)
{
    return SGP30_SendCmd(hi2c, SGP30_CMD_INIT);
}


HAL_StatusTypeDef SGP30_ReadData(I2C_HandleTypeDef *hi2c, uint16_t *co2, uint16_t *tvoc)
{
    uint8_t data_buf[6];
    HAL_StatusTypeDef status;

    /* 发送测量命令 0x2008 */
    status = SGP30_SendCmd(hi2c, SGP30_CMD_MEASURE);
    if (status != HAL_OK) return status;

    /* 等待测量完成, 数据手册最大测量时间12ms, 留余量延时15ms */
    HAL_Delay(15);

    /* 读取6字节数据:
     * data_buf[0]: CO2高8位
     * data_buf[1]: CO2低8位
     * data_buf[2]: CO2的CRC校验
     * data_buf[3]: TVOC高8位
     * data_buf[4]: TVOC低8位
     * data_buf[5]: TVOC的CRC校验
     */
    status = HAL_I2C_Master_Receive(hi2c, SGP30_I2C_ADDR_WR | 0x01, data_buf, 6, 100);
    if (status != HAL_OK) return status;

    *co2  = ((uint16_t)data_buf[0] << 8) | data_buf[1];
    *tvoc = ((uint16_t)data_buf[3] << 8) | data_buf[4];

    return HAL_OK;
}
```

---

## 五、BH1750 光强传感器

### bh1750.h

```c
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
 *        必须先拉低复位再拉高, 传感器才能正常工作!
 */

#define BH1750_I2C_ADDR       0x23
#define BH1750_CMD_CONT_H     0x10

HAL_StatusTypeDef BH1750_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef BH1750_ReadData(I2C_HandleTypeDef *hi2c, float *lux);

#endif
```

### bh1750.c

```c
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
 *   DVI -> PD12 (复位控制引脚)
 *   ADDR-> GND   (地址选择, 接低=0x23)
 *
 * 【DVI引脚说明】
 *   DVI是BH1750的复位/使能引脚, 上电后需要:
 *   1. DVI拉低 >= 1us, 产生异步复位信号
 *   2. DVI拉高, 传感器进入正常工作状态
 *   如果DVI一直为低, 传感器处于复位状态, 不会响应I2C通信
 */

#define BH1750_I2C_ADDR_WR   (BH1750_I2C_ADDR << 1)


/*
 * BH1750_Init: 初始化BH1750光强传感器
 *
 * 第1步: PD12(DVI)先拉低, 产生异步复位脉冲(>=1us)
 * 第2步: PD12(DVI)拉高, 传感器进入正常工作状态
 * 第3步: 等待传感器稳定
 * 第4步: 发送0x10命令, 设置连续H分辨率模式
 */
HAL_StatusTypeDef BH1750_Init(I2C_HandleTypeDef *hi2c)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    uint8_t cmd = BH1750_CMD_CONT_H;

    /* 初始化PD12(DVI引脚)为推挽输出 */
    __HAL_RCC_GPIOD_CLK_ENABLE();
    GPIO_InitStruct.Pin   = GPIO_PIN_12;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    /* 第1步: DVI拉低, 产生异步复位脉冲(>=1us) */
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_RESET);
    HAL_Delay(1);

    /* 第2步: DVI拉高, 传感器进入正常工作状态 */
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12, GPIO_PIN_SET);

    /* 第3步: 等待传感器上电稳定 */
    HAL_Delay(10);

    /* 第4步: 发送连续H分辨率模式命令 */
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
```

---

## 六、main.c (用户代码部分)

以下仅展示 `USER CODE BEGIN` 和 `USER CODE END` 之间的代码，其余为CubeMX自动生成。

### Includes

```c
#include "lcd.h"
#include "gui.h"
#include "cps121.h"
#include "sht30.h"
#include "sgp30.h"
#include "bh1750.h"
```

### 变量

```c
static uint32_t sensor_tick = 0;
```

### 初始化 (USER CODE BEGIN 2)

```c
LCD_Init();

/* 在LCD上显示各传感器的标签(只显示一次,不会闪烁) */
Show_Str(10, 50, BLACK, WHITE, (uint8_t*)"压强:", 16, 1);
Show_Str(10, 70, BLACK, WHITE, (uint8_t*)"芯片温:", 16, 1);
Show_Str(10, 90, BLACK, WHITE, (uint8_t*)"温度:", 16, 1);
Show_Str(10, 110, BLACK, WHITE, (uint8_t*)"湿度:", 16, 1);
Show_Str(10, 130, BLACK, WHITE, (uint8_t*)"CO2:", 16, 1);
Show_Str(10, 150, BLACK, WHITE, (uint8_t*)"TVOC:", 16, 1);
Show_Str(10, 170, BLACK, WHITE, (uint8_t*)"光强:", 16, 1);

/* SGP30初始化: 上电后约15秒数据才有效 */
SGP30_Init(&hi2c2);
printf("SGP30 init done\r\n");

/* BH1750初始化: 设置DVI(PD12)高电平 + 连续H分辨率模式 */
BH1750_Init(&hi2c2);
printf("BH1750 init done\r\n");
```

### 主循环 (USER CODE BEGIN WHILE)

```c
while (1)
{
    /*
     * 传感器数据采集与显示流程(每1秒执行一次):
     *
     * 第1步: 读取所有传感器数据(约45ms)
     *        此时屏幕仍显示上一次的数据, 不会闪烁
     *
     * 第2步+第3步: 逐行清屏+立即显示, 避免刷屏
     */
    if ((HAL_GetTick() - sensor_tick) >= 1000)
    {
        sensor_tick = HAL_GetTick();

        /* === 第1步: 读取所有传感器数据 === */
        float pressure = 0, cps_temp = 0, temp = 0, hum = 0, lux = 0;
        uint16_t co2 = 0, tvoc = 0;

        /* 读取大气压强+CPS121内部温度(发送命令+延时10ms+一次读取6字节) */
        CPS121_SendMRCommand(&hi2c2);
        HAL_Delay(10);
        CPS121_ReadData(&hi2c2, &pressure, &cps_temp);

        /* 读取温湿度(发送命令+延时20ms+读取) */
        SHT30_ReadData(&hi2c2, &temp, &hum);

        /* 读取CO2和TVOC(发送命令+延时15ms+读取) */
        SGP30_ReadData(&hi2c2, &co2, &tvoc);

        /* 读取光照强度(直接读取, 无需延时) */
        BH1750_ReadData(&hi2c2, &lux);

        /* === 第2步+第3步: 逐行清屏+立即显示, 避免刷屏 === */
        char str[30];

        sprintf(str, "%.2fkPa", pressure);
        LCD_Fill(75, 50, 235, 66, WHITE);
        Show_Str(75, 50, RED, WHITE, (uint8_t*)str, 16, 1);

        sprintf(str, "%.1fC", cps_temp);
        LCD_Fill(75, 70, 235, 86, WHITE);
        Show_Str(75, 70, MAGENTA, WHITE, (uint8_t*)str, 16, 1);

        sprintf(str, "%.1fC", temp);
        LCD_Fill(55, 90, 235, 106, WHITE);
        Show_Str(55, 90, RED, WHITE, (uint8_t*)str, 16, 1);

        sprintf(str, "%.1f%%", hum);
        LCD_Fill(55, 110, 235, 126, WHITE);
        Show_Str(55, 110, BLUE, WHITE, (uint8_t*)str, 16, 1);

        sprintf(str, "%dppm", co2);
        LCD_Fill(55, 130, 235, 146, WHITE);
        Show_Str(55, 130, RED, WHITE, (uint8_t*)str, 16, 1);

        sprintf(str, "%dppb", tvoc);
        LCD_Fill(55, 150, 235, 166, WHITE);
        Show_Str(55, 150, BLUE, WHITE, (uint8_t*)str, 16, 1);

        sprintf(str, "%.1flx", lux);
        LCD_Fill(55, 170, 235, 186, WHITE);
        Show_Str(55, 170, RED, WHITE, (uint8_t*)str, 16, 1);

        /* 串口打印所有数据 */
        printf("P:%.2fkPa CT:%.1fC T:%.1fC H:%.1f%% CO2:%d TVOC:%d L:%.1flx\r\n",
                pressure, cps_temp, temp, hum, co2, tvoc, lux);
    }
}
```

---

## 七、I2C通信方式对比

| 传感器 | HAL函数 | 原因 |
|--------|---------|------|
| CPS121 | `HAL_I2C_Mem_Read` | 寄存器读取, 数据立即可用, 一次读取6字节 |
| SHT30 | `Transmit` + 延时 + `Receive` | 发命令后需等20ms测量完成, 0x2C06是命令不是寄存器地址 |
| SGP30 | `Transmit` + 延时 + `Receive` | 发命令后需等15ms测量完成, 0x2008是命令不是寄存器地址 |
| BH1750 | `Master_Receive` | 连续模式, 传感器后台持续测量, 直接读即可 |

## 八、LCD显示布局

```
Y=50:  压强:    xxx.xxkPa     (标签x=10, 数值x=75, 红色)
Y=70:  芯片温:  xx.xC         (标签x=10, 数值x=75, 紫色)
Y=90:  温度:    xx.xC         (标签x=10, 数值x=55, 红色)
Y=110: 湿度:    xx.x%         (标签x=10, 数值x=55, 蓝色)
Y=130: CO2:     xxxppm        (标签x=10, 数值x=55, 红色)
Y=150: TVOC:    xxxppb        (标签x=10, 数值x=55, 蓝色)
Y=170: 光强:    xxxx.xlx      (标签x=10, 数值x=55, 红色)
```

## 九、延时依据

| 传感器 | 命令 | 数据手册最大测量时间 | 代码中延时 |
|--------|------|---------------------|-----------|
| CPS121 | 0x300A | ~10ms | 10ms |
| SHT30 | 0x2C06 | 15ms (高重复性) | 20ms |
| SGP30 | 0x2008 | 12ms | 15ms |
| BH1750 | 0x10 | 120ms (连续模式自动) | 无需手动延时 |
