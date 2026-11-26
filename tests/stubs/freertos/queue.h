#pragma once
#include <cstdint>
#include <cstring>
#include <deque>
#include <memory>
#include <vector>
struct FakeQueue { size_t capacity, size; std::deque<std::vector<uint8_t>> values; };
using QueueHandle_t = FakeQueue *;
inline std::vector<std::unique_ptr<FakeQueue>> queue_storage;
inline unsigned fake_isr_sends{0};
inline QueueHandle_t xQueueCreate(size_t capacity, size_t size) {
  queue_storage.emplace_back(new FakeQueue{capacity,size,{}});return queue_storage.back().get();
}
inline int xQueueSend(QueueHandle_t q, const void *p, int) {
  if(q->values.size() >= q->capacity) return 0;
  const auto *b=static_cast<const uint8_t *>(p); q->values.emplace_back(b,b+q->size); return 1;
}
inline int xQueueReceive(QueueHandle_t q, void *p, int) {
  if(q->values.empty()) return 0;
  std::memcpy(p,q->values.front().data(),q->size);q->values.pop_front();return 1;
}
inline int xQueueSendFromISR(QueueHandle_t q,const void *p,int *) {fake_isr_sends++;return xQueueSend(q,p,0);}
inline void xQueueReset(QueueHandle_t q) { q->values.clear(); }
inline size_t uxQueueMessagesWaiting(QueueHandle_t q) { return q->values.size(); }
