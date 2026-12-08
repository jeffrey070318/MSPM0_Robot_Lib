/**
 * @file bsp_encoder.c
 * @brief 静态池四倍频编码器实现（中断内极短查表计数，无阻塞）。
 */
#include "bsp_encoder.h"

#include <limits.h>
#include <string.h>

#include "bsp_encoder_decode.h"

static BSP_Encoder_t g_encoder_pool[BSP_ENCODER_MAX_INSTANCES];

static uint8_t EncoderReadPhase(const BSP_Encoder_t *enc)
{
    uint8_t a = (BSP_Gpio_Read(enc->gpio_a) == BSP_PIN_HIGH) ? 1U : 0U;
    uint8_t b = (BSP_Gpio_Read(enc->gpio_b) == BSP_PIN_HIGH) ? 1U : 0U;
    return (uint8_t) ((a << 1U) | b);
}

static void EncoderEdgeCallback(BSP_Gpio_t *gpio, void *context)
{
    (void) gpio;
    BSP_Encoder_t *enc = (BSP_Encoder_t *) context;
    if ((enc == NULL) || !enc->in_use) {
        return;
    }

    uint8_t curr = EncoderReadPhase(enc);
    int8_t delta = BSP_Encoder_DecodeTransition(enc->last_state, curr);
    if ((delta == 0) && (curr != enc->last_state)) {
        enc->invalid_transitions++;
    }
    enc->last_state = curr;

    if (enc->reverse) {
        delta = (int8_t) -delta;
    }
    if ((delta > 0) && (enc->total_count < INT32_MAX)) {
        enc->total_count++;
    } else if ((delta < 0) && (enc->total_count > INT32_MIN)) {
        enc->total_count--;
    }
}

BSP_Encoder_t *BSP_Encoder_Register(const BSP_EncoderConfig_t *config)
{
    if ((config == NULL) || (config->phase_a.port == NULL) ||
        (config->phase_b.port == NULL) || (config->phase_a.mask == 0U) ||
        (config->phase_b.mask == 0U)) {
        return NULL;
    }

    BSP_Encoder_t *slot = NULL;
    for (uint8_t i = 0U; i < BSP_ENCODER_MAX_INSTANCES; ++i) {
        if (!g_encoder_pool[i].in_use) {
            slot = &g_encoder_pool[i];
            break;
        }
    }
    if (slot == NULL) {
        return NULL;
    }

    memset(slot, 0, sizeof(*slot));

    BSP_GpioConfig_t cfg_a = {
        .pin = config->phase_a,
        .irq_callback = EncoderEdgeCallback,
        .irq_context = slot,
    };
    BSP_GpioConfig_t cfg_b = {
        .pin = config->phase_b,
        .irq_callback = EncoderEdgeCallback,
        .irq_context = slot,
    };

    slot->gpio_a = BSP_Gpio_Register(&cfg_a);
    if (slot->gpio_a == NULL) {
        return NULL;
    }
    slot->gpio_b = BSP_Gpio_Register(&cfg_b);
    if (slot->gpio_b == NULL) {
        BSP_Gpio_Unregister(slot->gpio_a);
        memset(slot, 0, sizeof(*slot));
        return NULL;
    }

    uint32_t primask = BSP_EnterCritical();
    slot->reverse = config->reverse;
    slot->total_count = 0;
    slot->last_sample_count = 0;
    slot->delta_count = 0;
    slot->invalid_transitions = 0U;
    slot->last_state = EncoderReadPhase(slot);
    slot->in_use = true;
    BSP_ExitCritical(primask);
    return slot;
}

void BSP_Encoder_Unregister(BSP_Encoder_t *enc)
{
    if ((enc == NULL) || !enc->in_use) {
        return;
    }
    uint32_t primask = BSP_EnterCritical();
    enc->in_use = false;
    BSP_ExitCritical(primask);

    BSP_Gpio_Unregister(enc->gpio_a);
    BSP_Gpio_Unregister(enc->gpio_b);
    memset(enc, 0, sizeof(*enc));
}

void BSP_Encoder_Reset(BSP_Encoder_t *enc)
{
    if ((enc == NULL) || !enc->in_use) {
        return;
    }
    uint32_t primask = BSP_EnterCritical();
    enc->total_count = 0;
    enc->last_sample_count = 0;
    enc->delta_count = 0;
    enc->invalid_transitions = 0U;
    enc->last_state = EncoderReadPhase(enc);
    BSP_ExitCritical(primask);
}

void BSP_Encoder_SetReverse(BSP_Encoder_t *enc, bool reverse)
{
    if ((enc != NULL) && enc->in_use) {
        enc->reverse = reverse;
    }
}

int16_t BSP_Encoder_SampleDelta(BSP_Encoder_t *enc)
{
    if ((enc == NULL) || !enc->in_use) {
        return 0;
    }
    int32_t current = enc->total_count;
    int64_t diff = (int64_t) current - (int64_t) enc->last_sample_count;
    enc->last_sample_count = current;

    if (diff > INT16_MAX) {
        enc->delta_count = INT16_MAX;
    } else if (diff < INT16_MIN) {
        enc->delta_count = INT16_MIN;
    } else {
        enc->delta_count = (int16_t) diff;
    }
    return enc->delta_count;
}

int32_t BSP_Encoder_GetTotal(const BSP_Encoder_t *enc)
{
    return ((enc != NULL) && enc->in_use) ? enc->total_count : 0;
}

int16_t BSP_Encoder_GetLastDelta(const BSP_Encoder_t *enc)
{
    return ((enc != NULL) && enc->in_use) ? enc->delta_count : 0;
}

uint32_t BSP_Encoder_GetInvalidCount(const BSP_Encoder_t *enc)
{
    return ((enc != NULL) && enc->in_use) ? enc->invalid_transitions : 0U;
}
