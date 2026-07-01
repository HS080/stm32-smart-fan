#include "motor.h"
#include "main.h"

static TIM_HandleTypeDef htim2;  /* TIM2句柄，用于PWM输出 */

/*
 * Motor_Init - 电机驱动初始化
 * 功能：配置PA1为TIM2_CH2复用推挽输出（PWM），
 *       PB4/PB5为方向控制推挽输出，PB9为使能引脚。
 *       TIM2分频72MHz/72=1MHz，ARR=9999，PWM频率100Hz。
 */
void Motor_Init(void)
{
    GPIO_InitTypeDef gpio = {0};
    TIM_OC_InitTypeDef sConfigOC = {0};

    /* 使能TIM2、GPIOA、GPIOB时钟 */
    __HAL_RCC_TIM2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* PA1 = TIM2_CH2，复用推挽输出（PWM信号） */
    gpio.Pin = MOTOR_PWM_PIN;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(MOTOR_PWM_PORT, &gpio);

    /* PB4(IN1)、PB5(IN2)、PB9(STBY) 配置为推挽输出 */
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pin = MOTOR_IN1_PIN;
    HAL_GPIO_Init(MOTOR_IN1_PORT, &gpio);
    gpio.Pin = MOTOR_IN2_PIN;
    HAL_GPIO_Init(MOTOR_IN2_PORT, &gpio);
    gpio.Pin = MOTOR_STBY_PIN;
    HAL_GPIO_Init(MOTOR_STBY_PORT, &gpio);

    /* TIM2配置：72MHz / 72 = 1MHz计数频率，ARR=9999 → 100Hz PWM */
    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 72 - 1;
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = 10000 - 1;
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_PWM_Init(&htim2);

    /* PWM通道2配置：PWM1模式，初始占空比为0 */
    sConfigOC.OCMode = TIM_OCMODE_PWM1;
    sConfigOC.Pulse = 0;
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, MOTOR_PWM_CHANNEL);

    /* 初始状态：IN1=0, IN2=0（停止），STBY=1（使能芯片） */
    HAL_GPIO_WritePin(MOTOR_IN1_PORT, MOTOR_IN1_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(MOTOR_IN2_PORT, MOTOR_IN2_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(MOTOR_STBY_PORT, MOTOR_STBY_PIN, GPIO_PIN_SET);
}

/*
 * Motor_SetSpeed - 设置电机转速
 * 参数duty: PWM占空比，范围0~9999（0=停，9999=满速）
 * 原理：改变TIM2的CCR值，即改变PWM高电平占比
 */
void Motor_SetSpeed(uint16_t duty)
{
    if (duty > 9999) duty = 9999;  /* 限幅保护 */
    __HAL_TIM_SET_COMPARE(&htim2, MOTOR_PWM_CHANNEL, duty);
}

/*
 * Motor_SetDir - 设置电机转向
 * IN1=1, IN2=0 → 正转
 * IN1=0, IN2=1 → 反转
 * IN1=0, IN2=0 → 滑行停止
 * IN1=1, IN2=1 → 刹车制动
 */
void Motor_SetDir(MotorDir_t dir)
{
    switch (dir) {
        case MOTOR_STOP:
            HAL_GPIO_WritePin(MOTOR_IN1_PORT, MOTOR_IN1_PIN, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(MOTOR_IN2_PORT, MOTOR_IN2_PIN, GPIO_PIN_RESET);
            break;
        case MOTOR_FORWARD:
            HAL_GPIO_WritePin(MOTOR_IN1_PORT, MOTOR_IN1_PIN, GPIO_PIN_SET);
            HAL_GPIO_WritePin(MOTOR_IN2_PORT, MOTOR_IN2_PIN, GPIO_PIN_RESET);
            break;
        case MOTOR_REVERSE:
            HAL_GPIO_WritePin(MOTOR_IN1_PORT, MOTOR_IN1_PIN, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(MOTOR_IN2_PORT, MOTOR_IN2_PIN, GPIO_PIN_SET);
            break;
        case MOTOR_BRAKE:
            HAL_GPIO_WritePin(MOTOR_IN1_PORT, MOTOR_IN1_PIN, GPIO_PIN_SET);
            HAL_GPIO_WritePin(MOTOR_IN2_PORT, MOTOR_IN2_PIN, GPIO_PIN_SET);
            break;
    }
}

/*
 * Motor_Enable - 使能电机
 * 拉高STBY引脚，同时启动PWM输出
 */
void Motor_Enable(void)
{
    HAL_GPIO_WritePin(MOTOR_STBY_PORT, MOTOR_STBY_PIN, GPIO_PIN_SET);
    HAL_TIM_PWM_Start(&htim2, MOTOR_PWM_CHANNEL);
}

/*
 * Motor_Disable - 禁用电机（三重保险停机）
 * 1. 停止PWM输出
 * 2. CCR清零
 * 3. IN1+IN2同时置高（刹车制动）
 * 4. 拉低STBY（芯片进入待机）
 */
void Motor_Disable(void)
{
    HAL_TIM_PWM_Stop(&htim2, MOTOR_PWM_CHANNEL);
    __HAL_TIM_SET_COMPARE(&htim2, MOTOR_PWM_CHANNEL, 0);
    HAL_GPIO_WritePin(MOTOR_IN1_PORT, MOTOR_IN1_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(MOTOR_IN2_PORT, MOTOR_IN2_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(MOTOR_STBY_PORT, MOTOR_STBY_PIN, GPIO_PIN_RESET);
}
