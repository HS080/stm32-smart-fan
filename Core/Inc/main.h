#ifndef __MAIN_H
#define __MAIN_H

#include "stm32f1xx_hal.h"
#include <stdint.h>
#include <string.h>
#include <stdio.h>

/* 引脚定义 - 将所有硬件引脚集中管理，方便修改 */

/* OLED (软件I2C) - PA2 SCL, PA3 SDA */

/* 热敏电阻 - ADC1_IN0, 用于采集环境温度 */
#define THERMISTOR_ADC_PORT       GPIOA
#define THERMISTOR_ADC_PIN        GPIO_PIN_0
#define THERMISTOR_ADC_CHANNEL    ADC_CHANNEL_0

/* 对射式红外传感器(人体检测) - PB0, 遮挡时为LOW */
#define IR_THROUGH_PORT           GPIOB
#define IR_THROUGH_PIN            GPIO_PIN_0

/* TB6612 电机驱动模块
 * PA1 = TIM2_CH2 (PWM控制转速)
 * PB4 = IN1, PB5 = IN2 (控制正反转)
 * PB9 = STBY (使能/待机) */
#define MOTOR_PWM_PORT            GPIOA
#define MOTOR_PWM_PIN             GPIO_PIN_1
#define MOTOR_PWM_TIM             TIM2
#define MOTOR_PWM_CHANNEL         TIM_CHANNEL_2
#define MOTOR_IN1_PORT            GPIOB
#define MOTOR_IN1_PIN             GPIO_PIN_4
#define MOTOR_IN2_PORT            GPIOB
#define MOTOR_IN2_PIN             GPIO_PIN_5
#define MOTOR_STBY_PORT           GPIOB
#define MOTOR_STBY_PIN            GPIO_PIN_9

/* USART1 串口通信 (CH340 USB转串口)
 * PA9 = TX, PA10 = RX, 波特率 115200 */
#define UART1_TX_PORT             GPIOA
#define UART1_TX_PIN              GPIO_PIN_9
#define UART1_RX_PORT             GPIOA
#define UART1_RX_PIN              GPIO_PIN_10

/* 模式按钮 - PA4自动, PA5手动, PA8强制开关 */
#define BTN_AUTO_PORT             GPIOA
#define BTN_AUTO_PIN              GPIO_PIN_4
#define BTN_MANUAL_PORT           GPIOA
#define BTN_MANUAL_PIN            GPIO_PIN_5
#define BTN_PWR_PORT              GPIOA
#define BTN_PWR_PIN               GPIO_PIN_8
#define BTN_PWR_EXTI_IRQn         EXTI9_5_IRQn

/* 手动模式串口指令
 * 串口发送: M=开关风扇, P<值>=设置PWM(100~9999) */

/* 系统参数定义 */
#define PERSON_DETECT_MS          3000     /* 人停留 ≥3秒 才启动风扇（防误触发） */
#define FAN_RUNTIME_MS            15000    /* 自动模式风扇每次运行 15秒 */

/* 系统工作模式枚举
 * MODE_AUTO  - 自动模式：红外检测+温度调速
 * MODE_MANUAL - 手动模式：按钮/串口控制 */
typedef enum {
    MODE_AUTO   = 0,
    MODE_MANUAL = 1
} SystemMode_t;

/* 全局变量声明（在 main.c 中定义） */
extern volatile uint32_t fan_runtime_ms;  /* 自动模式风扇剩余运行时间(ms) */
extern SystemMode_t      sys_mode;        /* 当前系统工作模式 */

/* 函数声明 */
void SystemClock_Config(void);          /* 系统时钟配置 */
void Error_Handler(void);               /* 错误处理函数 */
void TIM3_SystemTick_Init(void);        /* TIM3 1ms系统定时器初始化 */

#endif /* __MAIN_H */
