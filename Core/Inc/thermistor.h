#ifndef __THERMISTOR_H
#define __THERMISTOR_H
#include "stm32f1xx_hal.h"

void Thermistor_Init(void);       /* ADC1初始化，配置PA0为模拟输入通道0 */
float Thermistor_GetTemp(void);   /* 读取NTC热敏电阻温度，返回摄氏度 */

#endif
