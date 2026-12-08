#include <assert.h>
#include <stdint.h>

#include "topic_bus.h"

typedef struct {
    uint32_t seq;
    float value;
} SamplePayload_t;

int main(void)
{
    TopicBus_Init();

    TopicPublisher_t *pub =
        TopicBus_RegisterPublisher(TOPIC_CHASSIS_COMMAND, sizeof(SamplePayload_t));
    TopicSubscriber_t *sub =
        TopicBus_RegisterSubscriber(TOPIC_CHASSIS_COMMAND, sizeof(SamplePayload_t));
    assert(pub != NULL);
    assert(sub != NULL);

    /* 同一话题不允许以不同负载大小重复登记。 */
    assert(TopicBus_RegisterSubscriber(TOPIC_CHASSIS_COMMAND, sizeof(uint8_t)) == NULL);

    SamplePayload_t out = {0};
    assert(!TopicBus_ReadLatest(sub, &out));
    assert(!TopicBus_PeekLatest(sub, &out));

    SamplePayload_t in = {.seq = 7U, .value = 1.25f};
    assert(TopicBus_Publish(pub, &in));
    assert(TopicBus_ReadLatest(sub, &out));
    assert(out.seq == 7U);
    assert(out.value == 1.25f);

    /* 无新发布时 ReadLatest 返回 false，但 PeekLatest 仍可读出最新快照。 */
    assert(!TopicBus_ReadLatest(sub, &out));
    out.seq = 0U;
    assert(TopicBus_PeekLatest(sub, &out));
    assert(out.seq == 7U);
    return 0;
}
