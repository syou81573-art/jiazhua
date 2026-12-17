#include "FreeRTOS.h"
#include "task.h"
#include "gw_os_freertos.h"
#include "gw_port.h"
#include "gw_core.h"
#include "gw_health.h"
#include "hpm_interrupt.h"
#if GW_LOG_ENABLED
#include "gw_heartbeat_log.h"
#define BOOT_LOG(s) gw_heartbeat_log_status(s)
volatile uint32_t gw_trap_diag[4];
void freertos_exception_handler(void)
{
    gw_trap_diag[0]=read_csr(CSR_MCAUSE);
    gw_trap_diag[1]=read_csr(CSR_MEPC);
    gw_trap_diag[2]=read_csr(CSR_MTVAL);
    gw_trap_diag[3]=read_csr(CSR_MSCRATCH);
    BOOT_LOG("FATAL CPU exception; inspect gw_trap_diag\n");
    gw_os_fatal();
}
#else
#define BOOT_LOG(s) ((void)0)
#endif

enum { COMM_WORDS=2048, SENSOR_WORDS=2048, HEALTH_WORDS=384 };
static StaticTask_t comm_tcb, sensor_tcb, health_tcb;
static StackType_t comm_stack[COMM_WORDS], sensor_stack[SENSOR_WORDS];
static StackType_t health_stack[HEALTH_WORDS];
static TaskHandle_t comm_task, sensor_task, health_task;
static volatile bool scheduler_ready;

/* Only HEALTH accesses this static workspace. No task-name lookup or heap. */
static TaskStatus_t runtime_tasks[4];
static uint32_t runtime_previous[4];
static uint64_t runtime_total_previous;
static uint32_t metrics_sequence;
static bool runtime_baseline_valid;
volatile uint32_t gw_task_diag[4]; /* COMM passes, max step us, sum step us, forced yields */
static uint32_t stack_min_words[3] = {UINT32_MAX, UINT32_MAX, UINT32_MAX};

static uint32_t runtime_permille(uint32_t elapsed, uint32_t total)
{
    uint64_t result = (uint64_t)elapsed * 1000u / total;
    return result > 1000u ? 1000u : (uint32_t)result;
}
static void health_collect_metrics(void)
{
    gw_health_metrics_t metrics = {0};
    TaskHandle_t expected[4] = {comm_task, sensor_task, health_task, xTaskGetIdleTaskHandle()};
    uint32_t current[4] = {0};
    uint32_t seen = 0;
    configRUN_TIME_COUNTER_TYPE total = 0;
    UBaseType_t count = uxTaskGetSystemState(runtime_tasks, 4, &total);
    metrics.sequence = ++metrics_sequence;
    if (count == 4) {
        for (unsigned i = 0; i < 4; ++i) {
            for (unsigned task = 0; task < 4; ++task) {
                if (runtime_tasks[i].xHandle == expected[task] && !(seen & (1u << task))) {
                    current[task] = (uint32_t)runtime_tasks[i].ulRunTimeCounter;
                    seen |= 1u << task;
                    break;
                }
            }
        }
    }
    if (seen != 0x0fu) {
        /* An extra/missing task or snapshot failure must not look like 0% load. */
        runtime_baseline_valid = false;
        gw_health_metrics_publish(&metrics);
        return;
    }
    for (unsigned task = 0; task < 3; ++task) {
        uint32_t free_words = (uint32_t)uxTaskGetStackHighWaterMark(expected[task]);
        if (free_words < stack_min_words[task]) stack_min_words[task] = free_words;
        metrics.stack_free_words[task] = stack_min_words[task];
    }
    /* Unsigned subtraction is deliberate: each low-32 task/total counter may
     * wrap between snapshots. Reject gaps longer than one full 32-bit period. */
    uint32_t interval = (uint32_t)total - (uint32_t)runtime_total_previous;
    if (runtime_baseline_valid && total > runtime_total_previous &&
        total - runtime_total_previous <= UINT32_MAX && interval) {
        for (unsigned task = 0; task < 3; ++task)
            metrics.cpu_permille[task] = runtime_permille(current[task] - runtime_previous[task], interval);
        metrics.idle_permille = runtime_permille(current[3] - runtime_previous[3], interval);
        metrics.valid = true;
    }
    for (unsigned task = 0; task < 4; ++task) runtime_previous[task] = current[task];
    runtime_total_previous = total;
    runtime_baseline_valid = true;
    gw_health_metrics_publish(&metrics);
}

static void comm_main(void *unused)
{
    (void)unused;
    BOOT_LOG("BOOT COMM started\n");
    gw_app_init(gw_port_boot_id(), gw_port_now_us());
    for (;;) {
        uint64_t started = gw_port_now_us();
        gw_app_step(started);
        uint32_t elapsed = (uint32_t)(gw_port_now_us() - started);
        if (elapsed > gw_task_diag[1]) gw_task_diag[1] = elapsed;
        gw_task_diag[2] += elapsed;
        if ((++gw_task_diag[0] & 3u) == 0u) {
            /* TX interrupts can keep a notification permanently pending.
             * Give SENSOR a real time slice; one tick is 250 us. */
            ++gw_task_diag[3];
            vTaskDelay(1);
        }
        /* A notification posted between step and take is retained by FreeRTOS.
         * Do not clear it before waiting. Timeout provides bounded deadline work. */
        (void)ulTaskNotifyTake(pdTRUE, 1);
    }
}
static void sensor_main(void *unused)
{
    (void)unused;
    BOOT_LOG("BOOT SENSOR started\n");
    for (;;) {
        gw_port_service();
        (void)ulTaskNotifyTake(pdTRUE, 1);
    }
}
static void health_main(void *unused)
{
    (void)unused;
    BOOT_LOG("BOOT HEALTH started\n");
    TickType_t previous = xTaskGetTickCount();
    uint64_t last_metrics = gw_port_now_us();
    health_collect_metrics(); /* Baseline only: valid remains false. */
    BOOT_LOG("BOOT HEALTH baseline collected\n");
    for (;;) {
        uint64_t now = gw_port_now_us();
        if (now - last_metrics >= 1000000u) {
            last_metrics = now;
            health_collect_metrics();
        }
        vTaskDelayUntil(&previous, pdMS_TO_TICKS(1000));
    }
}
void gw_os_notify_comm(void)
{
    if (scheduler_ready && comm_task) xTaskNotifyGive(comm_task);
}
void gw_os_notify_sensor(void)
{
    if (scheduler_ready && sensor_task) xTaskNotifyGive(sensor_task);
}
void gw_os_notify_comm_from_isr(void)
{
    if (!scheduler_ready || !comm_task) return;
    BaseType_t wake = pdFALSE;
    vTaskNotifyGiveFromISR(comm_task, &wake);
    portYIELD_FROM_ISR(wake);
}
void gw_os_notify_sensor_from_isr(void)
{
    if (!scheduler_ready || !sensor_task) return;
    BaseType_t wake = pdFALSE;
    vTaskNotifyGiveFromISR(sensor_task, &wake);
    portYIELD_FROM_ISR(wake);
}
void gw_os_start(void)
{
    /* Global IRQs remain disabled until vTaskStartScheduler restores first task. */
    gw_health_init(gw_port_now_us());
    comm_task = xTaskCreateStatic(comm_main, "COMM", COMM_WORDS, NULL, 4, comm_stack, &comm_tcb);
    sensor_task = xTaskCreateStatic(sensor_main, "SENSOR", SENSOR_WORDS, NULL, 3, sensor_stack, &sensor_tcb);
    health_task = xTaskCreateStatic(health_main, "HEALTH", HEALTH_WORDS, NULL, 1, health_stack, &health_tcb);
    if (!comm_task || !sensor_task || !health_task) gw_os_fatal();
    scheduler_ready = true;
    BOOT_LOG("BOOT starting scheduler; watchdog disabled\n");
    vTaskStartScheduler();
    gw_os_fatal();
}
/* SDK port.c owns the static idle TCB/stack and its memory callback. */
void vApplicationIdleHook(void)
{
    /* Bounded idle until an enabled interrupt; task notifications remain latched. */
    __asm volatile("wfi");
}
void gw_os_fatal(void)
{
    disable_global_irq(CSR_MSTATUS_MIE_MASK);
    BOOT_LOG("FATAL RTOS startup/assert/stack failure\n");
    for (;;) __asm volatile("wfi");
}
void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task; (void)name; gw_os_fatal();
}
