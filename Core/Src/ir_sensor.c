/**
  * @file    ir_sensor.c
  * @brief   对射式红外传感器 - PB0 (人体检测)
  *
  *  工作原理：发射管持续发出红外光，接收管接收。
  *  无人遮挡时 PB0 = HIGH（上拉），有人遮挡时光束被阻断 PB0 = LOW。
  *  主循环中每200ms读取一次状态，判断是否有人在场。
  */

#include "ir_sensor.h"
#include "main.h"

/*
 * IR_Through_Init - 对射式红外传感器初始化
 * PB0配置为上拉输入模式：
 * - 无遮挡时默认高电平（上拉电阻维持）
 * - 有人遮挡时接收管收不到红外光，输出低电平
 */
void IR_Through_Init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOB_CLK_ENABLE();

    gpio.Pin  = IR_THROUGH_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;     /* 内部上拉，确保无遮挡时为高电平 */
    HAL_GPIO_Init(IR_THROUGH_PORT, &gpio);
}
