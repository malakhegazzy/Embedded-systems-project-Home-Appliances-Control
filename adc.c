<<<<<<< HEAD
#include "adc.h"
#include "tm4c123gh6pm.h"

void ADC0_Init_PE3(void)
{
    SYSCTL_RCGCADC_R  |= (1U << 0);
    SYSCTL_RCGCGPIO_R |= (1U << 4);
    while ((SYSCTL_PRADC_R & (1U << 0)) == 0U) {}
    while ((SYSCTL_PRGPIO_R & (1U << 4)) == 0U) {}

    GPIO_PORTE_DIR_R   &= ~(1U << 3);
    GPIO_PORTE_AFSEL_R |=  (1U << 3);
    GPIO_PORTE_DEN_R   &= ~(1U << 3);
    GPIO_PORTE_AMSEL_R |=  (1U << 3);

    ADC0_ACTSS_R  &= ~(1U << 3);
    ADC0_SAC_R     = 0x06U;
    ADC0_EMUX_R   &= ~0xF000U;
    ADC0_SSMUX3_R  = 0x00U;
    ADC0_SSCTL3_R  = 0x06U;
    ADC0_ACTSS_R  |= (1U << 3);
}

uint32_t ADC0_ReadRaw_PE3(void)
{
    uint32_t result;
    ADC0_PSSI_R = (1U << 3);
    while ((ADC0_RIS_R & (1U << 3)) == 0U) {}
    result = (ADC0_SSFIFO3_R & 0xFFFU);
    ADC0_ISC_R = (1U << 3);
    return result;
}

int32_t LM35_ReadTempTenthsC(void)
{
    uint32_t sum = 0;
    uint32_t i;
    for (i = 0; i < 4U; i++)
    {
        sum += ADC0_ReadRaw_PE3();
    }
    uint32_t avgAdc = sum / 4U;
    return (int32_t)((avgAdc * 3300UL + 2047UL) / 4095UL);
}

float LM35_ReadTempC(void)
{
    return (float)LM35_ReadTempTenthsC() / 10.0f;
=======
#include "adc.h"
#include "tm4c123gh6pm.h"

void ADC0_Init_PE3(void)
{
    SYSCTL_RCGCADC_R  |= (1U << 0);
    SYSCTL_RCGCGPIO_R |= (1U << 4);
    while ((SYSCTL_PRADC_R & (1U << 0)) == 0U) {}
    while ((SYSCTL_PRGPIO_R & (1U << 4)) == 0U) {}

    GPIO_PORTE_DIR_R   &= ~(1U << 3);
    GPIO_PORTE_AFSEL_R |=  (1U << 3);
    GPIO_PORTE_DEN_R   &= ~(1U << 3);
    GPIO_PORTE_AMSEL_R |=  (1U << 3);

    ADC0_ACTSS_R  &= ~(1U << 3);
    ADC0_SAC_R     = 0x06U;
    ADC0_EMUX_R   &= ~0xF000U;
    ADC0_SSMUX3_R  = 0x00U;
    ADC0_SSCTL3_R  = 0x06U;
    ADC0_ACTSS_R  |= (1U << 3);
}

uint32_t ADC0_ReadRaw_PE3(void)
{
    uint32_t result;
    ADC0_PSSI_R = (1U << 3);
    while ((ADC0_RIS_R & (1U << 3)) == 0U) {}
    result = (ADC0_SSFIFO3_R & 0xFFFU);
    ADC0_ISC_R = (1U << 3);
    return result;
}

int32_t LM35_ReadTempTenthsC(void)
{
    uint32_t sum = 0;
    uint32_t i;
    for (i = 0; i < 4U; i++)
    {
        sum += ADC0_ReadRaw_PE3();
    }
    uint32_t avgAdc = sum / 4U;
    return (int32_t)((avgAdc * 3300UL + 2047UL) / 4095UL);
}

float LM35_ReadTempC(void)
{
    return (float)LM35_ReadTempTenthsC() / 10.0f;
>>>>>>> 1b8029d4036885a6fb02762ccd2dd0a75831e030
}