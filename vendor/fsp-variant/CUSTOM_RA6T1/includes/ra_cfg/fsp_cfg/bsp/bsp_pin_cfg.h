/* generated configuration header file - do not edit */
#ifndef BSP_PIN_CFG_H_
#define BSP_PIN_CFG_H_
#include "r_ioport.h"

/* Common macro for FSP header files. There is also a corresponding FSP_FOOTER macro at the end of this file. */
FSP_HEADER

/* Named pins on the custom R7FA6T1AD3CFM board. */
#define FAULT_LED     (BSP_IO_PORT_01_PIN_06) /* P106 */
#define FOOTSWITCH    (BSP_IO_PORT_04_PIN_10) /* P410, IRQ5, low = depressed */
#define PI_FOOTSWITCH (BSP_IO_PORT_02_PIN_07) /* P207, output to Raspberry Pi */
#define TEMP_OS       (BSP_IO_PORT_04_PIN_09) /* P409, LM75BD OS (overtemp) input */
#define PI_TEMP_OS    (BSP_IO_PORT_01_PIN_12) /* P112, output to Raspberry Pi */
#define PI_SOUNDER    (BSP_IO_PORT_01_PIN_01) /* P101, sounder cmd from Raspberry Pi (CH10) */
#define SOUNDER       (BSP_IO_PORT_04_PIN_07) /* P407, drives the buzzer */
#define PI_PWM        (BSP_IO_PORT_01_PIN_04) /* P104, GTIOC1B, PWM from Pi (CH11) */
#define PI_TREAT_EN   (BSP_IO_PORT_01_PIN_11) /* P111, mode from Pi (Pi-inverted): HIGH=Bipolar LOW=Monopolar (CH8) */
#define PI_EN         (BSP_IO_PORT_02_PIN_00) /* P200, master enable from Pi: high=Enabled (CH9) */
#define RLY           (BSP_IO_PORT_04_PIN_08) /* P408, relay output (inverse of PiTreatEn) */
#define SD            (BSP_IO_PORT_01_PIN_02) /* P102, power-stage shutdown: LOW=run HIGH=shutdown */
#define HVDC          (BSP_IO_PORT_00_PIN_14) /* P014, HV DC enable: HIGH=on LOW=off */

extern const ioport_cfg_t g_bsp_pin_cfg; /* R7FA6T1AD3CFM.pincfg */

/* Common macro for FSP header files. There is also a corresponding FSP_HEADER macro at the top of this file. */
FSP_FOOTER

#endif /* BSP_PIN_CFG_H_ */
