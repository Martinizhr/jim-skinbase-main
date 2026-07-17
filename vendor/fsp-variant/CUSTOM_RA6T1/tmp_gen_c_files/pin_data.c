/* generated pin source file - do not edit */
#include "bsp_api.h"
#include "r_ioport_api.h"

const ioport_pin_cfg_t g_bsp_pin_cfg_data[] =
{
    /* P106 - Fault light (used here as the "hello world" blink LED). */
    { .pin = BSP_IO_PORT_01_PIN_06, .pin_cfg = ((uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT
              | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW) },
    /* P400 = GTIOC6A = RH, P401 = GTIOC6B = LH, P500 = GTIOC11A = PWM-DAC.
       These three "signal" pins boot as GPIO output LOW (safe-off): the firmware
       only re-muxes them to their GPT peripheral function once PiEN (P200) is read
       HIGH (see signals_set_enabled() in main.c). This guarantees no LH/RH/DAC is
       generated before the master enable is checked. P400/P401 are 5 V tolerant
       and need middle drive when driven by the GPT. */
    { .pin = BSP_IO_PORT_04_PIN_00, .pin_cfg = ((uint32_t) IOPORT_CFG_DRIVE_MID
              | (uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW) },
    { .pin = BSP_IO_PORT_04_PIN_01, .pin_cfg = ((uint32_t) IOPORT_CFG_DRIVE_MID
              | (uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW) },
    { .pin = BSP_IO_PORT_05_PIN_00, .pin_cfg = ((uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT
              | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW) },
    /* P410 = Footswitch input (low = depressed). Polled + debounced in the 1 kHz
       timer ISR. Internal pull-up for the real switch-to-GND; the LA's push-pull
       PWM1 drive overrides it for testing. */
    { .pin = BSP_IO_PORT_04_PIN_10, .pin_cfg = ((uint32_t) IOPORT_CFG_PULLUP_ENABLE
              | (uint32_t) IOPORT_CFG_PORT_DIRECTION_INPUT) },
    /* P207 = Pi_Footswitch: GPIO output to the Raspberry Pi, mirrors the switch.
       Idle high (footswitch released). */
    { .pin = BSP_IO_PORT_02_PIN_07, .pin_cfg = ((uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT
              | (uint32_t) IOPORT_CFG_PORT_OUTPUT_HIGH) },
    /* P205 = SCL1_A : I2C channel 1 clock (to LM75BD). PSEL 00111b = IIC.
       SCL1_A/SDA1_A need middle-drive output (DS Electrical Char.). 5 V tolerant. */
    { .pin = BSP_IO_PORT_02_PIN_05, .pin_cfg = ((uint32_t) IOPORT_CFG_DRIVE_MID
              | (uint32_t) IOPORT_CFG_PERIPHERAL_PIN | (uint32_t) IOPORT_PERIPHERAL_IIC) },
    /* P206 = SDA1_A : I2C channel 1 data (to LM75BD). */
    { .pin = BSP_IO_PORT_02_PIN_06, .pin_cfg = ((uint32_t) IOPORT_CFG_DRIVE_MID
              | (uint32_t) IOPORT_CFG_PERIPHERAL_PIN | (uint32_t) IOPORT_PERIPHERAL_IIC) },
    /* P409 = Temp_OS : input from the LM75BD OS (overtemp) open-drain output.
       Internal pull-up in case the board has none (OS is open-drain). 5 V tolerant. */
    { .pin = BSP_IO_PORT_04_PIN_09, .pin_cfg = ((uint32_t) IOPORT_CFG_PULLUP_ENABLE
              | (uint32_t) IOPORT_CFG_PORT_DIRECTION_INPUT) },
    /* P112 = Pi_Temp_OS : GPIO output to the Raspberry Pi, INVERTED mirror of
       Temp_OS (P409). The real Pi expects active-HIGH over-temp (verified on
       hardware), while the LM75 OS is active-low, so P112 = !P409: idle/cool =
       LOW, over-temp = HIGH. Boot LOW (no false over-temp before the first tick). */
    { .pin = BSP_IO_PORT_01_PIN_12, .pin_cfg = ((uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT
              | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW) },
    /* P101 = PiSounder : input from the Raspberry Pi (sounder command). Plain
       input -- the Pi (or the LA's PWM2 for testing) drives it push-pull; RA has
       no internal pull-down, so the line must always be driven. */
    { .pin = BSP_IO_PORT_01_PIN_01, .pin_cfg = ((uint32_t) IOPORT_CFG_PORT_DIRECTION_INPUT) },
    /* P407 = Sounder : GPIO output to the buzzer, mirrors PiSounder (P101).
       Idle low (silent). 5 V tolerant. */
    { .pin = BSP_IO_PORT_04_PIN_07, .pin_cfg = ((uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT
              | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW) },
    /* P104 = GTIOC1B = PiPWM : incoming PWM from the Pi, measured by GPT1 input
       capture. PSEL 00011b = GPT peripheral. Not 5 V tolerant (Pi is 3.3 V). */
    { .pin = BSP_IO_PORT_01_PIN_04, .pin_cfg = ((uint32_t) IOPORT_CFG_PERIPHERAL_PIN
              | (uint32_t) IOPORT_PERIPHERAL_GPT1) },
    /* P111 = PiTreatEn : mode input from the Pi (Pi-inverted polarity:
       HIGH = Bipolar, LOW = Monopolar). Plain input; RA has no internal pull-down,
       so it must be driven (or have an external pull-down). RLY (P408) = its inverse. */
    { .pin = BSP_IO_PORT_01_PIN_11, .pin_cfg = ((uint32_t) IOPORT_CFG_PORT_DIRECTION_INPUT) },
    /* P200 = PiEN : master enable input from the Pi (low = Disabled, high =
       Enabled). Plain input (this is also the NMI pin -- NMI stays disabled).
       No internal pull-down; drive it or fit an external pull-down so undriven =
       Disabled. */
    { .pin = BSP_IO_PORT_02_PIN_00, .pin_cfg = ((uint32_t) IOPORT_CFG_PORT_DIRECTION_INPUT) },
    /* P408 = RLY : GPIO output (no probe). Driven to the inverse of PiTreatEn.
       Boots LOW; the first 1 kHz tick sets it from PiTreatEn. 5 V tolerant. */
    { .pin = BSP_IO_PORT_04_PIN_08, .pin_cfg = ((uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT
              | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW) },
    /* P302 = TXD2, P301 = RXD2 : SCI channel 2 UART for the RS-232 debug console
       (-> TRS3232ECDR -> RS-232). PSEL 00100b = SCI even-channel group. */
    { .pin = BSP_IO_PORT_03_PIN_02, .pin_cfg = ((uint32_t) IOPORT_CFG_PERIPHERAL_PIN
              | (uint32_t) IOPORT_PERIPHERAL_SCI0_2_4_6_8) },
    { .pin = BSP_IO_PORT_03_PIN_01, .pin_cfg = ((uint32_t) IOPORT_CFG_PERIPHERAL_PIN
              | (uint32_t) IOPORT_PERIPHERAL_SCI0_2_4_6_8) },
    /* P102 = SD : power-stage shutdown, GPIO output. LOW = run, HIGH = shutdown.
       Safe boot = HIGH (shutdown asserted). Not 5 V tolerant (3.3 V logic). */
    { .pin = BSP_IO_PORT_01_PIN_02, .pin_cfg = ((uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT
              | (uint32_t) IOPORT_CFG_PORT_OUTPUT_HIGH) },
    /* P014 = HVDC : HV DC supply enable, GPIO output. HIGH = on, LOW = off. Safe
       boot = LOW (HV off). Analog-capable port-0 pin used as digital out; 3.3 V. */
    { .pin = BSP_IO_PORT_00_PIN_14, .pin_cfg = ((uint32_t) IOPORT_CFG_PORT_DIRECTION_OUTPUT
              | (uint32_t) IOPORT_CFG_PORT_OUTPUT_LOW) },
};

const ioport_cfg_t g_bsp_pin_cfg =
{ .number_of_pins = sizeof(g_bsp_pin_cfg_data) / sizeof(ioport_pin_cfg_t), .p_pin_cfg_data = &g_bsp_pin_cfg_data[0], };
