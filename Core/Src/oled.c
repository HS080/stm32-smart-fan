/**
  * @file    oled.c
  * @brief   SSD1306 OLED 驱动 - 缓冲区模式（无屏闪）
  *
  *  显示原理：
  *  - SSD1306是128x64像素的OLED屏，内部按8个页（page）组织，每页8行
  *  - 所有显示操作先写入内存缓冲区 oled_buff[128][8]
  *  - 最后调用 oled_refresh_gram() 一次性通过I2C刷新到屏幕
  *  - 这样避免了逐字符刷新导致的闪烁问题
  */

#include "oled.h"
#include "iic.h"
#include "OledFont.h"
#include <stdio.h>

/* OLED显示缓冲区：128列 × 8页，每页8像素高，共64行 */
uint8_t oled_buff[128][8];

/*
 * oled_wr_byte - 向OLED写入一个字节
 * 参数data: 要写入的数据
 * 参数cmd:  0=命令字节，1=数据字节
 * I2C通信协议：起始→设备地址(0x78)→控制字节(0x00命令/0x40数据)→数据→停止
 */
void oled_wr_byte(uint8_t data, uint8_t cmd)
{
    iic_start();
    iic_send_byte(0x78);            /* OLED的I2C从机地址 */
    iic_wait_ack();
    cmd ? iic_send_byte(0x40) : iic_send_byte(0x00);  /* 0x40=数据，0x00=命令 */
    iic_wait_ack();
    iic_send_byte(data);
    iic_wait_ack();
    iic_stop();
}

/*
 * oled_refresh_gram - 将整个缓冲区刷新到OLED
 * 逐页发送：先设置页地址+列地址，再连续发送128字节像素数据
 * 8页 × 128列 = 1024字节，一次完整刷新约10ms
 */
void oled_refresh_gram(void)
{
    uint8_t i, n;
    for (i = 0; i < 8; i++)
    {
        oled_wr_byte(0xb0 + i, OLED_CMD); /* 设置页地址 0~7 */
        oled_wr_byte(0x00, OLED_CMD);     /* 设置列低地址（起始列=0） */
        oled_wr_byte(0x10, OLED_CMD);     /* 设置列高地址 */

        for (n = 0; n < 128; n++)
            oled_wr_byte(oled_buff[n][i], OLED_DATA);
    }
}

/*
 * oled_clear - 清屏（缓冲区全清零 + 立即刷新）
 */
void oled_clear(void)
{
    uint8_t i, n;
    for (i = 0; i < 8; i++)
        for (n = 0; n < 128; n++)
            oled_buff[n][i] = 0x00;
    oled_refresh_gram();
}

/*
 * oled_clear_buf - 仅清空缓冲区（不刷新屏幕）
 * 用于重绘前先清缓冲区，写完所有内容后再统一调用 oled_refresh_gram()
 */
void oled_clear_buf(void)
{
    uint8_t i, n;
    for (i = 0; i < 8; i++)
        for (n = 0; n < 128; n++)
            oled_buff[n][i] = 0x00;
}

/*
 * oled_init - OLED初始化序列
 * 按照SSD1306数据手册的初始化流程发送配置命令：
 * 关显示→时钟→多路复用→偏移→起始行→电荷泵→内存模式→
 * 段重映射→COM方向→COM引脚→对比度→预充电→VCOMH→全局显示→开显示
 */
void oled_init(void)
{
    iic_init();                     /* 先初始化I2C总线 */
    oled_wr_byte(0xAE, OLED_CMD);  /* 0xAE: 关闭显示 */
    oled_wr_byte(0xD5, OLED_CMD);  /* 0xD5: 设置时钟分频 */
    oled_wr_byte(80,   OLED_CMD);
    oled_wr_byte(0xA8, OLED_CMD);  /* 0xA8: 设置多路复用比(1/64) */
    oled_wr_byte(0X3F, OLED_CMD);
    oled_wr_byte(0xD3, OLED_CMD);  /* 0xD3: 设置显示偏移(0) */
    oled_wr_byte(0X00, OLED_CMD);
    oled_wr_byte(0x40, OLED_CMD);  /* 0x40: 设置显示起始行(第0行) */
    oled_wr_byte(0x8D, OLED_CMD);  /* 0x8D: 电荷泵设置 */
    oled_wr_byte(0x14, OLED_CMD);  /* 0x14: 使能电荷泵 */
    oled_wr_byte(0x20, OLED_CMD);  /* 0x20: 设置内存地址模式 */
    oled_wr_byte(0x02, OLED_CMD);  /* 0x02: 页地址模式 */
    oled_wr_byte(0xA1, OLED_CMD);  /* 0xA1: 段重映射(正常) */
    oled_wr_byte(0xC8, OLED_CMD);  /* 0xC8: COM扫描方向(从上到下) */
    oled_wr_byte(0xDA, OLED_CMD);  /* 0xDA: COM引脚硬件配置 */
    oled_wr_byte(0x12, OLED_CMD);
    oled_wr_byte(0x81, OLED_CMD);  /* 0x81: 设置对比度 */
    oled_wr_byte(0xEF, OLED_CMD);  /* 对比度值(0~255)，越大越亮 */
    oled_wr_byte(0xD9, OLED_CMD);  /* 0xD9: 设置预充电周期 */
    oled_wr_byte(0xf1, OLED_CMD);
    oled_wr_byte(0xDB, OLED_CMD);  /* 0xDB: 设置VCOMH取消选择电压 */
    oled_wr_byte(0x30, OLED_CMD);
    oled_wr_byte(0xA4, OLED_CMD);  /* 0xA4: 全局显示(跟随RAM) */
    oled_wr_byte(0xA6, OLED_CMD);  /* 0xA6: 正常显示(非反色) */
    oled_wr_byte(0xAF, OLED_CMD);  /* 0xAF: 开启显示 */
}

/*
 * oled_setcursor - 设置光标位置（页地址+列地址）
 * page: 0~7 页（每页8像素高）
 * column: 0~127 列
 * 同时发送页地址命令和列地址（分高低4位）
 */
void oled_setcursor(uint8_t page, uint8_t column)
{
    if (page > 7 || column > 127) return;
    oled_wr_byte(0xB0 + page, OLED_CMD);              /* 页地址: 0xB0~0xB7 */
    oled_wr_byte(0x0f & column, OLED_CMD);             /* 列低4位 */
    oled_wr_byte(0x10 | ((column >> 4) & 0x0f), OLED_CMD); /* 列高4位 */
}

/*
 * oled_showchar - 将单个字符写入缓冲区
 * fontsize=6: 6×8字体，占1页，适合紧凑显示
 * fontsize=8: 8×16字体，占2页，适合大字显示
 * 字模数据存储在 OledFont.h 的 OLED_F6x8[] 和 OLED_F8x16[] 数组中
 * 字符ASCII码减去空格' '作为字模数组的索引
 */
void oled_showchar(uint8_t page, uint8_t column, char Char, uint8_t fontsize)
{
    if (page > 7 || column > 127) return;

    if (fontsize == 6)
    {
        /* 6×8字体：占1页高，6像素宽 */
        for (uint8_t i = 0; i < 6; i++)
        {
            if (column + i < 128)
                oled_buff[column + i][page] = OLED_F6x8[Char - ' '][i];
        }
    }
    else if (fontsize == 8)
    {
        /* 8×16字体：占2页高，8像素宽 */
        if (page + 1 > 7) return;
        for (uint8_t i = 0; i < 8; i++)
        {
            if (column + i < 128)
            {
                oled_buff[column + i][page]     = OLED_F8x16[Char - ' '][i];
                oled_buff[column + i][page + 1] = OLED_F8x16[Char - ' '][i + 8];
            }
        }
    }
}

/*
 * Oled_ShowString - 显示字符串
 * 逐个字符调用 oled_showchar，字符间距为fontsize像素
 */
void Oled_ShowString(uint8_t page, uint8_t column, const char *string, uint8_t fontsize)
{
    for (uint8_t i = 0; string[i] != '\0'; i++)
        oled_showchar(page, column + i * fontsize, string[i], fontsize);
}

/*
 * Oled_ShowNum - 显示整数
 * 参数len: 显示的数字位数（不足左侧补空格）
 * 支持负数，自动处理符号位
 */
void Oled_ShowNum(uint8_t page, uint8_t column, int32_t num, uint8_t len, uint8_t fontsize)
{
    char buf[16];
    uint8_t i = 0;
    if (num < 0) { buf[0] = '-'; num = -num; i = 1; }  /* 处理负号 */
    uint32_t n = (uint32_t)num;
    /* 从低位到高位逐位提取数字，填入缓冲区 */
    for (int8_t j = len - 1; j >= (int8_t)i; j--) {
        buf[j] = '0' + n % 10;
        n /= 10;
    }
    buf[len] = '\0';
    Oled_ShowString(page, column, buf, fontsize);
}

/*
 * Oled_ShowFloat - 显示浮点数
 * 参数intLen: 整数部分位数
 * 参数decLen: 小数部分位数
 * 手动拆分整数和小数部分，避免使用sprintf的浮点开销
 */
void Oled_ShowFloat(uint8_t page, uint8_t column, float num, uint8_t intLen, uint8_t decLen, uint8_t fontsize)
{
    char buf[16];
    int32_t intPart = (int32_t)num;
    uint32_t dec = 1;
    for (uint8_t i = 0; i < decLen; i++) dec *= 10;
    uint32_t frac = (uint32_t)((num - (float)intPart) * dec);
    if (frac >= dec) frac = dec - 1;  /* 防止四舍五入溢出 */
    snprintf(buf, sizeof(buf), "%d.%0*d", (int)intPart, decLen, (int)frac);
    Oled_ShowString(page, column, buf, fontsize);
}

/*
 * oled_draw_progressbar - 绘制进度条
 * 从第y列开始，宽度width像素，按percent百分比填充
 * 填充区域写入0xFF（全亮），空白区域写入0x00（全灭）
 */
void oled_draw_progressbar(uint8_t page, uint8_t y, uint8_t width, uint8_t percent)
{
    if (page > 7 || y + width > 128) return;
    if (percent > 100) percent = 100;
    uint8_t fill = (uint8_t)((uint16_t)width * percent / 100);

    for (uint8_t i = 0; i < width; i++)
    {
        if (i < fill)
            oled_buff[y + i][page] = 0xFF;  /* 填充区域：全亮 */
        else
            oled_buff[y + i][page] = 0x00;  /* 空白区域：全灭 */
    }
}
