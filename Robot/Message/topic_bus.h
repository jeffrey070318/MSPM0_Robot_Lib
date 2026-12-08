/**
 * @file topic_bus.h
 * @brief 编译期标识的静态双缓冲状态邮箱，替代动态内存消息中心。
 */
#ifndef TOPIC_BUS_H
#define TOPIC_BUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TOPIC_BUS_MAX_PAYLOAD_SIZE 96U
#define TOPIC_BUS_MAX_SUBSCRIBERS  16U

typedef enum {
    TOPIC_ROBOT_STATUS = 0,
    TOPIC_CHASSIS_COMMAND,
    TOPIC_CHASSIS_FEEDBACK,
    TOPIC_IMU_SAMPLE,
    TOPIC_GRAY_SAMPLE,
    TOPIC_VISION_SAMPLE,
    TOPIC_ZDT_FEEDBACK,
    TOPIC_USER_EVENT,
    TOPIC_COUNT
} TopicId_e;

typedef struct TopicPublisher TopicPublisher_t;
typedef struct TopicSubscriber TopicSubscriber_t;

void TopicBus_Init(void);

TopicPublisher_t *TopicBus_RegisterPublisher(TopicId_e id, size_t data_size);
TopicSubscriber_t *TopicBus_RegisterSubscriber(TopicId_e id, size_t data_size);

/* 单发布者最新值覆写，返回 true 表示发布成功。 */
bool TopicBus_Publish(TopicPublisher_t *publisher, const void *data);

/* 若自上次读取后有新数据则拷出并返回 true，否则返回 false。 */
bool TopicBus_ReadLatest(TopicSubscriber_t *subscriber, void *data);

/* 忽略序号直接读取当前最新快照（至少发布过一次才返回 true）。 */
bool TopicBus_PeekLatest(const TopicSubscriber_t *subscriber, void *data);

#endif
