#ifndef GPIO_H
#define GPIO_H

#include <stdint.h>

/* Set to 1 for active-LOW.
 * Set to 0 if your relay module turns ON when IN is driven HIGH. */
#define RELAY_ACTIVE_LOW        1U

/* Set to 1 for a Normally-Open (NO) switch
 * Set to 0 if using a Normally-Closed (NC) switch. */
#define DOOR_CLOSED_WHEN_LOW    1U

/* Pins GPIO Port A */
#define LAMP_RELAY_PIN          (1U << 2)   /* PA2:0x04*/
#define PLUG_RELAY_PIN          (1U << 3)   /* PA3:0x08*/
#define DOOR_SWITCH_PIN         (1U << 4)   /* PA4:0x10*/

/* Logical states */
typedef enum {
    DOOR_CLOSED = 0U,
    DOOR_OPEN   = 1U
} DoorState_t;

/* --------------------------------------------------------------------------
 * Public Function Prototypes
 * -------------------------------------------------------------------------- */

/* Initializes Port A pins: PA2 & PA3 as digital outputs (relays OFF),
and PA4 as a digital input with internal weak pull-up enabled.*/
void GPIO_Init(void);

/* Turns the lamp relay ON (1) or OFF (0).*/
void GPIO_SetLamp(uint8_t on);

/* Returns current lamp relay state: 1 = ON, 0 = OFF.*/
uint8_t GPIO_GetLampState(void);

/* Turns the power plug relay ON (1) or OFF (0).*/
void GPIO_SetPlug(uint8_t on);

/* Returns current plug relay state: 1 = ON, 0 = OFF.*/
uint8_t GPIO_GetPlugState(void);

/* Reads the current magnetic door switch state (DOOR_OPEN or DOOR_CLOSED).*/
DoorState_t GPIO_ReadDoor(void);

/* Optional: Enables both-edge interrupts on PA4 (GPIO Port A, IRQ 0) to flag door state transitions automatically.*/
void GPIO_DoorInterruptInit(void);

/* Returns 1 if a PA4 edge interrupt occurred since last clear, else 0.*/
uint8_t GPIO_IsDoorChanged(void);

/*Clears the software door-change flag set by GPIOA_Handler. */
void GPIO_ClearDoorChangedFlag(void);

#endif