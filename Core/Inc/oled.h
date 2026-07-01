#ifndef __OLED_H
#define __OLED_H

#include "stm32f1xx_hal.h"

/* SSD1306 OLED 驱动头文件
 * 分辨率：128x64 像素
 * 通信方式：软件I2C（PA2=SCL, PA3=SDA）
 * 显示模式：缓冲区模式，先写内存再批量刷新，避免屏闪 */

#define OLED_CMD  0   /* 命令字节标识 */
#define OLED_DATA 1   /* 数据字节标识 */

/* 底层函数 */
void oled_wr_byte(uint8_t data, uint8_t cmd);  /* 写一个字节到OLED（命令/数据） */

/* 初始化与刷新 */
void oled_init(void);                /* OLED初始化（发送配置命令序列） */
void oled_clear(void);               /* 清屏（清缓冲区+刷新到屏幕） */
void oled_refresh_gram(void);        /* 将缓冲区内容一次性刷新到OLED */
void oled_clear_buf(void);           /* 仅清缓冲区（不刷新，用于重绘前准备） */

/* 光标与画点 */
void oled_setcursor(uint8_t page, uint8_t column);  /* 设置页地址和列地址 */
void oled_draw_point(uint8_t x, uint8_t y);          /* 画一个像素点 */

/* 字符显示 */
void oled_showchar(uint8_t page, uint8_t column, char Char, uint8_t fontsize);
void Oled_ShowString(uint8_t page, uint8_t column, const char *string, uint8_t fontsize);
void Oled_ShowNum(uint8_t page, uint8_t column, int32_t num, uint8_t len, uint8_t fontsize);
void Oled_ShowFloat(uint8_t page, uint8_t column, float num, uint8_t intLen, uint8_t decLen, uint8_t fontsize);

/* 图形显示 */
void Oled_ShowImage(uint8_t page, uint8_t column, uint8_t Width, uint8_t Height, const uint8_t *Image);
void oled_draw_progressbar(uint8_t page, uint8_t y, uint8_t width, uint8_t percent);

#endif
