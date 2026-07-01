/**
  * @file    iic.c
  * @brief   软件I2C驱动
  *
  *  用GPIO模拟I2C通信时序，驱动SSD1306 OLED。
  *  I2C协议要点：
  *  - 起始：SCL=1时，SDA从1→0
  *  - 停止：SCL=1时，SDA从0→1
  *  - 每个SCL高电平期间SDA上的数据有效
  *  - 数据在SCL低电平时改变
  *  - 每发8bit后，第9个时钟为应答位
  */

#include "iic.h"

/*
 * iic_init - I2C总线GPIO初始化
 * SDA(PA3): 开漏输出模式（I2C规范要求，支持双向通信和线与）
 * SCL(PA2): 推挽输出模式（时钟线只需单向输出）
 */
void iic_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();

    /* SDA配置为开漏输出（I2C数据线必须用开漏模式） */
    gpio.Pin = GPIO_PIN_3;
    gpio.Mode = GPIO_MODE_OUTPUT_OD;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);

    /* SCL配置为推挽输出 */
    gpio.Pin = GPIO_PIN_2;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(GPIOA, &gpio);

    /* 初始状态：SCL=1, SDA=1（空闲态，总线释放） */
    IIC_SCL(1);
    IIC_SDA(1);
}

/*
 * iic_delay - I2C时序延时
 * 约几个微秒，控制I2C通信速率（约100~200kHz）
 */
static void iic_delay(void)
{
    uint8_t t = 3;
    while (t--);
}

/*
 * iic_start - 产生起始条件
 * 时序：SCL=1期间，SDA从1变为0，然后SCL拉低
 */
void iic_start(void)
{
    IIC_SDA(1);
    IIC_SCL(1);
    iic_delay();
    IIC_SDA(0);    /* SDA下降沿（SCL为高时）= 起始信号 */
    iic_delay();
    IIC_SCL(0);    /* SCL拉低，准备传输数据 */
    iic_delay();
}

/*
 * iic_stop - 产生停止条件
 * 时序：SCL=1期间，SDA从0变为1
 */
void iic_stop(void)
{
    IIC_SDA(0);
    iic_delay();
    IIC_SCL(1);
    iic_delay();
    IIC_SDA(1);    /* SDA上升沿（SCL为高时）= 停止信号 */
    iic_delay();
}

/*
 * iic_ack - 主机发送应答信号（ACK）
 * SDA拉低 = 应答，表示主机收到数据
 */
void iic_ack(void)
{
    IIC_SDA(0);     /* SDA=0 表示应答 */
    iic_delay();
    IIC_SCL(1);     /* 产生一个时钟脉冲 */
    iic_delay();
    IIC_SCL(0);
    iic_delay();
    IIC_SDA(1);     /* 释放SDA线 */
    iic_delay();
}

/*
 * iic_nack - 主机发送非应答信号（NACK）
 * SDA保持高 = 非应答，表示主机不再接收数据
 */
void iic_nack(void)
{
    IIC_SDA(1);     /* SDA=1 表示非应答 */
    iic_delay();
    IIC_SCL(1);
    iic_delay();
    IIC_SCL(0);
    iic_delay();
}

/*
 * iic_wait_ack - 等待从机应答
 * 返回0: 从机应答成功（SDA=0）
 * 返回1: 超时未收到应答（从机无响应或总线异常）
 * 超时时间约250次循环
 */
uint8_t iic_wait_ack(void)
{
    uint8_t rack = 0;
    uint8_t waittime = 0;
    IIC_SDA(1);     /* 先释放SDA，让从机来控制 */
    iic_delay();
    IIC_SCL(1);     /* 拉高SCL，读取从机的应答位 */
    iic_delay();
    while (IIC_READ_SDA)  /* 等待SDA被从机拉低（应答） */
    {
        waittime++;
        if (waittime > 250)  /* 超时，从机无响应 */
        {
            iic_stop();      /* 产生停止条件，释放总线 */
            rack = 1;
            break;
        }
    }
    IIC_SCL(0);     /* 拉低SCL，完成应答周期 */
    iic_delay();
    return rack;
}

/*
 * iic_send_byte - 发送一个字节数据
 * 按位发送，MSB（最高位）先发
 * 每发1位：先放好SDA数据 → SCL上升沿锁存 → SCL下降沿准备下一位
 */
void iic_send_byte(uint8_t data)
{
    uint8_t i;
    for (i = 0; i < 8; i++)
    {
        IIC_SDA((data & 0x80) >> 7);  /* 发送最高位 */
        iic_delay();
        IIC_SCL(1);                   /* SCL上升沿，从机采样 */
        iic_delay();
        IIC_SCL(0);                   /* SCL下降沿，准备下一位 */
        iic_delay();
        data <<= 1;                   /* 左移一位，准备发送下一位 */
    }
    IIC_SDA(1);  /* 发送完毕后释放SDA线（等从机应答） */
    iic_delay();
}

/*
 * iic_read_byte - 从I2C总线读取一个字节
 * 按位读取，MSB先读
 * 读取8位后，根据ack参数决定是否发送应答/非应答
 * 返回读取到的字节
 */
uint8_t iic_read_byte(uint8_t ack)
{
    uint8_t reveive = 0;

    for (uint8_t i = 0; i < 8; i++)
    {
        IIC_SDA(1);          /* 释放SDA，准备读取 */
        iic_delay();
        reveive <<= 1;       /* 左移一位，腾出最低位 */
        IIC_SCL(1);          /* 拉高SCL，此时SDA数据有效 */
        iic_delay();
        if (IIC_READ_SDA)
            reveive |= 1;    /* 如果SDA=1，则最低位置1 */
        IIC_SCL(0);          /* 拉低SCL，准备下一位 */
        iic_delay();
    }

    /* 根据ack参数决定是否发送应答 */
    if (!ack)
        iic_nack();          /* ack=0: 发送非应答（不再读取） */
    else
        iic_ack();           /* ack=1: 发送应答（还会继续读取） */

    return reveive;
}
