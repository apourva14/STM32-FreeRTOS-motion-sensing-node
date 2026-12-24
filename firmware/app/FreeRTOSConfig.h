/*
 * FreeRTOSConfig.h - Settings for the FreeRTOS kernel.
 *
 * FreeRTOS reads this file when it is compiled. Every "config..." switch is
 * explained in "Mastering the FreeRTOS Real Time Kernel" and at
 * https://www.freertos.org/a00110.html. The ones that matter most here have
 * a comment.
 */
#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#include <stdint.h>

/* ---- Clock and tick --------------------------------------------------- */
#define configCPU_CLOCK_HZ                      ( 84000000UL )   /* drivers/clock.c */
/* The tick is FreeRTOS's heartbeat: SysTick interrupts this many times per
 * second, and every delay is counted in ticks. The guide suggests 1000 Hz.
 * We use 2000 Hz because the fusion task must run at 400 Hz, i.e. every
 * 2.5 ms: with a 0.5 ms tick that is exactly 5 ticks, with a 1 ms tick it
 * cannot be expressed. Costs ~2000 short interrupts per second (< 0.5% CPU). */
#define configTICK_RATE_HZ                      ( 2000 )
#define configUSE_PREEMPTION                    1   /* a higher-priority task that becomes ready runs at once */
#define configUSE_TIME_SLICING                  1
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 1   /* uses the CLZ instruction: fast */
#define configUSE_TICKLESS_IDLE                 0
#define configTICK_TYPE_WIDTH_IN_BITS           TICK_TYPE_WIDTH_32_BITS

/* ---- Tasks and memory ------------------------------------------------- */
#define configMAX_PRIORITIES                    ( 6 )    /* 0 = idle ... 5 = sensor task */
#define configMINIMAL_STACK_SIZE                ( 128 )  /* in WORDS (4 bytes each): 512 bytes */
#define configMAX_TASK_NAME_LEN                 ( 12 )
#define configSUPPORT_DYNAMIC_ALLOCATION        1
#define configSUPPORT_STATIC_ALLOCATION         0
/* Tasks, queues etc. are allocated from this heap (heap_4.c). */
#define configTOTAL_HEAP_SIZE                   ( 32 * 1024 )
#define configUSE_MUTEXES                       1
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           0
#define configQUEUE_REGISTRY_SIZE               0
#define configUSE_TASK_NOTIFICATIONS            1
#define configUSE_TIMERS                        0   /* software timers: not needed */
#define configUSE_CO_ROUTINES                   0
#define configUSE_NEWLIB_REENTRANT              0   /* see app/app.c: newlib is only used carefully */

/* ---- Hooks: our functions FreeRTOS calls (app/rtos_hooks.c) ----------- */
#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configUSE_MALLOC_FAILED_HOOK            1   /* heap full -> fatal error message */
/* Method 2: FreeRTOS fills each stack with a pattern and checks, at every
 * task switch, that the end of the stack is untouched. Catches most stack
 * overflows (the #1 cause of "random" crashes with an RTOS). */
#define configCHECK_FOR_STACK_OVERFLOW          2

/* ---- Statistics: CPU load per task ------------------------------------ */
#define configUSE_TRACE_FACILITY                1   /* uxTaskGetSystemState() */
#define configGENERATE_RUN_TIME_STATS           1
#define configUSE_STATS_FORMATTING_FUNCTIONS    0
/* Run-time stats need a clock much faster than the tick. TIM2 counts in
 * microseconds (drivers/timebase.c, started in main before the scheduler).
 * The guide mentions the DWT cycle counter, which also works on the board;
 * TIM2 is used because it also works in the Renode simulation. */
extern uint32_t app_runtime_counter(void);
#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS()   /* already running */
#define portGET_RUN_TIME_COUNTER_VALUE()        app_runtime_counter()

/* ---- Interrupt priorities: the classic FreeRTOS trap ------------------- */
/* The STM32F4 implements 4 priority bits: 16 levels, 0 (most urgent) to 15.
 * The kernel's own interrupts (SysTick, PendSV) run at the lowest level, 15.
 * Any interrupt that calls a FreeRTOS "...FromISR()" function must have a
 * priority number >= 5 (less or equally urgent). Interrupts at 0..4 are
 * never delayed by the kernel but may not call FreeRTOS at all.
 * Ours: DMA2_Stream0 = 5 (calls vTaskNotifyGiveFromISR), EXTI9_5 = 6,
 * USART2 = 7. None at 0..4. */
#define configPRIO_BITS                         4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY      15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5
#define configKERNEL_INTERRUPT_PRIORITY \
    ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY \
    ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )

/* ---- Catch mistakes ---------------------------------------------------- */
/* configASSERT checks hundreds of conditions inside the kernel (wrong
 * interrupt priority, NULL handle, ...). On failure we print the file and
 * line on the serial port and blink the LED fast (app/rtos_hooks.c). */
extern void rtos_assert_failed(const char *file, int line);
#define configASSERT( x ) if( ( x ) == 0 ) { rtos_assert_failed( __FILE__, __LINE__ ); }

/* ---- Which optional API functions to include ---------------------------- */
#define INCLUDE_vTaskPrioritySet                0
#define INCLUDE_uxTaskPriorityGet               0
#define INCLUDE_vTaskDelete                     0
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_xTaskDelayUntil                 1
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskGetIdleTaskHandle          1
#define INCLUDE_uxTaskGetStackHighWaterMark     1
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xTaskGetCurrentTaskHandle       1

/* ---- Map the FreeRTOS handlers onto the vector table names ------------- */
/* startup.c's vector table calls SVC_Handler, PendSV_Handler and
 * SysTick_Handler. FreeRTOS's port.c names them differently; these defines
 * rename FreeRTOS's functions so they land in the right table slots. (If
 * they are missing, the scheduler hangs at start: Default_Handler runs.) */
#define vPortSVCHandler                         SVC_Handler
#define xPortPendSVHandler                      PendSV_Handler
#define xPortSysTickHandler                     SysTick_Handler

#endif /* FREERTOS_CONFIG_H */
