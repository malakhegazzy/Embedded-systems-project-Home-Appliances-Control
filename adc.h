<<<<<<< HEAD
#ifndef ADC_H
#define ADC_H

#include <stdint.h>

void ADC0_Init_PE3(void);
uint32_t ADC0_ReadRaw_PE3(void);
int32_t LM35_ReadTempTenthsC(void);
float LM35_ReadTempC(void);

=======
#ifndef ADC_H
#define ADC_H

#include <stdint.h>

void ADC0_Init_PE3(void);
uint32_t ADC0_ReadRaw_PE3(void);
int32_t LM35_ReadTempTenthsC(void);
float LM35_ReadTempC(void);

>>>>>>> 1b8029d4036885a6fb02762ccd2dd0a75831e030
#endif /* ADC_H */