/**
  * @file    usart1.c
  * @brief   USART1串口通信驱动
  *
  *  使用CH340 USB转串口模块与PC通信
  *  波特率115200，8数据位，无校验，1停止位
  *  功能：
  *  - TX发送：定时上报温度、风扇状态等数据
  *  - RX接收：手动模式下通过串口指令控制风扇（M=开关）
  */

#include "usart1.h"
#include "main.h"
#include <string.h>

static UART_HandleTypeDef huart1;  /* USART1句柄 */

/* 轮询方式检查是否有数据可读 */
uint8_t USART1_Available(void)
{
    return __HAL_UART_GET_FLAG(&huart1, UART_FLAG_RXNE);
}

/* 读取接收到的一个字节 */
uint8_t USART1_ReadByte(void)
{
    return (uint8_t)(huart1.Instance->DR & 0xFF);
}

/*
 * USART1_Init - 串口初始化
 * 配置：115200波特率, 8位数据, 无校验, 1位停止位, 收发模式
 * GPIO：PA9(TX)复用推挽, PA10(RX)浮空输入
 */
void USART1_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    /* 使能USART1和GPIOA时钟 */
    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    /* PA9 = TX，复用推挽输出 */
    gpio.Pin = UART1_TX_PIN;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(UART1_TX_PORT, &gpio);

    /* PA10 = RX，浮空输入（UART接收引脚默认浮空） */
    gpio.Pin = UART1_RX_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(UART1_RX_PORT, &gpio);

    /* USART1参数配置 */
    huart1.Instance = USART1;
    huart1.Init.BaudRate = 115200;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    HAL_UART_Init(&huart1);
}

/*
 * USART1_SendChar - 发送单个字节
 * 阻塞方式，最多等待100ms
 */
void USART1_SendChar(uint8_t c)
{
    HAL_UART_Transmit(&huart1, &c, 1, 100);
}

/*
 * USART1_SendString - 发送字符串
 * 逐字节发送直到遇到 '\0' 结束符
 */
void USART1_SendString(char *str)
{
    while (*str) USART1_SendChar(*str++);
}

/*
 * USART1_Printf - 格式化打印
 * 功能类似printf，支持格式化输出到串口
 * 原理：先用vsnprintf格式化到缓冲区，再通过串口发送
 * 缓冲区大小128字节，足够一般的调试信息
 */
void USART1_Printf(const char *fmt, ...)
{
    char buf[128];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    USART1_SendString(buf);
}
