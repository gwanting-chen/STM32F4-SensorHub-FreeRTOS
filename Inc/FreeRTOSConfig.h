/*
 * FreeRTOSConfig.h
 *
 *  Created on: May 25, 2026
 *      Author: lovea
 */

#ifndef FREERTOSCONFIG_H_
#define FREERTOSCONFIG_H_

// -------------------------------------------------------------
// Core Basics
// -------------------------------------------------------------

#define configUSE_PREEMPTION                    1

#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configMAX_PRIORITIES                    5

#define configMINIMAL_STACK_SIZE                ((unsigned short)130)

//#define configUSE_16_BIT_TICKS                  0
#define configTICK_TYPE_WIDTH_IN_BITS           TICK_TYPE_WIDTH_32_BITS

#define configCPU_CLOCK_HZ                      (16000000UL)
#define configTICK_RATE_HZ                      ((TickType_t)1000)

#define configUSE_MUTEXES                       1


// -------------------------------------------------------------
// Memory Management
// -------------------------------------------------------------
// 10KB static memory for heap_4.c ==> Task, Queue
#define configTOTAL_HEAP_SIZE                   ((size_t)(10 * 1024))


// -------------------------------------------------------------
// Cortex-M4 ARM Cortex-M Strictest Settings
// -------------------------------------------------------------
#define configPRIO_BITS                         4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY 15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5

#define configKERNEL_INTERRUPT_PRIORITY         ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS) )

// -------------------------------------------------------------
//Core API Setting
// -------------------------------------------------------------
#define INCLUDE_vTaskPrioritySet                1
#define INCLUDE_uxTaskPriorityGet               1
#define INCLUDE_vTaskDelete                     1
#define INCLUDE_vTaskCleanUpResources           0
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_vTaskDelayUntil                 1
#define INCLUDE_vTaskDelay                      1


// -------------------------------------------------------------
//Interrupt Vector Mapping
// -------------------------------------------------------------
#define vPortSVCHandler         SVC_Handler
#define xPortPendSVHandler      PendSV_Handler
#define xPortSysTickHandler     SysTick_Handler

#define configUSE_TRACE_FACILITY  1

#include "SEGGER_SYSVIEW_FreeRTOS.h"
#endif /* FREERTOSCONFIG_H_ */
