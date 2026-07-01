#ifndef __USART1_H
#define __USART1_H
#include "stm32f1xx_hal.h"
#include <stdarg.h>
#include <stdio.h>

/* USART1串口通信接口（CH340 USB转串口）
 * 硬件：PA9=TX, PA10=RX, 波特率115200, 8N1
 * 功能：串口打印调试信息、上报传感器数据、接收手动模式指令 */

void USART1_Init(void);                        /* USART1初始化 */
void USART1_SendChar(uint8_t c);               /* 发送单个字节 */
void USART1_SendString(char *str);             /* 发送字符串 */
void USART1_Printf(const char *fmt, ...);      /* 格式化打印（类似printf） */

uint8_t USART1_Available(void);                /* 检查是否有数据可读 */
uint8_t USART1_ReadByte(void);                 /* 读取一个字节 */

#endif
