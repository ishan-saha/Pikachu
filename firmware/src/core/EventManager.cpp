#include "core/EventManager.h"

bool EventManager::isCritical(EventType t) {
    return t == EventType::BatteryCritical || t == EventType::ReminderDue || t == EventType::CveAlert ||
           t == EventType::SleepEnter || t == EventType::SleepExit;
}

bool EventManager::subscribe(EventType type, Handler handler) {
    if (handlerCount_ >= MAX_HANDLERS) return false;
    handlers_[handlerCount_++] = {type, std::move(handler)};
    return true;
}

void EventManager::publish(EventType type, int32_t arg) {
    if (count_ == CAPACITY) {
        size_t victim = CAPACITY;
        for (size_t i = 0; i < count_; i++) {
            if (!isCritical(queue_[(head_ + i) % CAPACITY].type)) { victim = i; break; }
        }
        if (victim == CAPACITY) {
            if (isCritical(type)) {
                latched_ |= 1UL << (uint8_t)type;
                latchedArg_[(size_t)type] = arg;
            } else {
                dropped_++;
            }
            return;
        }
        for (size_t i = victim; i + 1 < count_; i++)
            queue_[(head_ + i) % CAPACITY] = queue_[(head_ + i + 1) % CAPACITY];
        count_--;
        dropped_++;
    }
    queue_[(head_ + count_) % CAPACITY] = {type, arg};
    count_++;
}

void EventManager::deliver(const Event& e) {
    for (size_t i = 0; i < handlerCount_; i++)
        if (handlers_[i].type == e.type) handlers_[i].fn(e);
}

void EventManager::dispatch() {
    // Handlers may publish; those events wait for the next pass so one loop stays bounded.
    size_t n = count_;
    while (n-- && count_) {
        Event e = queue_[head_];
        head_ = (head_ + 1) % CAPACITY;
        count_--;
        deliver(e);
    }
    uint32_t latched = latched_;
    latched_ = 0;
    for (uint8_t t = 0; latched; t++, latched >>= 1)
        if (latched & 1) deliver({(EventType)t, latchedArg_[t]});
}
