/* generated common source file - do not edit */
#include "common_data.h"
#include "vector_data.h"
ioport_instance_ctrl_t g_ioport_ctrl;
const ioport_instance_t g_ioport =
{ .p_api = &g_ioport_on_ioport, .p_ctrl = &g_ioport_ctrl, .p_cfg = &g_bsp_pin_cfg, };
void g_common_init(void)
{
}

/*
 * Option-setting (ROM) registers and ID code.
 *
 * FSP normally emits these from fsp/src/bsp/mcu/all/bsp_rom_registers.c, but in
 * this PlatformIO port that file is compiled into a static archive and, because
 * it only exports file-local (static) symbols, the linker never pulls it in.
 * For a board that boots directly from the application (no bootloader) the image
 * itself must carry OFS0/OFS1/MPU at 0x400 and the ID code, so they are defined
 * here in a translation unit that is guaranteed to be linked (g_ioport above is
 * referenced by main). The contents mirror bsp_rom_registers.c (non-TrustZone,
 * Cortex-M4 path) and are driven by the same bsp_mcu_family_cfg.h macros.
 *
 * Only the ROM registers (OFS0/OFS1/MPU at 0x400, inside code flash) are
 * emitted. The ID code lives far away at the OSIS region (~0x01010018); placing
 * it here would make objcopy pad the .bin out to ~16 MB, so it is deliberately
 * omitted and left in its erased (unlocked, 0xFFFFFFFF) default state.
 */
#define BSP_ROM_REG_OFS1_SETTING                                             \
    (((uint32_t) BSP_CFG_ROM_REG_OFS1 & BSP_FEATURE_BSP_OFS1_HOCOFRQ_MASK) | \
     ((uint32_t) BSP_CFG_HOCO_FREQUENCY << BSP_FEATURE_BSP_OFS1_HOCOFRQ_OFFSET))

#define BSP_ROM_REG_MPU_CONTROL_SETTING                     \
    ((0xFFFFFCF0U) |                                        \
     ((uint32_t) BSP_CFG_ROM_REG_MPU_PC0_ENABLE << 8) |     \
     ((uint32_t) BSP_CFG_ROM_REG_MPU_PC1_ENABLE << 9) |     \
     ((uint32_t) BSP_CFG_ROM_REG_MPU_REGION0_ENABLE) |      \
     ((uint32_t) BSP_CFG_ROM_REG_MPU_REGION1_ENABLE << 1) | \
     ((uint32_t) BSP_CFG_ROM_REG_MPU_REGION2_ENABLE << 2) | \
     ((uint32_t) BSP_CFG_ROM_REG_MPU_REGION3_ENABLE << 3))

BSP_DONT_REMOVE static const uint32_t g_bsp_rom_registers[] BSP_PLACE_IN_SECTION(BSP_SECTION_ROM_REGISTERS) =
{
    (uint32_t) BSP_CFG_ROM_REG_OFS0,
    (uint32_t) BSP_ROM_REG_OFS1_SETTING,
    ((uint32_t) BSP_CFG_ROM_REG_MPU_PC0_START & 0xFFFFFFFCU),
    ((uint32_t) BSP_CFG_ROM_REG_MPU_PC0_END | 0x00000003U),
    ((uint32_t) BSP_CFG_ROM_REG_MPU_PC1_START & 0xFFFFFFFCU),
    ((uint32_t) BSP_CFG_ROM_REG_MPU_PC1_END | 0x00000003U),
    ((uint32_t) BSP_CFG_ROM_REG_MPU_REGION0_START & BSP_FEATURE_BSP_MPU_REGION0_MASK & 0xFFFFFFFCU),
    (((uint32_t) BSP_CFG_ROM_REG_MPU_REGION0_END & BSP_FEATURE_BSP_MPU_REGION0_MASK) | 0x00000003U),
    ((uint32_t) BSP_CFG_ROM_REG_MPU_REGION1_START & 0xFFFFFFFCU),
    ((uint32_t) BSP_CFG_ROM_REG_MPU_REGION1_END | 0x00000003U),
    (((uint32_t) BSP_CFG_ROM_REG_MPU_REGION2_START & 0x407FFFFCU) | 0x40000000U),
    (((uint32_t) BSP_CFG_ROM_REG_MPU_REGION2_END & 0x407FFFFCU) | 0x40000003U),
    (((uint32_t) BSP_CFG_ROM_REG_MPU_REGION3_START & 0x407FFFFCU) | 0x40000000U),
    (((uint32_t) BSP_CFG_ROM_REG_MPU_REGION3_END & 0x407FFFFCU) | 0x40000003U),
    (uint32_t) BSP_ROM_REG_MPU_CONTROL_SETTING
};

/*
 * Interrupt vector table. Same archive-pull issue as above: FSP's generated
 * vector_data.c only exports g_vector_table / g_interrupt_event_link_select,
 * both of which are otherwise only referenced weakly (bsp_irq.c provides a weak
 * empty g_interrupt_event_link_select), so vector_data.o is never pulled from
 * the archive and the relocatable vector table ends up empty. Defining the
 * tables here (in this always-linked TU) makes the real ones win.
 *
 * Slot 0 = GPT11 counter overflow -> gpt_counter_overflow_isr (PWM-DAC duty step;
 * the same 1 kHz ISR also polls/debounces the footswitch and mirrors Temp_OS).
 * Slots 1-4 = IIC1 (I2C ch1) RXI/TXI/TEI/ERI for the LM75BD temperature sensor.
 * Slots 5-6 = GPT1 capture A/B for measuring the PiPWM (P104 = GTIOC1B) duty.
 * Slots 7-10 = SCI2 UART. Slot 11 = GPT6 counter overflow (LH/RH timer), used
 * only by the swept start (START_SWEEP_ENABLE) and NVIC-enabled only during a sweep.
 */
BSP_DONT_REMOVE const fsp_vector_t g_vector_table[BSP_ICU_VECTOR_MAX_ENTRIES] BSP_PLACE_IN_SECTION(BSP_SECTION_APPLICATION_VECTORS) =
{
    [0] = gpt_counter_overflow_isr, /* GPT11 COUNTER OVERFLOW */
    [1] = iic_master_rxi_isr,       /* IIC1 RXI (Receive data full) */
    [2] = iic_master_txi_isr,       /* IIC1 TXI (Transmit data empty) */
    [3] = iic_master_tei_isr,       /* IIC1 TEI (Transmit end) */
    [4] = iic_master_eri_isr,       /* IIC1 ERI (Transfer error) */
    [5] = gpt_capture_a_isr,        /* GPT1 CAPTURE A (PiPWM rising/period) */
    [6] = gpt_capture_b_isr,        /* GPT1 CAPTURE B (PiPWM falling/high-time) */
    [7] = sci_uart_rxi_isr,         /* SCI2 RXI (debug console) */
    [8] = sci_uart_txi_isr,         /* SCI2 TXI (debug console) */
    [9] = sci_uart_tei_isr,         /* SCI2 TEI (debug console) */
    [10] = sci_uart_eri_isr,        /* SCI2 ERI (debug console) */
    [11] = gpt_counter_overflow_isr, /* GPT6 COUNTER OVERFLOW (LH/RH swept start; enabled only during a sweep) */
};

const bsp_interrupt_event_t g_interrupt_event_link_select[BSP_ICU_VECTOR_MAX_ENTRIES] =
{
    [0] = BSP_PRV_IELS_ENUM(EVENT_GPT11_COUNTER_OVERFLOW), /* GPT11 COUNTER OVERFLOW */
    [1] = BSP_PRV_IELS_ENUM(EVENT_IIC1_RXI),               /* IIC1 RXI */
    [2] = BSP_PRV_IELS_ENUM(EVENT_IIC1_TXI),               /* IIC1 TXI */
    [3] = BSP_PRV_IELS_ENUM(EVENT_IIC1_TEI),               /* IIC1 TEI */
    [4] = BSP_PRV_IELS_ENUM(EVENT_IIC1_ERI),               /* IIC1 ERI */
    [5] = BSP_PRV_IELS_ENUM(EVENT_GPT1_CAPTURE_COMPARE_A), /* GPT1 CAPTURE A */
    [6] = BSP_PRV_IELS_ENUM(EVENT_GPT1_CAPTURE_COMPARE_B), /* GPT1 CAPTURE B */
    [7] = BSP_PRV_IELS_ENUM(EVENT_SCI2_RXI),               /* SCI2 RXI */
    [8] = BSP_PRV_IELS_ENUM(EVENT_SCI2_TXI),               /* SCI2 TXI */
    [9] = BSP_PRV_IELS_ENUM(EVENT_SCI2_TEI),               /* SCI2 TEI */
    [10] = BSP_PRV_IELS_ENUM(EVENT_SCI2_ERI),              /* SCI2 ERI */
    [11] = BSP_PRV_IELS_ENUM(EVENT_GPT6_COUNTER_OVERFLOW), /* GPT6 COUNTER OVERFLOW */
};
