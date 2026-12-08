/* uart_hc05.c
 * UART1 driver for the HC-05 (PB0 = U1Rx, PB1 = U1Tx), 9600 8N1.
 * Needs only tm4c123gh6pm.h (register definitions), no TivaWare.
 *
 * NOTE: Ensure your external startup file places UART1_Handler in the
 * UART1 slot (Vector 22, IRQ 6) of the interrupt vector table.
 */
#include <stddef.h>
#include "tm4c123gh6pm.h"
#include "uart_hc05.h"

/* ---- bit masks (named here so the code does not depend on header version) ---- */
#define U1_FR_TXFF      0x20u       /* TX FIFO full                         */
#define U1_FR_RXFE      0x10u       /* RX FIFO empty                        */
#define U1_LCRH_8N1_FEN 0x70u       /* WLEN = 8 bits (0x60) | FIFO enable   */
#define U1_CTL_ENABLE   0x301u      /* UARTEN | TXE | RXE                   */
#define U1_INT_RX       0x10u       /* receive interrupt                    */
#define U1_INT_TX       0x20u       /* transmit interrupt                   */
#define U1_INT_RT       0x40u       /* receive time-out interrupt           */
#define U1_DR_ERRORS    0xF00u      /* overrun/break/parity/framing flags   */
#define U1_IRQ_BIT      (1u << 6)   /* UART1 = IRQ 6                        */

/* ---- baud-rate divisor: BRD = SYSCLK / (16 * baud), as 16.6 fixed point ----
 * BRD64 = round(BRD * 64);  IBRD = BRD64 >> 6;  FBRD = BRD64 & 63
 *   16 MHz: IBRD = 104, FBRD = 11
 *   80 MHz: IBRD = 520, FBRD = 53                                          */
#define BRD64   (((SYSCLK_HZ * 8u) / UART1_BAUD + 1u) / 2u)

/* ---- ring buffers (single producer / single consumer) ----
 * RX: ISR writes rxHead, main() writes rxTail.
 * TX: main() writes txHead; txTail is written by TxFill(), which only runs
 *     in the ISR or in TxKick() while the UART1 IRQ is disabled, so the two
 *     never run at the same time. */
static volatile uint8_t  rxBuf[UART1_RX_BUF_SIZE];
static volatile uint32_t rxHead = 0;
static volatile uint32_t rxTail = 0;
static volatile uint32_t rxOverflow = 0;

static volatile uint8_t  txBuf[UART1_TX_BUF_SIZE];
static volatile uint32_t txHead = 0;
static volatile uint32_t txTail = 0;
static volatile uint32_t txOverflow = 0;

void UART1_Init(void)
{
    /* clocks for UART1 and GPIO Port B, then wait until they are ready */
    SYSCTL_RCGCUART_R |= 0x02u;
    SYSCTL_RCGCGPIO_R |= 0x02u;
    while ((SYSCTL_PRUART_R & 0x02u) == 0u) {}
    while ((SYSCTL_PRGPIO_R & 0x02u) == 0u) {}

    /* PB0 / PB1 -> alternate function 1 (U1Rx / U1Tx), digital */
    GPIO_PORTB_AMSEL_R &= ~0x03u;
    GPIO_PORTB_AFSEL_R |=  0x03u;
    GPIO_PORTB_PCTL_R   = (GPIO_PORTB_PCTL_R & 0xFFFFFF00u) | 0x00000011u;
    GPIO_PORTB_DEN_R   |=  0x03u;

    /* UART configuration (UART must be disabled while changing it) */
    UART1_CTL_R  &= ~0x01u;
    UART1_IBRD_R  = BRD64 >> 6;
    UART1_FBRD_R  = BRD64 & 0x3Fu;
    UART1_LCRH_R  = U1_LCRH_8N1_FEN;        /* must be written after IBRD/FBRD */
    UART1_CC_R    = 0x0u;                   /* clock source = system clock     */

    /* FIFO levels: RX interrupt at 1/8 full (2 bytes),
     *              TX interrupt when the FIFO is at or below 1/2 (8 bytes) */
    UART1_IFLS_R  = 0x02u;

    /* RX interrupt + RX time-out (so a single byte is not left in the FIFO).
     * The TX interrupt is only switched on while there is data to send.   */
    UART1_ICR_R   = 0x7FFu;
    UART1_IM_R    = U1_INT_RX | U1_INT_RT;

    /* NVIC: UART1 is IRQ 6, priority field is PRI1 bits 23:21 (priority 3) */
    NVIC_PRI1_R   = (NVIC_PRI1_R & 0xFF00FFFFu) | (3u << 21);
    NVIC_EN0_R    = U1_IRQ_BIT;

    UART1_CTL_R  |= U1_CTL_ENABLE;
}

/* -------------------------------------------------------------- transmit -- */

/* Move bytes from the TX ring buffer into the hardware FIFO until the FIFO is
 * full or the buffer is empty. The TX interrupt stays on only while bytes are
 * still waiting in the buffer. */
static void TxFill(void)
{
    while (((UART1_FR_R & U1_FR_TXFF) == 0u) && (txTail != txHead))
    {
        UART1_DR_R = txBuf[txTail];
        txTail = (txTail + 1u) & (UART1_TX_BUF_SIZE - 1u);
    }

    if (txTail != txHead) UART1_IM_R |=  U1_INT_TX;
    else                  UART1_IM_R &= ~U1_INT_TX;
}

/* Start / continue transmission from main(). The UART1 IRQ is paused so the
 * ISR cannot run TxFill() at the same time; a pending interrupt is not lost,
 * it fires when the IRQ is enabled again. */
static void TxKick(void)
{
    NVIC_DIS0_R = U1_IRQ_BIT;
    TxFill();
    NVIC_EN0_R  = U1_IRQ_BIT;
}

/* Copy n bytes into the TX ring buffer (drop + count if full), then kick. */
static void TxPut(const char *p, uint32_t n)
{
    while (n--)
    {
        uint32_t next = (txHead + 1u) & (UART1_TX_BUF_SIZE - 1u);
        if (next == txTail)
        {
            txOverflow += n + 1u;                   /* this byte and the rest */
            break;
        }
        txBuf[txHead] = (uint8_t)*p++;
        txHead = next;
    }
    TxKick();
}

void UART1_OutChar(char c)
{
    TxPut(&c, 1u);
}

void UART1_OutString(const char *s)
{
    uint32_t n = 0u;
    while (s[n]) n++;
    TxPut(s, n);
}

void UART1_OutDec(int32_t n)
{
    char     tmp[12];
    uint32_t i = 12u;
    uint32_t u;

    if (n < 0) u = (uint32_t)(-(n + 1)) + 1u;       /* safe for INT32_MIN */
    else       u = (uint32_t)n;

    do { tmp[--i] = (char)('0' + (u % 10u)); u /= 10u; } while (u);
    if (n < 0) tmp[--i] = '-';

    TxPut(&tmp[i], 12u - i);
}

uint32_t UART1_TxOverflows(void)
{
    return txOverflow;
}

/* ------------------------------------------------------------------ ISR -- */
void UART1_Handler(void)
{
    uint32_t mis = UART1_MIS_R;                     /* masked interrupt status */

    if (mis & (U1_INT_RX | U1_INT_RT))
    {
        UART1_ICR_R = (U1_INT_RX | U1_INT_RT);      /* clear first, then drain */

        while ((UART1_FR_R & U1_FR_RXFE) == 0u)
        {
            uint32_t d = UART1_DR_R;
            if (d & U1_DR_ERRORS) continue;         /* drop corrupted byte */

            uint32_t next = (rxHead + 1u) & (UART1_RX_BUF_SIZE - 1u);
            if (next != rxTail)
            {
                rxBuf[rxHead] = (uint8_t)d;
                rxHead = next;
            }
            else
            {
                rxOverflow++;                       /* buffer full: drop   */
            }
        }
    }

    if (mis & U1_INT_TX)
    {
        UART1_ICR_R = U1_INT_TX;
        TxFill();                                   /* refill the FIFO     */
    }
}

/* -------------------------------------------------------------- receive -- */
bool UART1_GetChar(uint8_t *c)
{
    if (rxTail == rxHead) return false;
    *c = rxBuf[rxTail];
    rxTail = (rxTail + 1u) & (UART1_RX_BUF_SIZE - 1u);
    return true;
}

/* Non-blocking line reader. Call it from the main loop.
 * Returns a pointer to a NUL-terminated line (without '\r' / '\n') when a
 * complete line has arrived, otherwise NULL. The pointer is valid until the
 * next call. Empty lines and lines longer than UART1_LINE_MAX-1 are dropped. */
const char *UART1_PollLine(void)
{
    static char     line[UART1_LINE_MAX];
    static uint32_t len = 0u;
    static bool     tooLong = false;
    uint8_t         c;

    while (UART1_GetChar(&c))
    {
        if (c == '\r') continue;

        if (c == '\n')
        {
            bool ok = (len > 0u) && !tooLong;
            line[len] = '\0';
            len = 0u;
            tooLong = false;
            if (ok) return line;
            continue;
        }

        if (len < (UART1_LINE_MAX - 1u)) line[len++] = (char)c;
        else                             tooLong = true;
    }
    return NULL;
}

void UART1_FlushRx(void)
{
    rxTail = rxHead;
}

uint32_t UART1_RxOverflows(void)
{
    return rxOverflow;
}