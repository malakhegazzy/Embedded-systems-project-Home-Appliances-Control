#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <intrinsics.h>     /* IAR intrinsic for __enable_interrupt() */

#include "gpio.h"
#include "UART.h"
#include "adc.h"
#include "systick.h"

#define TEMP_REPORT_PERIOD_MS   1000U
#define DOOR_DEBOUNCE_MS        50U
#define DEFAULT_TEMP_LIMIT_C    30
#define TX_MSG_BUFFER_SIZE      96U
#define RX_CMD_BUFFER_SIZE      64U

volatile int32_t     g_tempLimitC     = DEFAULT_TEMP_LIMIT_C;
volatile uint8_t     g_alarmState     = 0U;
volatile int32_t     g_lastTempTenths = 0;
volatile DoorState_t g_doorState      = DOOR_CLOSED;

static void StripLineEndings(char *str);
static void CheckTempAlarm(int32_t tempTenths);
static void SendTemperature(int32_t tempTenths);
static void SendDoorState(DoorState_t state);
static void SendStatus(void);
static void ProcessCommand(char *cmd);

int main(void)
{
    uint32_t lastTempMs        = 0U;
    uint32_t doorDebounceStart = 0U;
    uint8_t  doorDebounceBusy  = 0U;

    /* 1. Initialize hardware drivers */
    GPIO_Init();
    GPIO_DoorInterruptInit();   /* PA4 edge interrupt */
    UART1_Init();               /* PB0/PB1 at 9600 baud, 8N1 */
    ADC0_Init_PE3();            /* PE3 (AIN0) for LM35 sensor */
    Timer_Init();               /* SysTick 1 ms periodic tick */

    /* 2. Sample initial sensor states before entering event loop */
    g_doorState      = GPIO_ReadDoor();
    g_lastTempTenths = LM35_ReadTempTenthsC();

    /* 3. Enable Cortex-M4 global interrupts */
    __enable_interrupt();

    lastTempMs = Timer_GetMs();

    while (1) {
        uint32_t now = Timer_GetMs();

        /* --- Task 1: Incoming Bluetooth Commands --- */
        const char *rawCmd = UART1_PollLine();
        if (rawCmd != NULL) {
            char cmdBuf[RX_CMD_BUFFER_SIZE];
            strncpy(cmdBuf, rawCmd, sizeof(cmdBuf) - 1U);
            cmdBuf[sizeof(cmdBuf) - 1U] = '\0';
            StripLineEndings(cmdBuf);

            if (cmdBuf[0] != '\0') {
                ProcessCommand(cmdBuf);
            }
        }

        /* --- Task 2: Door Switch Debouncing (interrupt + polling fallback) --- */
        if ((GPIO_IsDoorChanged() != 0U) ||
            ((doorDebounceBusy == 0U) && (GPIO_ReadDoor() != g_doorState))) {
            GPIO_ClearDoorChangedFlag();
            doorDebounceStart = now;
            doorDebounceBusy  = 1U;
        }

        if ((doorDebounceBusy != 0U) && ((now - doorDebounceStart) >= DOOR_DEBOUNCE_MS)) {
            DoorState_t settledState = GPIO_ReadDoor();
            doorDebounceBusy = 0U;

            if (settledState != g_doorState) {
                g_doorState = settledState;
                SendDoorState(g_doorState);
            }
        }

        /* --- Task 3: 1-Second Periodic Temperature Sampling & Alarm --- */
        if ((now - lastTempMs) >= TEMP_REPORT_PERIOD_MS) {
            lastTempMs = now;

            g_lastTempTenths = LM35_ReadTempTenthsC();
            SendTemperature(g_lastTempTenths);
            CheckTempAlarm(g_lastTempTenths);
        }
    }
}

static void StripLineEndings(char *str)
{
    size_t len = strlen(str);
    while ((len > 0U) && ((str[len - 1U] == '\n') || (str[len - 1U] == '\r') || (str[len - 1U] == ' '))) {
        str[len - 1U] = '\0';
        len--;
    }
}

static void CheckTempAlarm(int32_t tempTenths)
{
    int32_t limitTenths = g_tempLimitC * 10;

    if ((tempTenths > limitTenths) && (g_alarmState == 0U)) {
        g_alarmState = 1U;
        UART1_OutString("ALARM:1\n");
    } else if ((tempTenths <= limitTenths) && (g_alarmState != 0U)) {
        g_alarmState = 0U;
        UART1_OutString("ALARM:0\n");
    }
}

static void SendTemperature(int32_t tempTenths)
{
    char txBuf[TX_MSG_BUFFER_SIZE];
    int32_t absVal   = (tempTenths < 0) ? -tempTenths : tempTenths;
    const char *sign = (tempTenths < 0) ? "-" : "";

    snprintf(txBuf, sizeof(txBuf), "TEMP:%s%ld.%ld\n",
             sign, (long)(absVal / 10), (long)(absVal % 10));
    UART1_OutString(txBuf);
}

static void SendDoorState(DoorState_t state)
{
    if (state == DOOR_OPEN) {
        UART1_OutString("DOOR:OPEN\n");
    } else {
        UART1_OutString("DOOR:CLOSED\n");
    }
}

static void SendStatus(void)
{
    char txBuf[TX_MSG_BUFFER_SIZE];
    int32_t absVal      = (g_lastTempTenths < 0) ? -g_lastTempTenths : g_lastTempTenths;
    const char *sign    = (g_lastTempTenths < 0) ? "-" : "";
    const char *doorStr = (g_doorState == DOOR_OPEN) ? "OPEN" : "CLOSED";

    snprintf(txBuf, sizeof(txBuf),
             "STATUS:LAMP=%u,PLUG=%u,DOOR=%s,TEMP=%s%ld.%ld,ALARM=%u\n",
             (unsigned int)GPIO_GetLampState(),
             (unsigned int)GPIO_GetPlugState(),
             doorStr,
             sign, (long)(absVal / 10), (long)(absVal % 10),
             (unsigned int)g_alarmState);
    UART1_OutString(txBuf);
}

static void ProcessCommand(char *cmd)
{
    char txBuf[TX_MSG_BUFFER_SIZE];

    if (strcmp(cmd, "LAMP:1") == 0) {
        GPIO_SetLamp(1U);
        UART1_OutString("ACK:LAMP:1\n");
    } else if (strcmp(cmd, "LAMP:0") == 0) {
        GPIO_SetLamp(0U);
        UART1_OutString("ACK:LAMP:0\n");
    } else if (strcmp(cmd, "PLUG:1") == 0) {
        GPIO_SetPlug(1U);
        UART1_OutString("ACK:PLUG:1\n");
    } else if (strcmp(cmd, "PLUG:0") == 0) {
        GPIO_SetPlug(0U);
        UART1_OutString("ACK:PLUG:0\n");
    } else if (strcmp(cmd, "ALL:1") == 0) {
        GPIO_SetLamp(1U);
        GPIO_SetPlug(1U);
        UART1_OutString("ACK:ALL:1\n");
    } else if (strcmp(cmd, "ALL:0") == 0) {
        GPIO_SetLamp(0U);
        GPIO_SetPlug(0U);
        UART1_OutString("ACK:ALL:0\n");
    } else if (strcmp(cmd, "DOOR?") == 0) {
        SendDoorState(g_doorState);
    } else if (strncmp(cmd, "LIMIT:", 6U) == 0) {
        char *endPtr = NULL;
        long newLimit = strtol(&cmd[6], &endPtr, 10);

        if ((endPtr != &cmd[6]) && (*endPtr == '\0')) {
            g_tempLimitC = (int32_t)newLimit;
            snprintf(txBuf, sizeof(txBuf), "ACK:LIMIT:%ld\n", newLimit);
            UART1_OutString(txBuf);
            CheckTempAlarm(g_lastTempTenths);
        }
    } else if (strcmp(cmd, "STATUS?") == 0) {
        SendStatus();
    }
}