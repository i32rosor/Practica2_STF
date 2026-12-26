/***********************************************************************
* FILENAME : system.h            
*
* DESCRIPTION :
*       Abstraction module to create systems that function as state machines. It allows the creation 
*       of tasks that can be stopped in a controlled manner, and can safely change the state of the machine. 
*
* PUBLIC FUNCTIONS :
*       system_create
*       system_register_state
*       system_set_default_state
*       system_task_start
*       system_task_start_in_core
*		system_task_stop
*		
* MACROS:
*		STATE_MACHINE(system)
*		STATE_MACHINE_BEGIN() /STATE_MACHINE_END()
*		STATE(state)
*		STATE_BEGIN()/STATE_END()
*       SYSTEM_TASK(task)
*		TASK_BEGIN()/TASK_END()
*		TASK_ARGS
*		TASK_LOOP()
*		SWITCH_ST_FROM_TASK(state)
*
* PUBLIC LICENSE :
* Este código es de uso público y libre de modificar bajo los términos de la
* Licencia Pública General GNU (GPL v3) o posterior. Se proporciona "tal cual",
* sin garantías de ningún tipo.
*
* AUTHOR :   Dr. Fernando Leon (fernando.leon@uco.es) University of Cordoba
******************************************************************************/

#ifndef __SYSTEM_H__
#define __SYSTEM_H__

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

#include <esp_event.h>

// system
typedef struct
{
	char sys_id[16];                          // system id
	SemaphoreHandle_t sys_st_mutex;          // mutex to change the system state
	SemaphoreHandle_t sys_new_state;         // lock to wait a new state
	uint8_t sys_state;                       // system current state
	uint8_t sys_nstates;                     // number of states
	esp_event_loop_handle_t sys_evt_loop;    // system event loop handler
	esp_event_loop_args_t sys_evt_loop_args; // system event loop configuration
}system_t;

// system tasks
typedef struct
{
	system_t *system;
	SemaphoreHandle_t sys_task_stop;
	TaskHandle_t sys_task_handler;
	void *sys_task_args;
}system_task_t;

void system_create(system_t* sys, const char* id);
void system_register_state(system_t *sys, uint8_t st);
void system_set_default_state(system_t *sys, uint8_t default_st);
void system_task_start(system_t *sys, system_task_t *task, TaskFunction_t function, const char * const name,
					configSTACK_DEPTH_TYPE stack_depth, void* args, UBaseType_t priority);
void system_task_start_in_core(system_t *sys, system_task_t *task, TaskFunction_t function, const char * const name,
					configSTACK_DEPTH_TYPE stack_depth, void* args, UBaseType_t priority, BaseType_t coreid);
void system_task_stop(system_t *sys, system_task_t *task, uint16_t timeout_ms);

#define system_task_alive(sys, task) ((task)->system == (sys))

// macros to develop the state machine system
#define STATE_MACHINE(sys) while(1){if(xSemaphoreTake(sys.sys_new_state, pdMS_TO_TICKS(100)) == pdTRUE){switch (sys.sys_state)

#define STATE_MACHINE_BEGIN()

#define STATE(x) case x:

#define STATE_BEGIN()

#define STATE_END() break

#define STATE_MACHINE_END() }}

// macros to develop tasks
#define SYSTEM_TASK(fn) void fn(void *__ptr)

#define TASK_BEGIN() system_task_t *__task = (system_task_t*) __ptr
		
		
#define TASK_END() xSemaphoreGive(__task->sys_task_stop);vTaskDelay(pdMS_TO_TICKS(50)); while(1) vTaskDelay(pdMS_TO_TICKS(50))
//vTaskDelete(NULL)
	
#define TASK_ARGS __task->sys_task_args

#define TASK_LOOP() while(uxSemaphoreGetCount(__task->sys_task_stop))

// macros to switch state from a task
#define SWITCH_ST_FROM_TASK(new_st)     esp_event_post_to(__task->system->sys_evt_loop, (esp_event_base_t) __task->system->sys_id, new_st, NULL, 0, portMAX_DELAY)
#define SWITCH_ST(sys, new_st) esp_event_post_to((sys)->sys_evt_loop, (esp_event_base_t) (sys)->sys_id, new_st, NULL, 0, portMAX_DELAY)

// AÑADIDO (Parte 2): Macro para consultar el estado actual del sistema desde una tarea
#define GET_ST_FROM_TASK() __task->system->sys_state

#endif