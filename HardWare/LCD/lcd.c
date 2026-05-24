/*==============================================================================
 * 文件名  : lcd.c
 * 描述    : TFT LCD (ILI9341, 240x320) 底层驱动 —— CubeMX HAL 移植版本
 * 原版本  : 供应商 V0.0.2（依赖 spi_api / gpio_api 非标准库）
 * 移植版  : 改为 STM32 HAL 标准接口，适配 CubeMX 生成的工程
 *
 * 移植改动说明：
 *   1. 删除 #include "spi_api.h" 和 #include "gpio_api.h"
 *   2. SPI 发送：spi_ReadWriteByte() → HAL_SPI_Transmit(&hspi1, ...)
 *   3. GPIO 引脚操作：通过 lcd.h 中定义的 HAL_GPIO_WritePin 宏实现
 *   4. LCD_Init() 中删除 SPI_GPIO_Init() 和 LCD_GPIO_init()（CubeMX已初始化）
 *   5. 延时保留原 HAL_Delay()，无需修改
 *============================================================================*/

#include "stm32l4xx_hal.h"
#include "stdlib.h"
#include "spi.h"       // CubeMX 生成的 spi.h，提供 hspi1
#include "lcd.h"

/* 宏：Byte_to_Word，将两字节小端序合并为16位 */
#define Byte_to_Word(byte)  (((byte)[1] & 0xff) << 8) | ((byte)[0] & 0xff)

/* SPI 发送单字节 —— 使用 HAL 标准接口 */
static inline void SPI_WriteByte(uint8_t data)
{
    HAL_SPI_Transmit(&hspi1, &data, 1, 10);
}

/*****************************全局变量定义*************************************/	
_lcd_dev lcddev;
uint16_t POINT_COLOR = 0x0000;
uint16_t BACK_COLOR  = 0xFFFF;

/*****************************内部函数声明*************************************/	
static void LCD_WR_REG(uint8_t data);
static void LCD_WR_DATA(uint8_t data);
static void LCD_WriteReg(uint8_t LCD_Reg, uint16_t LCD_RegValue);
static void LCD_WriteRAM_Prepare(void); 
static void LCD_RESET(void);
/*******************************************************************************
* 名    称：LCD_WR_REG
* 功    能：LCD写寄存器函数
* 参数说明：data：写入寄存器的数据
* 返 回 值：无
* 说    明：无
*******************************************************************************/
static void LCD_WR_REG(uint8_t data)
{ 
   LCD_CS_CLR;     
   LCD_RS_CLR;	  
   SPI_WriteByte(data);
   LCD_CS_SET;	
}

/*******************************************************************************
* 名    称：LCD_WR_DATA
* 功    能：写数据函数
* 参数说明：data：要写入的数据
* 返 回 值：无
* 说    明：无
*******************************************************************************/
static void LCD_WR_DATA(uint8_t data)
{
    LCD_CS_CLR;
    LCD_RS_SET;
    SPI_WriteByte(data);
    LCD_CS_SET;
}

/*******************************************************************************
* 名    称：LCD_WriteReg
* 功    能：往寄存器里写入数据
* 参数说明：LCD_Reg:寄存器地址
            LCD_RegValue：数据
* 返 回 值：无
* 说    明：无
*******************************************************************************/
static void LCD_WriteReg(uint8_t LCD_Reg, uint16_t LCD_RegValue)
{	
	LCD_WR_REG(LCD_Reg);  
	LCD_WR_DATA(LCD_RegValue);	    		 
}
 
/*******************************************************************************
* 名    称：Lcd_WriteData_16Bit
* 功    能：写入16位数据
* 参数说明：Data：16位数据
* 返 回 值：无
* 说    明：无
*******************************************************************************/
void Lcd_WriteData_16Bit(uint16_t Data)
{	
    LCD_CS_CLR;
    LCD_RS_SET;  
    SPI_WriteByte(Data>>8);
    SPI_WriteByte(Data);
    LCD_CS_SET;
}

/*******************************************************************************
* 名    称：LCD_WriteRAM_Prepare
* 功    能：写RAM函数
* 参数说明：无
* 返 回 值：无
* 说    明：无
*******************************************************************************/ 
static void LCD_WriteRAM_Prepare(void)
{
	LCD_WR_REG(lcddev.wramcmd);
}	 

/*******************************************************************************
* 名    称：LCD_DrawPoint
* 功    能：画点函数
* 参数说明：x:x轴的位置
            y:y轴的位置
* 返 回 值：无
* 说    明：固定颜色
*******************************************************************************/ 
void LCD_DrawPoint(uint16_t x,uint16_t y)
{
	LCD_SetCursor(x,y);     //设置光标位置 
	Lcd_WriteData_16Bit(POINT_COLOR); 
}

/*******************************************************************************
* 名    称：LCD_DrawPoint1
* 功    能：画点函数
* 参数说明：x:x轴的位置
            y:y轴的位置
            color:颜色
* 返 回 值：无
* 说    明：无
*******************************************************************************/ 
void LCD_DrawPoint1(uint16_t x,uint16_t y,uint16_t color)
{
	LCD_SetCursor(x,y);//设置光标位置 
	Lcd_WriteData_16Bit(color); 
}

/*******************************************************************************
* 名    称：LCD_Clear
* 功    能：清屏函数
* 参数说明：Color:清屏后的颜色
* 返 回 值：无
* 说    明：无
*******************************************************************************/ 
void LCD_Clear(uint16_t Color)
{
    unsigned int i,m;  
	LCD_SetWindows(0,0,lcddev.width-1,lcddev.height-1);   
	LCD_CS_CLR;
	LCD_RS_SET;
	for(i=0;i<lcddev.height;i++)
	{
        for(m=0;m<lcddev.width;m++)
        {	
			Lcd_WriteData_16Bit(Color);
		}
	}
	LCD_CS_SET;
} 

/*******************************************************************************
* 名    称：LCD_RESET
* 功    能：LCD复位函数
* 参数说明：无
* 返 回 值：无
* 说    明：无
*******************************************************************************/ 
static void LCD_RESET(void)
{
	LCD_RST_CLR;
	HAL_Delay(100);	
	LCD_RST_SET;
	HAL_Delay(50);
}

/*******************************************************************************
* 名    称：LCD_Init
* 功    能：LCD初始化函数
* 参数说明：无
* 返 回 值：无
* 说    明：无
*******************************************************************************/	 
void LCD_Init(void)
{  
//    SPI_GPIO_Init(); 
//    LCD_GPIO_init();    
 	LCD_RESET();    	
    LCD_WR_REG(0xCF);  
	LCD_WR_DATA(0x00); 
	LCD_WR_DATA(0xC1); 
	LCD_WR_DATA(0X30); 
	LCD_WR_REG(0xED);  
	LCD_WR_DATA(0x64); 
	LCD_WR_DATA(0x03); 
	LCD_WR_DATA(0X12); 
	LCD_WR_DATA(0X81); 
	LCD_WR_REG(0xE8);  
	LCD_WR_DATA(0x85); 
	LCD_WR_DATA(0x10); 
	LCD_WR_DATA(0x7A); 
	LCD_WR_REG(0xCB);  
	LCD_WR_DATA(0x39); 
	LCD_WR_DATA(0x2C); 
	LCD_WR_DATA(0x00); 
	LCD_WR_DATA(0x34); 
	LCD_WR_DATA(0x02); 
	LCD_WR_REG(0xF7);  
	LCD_WR_DATA(0x20); 
	LCD_WR_REG(0xEA);  
	LCD_WR_DATA(0x00); 
	LCD_WR_DATA(0x00); 
	LCD_WR_REG(0xC0);    
	LCD_WR_DATA(0x1B);  
	LCD_WR_REG(0xC1);
	LCD_WR_DATA(0x01); 
	LCD_WR_REG(0xC5);    
	LCD_WR_DATA(0x30); 	
	LCD_WR_DATA(0x30); 	 
	LCD_WR_REG(0xC7);    
	LCD_WR_DATA(0XB7); 
	LCD_WR_REG(0x36);   
	LCD_WR_DATA(0x48); 
	LCD_WR_REG(0x3A);   
	LCD_WR_DATA(0x55); 
	LCD_WR_REG(0xB1);   
	LCD_WR_DATA(0x00);   
	LCD_WR_DATA(0x1A); 
	LCD_WR_REG(0xB6);    
	LCD_WR_DATA(0x0A); 
	LCD_WR_DATA(0xA2); 
	LCD_WR_REG(0xF2);   
	LCD_WR_DATA(0x00); 
	LCD_WR_REG(0x26);  
	LCD_WR_DATA(0x01); 
	LCD_WR_REG(0xE0);   
	LCD_WR_DATA(0x0F); 
	LCD_WR_DATA(0x2A); 
	LCD_WR_DATA(0x28); 
	LCD_WR_DATA(0x08); 
	LCD_WR_DATA(0x0E); 
	LCD_WR_DATA(0x08); 
	LCD_WR_DATA(0x54); 
	LCD_WR_DATA(0XA9); 
	LCD_WR_DATA(0x43); 
	LCD_WR_DATA(0x0A); 
	LCD_WR_DATA(0x0F); 
	LCD_WR_DATA(0x00); 
	LCD_WR_DATA(0x00); 
	LCD_WR_DATA(0x00); 
	LCD_WR_DATA(0x00); 		 
	LCD_WR_REG(0XE1);   
	LCD_WR_DATA(0x00); 
	LCD_WR_DATA(0x15); 
	LCD_WR_DATA(0x17); 
	LCD_WR_DATA(0x07); 
	LCD_WR_DATA(0x11); 
	LCD_WR_DATA(0x06); 
	LCD_WR_DATA(0x2B); 
	LCD_WR_DATA(0x56); 
	LCD_WR_DATA(0x3C); 
	LCD_WR_DATA(0x05); 
	LCD_WR_DATA(0x10); 
	LCD_WR_DATA(0x0F); 
	LCD_WR_DATA(0x3F); 
	LCD_WR_DATA(0x3F); 
	LCD_WR_DATA(0x0F); 
	LCD_WR_REG(0x2B); 
	LCD_WR_DATA(0x00);
	LCD_WR_DATA(0x00);
	LCD_WR_DATA(0x01);
	LCD_WR_DATA(0x3f);
	LCD_WR_REG(0x2A); 
	LCD_WR_DATA(0x00);
	LCD_WR_DATA(0x00);
	LCD_WR_DATA(0x00);
	LCD_WR_DATA(0xef);	 
	LCD_WR_REG(0x11); 
	HAL_Delay (120);
	LCD_WR_REG(0x29); 
    LCD_direction(USE_HORIZONTAL);//设置LCD显示方向 
    LCD_LED_SET;
    LCD_Clear(WHITE);//清全屏白色
}
  
/*******************************************************************************
* 名    称：LCD_SetWindows
* 功    能：LCD设置窗口函数
* 参数说明：xStar：x轴起始点
            yStar：y轴起始点
            xEnd：x轴终止点
            yEnd：y轴中止点
* 返 回 值：无
* 说    明：无
*******************************************************************************/	
void LCD_SetWindows(uint16_t xStar, uint16_t yStar,uint16_t xEnd,uint16_t yEnd)
{	
	LCD_WR_REG(lcddev.setxcmd);	
	LCD_WR_DATA(xStar>>8);
	LCD_WR_DATA(0x00FF&xStar);		
	LCD_WR_DATA(xEnd>>8);
	LCD_WR_DATA(0x00FF&xEnd);

	LCD_WR_REG(lcddev.setycmd);	
	LCD_WR_DATA(yStar>>8);
	LCD_WR_DATA(0x00FF&yStar);		
	LCD_WR_DATA(yEnd>>8);
	LCD_WR_DATA(0x00FF&yEnd);

	LCD_WriteRAM_Prepare();		
}   

/*******************************************************************************
* 名    称：LCD_SetCursor
* 功    能：LCD设置光标函数
* 参数说明：Xpos:x轴位置
            Ypos：y轴位置
* 返 回 值：无
* 说    明：无
*******************************************************************************/
void LCD_SetCursor(uint16_t Xpos, uint16_t Ypos)
{	  	    			
	LCD_SetWindows(Xpos,Ypos,Xpos,Ypos);	
} 

/*******************************************************************************
* 名    称：LCD_direction
* 功    能：LCD设置方向函数
* 参数说明：direction:0  0°
                      1  90°
                      2  180°
                      3  270°
* 返 回 值：无
* 说    明：无
*******************************************************************************/
void LCD_direction(uint8_t direction)
{ 
    lcddev.setxcmd=0x2A;
    lcddev.setycmd=0x2B;
    lcddev.wramcmd=0x2C;
	switch(direction)
    {		  
		case 0:						 	 		
			lcddev.width=LCD_W;
			lcddev.height=LCD_H;		
			LCD_WriteReg(0x36,(1<<3)|(0<<6)|(0<<7));
		break;
		case 1:
			lcddev.width=LCD_H;
			lcddev.height=LCD_W;
			LCD_WriteReg(0x36,(1<<3)|(0<<7)|(1<<6)|(1<<5));
		break;
		case 2:						 	 		
			lcddev.width=LCD_W;
			lcddev.height=LCD_H;	
			LCD_WriteReg(0x36,(1<<3)|(1<<6)|(1<<7));
		break;
		case 3:
			lcddev.width=LCD_H;
			lcddev.height=LCD_W;
			LCD_WriteReg(0x36,(1<<3)|(1<<7)|(1<<5));
		break;	
		default:break;
	}		
}	 

/*******************************************************************************
* 名    称：LCD_draw_bmp
* 功    能：LCD绘制图片函数
* 参数说明：x；x轴位置
            y:y轴位置
            bmp_size:图片尺寸
            buf:图片数据
* 返 回 值：无
* 说    明：无
*******************************************************************************/
void LCD_draw_bmp(uint16_t x,uint16_t y,uint8_t bmp_size,const uint8_t *buf)
{  							  
    uint16_t t1,t;
	uint16_t temp=0;
	uint8_t *p=NULL;
    
	for(t=0;t<bmp_size;t++)
	{   						
		for(t1=0;t1<bmp_size;t1++)
		{	
			p=(uint8_t*)&buf[(t*bmp_size+t1)*2];
			temp=Byte_to_Word(p);
				LCD_DrawPoint1(x+t1,y+t,temp);		
		}  	 
	}  	    	   	 	  
}
