#ifndef __IR_SENSOR_H
#define __IR_SENSOR_H
#include "stm32f1xx_hal.h"

/* 对射式红外传感器接口
 * 硬件：发射管+接收管对射，有人经过遮挡光束时输出低电平
 * 接线：PB0，上拉输入模式 */
void IR_Through_Init(void);  /* 初始化PB0为上拉输入 */

#endif
