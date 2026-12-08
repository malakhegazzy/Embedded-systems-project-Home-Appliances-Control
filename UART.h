/* uart_hc05.h
 * UART1 driver for the HC-05 Bluetooth module on the TM4C123GH6PM
 *
 *   HC-05 TXD -> PB0 (U1Rx)
 *   HC-05 RXD -> PB1 (U1Tx)
 *   9600 baud, 8 data bits, no parity, 1 stop bit
 *
 * Receive  : interrupt driven, bytes go into a ring buffer
 * Transmit : interrupt driven through a ring buffer. The UART1_Out...()
 *            functions never wait: they copy the data into the buffer and
 *            return; the ISR feeds the hardware FIFO. If the buffer is full
 *            the excess bytes are dropped and counted (UART1_TxOverflows).
 *
 * Call the transmit functions from main() only (not from other ISRs).
 */
#ifndef UART_HC05_H
#define UART_HC05_H

#include <stdint.h>
#include <stdbool.h>

/* System clock in Hz. Must match the real clock of your project:
 *   16 MHz = reset default (PIOSC), no PLL
 *   80 MHz = if you call a PLL_Init() before UART1_Init()          */
#ifndef SYSCLK_HZ
#define SYSCLK_HZ           16000000u
#endif

#define UART1_BAUD          9600u
#define UART1_RX_BUF_SIZE   128u    /* must be a power of 2                */
#define UART1_TX_BUF_SIZE   256u    /* must be a power of 2                */
#define UART1_LINE_MAX      48u     /* longest command line, incl. '\0'    */

/* Setup & ISR (register UART1_Handler at Vector 22 / IRQ 6 in startup file) */
void UART1_Init(void);
void UART1_Handler(void);

/* Transmit (non-blocking) */
void UART1_OutChar(char c);
void UART1_OutString(const char *s);
void UART1_OutDec(int32_t n);               /* prints a signed decimal    */
uint32_t UART1_TxOverflows(void);           /* bytes dropped (buffer full) */

/* Receive */
bool        UART1_GetChar(uint8_t *c);      /* false if no byte waiting   */
const char *UART1_PollLine(void);           /* see uart_hc05.c            */
void        UART1_FlushRx(void);
uint32_t    UART1_RxOverflows(void);        /* bytes dropped (buffer full) */

#endif /* UART_HC05_H */