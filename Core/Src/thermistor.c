#include "thermistor.h"
#include "main.h"
#include <math.h>

static ADC_HandleTypeDef hadc1;  /* ADC1句柄 */

/*
 * Thermistor_Init - ADC初始化
 * 配置ADC1通道0（PA0），单次转换模式，采样时间239.5个周期。
 * 电路接法：3.3V → NTC热敏电阻 → PA0 → 10kΩ固定电阻 → GND
 * 温度升高 → NTC阻值下降 → PA0分压升高 → ADC值增大
 */
void Thermistor_Init(void)
{
    ADC_ChannelConfTypeDef sConfig = {0};

    /* 使能ADC1和GPIOA时钟 */
    __HAL_RCC_ADC1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    /* ADC1基础配置：单通道、单次转换、软件触发、右对齐 */
    hadc1.Instance = ADC1;
    hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 1;
    HAL_ADC_Init(&hadc1);

    /* 配置ADC通道0，采样时间239.5周期（较长采样时间提高精度） */
    sConfig.Channel = THERMISTOR_ADC_CHANNEL;
    sConfig.Rank = ADC_REGULAR_RANK_1;
    sConfig.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
    HAL_ADC_ConfigChannel(&hadc1, &sConfig);
}

/*
 * Thermistor_ReadADC - 读取一次ADC值
 * 启动ADC转换 → 等待完成 → 读取12位ADC值（0~4095）
 */
static uint16_t Thermistor_ReadADC(void)
{
    uint16_t adc_val = 0;
    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK)
        adc_val = HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1);
    return adc_val;
}

/*
 * Thermistor_GetTemp - 从ADC值换算温度
 *
 * 原理：
 * 1. ADC值 → NTC电阻值：R_ntc = 10k * ADC / (4095 - ADC)
 * 2. 电阻值 → 开尔文温度：B = 3950, T = 1 / (1/298.15 + ln(R/10000)/3950)
 * 3. 开尔文 → 摄氏度：减去 273.15
 * 4. 校准修正：再减5°C补偿固定电阻偏差
 *
 * 特殊处理：ADC=0视为开路（返回高温保护），ADC>=4095视为短路
 */
float Thermistor_GetTemp(void)
{
    uint16_t adc = Thermistor_ReadADC();
    if (adc == 0) return 99.9f;     /* 开路保护，返回异常高温 */
    if (adc >= 4095) return -20.0f;  /* 短路保护，返回异常低温 */

    /* Steinhart-Hart简化公式：NTC电阻→温度 */
    float R = 10000.0f * (float)adc / (4095.0f - (float)adc);
    float T = 1.0f / (1.0f / 298.15f + 1.0f / 3950.0f * (float)log(R / 10000.0f));
    return T - 273.15f - 5.0f;  /* 开尔文→摄氏度，并校准偏移 */
}
