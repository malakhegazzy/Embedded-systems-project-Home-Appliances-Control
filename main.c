#include <stdint.h>
#include <intrinsics.h>
#include "tm4c123gh6pm.h"
#include "gpio.h"
#include "systick.h"

/* --------------------------------------------------------------------------
 * LaunchPad Visual Indicators & Buttons (Port F)
 * -------------------------------------------------------------------------- */
#define LED_GREEN_PIN       (1U << 3)   /* PF3: ON when Plug Relay is energized */
#define SW1_PIN             (1U << 4)   /* PF4: Manual toggle / pause button    */

#define PORTF_USED_PINS     (LED_GREEN_PIN | SW1_PIN)
#define CYCLE_INTERVAL_MS   3000U       /* 3 seconds ON, 3 seconds OFF          */
#define DEBOUNCE_MS         50U

/* --------------------------------------------------------------------------
 * Local Prototypes
 * -------------------------------------------------------------------------- */
static void PortF_TestInit(void);
static void SetPlugAndLed(uint8_t state);

/* --------------------------------------------------------------------------
 * Main Entry Point
 * -------------------------------------------------------------------------- */
int main(void)
{
    uint32_t lastCycleMs   = 0U;
    uint32_t lastBtnMs     = 0U;
    uint8_t  sw1Prev       = 0U;
    uint8_t  autoCycle     = 1U;        /* 1 = Auto 3s switching, 0 = Manual    */
    uint8_t  currentRelay  = 0U;

    /* 1. Initialize GPIO driver (PA3 configured as digital output) and SysTick */
    GPIO_Init();
    Timer_Init();
    PortF_TestInit();

    /* 2. Enable Cortex-M4 global interrupts for SysTick */
    __enable_interrupt();

    /* 3. Ensure relay starts safely in the de-energized (OFF) state */
    SetPlugAndLed(0U);
    lastCycleMs = Timer_GetMs();

    while (1) {
        uint32_t now = Timer_GetMs();

        /* --- Mode 1: Automated 3-Second Alternating Test --- */
        if ((autoCycle != 0U) && ((now - lastCycleMs) >= CYCLE_INTERVAL_MS)) {
            lastCycleMs += CYCLE_INTERVAL_MS;
            currentRelay = (currentRelay == 0U) ? 1U : 0U;
            SetPlugAndLed(currentRelay);
        }

        /* --- Mode 2: Manual SW1 Override (Switches mode and toggles state) --- */
        uint8_t sw1Now = ((GPIO_PORTF_DATA_R & SW1_PIN) == 0U) ? 1U : 0U;
        if ((sw1Now != sw1Prev) && ((now - lastBtnMs) >= DEBOUNCE_MS)) {
            lastBtnMs = now;
            if ((sw1Now == 1U) && (sw1Prev == 0U)) {
                /* Pressing SW1 stops auto-cycle and toggles the relay */
                autoCycle    = 0U;
                currentRelay = (currentRelay == 0U) ? 1U : 0U;
                SetPlugAndLed(currentRelay);
            }
            sw1Prev = sw1Now;
        }
    }
}

/* --------------------------------------------------------------------------
 * Helper Functions
 * -------------------------------------------------------------------------- */
static void PortF_TestInit(void)
{
    SYSCTL_RCGCGPIO_R |= 0x20U;             /* Enable clock to Port F */
    while ((SYSCTL_PRGPIO_R & 0x20U) == 0U) {
        /* Wait for clock ready */
    }

    GPIO_PORTF_AMSEL_R &= ~PORTF_USED_PINS;
    GPIO_PORTF_PCTL_R  &= ~0x000F0000U;
    GPIO_PORTF_AFSEL_R &= ~PORTF_USED_PINS;

    GPIO_PORTF_DIR_R   |= LED_GREEN_PIN;    /* PF3 is output */
    GPIO_PORTF_DIR_R   &= ~SW1_PIN;         /* PF4 is input  */
    GPIO_PORTF_PUR_R   |= SW1_PIN;          /* Weak pull-up  */
    GPIO_PORTF_DEN_R   |= PORTF_USED_PINS;

    GPIO_PORTF_DATA_R  &= ~LED_GREEN_PIN;
}

static void SetPlugAndLed(uint8_t state)
{
    GPIO_SetPlug(state);

    if (state != 0U) {
        GPIO_PORTF_DATA_R |= LED_GREEN_PIN;   /* Green LED ON when relay ON   */
    } else {
        GPIO_PORTF_DATA_R &= ~LED_GREEN_PIN;  /* Green LED OFF when relay OFF */
    }
}