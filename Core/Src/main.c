/**
  * @file    main.c
  * @brief   智能温控风扇 v2.0
  *
  *  功能概述：
  *  自动模式：对射式红外传感器检测有人停留≥3秒 → 启动风扇 → 温度实时调速
  *  手动模式：PA8按钮循环切换档位，串口M指令开关风扇
  *
  *  温度调速策略（自动模式）：
  *  23°C = 50%转速 → 30°C = 100%转速，线性平滑过渡
  *  温度低于23°C自动停止风扇
  *
  *  显示信息（OLED 128x64）：
  *  第0行: 标题 + 红外状态
  *  第1行: 工作模式 + 当前温度
  *  第2行: 风扇状态 + 档位
  *  第3行: PWM占空比 + 运行倒计时
  *  第4行: 模式提示信息
  *  第7行: 系统状态
  */

#include "main.h"
#include "oled.h"
#include "thermistor.h"
#include "motor.h"
#include "ir_sensor.h"
#include "usart1.h"

/* ==================== 全局变量 ==================== */
volatile uint32_t fan_runtime_ms = 0;    /* 自动模式风扇剩余运行时间(ms)，每200ms递减 */
SystemMode_t      sys_mode       = MODE_MANUAL;  /* 当前系统模式，默认手动模式 */
volatile uint32_t g_ms_tick      = 0;    /* TIM3中断驱动的毫秒计数器，用于非阻塞延时 */

/* ==================== 局部状态变量 ==================== */
static uint32_t last_tick_200ms   = 0;   /* 上次200ms周期任务执行的时间戳 */
static uint32_t last_tick_serial  = 0;   /* 上次串口上报的时间戳 */

/* 自动模式状态 */
static uint16_t person_stay_ms    = 0;   /* 人持续在场的累计时间(ms) */
static uint8_t  person_was_here   = 0;   /* 上一次循环中人是否在场 */
static uint8_t  force_stopped     = 0;   /* PA8强制停止标志（防止自动重启） */

/* 手动模式状态 */
static uint8_t  manual_fan_on     = 0;   /* 手动模式风扇开关状态 */
static uint16_t manual_pwm        = 0;   /* 手动模式当前PWM占空比 */
static uint8_t  manual_level      = 0;   /* 手动模式档位: 0=OFF, 1=LOW, 2=MED, 3=HIGH */

/* 手动模式速度档位表 */
#define MANUAL_LEVEL_MAX  3
static const uint16_t manual_speed_tbl[] = { 0, 6000, 8000, 9999 };  /* OFF / 60% / 80% / 100% */
static const char*    manual_speed_str[] = { "OFF", "LOW", "MED", "HIGH" };

/* 按钮消抖状态 */
static uint8_t btn_auto_last   = 1;   /* 自动按钮上一次读取值 */
static uint8_t btn_manual_last = 1;   /* 手动按钮上一次读取值 */

/* ==================== 辅助函数 ==================== */

/*
 * TempToPWM - 温度到PWM占空比的映射（自动模式调速）
 *
 * 策略：23°C对应50%（5000），30°C对应100%（9999），线性插值
 * 低于23°C返回5000（最低转速），高于30°C返回9999（满速）
 * 线性公式：PWM = 5000 + (temp-23) / (30-23) × 4999
 */
static uint16_t TempToPWM(float temp)
{
    if (temp <= 23.0f) return 5000;
    if (temp >= 30.0f) return 9999;
    return (uint16_t)(5000.0f + (temp - 23.0f) / 7.0f * 4999.0f);
}

/*
 * SpeedStr - PWM值转速度等级字符串（用于OLED显示）
 * <6000 = "LOW ", 6000~8500 = "MED ", ≥8500 = "HIGH"
 */
static const char* SpeedStr(uint16_t pwm)
{
    if (pwm == 0)      return "OFF";
    if (pwm < 6000)    return "LOW ";
    if (pwm < 8500)    return "MED ";
    return "HIGH";
}

/*
 * PwmToPercent - PWM值转百分比（0~100）
 * 公式：percent = pwm × 100 / 9999
 */
static uint8_t PwmToPercent(uint16_t pwm)
{
    return (uint8_t)((uint32_t)pwm * 100 / 9999);
}

/* ==================== OLED 显示函数 ==================== */

/*
 * OLED_Update - 刷新OLED显示内容
 *
 * 采用缓冲区模式：先清空缓冲区，写入所有内容，再一次性刷新到屏幕
 * 这样避免了逐行更新时的闪烁问题
 *
 * 参数：
 *   temp      - 当前温度
 *   pwm       - 当前PWM占空比
 *   fan_on    - 风扇是否运行
 *   ir_blocked - 红外传感器是否被遮挡
 */
static void OLED_Update(float temp, uint16_t pwm, uint8_t fan_on, uint8_t ir_blocked)
{
    oled_clear_buf();   /* 先清空缓冲区（不刷新屏幕） */

    /* 第0行：项目标题 + 红外传感器状态 */
    Oled_ShowString(0, 0, "SmartFan v2.0", 6);
    Oled_ShowString(0, 78, "IR:", 6);
    Oled_ShowString(0, 96, ir_blocked ? "BLOCK" : "CLEAR", 6);

    /* 第1行：工作模式 + 温度值 */
    Oled_ShowString(1, 0, "Mode:", 6);
    if (sys_mode == MODE_AUTO)
        Oled_ShowString(1, 30, "AUTO", 6);
    else
        Oled_ShowString(1, 30, "MANU", 6);

    Oled_ShowFloat(1, 54, temp, 2, 1, 6);   /* 显示温度，2位整数+1位小数 */
    Oled_ShowString(1, 78, "C", 6);

    /* 第2行：风扇状态 + 档位 */
    Oled_ShowString(2, 0, "Fan:", 6);
    if (fan_on) {
        Oled_ShowString(2, 24, SpeedStr(pwm), 6);
    } else {
        Oled_ShowString(2, 24, "OFF", 6);
    }
    /* 手动模式额外显示档位等级 */
    if (sys_mode == MODE_MANUAL) {
        Oled_ShowString(2, 66, "Lv:", 6);
        Oled_ShowNum(2, 84, manual_level, 1, 6);
    }

    /* 第3行：PWM百分比 + 运行状态信息（根据模式显示不同内容） */
    if (sys_mode == MODE_AUTO) {
        Oled_ShowString(3, 0, "PWM:", 6);
        Oled_ShowNum(3, 24, PwmToPercent(pwm), 3, 6);
        Oled_ShowString(3, 48, "%", 6);
        if (fan_on) {
            /* 风扇运行中：显示剩余运行时间(秒) */
            Oled_ShowString(3, 60, "Run:", 6);
            Oled_ShowNum(3, 84, fan_runtime_ms / 1000, 2, 6);
            Oled_ShowString(3, 102, "s", 6);
        } else if (person_stay_ms > 0 && person_stay_ms < PERSON_DETECT_MS) {
            /* 人正在被检测中：显示检测进度 */
            Oled_ShowString(3, 60, "Det:", 6);
            Oled_ShowNum(3, 84, person_stay_ms / 1000, 1, 6);
            Oled_ShowString(3, 96, "/3s", 6);
        }
    } else {
        Oled_ShowString(3, 0, "PWM:", 6);
        Oled_ShowNum(3, 24, PwmToPercent(pwm), 3, 6);
        Oled_ShowString(3, 48, "%", 6);
    }

    /* 第4行：当前状态提示信息 */
    if (sys_mode == MODE_AUTO) {
        if (fan_on) {
            Oled_ShowString(4, 0, "Fan RUNNING", 6);
        } else if (person_stay_ms > 0 && person_stay_ms < PERSON_DETECT_MS) {
            Oled_ShowString(4, 0, "Detecting...", 6);
        } else if (ir_blocked) {
            /* 人已满足停留时间，等待温度条件 */
            if (temp < 23.0f)
                Oled_ShowString(4, 0, "Wait:Temp<23C", 6);
            else
                Oled_ShowString(4, 0, "Ready", 6);
        } else {
            Oled_ShowString(4, 0, "Idle", 6);
        }
    } else {
        /* 手动模式操作提示 */
        Oled_ShowString(4, 0, "PA8:Cycle M:ON/OFF", 6);
    }

    /* 第7行：系统运行状态 */
    if (pwm > 0)
        Oled_ShowString(7, 0, "SYS:RUNNING", 6);
    else
        Oled_ShowString(7, 0, "SYS:STANDBY", 6);

    oled_refresh_gram();   /* 一次性刷新缓冲区到OLED屏幕 */
}

/* ==================== 主函数 ==================== */
int main(void)
{
    /* 系统初始化 */
    HAL_Init();                     /* HAL库初始化（SysTick、中断优先级等） */
    SystemClock_Config();           /* 配置系统时钟（HSE 72MHz 或 HSI 64MHz） */
    TIM3_SystemTick_Init();         /* 启动TIM3产生1ms中断，作为系统滴答定时器 */

    /* 外设初始化 */
    oled_init();                    /* OLED显示屏初始化 */
    oled_clear();
    Oled_ShowString(0, 0, "SmartFan v2.0", 6);
    Oled_ShowString(2, 0, "Starting...", 8);
    oled_refresh_gram();

    Thermistor_Init();              /* NTC热敏电阻ADC初始化 */
    Motor_Init();                   /* TB6612电机驱动初始化（PWM + GPIO） */
    IR_Through_Init();              /* 对射式红外传感器初始化（PB0上拉输入） */
    USART1_Init();                  /* 串口初始化（115200, 8N1） */

    /* 释放JTAG引脚：PB3和PB4被JTAG占用，需要释放给GPIO使用
     * PB4 = 电机IN1引脚，必须释放 */
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_AFIO_REMAP_SWJ_NOJTAG();

    { uint32_t t0 = g_ms_tick; while (g_ms_tick - t0 < 500); }  /* 等待500ms，让外设稳定 */
    oled_clear();

    /* 串口打印开机信息 */
    USART1_Printf("\r\n=============================\r\n");
    USART1_Printf("  SmartFan v2.0\r\n");
    USART1_Printf("  Temp threshold: >23C, full at 30C\r\n");
    USART1_Printf("  Auto: IR detect %ds, run %ds\r\n",
        PERSON_DETECT_MS / 1000, FAN_RUNTIME_MS / 1000);
    USART1_Printf("  Manual: PA8 cycle / M=on/off\r\n");
    USART1_Printf("=============================\r\n\r\n");

    /* 初始状态变量 */
    float    current_temp = 25.0f;   /* 当前温度（初始假定25°C） */
    uint16_t current_pwm  = 0;       /* 当前PWM占空比 */
    uint8_t  fan_on       = 0;       /* 风扇是否运行 */
    uint8_t  ir_blocked   = 0;       /* 红外传感器是否被遮挡 */

    /* ==================== 主循环 ==================== */
    while (1)
    {
        uint32_t now = g_ms_tick;

        /* ---- PA8 按钮检测（每毫秒检测，50ms消抖） ----
         * 功能：
         *   自动模式下：风扇运行中按下→强制停止，风扇停止时按下→强制启动
         *   手动模式下：循环切换档位 OFF→LOW→MED→HIGH→OFF
         */
        {
            static uint8_t  pwr_prev = 1;    /* 上一次PA8电平 */
            static uint32_t pwr_tick = 0;    /* 上次按下时间（消抖用） */
            uint8_t pwr_now = HAL_GPIO_ReadPin(BTN_PWR_PORT, BTN_PWR_PIN);

            /* 检测下降沿（按下瞬间）且消抖时间>50ms */
            if (pwr_prev == 1 && pwr_now == 0 && (now - pwr_tick) > 50) {
                pwr_tick = now;
                USART1_Printf("[PA8] press detected, mode=%d fan_ms=%d force=%d\r\n",
                    sys_mode, fan_runtime_ms, force_stopped);

                if (sys_mode == MODE_AUTO) {
                    /* 自动模式：PA8 = 强制开/关风扇 */
                    if (fan_runtime_ms > 0) {
                        /* 风扇正在运行 → 强制停止 */
                        fan_runtime_ms = 0;
                        person_stay_ms = 0;
                        force_stopped = 1;
                        Motor_Disable();    /* 立即停电机，不等200ms周期 */
                        USART1_Printf("[BTN] Fan FORCE STOP\r\n");
                    } else {
                        /* 风扇未运行 → 强制启动，运行FAN_RUNTIME_MS毫秒 */
                        fan_runtime_ms = FAN_RUNTIME_MS;
                        person_stay_ms = 0;
                        force_stopped = 0;
                        person_was_here = 0;
                        USART1_Printf("[BTN] Fan FORCE START\r\n");
                    }
                } else {
                    /* 手动模式：PA8 循环切换档位 OFF→LOW→MED→HIGH→OFF */
                    manual_level++;
                    if (manual_level > MANUAL_LEVEL_MAX)
                        manual_level = 0;

                    manual_pwm = manual_speed_tbl[manual_level];
                    if (manual_level > 0) {
                        manual_fan_on = 1;
                        USART1_Printf("[BTN] Manual %s (%d%%)\r\n",
                            manual_speed_str[manual_level],
                            (int)(manual_pwm * 100 / 9999));
                    } else {
                        manual_fan_on = 0;
                        Motor_Disable();
                        USART1_Printf("[BTN] Manual OFF\r\n");
                    }
                }
            }
            pwr_prev = pwr_now;
        }

        /* ---- 每200ms执行一次的周期任务 ---- */
        if (now - last_tick_200ms >= 200) {
            last_tick_200ms = now;

            /* 1. 读取模式切换按钮（下降沿检测） */
            uint8_t btn_auto_raw   = HAL_GPIO_ReadPin(BTN_AUTO_PORT, BTN_AUTO_PIN);
            uint8_t btn_manual_raw = HAL_GPIO_ReadPin(BTN_MANUAL_PORT, BTN_MANUAL_PIN);

            /* 按下自动模式按钮 → 切换到自动模式 */
            if (btn_auto_last == 1 && btn_auto_raw == 0) {
                if (sys_mode != MODE_AUTO) {
                    /* 模式切换时：清除手动模式所有状态 */
                    manual_fan_on = 0;
                    Motor_Disable();
                    fan_runtime_ms = 0;
                    person_stay_ms = 0;
                    person_was_here = 0;
                    force_stopped = 0;
                    fan_on = 0;
                    current_pwm = 0;
                }
                sys_mode = MODE_AUTO;
                USART1_Printf("\r\n>>> Switch to AUTO mode <<<\r\n");
            }
            btn_auto_last = btn_auto_raw;

            /* 按下手动模式按钮 → 切换到手动模式 */
            if (btn_manual_last == 1 && btn_manual_raw == 0) {
                if (sys_mode != MODE_MANUAL) {
                    /* 模式切换时：关闭自动风扇，清除状态 */
                    Motor_Disable();
                    fan_runtime_ms = 0;
                    manual_fan_on = 0;
                    manual_pwm = 0;
                    fan_on = 0;
                    current_pwm = 0;
                }
                sys_mode = MODE_MANUAL;
                USART1_Printf("\r\n>>> Switch to MANUAL mode <<<\r\n");
            }
            btn_manual_last = btn_manual_raw;

            /* 2. 采集传感器数据 */
            current_temp = Thermistor_GetTemp();                              /* 读取NTC温度 */
            ir_blocked = (HAL_GPIO_ReadPin(IR_THROUGH_PORT, IR_THROUGH_PIN) == GPIO_PIN_SET);

            /* 3. 自动模式核心逻辑
             *
             *  流程：
             *  (1) 红外传感器检测到人 → 开始计时
             *  (2) 停留时间 ≥ 3秒 + 温度 ≥ 23°C → 启动风扇，运行15秒
             *  (3) 15秒内持续根据温度调整转速
             *  (4) 15秒后如果人还在且温度够 → 自动续转
             *  (5) 人离开 → 重置计时，停止风扇
             */
            if (sys_mode == MODE_AUTO) {

                if (ir_blocked) {
                    if (!person_was_here) {
                        person_stay_ms = 0;   /* 首次检测到人：重置计时 */
                    }
                    if (person_stay_ms < PERSON_DETECT_MS) {
                        person_stay_ms += 200;  /* 每200ms累加 */
                    }
                    /* 停留满3秒 + 温度≥23°C + 风扇未运行 → 启动风扇 */
                    if (person_stay_ms >= PERSON_DETECT_MS && fan_runtime_ms == 0
                        && current_temp >= 23.0f) {
                        fan_runtime_ms = FAN_RUNTIME_MS;    /* 设置15秒倒计时 */
                        USART1_Printf("[AUTO] FAN START! Stay=%d T=%.1f\r\n",
                            person_stay_ms, current_temp);
                    }
                    person_was_here = 1;
                } else {
                    person_stay_ms = 0;       /* 人离开，重置计时 */
                    force_stopped = 0;        /* 清除强制停止标志 */
                    person_was_here = 0;      /* 清除检测标记，下次重新检测 */
                }

                /* 管理风扇运行状态 */
                if (fan_runtime_ms > 0 && !force_stopped) {
                    /* 风扇运行中：根据当前温度实时调整转速 */
                    current_pwm = TempToPWM(current_temp);
                    Motor_SetDir(MOTOR_FORWARD);     /* 正转 */
                    Motor_SetSpeed(current_pwm);      /* 设置PWM速度 */
                    Motor_Enable();                   /* 使能电机 */
                    fan_on = 1;

                    if (fan_runtime_ms >= 200)
                        fan_runtime_ms -= 200;        /* 倒计时200ms */
                    else
                        fan_runtime_ms = 0;
                } else {
                    /* 风扇未运行：检查是否需要重新启动 */
                    if (person_was_here && ir_blocked && current_temp >= 23.0f) {
                        /* 人还在 + 温度够 → 无缝续转（倒计时结束后继续） */
                        fan_runtime_ms = FAN_RUNTIME_MS;
                        current_pwm = TempToPWM(current_temp);
                        Motor_SetDir(MOTOR_FORWARD);
                        Motor_SetSpeed(current_pwm);
                        Motor_Enable();
                        fan_on = 1;
                    } else {
                        /* 条件不满足 → 停止风扇 */
                        Motor_Disable();
                        fan_on = 0;
                        current_pwm = 0;
                    }
                }
            }

            /* 4. 手动模式逻辑
             * 串口发送 'M' 或 'm'：切换风扇开/关
             * 默认开启时使用MED档位（80%）
             */
            if (sys_mode == MODE_MANUAL) {
                while (USART1_Available()) {
                    char ch = USART1_ReadByte();
                    if (ch == 'M' || ch == 'm') {
                        manual_fan_on = !manual_fan_on;
                        if (!manual_fan_on) {
                            Motor_Disable();
                            manual_pwm = 0;
                            manual_level = 0;
                        } else {
                            if (manual_level == 0) manual_level = 2;  /* 默认MED档 */
                            manual_pwm = manual_speed_tbl[manual_level];
                        }
                    }
                }

                if (manual_fan_on) {
                    current_pwm = manual_pwm;
                    Motor_SetDir(MOTOR_FORWARD);
                    Motor_SetSpeed(current_pwm);
                    Motor_Enable();
                    fan_on = 1;
                } else {
                    current_pwm = 0;
                    fan_on = 0;
                }
            }

            /* 5. 刷新OLED显示 */
            OLED_Update(current_temp, current_pwm, fan_on, ir_blocked);
        }

        /* 每1秒通过串口上报一次系统数据（便于调试和监测） */
        if (now - last_tick_serial >= 1000) {
            last_tick_serial = now;
            if (sys_mode == MODE_AUTO) {
                USART1_Printf("[AUTO] Temp:%.1fC PWM:%d%% Fan:%s IR:%s Stay:%d/%ds Run:%ds\r\n",
                    current_temp,
                    PwmToPercent(current_pwm),
                    fan_on ? "ON" : "OFF",
                    ir_blocked ? "BLOCK" : "CLEAR",
                    person_stay_ms / 1000,
                    PERSON_DETECT_MS / 1000,
                    fan_runtime_ms / 1000);
            } else {
                USART1_Printf("[MANU] Temp:%.1fC PWM:%d%% Fan:%s\r\n",
                    current_temp,
                    PwmToPercent(current_pwm),
                    manual_fan_on ? "ON" : "OFF");
            }
        }
    }
}

/* ==================== TIM3 系统定时器 ==================== */

TIM_HandleTypeDef htim3;   /* TIM3系统定时器句柄 */

/*
 * TIM3_SystemTick_Init - 配置TIM3为1ms中断定时器
 *
 * 原理：72MHz / 72(预分频) = 1MHz → 计数器每1μs加1
 *       ARR=999 → 1000次计数 = 1ms → 产生溢出中断
 * 用途：提供全局毫秒计数器 g_ms_tick，替代SysTick，避免与HAL库冲突
 */
void TIM3_SystemTick_Init(void)
{
    __HAL_RCC_TIM3_CLK_ENABLE();

    htim3.Instance               = TIM3;
    htim3.Init.Prescaler         = 72 - 1;      /* 72MHz / 72 = 1MHz */
    htim3.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim3.Init.Period            = 1000 - 1;     /* 1MHz / 1000 = 1kHz → 1ms中断 */
    htim3.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim3);

    /* NVIC配置：最高优先级，确保计时准确 */
    HAL_NVIC_SetPriority(TIM3_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(TIM3_IRQn);

    HAL_TIM_Base_Start_IT(&htim3);   /* 启动定时器中断 */
    g_ms_tick = 0;
}

/* ==================== 系统时钟配置 ==================== */

/*
 * SystemClock_Config - 系统时钟源选择与配置
 *
 * 优先方案：HSE(8MHz外部晶振) × PLL(×9) = 72MHz（标准频率）
 * 备选方案：HSI(8MHz内部RC) / 2 × PLL(×16) = 64MHz（无外部晶振时自动降级）
 * 自动检测：如果HSE启动失败（如没有焊接晶振），自动切换到HSI方案
 */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    /* 先尝试 HSE (8MHz) + PLL ×9 = 72MHz */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
    RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    RCC_OscInitStruct.HSIState       = RCC_HSI_ON;
    RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL     = RCC_PLL_MUL9;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        /* HSE启动失败 → 降级到 HSI (8MHz/2 ×16 = 64MHz) */
        RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
        RCC_OscInitStruct.HSEState       = RCC_HSE_OFF;
        RCC_OscInitStruct.HSIState       = RCC_HSI_ON;
        RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSI_DIV2;
        RCC_OscInitStruct.PLL.PLLMUL     = RCC_PLL_MUL16;   /* 4MHz ×16 = 64MHz */
        if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
            Error_Handler();   /* 两种时钟源都失败，进入死循环 */
    }

    /* 配置总线时钟分频：AHB=SYSCLK, APB1=SYSCLK/2, APB2=SYSCLK */
    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                     | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
        Error_Handler();
}

/*
 * Error_Handler - 错误处理
 * 关闭所有中断后进入死循环，LED或串口可从此处扩展
 */
void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}
