#include "task-manager.h"

#include "public/debug.h"

#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>

struct task_manager_t {
    std::mutex lock;
    std::unordered_map<std::string, std::deque<otter_task_context *>> pools;
#if DEBUG_LEVEL >= 3
    std::unordered_map<std::string, size_t> insertion_counts;
#endif
};

task_manager_t *task_manager_create(void) {
    LOG_DEBUG("allocating task manager");
    task_manager_t *mgr = new task_manager_t();
    LOG_DEBUG("allocated task manager: %p", static_cast<void *>(mgr));
    return mgr;
}

void task_manager_destroy(task_manager_t *mgr) {
    if (mgr == nullptr) {
        return;
    }

    LOG_DEBUG("freeing task manager: %p", static_cast<void *>(mgr));

    {
        std::lock_guard<std::mutex> guard(mgr->lock);
#if DEBUG_LEVEL >= 1
        for (const auto &entry : mgr->pools) {
            if (!entry.second.empty()) {
                LOG_WARN("(manager=%p) destroying task manager with %zu unpopped task(s) in pool '%s'",
                         static_cast<void *>(mgr), entry.second.size(), entry.first.c_str());
            }
        }
#endif
#if DEBUG_LEVEL >= 3
        for (const auto &entry : mgr->insertion_counts) {
            LOG_DEBUG("label \"%s\" had %zu insertions", entry.first.c_str(), entry.second);
        }
#endif
    }

    delete mgr;
}

void task_manager_push(task_manager_t *mgr, const char *label, otter_task_context *task) {
    if (mgr == nullptr || label == nullptr || task == nullptr) {
        return;
    }

    std::lock_guard<std::mutex> guard(mgr->lock);
    LOG_DEBUG("pushing task (manager=%p, task=%p, label='%s')", static_cast<void *>(mgr), static_cast<void *>(task),
              label);

    std::string key(label);
    mgr->pools[key].push_back(task);
#if DEBUG_LEVEL >= 3
    mgr->insertion_counts[key]++;
#endif
}

otter_task_context *task_manager_pop(task_manager_t *mgr, const char *label) {
    if (mgr == nullptr || label == nullptr) {
        return nullptr;
    }

    std::lock_guard<std::mutex> guard(mgr->lock);
    auto it = mgr->pools.find(label);
    if (it == mgr->pools.end()) {
        LOG_WARN("(manager=%p) no task pool found for label: '%s'", static_cast<void *>(mgr), label);
        return nullptr;
    }

    if (it->second.empty()) {
        return nullptr;
    }

    otter_task_context *task = it->second.front();
    it->second.pop_front();

    LOG_DEBUG("popped task (manager=%p, task=%p, label='%s')", static_cast<void *>(mgr), static_cast<void *>(task),
              label);
    return task;
}

otter_task_context *task_manager_borrow(task_manager_t *mgr, const char *label) {
    if (mgr == nullptr || label == nullptr) {
        return nullptr;
    }

    std::lock_guard<std::mutex> guard(mgr->lock);
    auto it = mgr->pools.find(label);
    if (it == mgr->pools.end()) {
        LOG_WARN("(manager=%p) no task pool found for label: '%s'", static_cast<void *>(mgr), label);
        return nullptr;
    }

    if (it->second.empty()) {
        return nullptr;
    }

    otter_task_context *task = it->second.front();
    LOG_DEBUG("borrowed task (manager=%p, task=%p, label='%s')", static_cast<void *>(mgr), static_cast<void *>(task),
              label);
    return task;
}

size_t task_manager_pool_size(task_manager_t *mgr, const char *label) {
    if (mgr == nullptr || label == nullptr) {
        return 0;
    }

    std::lock_guard<std::mutex> guard(mgr->lock);
    auto it = mgr->pools.find(label);
    if (it == mgr->pools.end()) {
        LOG_WARN("(manager=%p) no task pool found for label: '%s'", static_cast<void *>(mgr), label);
        return 0;
    }

    return it->second.size();
}
