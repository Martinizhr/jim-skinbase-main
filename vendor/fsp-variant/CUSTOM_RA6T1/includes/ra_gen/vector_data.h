/* generated vector header file - do not edit */
#ifndef VECTOR_DATA_H
#define VECTOR_DATA_H
#ifdef __cplusplus
        extern "C" {
        #endif
/* Number of interrupts allocated */
#ifndef VECTOR_DATA_IRQ_COUNT
#define VECTOR_DATA_IRQ_COUNT    (12)
#endif
/* ISR prototypes */
void gpt_counter_overflow_isr(void);
void iic_master_rxi_isr(void);
void iic_master_txi_isr(void);
void iic_master_tei_isr(void);
void iic_master_eri_isr(void);
void gpt_capture_a_isr(void);
void gpt_capture_b_isr(void);
void sci_uart_rxi_isr(void);
void sci_uart_txi_isr(void);
void sci_uart_tei_isr(void);
void sci_uart_eri_isr(void);

/* Vector table allocations */
#define VECTOR_NUMBER_GPT11_COUNTER_OVERFLOW ((IRQn_Type) 0) /* GPT11 COUNTER OVERFLOW (Overflow) */
#define GPT11_COUNTER_OVERFLOW_IRQn          ((IRQn_Type) 0) /* GPT11 COUNTER OVERFLOW (Overflow) */
#define VECTOR_NUMBER_IIC1_RXI               ((IRQn_Type) 1) /* IIC1 RXI (Receive data full) */
#define IIC1_RXI_IRQn                        ((IRQn_Type) 1) /* IIC1 RXI (Receive data full) */
#define VECTOR_NUMBER_IIC1_TXI               ((IRQn_Type) 2) /* IIC1 TXI (Transmit data empty) */
#define IIC1_TXI_IRQn                        ((IRQn_Type) 2) /* IIC1 TXI (Transmit data empty) */
#define VECTOR_NUMBER_IIC1_TEI               ((IRQn_Type) 3) /* IIC1 TEI (Transmit end) */
#define IIC1_TEI_IRQn                        ((IRQn_Type) 3) /* IIC1 TEI (Transmit end) */
#define VECTOR_NUMBER_IIC1_ERI               ((IRQn_Type) 4) /* IIC1 ERI (Transfer error) */
#define IIC1_ERI_IRQn                        ((IRQn_Type) 4) /* IIC1 ERI (Transfer error) */
#define VECTOR_NUMBER_GPT1_CAPTURE_COMPARE_A ((IRQn_Type) 5) /* GPT1 CAPTURE A (PiPWM period/rising) */
#define GPT1_CAPTURE_COMPARE_A_IRQn          ((IRQn_Type) 5) /* GPT1 CAPTURE A (PiPWM period/rising) */
#define VECTOR_NUMBER_GPT1_CAPTURE_COMPARE_B ((IRQn_Type) 6) /* GPT1 CAPTURE B (PiPWM high-time/falling) */
#define GPT1_CAPTURE_COMPARE_B_IRQn          ((IRQn_Type) 6) /* GPT1 CAPTURE B (PiPWM high-time/falling) */
#define VECTOR_NUMBER_SCI2_RXI               ((IRQn_Type) 7) /* SCI2 RXI (debug console) */
#define SCI2_RXI_IRQn                        ((IRQn_Type) 7) /* SCI2 RXI (debug console) */
#define VECTOR_NUMBER_SCI2_TXI               ((IRQn_Type) 8) /* SCI2 TXI (debug console) */
#define SCI2_TXI_IRQn                        ((IRQn_Type) 8) /* SCI2 TXI (debug console) */
#define VECTOR_NUMBER_SCI2_TEI               ((IRQn_Type) 9) /* SCI2 TEI (debug console) */
#define SCI2_TEI_IRQn                        ((IRQn_Type) 9) /* SCI2 TEI (debug console) */
#define VECTOR_NUMBER_SCI2_ERI               ((IRQn_Type) 10) /* SCI2 ERI (debug console) */
#define SCI2_ERI_IRQn                        ((IRQn_Type) 10) /* SCI2 ERI (debug console) */
#define VECTOR_NUMBER_GPT6_COUNTER_OVERFLOW  ((IRQn_Type) 11) /* GPT6 COUNTER OVERFLOW (LH/RH swept start) */
#define GPT6_COUNTER_OVERFLOW_IRQn           ((IRQn_Type) 11) /* GPT6 COUNTER OVERFLOW (LH/RH swept start) */
#ifdef __cplusplus
        }
        #endif
#endif /* VECTOR_DATA_H */
