#include "bench.h"
#include <string.h>
volatile uint32_t bench_link_faults;
#if WAVE_LINK != 0
static uint8_t buffer[WAVE_FRAME_MAX];static size_t length;
#endif
#if WAVE_LINK == 1
static UART_HandleTypeDef uart;static size_t cursor;
#elif WAVE_LINK == 2
static CAN_HandleTypeDef can;static uint8_t frag;static uint32_t mbmask,launched;static uint8_t waiting;
static void can_fail(void){bench_link_faults++;waiting=0;length=0;}
#endif
int bench_link_init(void){
#if WAVE_LINK == 1
    __HAL_RCC_GPIOA_CLK_ENABLE();__HAL_RCC_USART1_CLK_ENABLE();GPIO_InitTypeDef p={0};
    p.Pin=GPIO_PIN_9;p.Mode=GPIO_MODE_AF_PP;p.Pull=GPIO_NOPULL;p.Speed=GPIO_SPEED_FREQ_HIGH;p.Alternate=GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA,&p);uart.Instance=USART1;uart.Init.BaudRate=115200;
    uart.Init.WordLength=UART_WORDLENGTH_8B;uart.Init.StopBits=UART_STOPBITS_1;uart.Init.Parity=UART_PARITY_NONE;
    uart.Init.Mode=UART_MODE_TX;uart.Init.HwFlowCtl=UART_HWCONTROL_NONE;uart.Init.OverSampling=UART_OVERSAMPLING_16;
    return HAL_UART_Init(&uart)==HAL_OK?0:-1;
#elif WAVE_LINK == 2
    __HAL_RCC_GPIOA_CLK_ENABLE();__HAL_RCC_CAN1_CLK_ENABLE();GPIO_InitTypeDef p={0};
    p.Pin=GPIO_PIN_11|GPIO_PIN_12;p.Mode=GPIO_MODE_AF_PP;p.Pull=GPIO_NOPULL;p.Speed=GPIO_SPEED_FREQ_HIGH;p.Alternate=GPIO_AF9_CAN1;
    HAL_GPIO_Init(GPIOA,&p);can.Instance=CAN1;can.Init.Prescaler=6;can.Init.Mode=CAN_MODE_NORMAL;
    can.Init.SyncJumpWidth=CAN_SJW_1TQ;can.Init.TimeSeg1=CAN_BS1_11TQ;can.Init.TimeSeg2=CAN_BS2_2TQ;
    can.Init.TimeTriggeredMode=DISABLE;can.Init.AutoBusOff=ENABLE;can.Init.AutoWakeUp=DISABLE;
    can.Init.AutoRetransmission=DISABLE;can.Init.ReceiveFifoLocked=DISABLE;can.Init.TransmitFifoPriority=ENABLE;
    /* TX-only bench. No invented TJA1050 S-pin GPIO; normal mode must be verified on the board. */
    if(HAL_CAN_Init(&can)!=HAL_OK)return -1;
    return HAL_CAN_Start(&can)==HAL_OK?0:-2;
#else
    return 0;
#endif
}
int bench_link_offer(const uint8_t *frame,size_t len){
#if WAVE_LINK == 0
    (void)frame;(void)len;return 1;
#else
    if(!frame||!len||len>sizeof buffer||length)return 0;
    memcpy(buffer,frame,len);length=len;
#if WAVE_LINK == 1
    cursor=0;
#else
    frag=0;
#endif
    return 1;
#endif
}
void bench_link_poll(uint32_t us){
#if WAVE_LINK == 1
    (void)us;
    if(length&&(uart.Instance->SR&USART_SR_TXE)){uart.Instance->DR=buffer[cursor++];if(cursor==length)length=0;}
#elif WAVE_LINK == 2
    if(!length)return;
    if(waiting){
        unsigned shift=mbmask==CAN_TX_MAILBOX0?0u:(mbmask==CAN_TX_MAILBOX1?8u:16u);
        uint32_t tsr=can.Instance->TSR, done=CAN_TSR_RQCP0<<shift;
        if(!(tsr&done)){
            if((uint32_t)(us-launched)>=10000u){(void)HAL_CAN_AbortTxRequest(&can,mbmask);can_fail();}
            return;
        }
        can.Instance->TSR=done; /* RQCP is write-one-to-clear, including its outcome bits. */
        waiting=0;if(!(tsr&(CAN_TSR_TXOK0<<shift))){can_fail();return;}
        if(6u*(++frag)>=length){length=0;return;}
    }
    /* Dedicated TX controller: detect an uncompleted abort instead of reusing that mailbox. */
    if(HAL_CAN_GetTxMailboxesFreeLevel(&can)!=3u){can_fail();return;}
    CAN_TxHeaderTypeDef h={0};uint8_t data[8];
    h.DLC=wave_can_fragment(buffer,length,buffer[8],frag,data);
    h.StdId=0x500u+WAVE_NODE;h.IDE=CAN_ID_STD;h.RTR=CAN_RTR_DATA;h.TransmitGlobalTime=DISABLE;
    /* A late abort may leave W1C status in an otherwise free mailbox. */
    can.Instance->TSR=CAN_TSR_RQCP0|CAN_TSR_RQCP1|CAN_TSR_RQCP2;
    if(!h.DLC||HAL_CAN_AddTxMessage(&can,&h,data,&mbmask)!=HAL_OK){can_fail();return;}
    launched=us;waiting=1;
#else
    (void)us;
#endif
}
