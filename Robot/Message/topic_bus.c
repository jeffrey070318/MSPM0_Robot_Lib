/**
 * @file topic_bus.c
 * @brief 静态双缓冲无锁状态邮箱实现，零动态分配、读端零关中断。
 */
#include "topic_bus.h"

#include <string.h>

#include "bsp_def.h"

/* 写端先写非活动槽 payload[(seq + 1) & 1]，release 屏障后提交 sequence；
 * 读端通过前后比对 sequence 保证读到一致快照，支持 ISR 发布与主循环读取。 */
struct TopicPublisher {
    uint8_t registered;
    uint16_t data_size;
    volatile uint32_t sequence;
    uint8_t payload[2][TOPIC_BUS_MAX_PAYLOAD_SIZE];
};

struct TopicSubscriber {
    struct TopicPublisher *topic;
    uint32_t last_sequence;
};

static struct TopicPublisher g_topics[TOPIC_COUNT];
static struct TopicSubscriber g_subscribers[TOPIC_BUS_MAX_SUBSCRIBERS];
static size_t g_subscriber_count;

static bool TopicValid(TopicId_e id, size_t data_size)
{
    return ((unsigned) id < (unsigned) TOPIC_COUNT) &&
           (data_size > 0U) && (data_size <= TOPIC_BUS_MAX_PAYLOAD_SIZE);
}

void TopicBus_Init(void)
{
    uint32_t primask = BSP_EnterCritical();
    memset(g_topics, 0, sizeof(g_topics));
    memset(g_subscribers, 0, sizeof(g_subscribers));
    g_subscriber_count = 0U;
    BSP_ExitCritical(primask);
}

TopicPublisher_t *TopicBus_RegisterPublisher(TopicId_e id, size_t data_size)
{
    if (!TopicValid(id, data_size)) {
        return NULL;
    }

    uint32_t primask = BSP_EnterCritical();
    struct TopicPublisher *topic = &g_topics[id];
    if ((topic->registered != 0U) && (topic->data_size != data_size)) {
        BSP_ExitCritical(primask);
        return NULL;
    }
    if (topic->registered == 0U) {
        topic->registered = 1U;
        topic->data_size = (uint16_t) data_size;
    }
    BSP_ExitCritical(primask);
    return topic;
}

TopicSubscriber_t *TopicBus_RegisterSubscriber(TopicId_e id, size_t data_size)
{
    if (!TopicValid(id, data_size)) {
        return NULL;
    }

    uint32_t primask = BSP_EnterCritical();
    struct TopicPublisher *topic = &g_topics[id];
    if ((topic->registered != 0U) && (topic->data_size != data_size)) {
        BSP_ExitCritical(primask);
        return NULL;
    }
    if (topic->registered == 0U) {
        topic->registered = 1U;
        topic->data_size = (uint16_t) data_size;
    }
    if (g_subscriber_count >= TOPIC_BUS_MAX_SUBSCRIBERS) {
        BSP_ExitCritical(primask);
        return NULL;
    }

    struct TopicSubscriber *sub = &g_subscribers[g_subscriber_count++];
    sub->topic = topic;
    sub->last_sequence = topic->sequence;
    BSP_ExitCritical(primask);
    return sub;
}

bool TopicBus_Publish(TopicPublisher_t *publisher, const void *data)
{
    if ((publisher == NULL) || (data == NULL) || (publisher->registered == 0U)) {
        return false;
    }

    const uint32_t next_seq = publisher->sequence + 1U;
    memcpy(publisher->payload[next_seq & 1U], data, publisher->data_size);
    __atomic_thread_fence(__ATOMIC_RELEASE);
    publisher->sequence = next_seq;
    return true;
}

static uint32_t CopyConsistentSnapshot(
    const struct TopicPublisher *topic, void *data)
{
    uint32_t seq;
    do {
        seq = topic->sequence;
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        memcpy(data, topic->payload[seq & 1U], topic->data_size);
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
    } while (topic->sequence != seq);
    return seq;
}

bool TopicBus_ReadLatest(TopicSubscriber_t *subscriber, void *data)
{
    if ((subscriber == NULL) || (subscriber->topic == NULL) || (data == NULL)) {
        return false;
    }

    struct TopicPublisher *topic = subscriber->topic;
    if (subscriber->last_sequence == topic->sequence) {
        return false;
    }

    subscriber->last_sequence = CopyConsistentSnapshot(topic, data);
    return true;
}

bool TopicBus_PeekLatest(const TopicSubscriber_t *subscriber, void *data)
{
    if ((subscriber == NULL) || (subscriber->topic == NULL) || (data == NULL)) {
        return false;
    }

    const struct TopicPublisher *topic = subscriber->topic;
    if (topic->sequence == 0U) {
        return false;
    }

    (void) CopyConsistentSnapshot(topic, data);
    return true;
}
