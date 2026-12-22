#include "services/HydrationEngine.h"

bool HydrationEngine::update(uint32_t now, bool paused) {
    uint32_t elapsed = now - last_;
    last_ = now;
    if (paused || !cfg_->enabled || due_) return false;
    if (left_ > intervalMs()) left_ = intervalMs();   // the interval was shortened
    if (elapsed < left_) { left_ -= elapsed; return false; }
    left_ = 0;
    return due_ = true;
}
