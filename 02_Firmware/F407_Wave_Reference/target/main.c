#include "bench.h"
#include "f407_wave_board.h"
/* Built for standalone reset at the normal flash base; SysTick belongs to HAL. */
void SysTick_Handler(void){HAL_IncTick();}
static TIM_HandleTypeDef timer;
static f407_board board;
#if WAVE_ACTIVE == 1
#ifndef WAVE_SINGLE_SOCKET
#define WAVE_SINGLE_SOCKET 1
#endif
_Static_assert(WAVE_SINGLE_SOCKET >= 1 && WAVE_SINGLE_SOCKET <= WAVE_SOCKET_COUNT,
               "Single-sensor socket must be in range 1..6");
const wave_route bench_routes[1] = {{1, WAVE_SINGLE_SOCKET}};
#elif WAVE_ACTIVE == 5
const wave_route bench_routes[5] = {{1,1}, {2,2}, {3,3}, {4,4}, {5,5}};
#else
const wave_route bench_routes[WAVE_ACTIVE] = {
#define WAVE_SOCKET(id, scl_port, scl_bit, sda_port, sda_bit) {id, id},
#include "board_iic.def"
#undef WAVE_SOCKET
};
#endif
typedef struct {uint8_t id,socket,status;uint32_t d1,d2;int32_t pa,milli_c;} bench_sample;
volatile struct {int32_t state;uint32_t rounds,seq,skipped_slots,link_busy,encode_errors;uint64_t round_us;bench_sample sample[WAVE_ACTIVE];} bench_debug;
static uint8_t frame[WAVE_FRAME_MAX],ids[WAVE_ACTIVE];
static void halt(int code){bench_debug.state=code;for(;;){__NOP();}}
int main(void){
    if(HAL_Init()!=HAL_OK)halt(-1);
    int rc=bench_clock_and_timer(&timer);if(rc)halt(-100+rc);
    if(bench_link_init()!=0)halt(-200);
    if(f407_board_start(&board,&timer,bench_routes,WAVE_ACTIVE)!=0)halt(-300);
    for(unsigned i=0;i<WAVE_ACTIVE;i++)ids[i]=bench_routes[i].sensor_id;
    uint32_t previous=__HAL_TIM_GET_COUNTER(&timer);uint64_t current=previous,next=current,round_us=0;
#if WAVE_ACTIVE == 6
    uint64_t next_retry = current + 1000000u;
#endif
    bench_debug.state=1; /* scheduler running; per-channel flags decide validity */
    for(;;){
        uint32_t now=__HAL_TIM_GET_COUNTER(&timer);current+=(uint32_t)(now-previous);previous=now;
        bench_link_poll(now);wave_poll(&board.wave);
        if(wave_round_done(&board.wave)){
            size_t n=wave_frame(frame,sizeof frame,&board.wave,ids,WAVE_NODE,round_us);
            if(!n)bench_debug.encode_errors++;else if(!bench_link_offer(frame,n))bench_debug.link_busy++;
            for(unsigned i=0;i<WAVE_ACTIVE;i++){
                wave_channel *c=&board.wave.channel[i];bench_sample s={.id=ids[i],.socket=bench_routes[i].socket,.status=c->status};
                if(c->state==CH_DONE){s.d1=c->d1;s.d2=c->d2;s.pa=c->value.pressure_pa;s.milli_c=c->value.temperature_milli_c;}
                bench_debug.sample[i]=s;
            }
            bench_debug.round_us=round_us;bench_debug.seq=board.wave.sequence;bench_debug.rounds++;
            (void)wave_consume_round(&board.wave);
#if WAVE_ACTIVE == 6
            if(current >= next_retry){
                wave_retry_faults(&board.wave);
                next_retry = current + 1000000u;
            }
#endif
        }
        if(!board.wave.active&&wave_init_done(&board.wave)&&current>=next){
            uint64_t missed=(current-next)/WAVE_PERIOD_US;bench_debug.skipped_slots+=(uint32_t)missed;
            next+=(missed+1u)*WAVE_PERIOD_US;
            if(wave_start_round(&board.wave)==0){round_us=current+(uint32_t)(board.wave.round_start_us-now);}
        }
    }
}
