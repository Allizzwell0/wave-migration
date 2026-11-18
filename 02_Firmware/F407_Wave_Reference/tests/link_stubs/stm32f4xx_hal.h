/* Test doubles for nonblocking link state transitions only. Real target uses vendor_cube. */
#ifndef WAVE_LINK_STUB
#define WAVE_LINK_STUB
#include <stdint.h>
typedef struct {uint32_t TSR,SR,DR;} Reg;extern Reg ureg,creg,gareg;
#define CAN1 (&creg)
#define USART1 (&ureg)
#define GPIOA (&gareg)
#define __HAL_RCC_GPIOA_CLK_ENABLE() ((void)0)
#define __HAL_RCC_USART1_CLK_ENABLE() ((void)0)
#define __HAL_RCC_CAN1_CLK_ENABLE() ((void)0)
#define GPIO_MODE_AF_PP 1
#define GPIO_SPEED_FREQ_HIGH 2
#define GPIO_NOPULL 0
#define GPIO_PIN_9 (1u<<9)
#define GPIO_PIN_11 (1u<<11)
#define GPIO_PIN_12 (1u<<12)
#define GPIO_AF7_USART1 7
#define GPIO_AF9_CAN1 9
#define HAL_OK 0
#define DISABLE 0
#define ENABLE 1
#define UART_WORDLENGTH_8B 8
#define UART_STOPBITS_1 1
#define UART_PARITY_NONE 0
#define UART_MODE_TX 1
#define UART_HWCONTROL_NONE 0
#define UART_OVERSAMPLING_16 16
#define USART_SR_TXE 128u
#define CAN_MODE_NORMAL 0
#define CAN_SJW_1TQ 1
#define CAN_BS1_11TQ 11
#define CAN_BS2_2TQ 2
#define CAN_TX_MAILBOX0 1u
#define CAN_TX_MAILBOX1 2u
#define CAN_TX_MAILBOX2 4u
#define CAN_ID_STD 0
#define CAN_RTR_DATA 0
#define CAN_TSR_RQCP0 1u
#define CAN_TSR_TXOK0 2u
#define CAN_TSR_RQCP1 (1u<<8)
#define CAN_TSR_RQCP2 (1u<<16)
typedef struct {int unused;} TIM_HandleTypeDef;
typedef struct {uint32_t Pin,Mode,Pull,Speed,Alternate;} GPIO_InitTypeDef;
typedef struct {Reg *Instance;struct{uint32_t BaudRate,WordLength,StopBits,Parity,Mode,HwFlowCtl,OverSampling;}Init;} UART_HandleTypeDef;
typedef struct {Reg *Instance;struct{uint32_t Prescaler,Mode,SyncJumpWidth,TimeSeg1,TimeSeg2,TimeTriggeredMode,AutoBusOff,AutoWakeUp,AutoRetransmission,ReceiveFifoLocked,TransmitFifoPriority;}Init;} CAN_HandleTypeDef;
typedef struct {uint32_t DLC,StdId,IDE,RTR,TransmitGlobalTime;} CAN_TxHeaderTypeDef;
void HAL_GPIO_Init(Reg*,GPIO_InitTypeDef*);int HAL_UART_Init(UART_HandleTypeDef*);int HAL_CAN_Init(CAN_HandleTypeDef*);int HAL_CAN_Start(CAN_HandleTypeDef*);unsigned HAL_CAN_GetTxMailboxesFreeLevel(CAN_HandleTypeDef*);int HAL_CAN_AbortTxRequest(CAN_HandleTypeDef*,uint32_t);int HAL_CAN_AddTxMessage(CAN_HandleTypeDef*,CAN_TxHeaderTypeDef*,uint8_t*,uint32_t*);
#endif
