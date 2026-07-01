#ifndef __IIC_H
#define __IIC_H
#include "stm32f1xx_hal.h"

/* 软件I2C驱动头文件
 * 用GPIO模拟I2C时序，用于驱动SSD1306 OLED屏
 * SCL = PA2（时钟线，推挽输出）
 * SDA = PA3（数据线，开漏输出，支持双向通信） */

/* SDA引脚定义 */
#define IIC_SDA_GPIO_PORT                  GPIOA
#define IIC_SDA_GPIO_PIN                   GPIO_PIN_3
#define IIC_SDA_GPIO_CLK_ENABLE()          do{ __HAL_RCC_GPIOA_CLK_ENABLE(); }while(0)

/* SCL引脚定义 */
#define IIC_SCL_GPIO_PORT                  GPIOA
#define IIC_SCL_GPIO_PIN                   GPIO_PIN_2
#define IIC_SCL_GPIO_CLK_ENABLE()          do{ __HAL_RCC_GPIOA_CLK_ENABLE(); }while(0)

/* SDA电平控制宏：x=1拉高，x=0拉低 */
#define IIC_SDA(x)   do{ x ? \
                      HAL_GPIO_WritePin(IIC_SDA_GPIO_PORT, IIC_SDA_GPIO_PIN, GPIO_PIN_SET) : \
                      HAL_GPIO_WritePin(IIC_SDA_GPIO_PORT, IIC_SDA_GPIO_PIN, GPIO_PIN_RESET); \
                  }while(0)

/* SCL电平控制宏：x=1拉高，x=0拉低 */
#define IIC_SCL(x)   do{ x ? \
                      HAL_GPIO_WritePin(IIC_SCL_GPIO_PORT, IIC_SCL_GPIO_PIN, GPIO_PIN_SET) : \
                      HAL_GPIO_WritePin(IIC_SCL_GPIO_PORT, IIC_SCL_GPIO_PIN, GPIO_PIN_RESET); \
                  }while(0)

/* 读取SDA引脚电平（用于接收从机应答和读数据） */
#define IIC_READ_SDA       HAL_GPIO_ReadPin(IIC_SDA_GPIO_PORT, IIC_SDA_GPIO_PIN)

/* I2C基础操作函数 */
void iic_init(void);               /* I2C总线初始化（配置GPIO） */
void iic_start(void);              /* 产生起始信号：SCL高电平时SDA下降沿 */
void iic_stop(void);               /* 产生停止信号：SCL高电平时SDA上升沿 */
void iic_ack(void);                /* 主机发送应答（SDA拉低） */
void iic_nack(void);               /* 主机发送非应答（SDA保持高） */
uint8_t iic_wait_ack(void);        /* 等待从机应答，返回0=应答成功，1=超时 */
void iic_send_byte(uint8_t data);  /* 发送一个字节（MSB先发） */
uint8_t iic_read_byte(uint8_t ack);  /* 接收一个字节，ack=1发应答，ack=0发非应答 */

#endif
