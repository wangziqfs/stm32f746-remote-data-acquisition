#include "function.h"
#include "main.h"
#include <string.h>

/* Keep the short acquisition paths fast even when CubeIDE uses -O0 for the
 * rest of the Debug build. State used for diagnosis remains explicit globals. */
#if defined(__GNUC__)
#define ACQUISITION_FAST __attribute__((optimize("O2")))
#define ACQUISITION_ALIGNED __attribute__((aligned(4)))
#define ACQUISITION_INLINE static inline __attribute__((always_inline))
typedef uint32_t Acquisition_word __attribute__((may_alias));
#else
#define ACQUISITION_FAST
#define ACQUISITION_ALIGNED
#define ACQUISITION_INLINE static inline
#endif

extern TIM_HandleTypeDef htim1;
extern TIM_HandleTypeDef htim2;
extern ADC_HandleTypeDef hadc3;

#define PWM_TIMER_CLOCK 1000000U

volatile uint16_t ADC_buffer[ADC_BUFFER_SIZE] ACQUISITION_ALIGNED;
uint16_t CH1_data[ADC_CHANNEL_BUFFER_SIZE];
uint16_t CH2_data[ADC_CHANNEL_BUFFER_SIZE];
uint8_t digital_data[ADC_CHANNEL_BUFFER_SIZE];
uint16_t CH1_average, CH2_average;
uint32_t CH1_voltage, CH2_voltage;
uint8_t CH3_buffer[CHANNEL_BUFFER_SIZE];
uint8_t CH4_buffer[CHANNEL_BUFFER_SIZE];
uint8_t CH5_buffer[CHANNEL_BUFFER_SIZE];
volatile uint16_t digital_index;
volatile Ready_flag ready_flag = {.Tx_ready = 1};

typedef struct
{
    uint16_t adc[ADC_CHANNEL_BUFFER_SIZE * ADC_CHANNEL_COUNT];
    uint8_t digital[ADC_CHANNEL_BUFFER_SIZE];
    uint8_t scan_code;
    uint32_t generation;
} Acquisition_block;

/* IRQ owns pending; main copies it with IRQs masked, then converts privately.
 * The DMA source is copied ONLY in its half/full callback, never in main.
 * At the fastest scan the opposite half takes 1ms to fill; this 250-byte
 * boundary copy must finish within that half (verify this bound on hardware).
 * Current project leaves D-cache disabled. Enabling it requires DMA cache
 * maintenance/noncacheable placement before using these buffers. */
static Acquisition_block pending;
static uint8_t digital_samples[CHANNEL_BUFFER_SIZE] ACQUISITION_ALIGNED;
static volatile uint8_t pending_ready, running, restart_needed;
static volatile uint8_t frame_valid;
static uint8_t configured_code, frame_code;
static uint32_t configured_time = SCAN_TIME_10MS;
static uint32_t digital_blocks, digital_half_generation[2], adc_blocks;
static uint32_t captured_generations;
static uint8_t expected_half;
volatile uint32_t acquisition_dropped_blocks;
volatile uint32_t acquisition_generation;
volatile uint32_t acquisition_irq_max_cycles;
volatile uint32_t acquisition_copy_max_cycles;
volatile uint32_t acquisition_digital_max_cycles;
static uint32_t next_sample_cycles, sample_period_cycles;

/* The nano-libc bytewise memcpy is too slow in a 20us acquisition path.
 * These sources/destinations are 4-byte aligned; may_alias permits copying
 * their object representation without violating the C aliasing rules.
 * Volatile loads also prevent GCC from replacing this with libc memcpy. */
ACQUISITION_INLINE void acquisition_copy_words(void *dest, const volatile void *source,
                                               uint32_t words)
{
#if defined(__GNUC__)
    Acquisition_word *d = (Acquisition_word *)dest;
    const volatile Acquisition_word *s = (const volatile Acquisition_word *)source;
    while (words >= 4U)
    {
        d[0] = s[0];
        d[1] = s[1];
        d[2] = s[2];
        d[3] = s[3];
        d += 4;
        s += 4;
        words -= 4;
    }
    while (words--)
        *d++ = *s++;
#else
    memcpy(dest, (const void *)source, words * 4U);
#endif
}

static void acquisition_fault(void)
{
    acquisition_dropped_blocks++;
    restart_needed = 1;
    pending_ready = 0;
    frame_valid = 0;
}

HAL_StatusTypeDef Sender_dma_prepare(DMA_HandleTypeDef *dma)
{
    /* UART abort skips a stream if DMAT was never set by a failed DMA start.
   * A timed-out HAL abort changes the handle state; re-init is required once
   * hardware can stop. Never release a buffer merely on UART state READY. */
    if (!dma)
        return HAL_ERROR;
    if (HAL_DMA_GetState(dma) == HAL_DMA_STATE_BUSY && HAL_DMA_Abort(dma) != HAL_OK)
        return HAL_ERROR;
    if (HAL_DMA_GetState(dma) != HAL_DMA_STATE_READY)
        return HAL_DMA_Init(dma);
    return HAL_OK;
}

static void acquisition_restart(void)
{
    uint32_t key = __get_PRIMASK();
    __disable_irq();
    running = 0;
    frame_valid = 0;
    pending_ready = 0;
    restart_needed = 1;
    HAL_TIM_Base_Stop_IT(&htim2);
    __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
    __set_PRIMASK(key);
    /* HAL abort may wait for hardware: do not mask SysTick across it. */
    if (HAL_ADC_Stop_DMA(&hadc3) != HAL_OK)
        return;
    if (Sender_dma_prepare(hadc3.DMA_Handle) != HAL_OK)
        return;
    digital_index = 0;
    digital_blocks = adc_blocks = 0;
    digital_half_generation[0] = digital_half_generation[1] = 0;
    expected_half = 0;
    __HAL_TIM_SET_AUTORELOAD(&htim2, configured_time / ADC_CHANNEL_BUFFER_SIZE - 1U);
    __HAL_TIM_SET_COUNTER(&htim2, 0);
    __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
    if (HAL_ADC_Start_DMA(&hadc3, (uint32_t *)ADC_buffer, ADC_BUFFER_SIZE) != HAL_OK)
        return;
    /* NDTR is circular, so it cannot identify missed full-buffer epochs by
   * itself. The independent CPU cycle clock detects skipped timer updates.
   * Freeze TIM2 under a debugger halt, when CYCCNT itself also stops. */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR = 0xC5ACCE55U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    __HAL_DBGMCU_FREEZE_TIM2();
    sample_period_cycles =
        (SystemCoreClock / 1000000U) * (configured_time / ADC_CHANNEL_BUFFER_SIZE);
    next_sample_cycles = DWT->CYCCNT + sample_period_cycles;
    restart_needed = 0;
    running = 1;
    if (HAL_TIM_Base_Start_IT(&htim2) != HAL_OK)
    {
        running = 0;
        restart_needed = 1;
    }
}

void Acquisition_start(void)
{
    configured_time = SCAN_TIME_10MS;
    configured_code = 0;
    acquisition_restart();
}

void set_scan_time(uint32_t scan_time)
{
    if (scan_time != SCAN_TIME_10MS && scan_time != SCAN_TIME_5MS && scan_time != SCAN_TIME_1MS)
        return;
    configured_time = scan_time;
    configured_code = scan_time == SCAN_TIME_10MS ? 0 : scan_time == SCAN_TIME_5MS ? 1 : 2;
    /* Discard the partial old block. Restart both ADC DMA and timer at index 0;
   * the first new publication therefore contains 50 new-rate sample pairs. */
    acquisition_restart();
}

void ACQUISITION_FAST Acquisition_process(void)
{
    Acquisition_block local;
    uint32_t sum1 = 0, sum2 = 0;
    uint32_t key, began, elapsed;
    if (restart_needed)
    {
        acquisition_restart();
        return;
    }
    key = __get_PRIMASK();
    __disable_irq();
    if (!pending_ready)
    {
        __set_PRIMASK(key);
        return;
    }
    began = DWT->CYCCNT;
    acquisition_copy_words(&local, &pending, sizeof local / 4U);
    pending_ready = 0;
    elapsed = DWT->CYCCNT - began;
    if (elapsed > acquisition_copy_max_cycles)
        acquisition_copy_max_cycles = elapsed;
    __set_PRIMASK(key);
    for (uint32_t i = 0; i < ADC_CHANNEL_BUFFER_SIZE; i++)
    {
        uint16_t a = local.adc[i * 2], b = local.adc[i * 2 + 1];
        sum1 += a;
        sum2 += b;
        CH1_data[i] = (uint16_t)((uint32_t)a * 3300U / 4095U);
        CH2_data[i] = (uint16_t)((uint32_t)b * 3300U / 4095U);
        digital_data[i] = local.digital[i];
    }
    CH1_average = (uint16_t)(sum1 / ADC_CHANNEL_BUFFER_SIZE);
    CH2_average = (uint16_t)(sum2 / ADC_CHANNEL_BUFFER_SIZE);
    CH1_voltage = (uint32_t)CH1_average * 3300U / 4095U;
    CH2_voltage = (uint32_t)CH2_average * 3300U / 4095U;
    key = __get_PRIMASK();
    __disable_irq();
    frame_code = local.scan_code;
    acquisition_generation = local.generation;
    if (!restart_needed)
        frame_valid = 1;
    __set_PRIMASK(key);
}

uint8_t Acquisition_frame_ready(void)
{
    return frame_valid;
}

uint8_t Acquisition_scan_code(void)
{
    return frame_code;
}

/* Existing main/LCD callers retain their names; all three streams publish
 * together. No legacy function reads a live DMA half from main context. */
void CH1_process(void)
{
    Acquisition_process();
}

void CH2_process(void)
{
}

void digital_data_process(void)
{
}

void CH1_dataprocess(uint32_t start_index)
{
    (void)start_index;
    Acquisition_process();
}

void CH2_dataprocess(uint32_t start_index)
{
    (void)start_index;
    Acquisition_process();
}

void digital_dataprocess(uint32_t start_index)
{
    (void)start_index;
    Acquisition_process();
}

void PWM_set_frequency(uint32_t frequency)
{
    uint32_t period_counts;
    if (!frequency || frequency > PWM_TIMER_CLOCK)
        return;
    period_counts = (PWM_TIMER_CLOCK + frequency / 2U) / frequency;
    __HAL_TIM_SET_AUTORELOAD(&htim1, period_counts - 1U);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, period_counts / 2U);
    __HAL_TIM_SET_COUNTER(&htim1, 0);
    HAL_TIM_GenerateEvent(&htim1, TIM_EVENTSOURCE_UPDATE);
}

void PWM_process(uint32_t frequency)
{
    PWM_set_frequency(frequency);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
}

void PWM_stop(void)
{
    HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_1);
}

void ACQUISITION_FAST digital_process(void)
{
    uint32_t remaining, before, began, elapsed;
    uint16_t i;
    if (!running || restart_needed)
        return;
    began = DWT->CYCCNT;
    /* Anchor to scheduled timer epochs, not the previous ISR's arrival time:
   * a late previous IRQ must not hide a subsequently missed update. */
    elapsed = began - next_sample_cycles;
    if (elapsed >= sample_period_cycles)
    {
        acquisition_fault();
        return;
    }
    next_sample_cycles += sample_period_cycles;
    i = digital_index;
    before = ADC_BUFFER_SIZE - (uint32_t)i * ADC_CHANNEL_COUNT;
    remaining = __HAL_DMA_GET_COUNTER(hadc3.DMA_Handle);
    /* The independent timer epoch above distinguishes a completed CURRENT
   * pair from a missed previous event. ADC may be before/during/after it.
   * TIM2 and DMA use priority 0; TIM2's lower IRQ number runs first when both
   * are pending, before the ADC half callback inspects the digital boundary. */
    if (!((remaining <= before && remaining + ADC_CHANNEL_COUNT >= before) ||
          (i == CHANNEL_BUFFER_SIZE - 1U && remaining == ADC_BUFFER_SIZE)))
    {
        acquisition_fault();
        return;
    }
    CH3_buffer[i] = (HAL_GPIO_ReadPin(CH3_GPIO_Port, CH3_Pin) == GPIO_PIN_SET);
    CH4_buffer[i] = (HAL_GPIO_ReadPin(CH4_GPIO_Port, CH4_Pin) == GPIO_PIN_SET);
    CH5_buffer[i] = (HAL_GPIO_ReadPin(CH5_GPIO_Port, CH5_Pin) == GPIO_PIN_SET);
    digital_samples[i] = CH3_buffer[i] | (CH4_buffer[i] << 1) | (CH5_buffer[i] << 2);
    i++;
    if (i == ADC_CHANNEL_BUFFER_SIZE)
        digital_half_generation[0] = ++digital_blocks;
    if (i == CHANNEL_BUFFER_SIZE)
    {
        digital_half_generation[1] = ++digital_blocks;
        i = 0;
    }
    digital_index = i;
    elapsed = DWT->CYCCNT - began;
    if (elapsed > acquisition_digital_max_cycles)
        acquisition_digital_max_cycles = elapsed;
}

static uint8_t half_owned(uint8_t half, uint32_t remaining)
{
    return half == 0 ? (remaining > 0 && remaining <= ADC_BUFFER_SIZE / 2U)
                     : (remaining > ADC_BUFFER_SIZE / 2U && remaining <= ADC_BUFFER_SIZE);
}

static void ACQUISITION_FAST complete_block(uint8_t half)
{
    uint32_t before, after, began = DWT->CYCCNT, elapsed,
                            start = (uint32_t)half * ADC_CHANNEL_BUFFER_SIZE;
    if (!running || restart_needed)
        return;
    before = __HAL_DMA_GET_COUNTER(hadc3.DMA_Handle);
    if (half != expected_half || !half_owned(half, before) ||
        digital_half_generation[half] != adc_blocks + 1U)
    {
        acquisition_fault();
        return;
    }
    pending_ready = 0;
    /* Contiguous copies keep this IRQ short even in an unoptimized Debug build.
   * Digital samples are already packed by TIM2. DMA owns the opposite half;
   * the surrounding counter reads/barriers validate the hardware source. */
    __DMB();
    acquisition_copy_words(pending.adc, &ADC_buffer[start * ADC_CHANNEL_COUNT],
                           sizeof pending.adc / 4U);
    acquisition_copy_words(pending.digital, &digital_samples[start], 12U);
    pending.digital[48] = digital_samples[start + 48];
    pending.digital[49] = digital_samples[start + 49];
    __DMB();
    after = __HAL_DMA_GET_COUNTER(hadc3.DMA_Handle);
    if (!half_owned(half, after) || after > before)
    {
        acquisition_fault();
        return;
    }
    pending.scan_code = configured_code;
    adc_blocks++;
    pending.generation = ++captured_generations;
    expected_half ^= 1U;
    __DMB();
    pending_ready = 1;
    elapsed = DWT->CYCCNT - began;
    if (elapsed > acquisition_irq_max_cycles)
        acquisition_irq_max_cycles = elapsed;
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2)
        digital_process();
    else if (htim->Instance == TIM3)
        ready_flag.uart_send_ready = 1;
}

void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC3)
        complete_block(0);
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC3)
        complete_block(1);
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC3)
        acquisition_fault();
}
