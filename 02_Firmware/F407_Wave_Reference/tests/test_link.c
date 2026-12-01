#include "bench.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
Reg ureg,creg,gareg;static unsigned idx,aborted,leased;static uint8_t bytes[WAVE_FRAME_MAX];
enum { LAST_FRAGMENT = (sizeof bytes - 1) / 6 };
void HAL_GPIO_Init(Reg *p,GPIO_InitTypeDef *i){assert(p==GPIOA);assert(i->Alternate==(WAVE_LINK==1?7u:9u));}
int HAL_UART_Init(UART_HandleTypeDef *u){assert(u->Instance==USART1&&u->Init.BaudRate==115200&&u->Init.Mode==UART_MODE_TX);return 0;}
int HAL_CAN_Init(CAN_HandleTypeDef *h){assert(h->Init.Prescaler==6&&h->Init.TimeSeg1==11&&h->Init.TimeSeg2==2&&h->Init.AutoRetransmission==DISABLE);return 0;}
int HAL_CAN_Start(CAN_HandleTypeDef *h){assert(h->Instance==CAN1);return 0;}
unsigned HAL_CAN_GetTxMailboxesFreeLevel(CAN_HandleTypeDef *h){(void)h;return leased?2:3;}
int HAL_CAN_AbortTxRequest(CAN_HandleTypeDef *h,uint32_t mask){(void)h;assert(mask==2);leased=0;aborted++;return 0;}
int HAL_CAN_AddTxMessage(CAN_HandleTypeDef *can,CAN_TxHeaderTypeDef *h,uint8_t *d,uint32_t *m){
    assert(can->Instance==CAN1&&!leased&&h->StdId==0x500+WAVE_NODE&&d[0]==bytes[8]);
    assert((d[1]&127u)==idx&&((d[1]&128u)!=0)==(idx==LAST_FRAGMENT));assert(h->DLC==(idx==LAST_FRAGMENT?2u+sizeof bytes-6u*idx:8u));assert(!memcmp(d+2,bytes+6*idx,h->DLC-2));idx++;*m=2;leased=1;creg.TSR=0;return 0;
}
int main(void){for(unsigned i=0;i<sizeof bytes;i++)bytes[i]=(uint8_t)i;assert(!bench_link_init());assert(bench_link_offer(bytes,sizeof bytes)==1);assert(!bench_link_offer(bytes,sizeof bytes));
#if WAVE_LINK == 1
    ureg.SR=0;bench_link_poll(0);ureg.SR=USART_SR_TXE;for(unsigned i=0;i<sizeof bytes;i++){bench_link_poll(i);assert(ureg.DR==i);}assert(bench_link_offer(bytes,sizeof bytes));puts("UART TX queue: backpressure, TXE gating and exact byte order PASS");
#else
    bench_link_poll(0);for(unsigned i=0;i<=LAST_FRAGMENT;i++){
        assert(leased);leased=0;creg.TSR=(CAN_TSR_RQCP0|CAN_TSR_TXOK0)<<8;bench_link_poll(i);
    }
    assert(idx==LAST_FRAGMENT+1&&!bench_link_faults);
    idx=0;assert(bench_link_offer(bytes,sizeof bytes));bench_link_poll(100);bench_link_poll(10101);assert(aborted==1&&bench_link_faults==1);
    idx=0;assert(bench_link_offer(bytes,sizeof bytes));bench_link_poll(20000);leased=0;creg.TSR=CAN_TSR_RQCP0<<8;bench_link_poll(20001);assert(bench_link_faults==2);
    puts("CAN TX queue: complete maximum-size frame, TX failure and 10-ms timeout PASS");
#endif
}
