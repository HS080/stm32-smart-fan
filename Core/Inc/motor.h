#ifndef __MOTOR_H
#define __MOTOR_H
#include "stm32f1xx_hal.h"

/* 电机转向枚举 */
typedef enum { MOTOR_STOP = 0, MOTOR_FORWARD, MOTOR_REVERSE, MOTOR_BRAKE } MotorDir_t;

void Motor_Init(void);                       /* 电机初始化（PWM + GPIO） */
void Motor_SetSpeed(uint16_t duty);          /* 设置PWM占空比，范围0-9999 */
void Motor_SetDir(MotorDir_t dir);           /* 设置电机转向 */
void Motor_Enable(void);                     /* 使能电机（启动PWM + STBY） */
void Motor_Disable(void);                    /* 禁用电机（刹车+关PWM+关STBY） */

#endif
