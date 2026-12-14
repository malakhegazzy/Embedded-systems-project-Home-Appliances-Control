#ifndef ADC_H
#define ADC_H

#include <stdint.h>

void     ADC0_Init_PE3(void);
uint32_t ADC0_ReadRaw_PE3(void);
int32_t  LM35_ReadTempTenthsC(void);
float    LM35_ReadTempC(void);

#endif /* ADC_H */