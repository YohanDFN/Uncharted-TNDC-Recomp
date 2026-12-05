#include "job_system.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

#if defined(_WIN32)
#define U2_JOB_ABI __attribute__((sysv_abi))
#else
#define U2_JOB_ABI
#endif

extern "C" {
void * U2_JOB_ABI u2_cpp_AllocateAllocStack(void);
void U2_JOB_ABI u2_cpp_FreeThreadAllocStack(void);
}

static std::mutex g_worker_alloc_stack_mtx;

namespace u2::engine {

const char *u2_native_CpuProfileName(CpuProfile profile) {
    switch (profile) {
    case CpuProfile::Ps4Baseline: return "ps4-baseline";
    case CpuProfile::PcBalanced: return "pc-balanced";
    case CpuProfile::PcMax: return "pc-max";
    }
    return "ps4-baseline";
}

JobSystemResolvedConfig u2_native_ResolveJobSystemConfig(const JobSystemConfig &requested) {
    JobSystemResolvedConfig out{};
    out.profile = requested.profile;
    out.max_workers = std::clamp<uint32_t>(requested.max_workers ? requested.max_workers : 64u, 1u, 128u);

    uint32_t hw = requested.hardware_threads;
    if (hw == 0) {
        hw = std::thread::hardware_concurrency();
        if (hw == 0) hw = 8; // PS4 Jaguar fallback
    }
    out.hardware_threads = hw;

    if (requested.worker_count > 0) {
        out.general_workers = std::clamp<uint32_t>(requested.worker_count, 1u, out.max_workers);
    } else {
        switch (requested.profile) {
        case CpuProfile::Ps4Baseline:
            out.general_workers = 6u; // NdJobWorkerThread 0..5 on PS4
            break;
        case CpuProfile::PcBalanced:
            out.general_workers = (hw > 2u) ? std::max<uint32_t>(6u, hw - 2u) : 6u;
            break;
        case CpuProfile::PcMax:
            out.general_workers = std::max<uint32_t>(6u, hw);
            break;
        }
        out.general_workers = std::clamp<uint32_t>(out.general_workers, 1u, out.max_workers);
    }

    if (requested.io_worker_count > 0) {
        out.io_workers = std::clamp<uint32_t>(requested.io_worker_count, 1u, 16u);
    } else {
        switch (requested.profile) {
        case CpuProfile::Ps4Baseline:
            out.io_workers = 2u; // SceFiosIO / SceFiosZlib0..1
            break;
        case CpuProfile::PcBalanced:
            out.io_workers = std::clamp<uint32_t>(hw >= 16u ? 4u : 2u, 2u, 8u);
            break;
        case CpuProfile::PcMax:
            out.io_workers = std::clamp<uint32_t>(hw / 4u, 2u, 8u);
            break;
        }
    }
    return out;
}

JobSystemConfig u2_native_LoadJobSystemConfigFromEnv(const JobSystemConfig &base) {
    JobSystemConfig cfg = base;
    if (const char *prof = std::getenv("BB_NATIVE_CPU_PROFILE")) {
        std::string s(prof);
        for (char &c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (s == "ps4" || s == "ps4-baseline" || s == "baseline") {
            cfg.profile = CpuProfile::Ps4Baseline;
        } else if (s == "balanced" || s == "pc-balanced" || s == "auto") {
            cfg.profile = CpuProfile::PcBalanced;
        } else if (s == "max" || s == "pc-max" || s == "unlimited") {
            cfg.profile = CpuProfile::PcMax;
        }
    }
    if (const char *workers = std::getenv("BB_NATIVE_JOB_WORKERS")) {
        const int n = std::atoi(workers);
        if (n > 0) cfg.worker_count = uint32_t(n);
    }
    if (const char *io_workers = std::getenv("BB_NATIVE_IO_WORKERS")) {
        const int n = std::atoi(io_workers);
        if (n > 0) cfg.io_worker_count = uint32_t(n);
    }
    return cfg;
}

void JobCounter::decrement() {
    if (m_remaining.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        std::lock_guard<std::mutex> lk(m_mtx);
        m_cv.notify_all();
    }
}

void JobCounter::wait() {
    std::unique_lock<std::mutex> lk(m_mtx);
    m_cv.wait(lk, [&] { return m_remaining.load(std::memory_order_acquire) == 0; });
}

bool JobSystem::init(const JobSystemConfig &cfg) {
    if (m_running.load(std::memory_order_acquire)) shutdown();

    m_resolved = u2_native_ResolveJobSystemConfig(cfg);
    m_stop_requested.store(false, std::memory_order_release);
    m_completed_jobs.store(0, std::memory_order_relaxed);
    m_running.store(true, std::memory_order_release);

    const bool alloc_stack = cfg.enable_alloc_stack;
    m_general_workers.reserve(m_resolved.general_workers);
    for (uint32_t i = 0; i < m_resolved.general_workers; ++i) {
        m_general_workers.emplace_back([this, i, alloc_stack]() {
            if (alloc_stack) {
                std::lock_guard<std::mutex> lk(g_worker_alloc_stack_mtx);
                (void)u2_cpp_AllocateAllocStack();
            }
            worker_loop(JobLane::General, i);
            if (alloc_stack) {
                std::lock_guard<std::mutex> lk(g_worker_alloc_stack_mtx);
                u2_cpp_FreeThreadAllocStack();
            }
        });
    }

    m_io_workers.reserve(m_resolved.io_workers);
    for (uint32_t i = 0; i < m_resolved.io_workers; ++i) {
        m_io_workers.emplace_back([this, i, alloc_stack]() {
            if (alloc_stack) {
                std::lock_guard<std::mutex> lk(g_worker_alloc_stack_mtx);
                (void)u2_cpp_AllocateAllocStack();
            }
            worker_loop(JobLane::IoStreaming, i);
            if (alloc_stack) {
                std::lock_guard<std::mutex> lk(g_worker_alloc_stack_mtx);
                u2_cpp_FreeThreadAllocStack();
            }
        });
    }
    return true;
}

void JobSystem::shutdown() {
    if (!m_running.exchange(false, std::memory_order_acq_rel)) return;
    m_stop_requested.store(true, std::memory_order_release);

    m_general_queue.cv.notify_all();
    m_io_queue.cv.notify_all();

    for (auto &t : m_general_workers) {
        if (t.joinable()) t.join();
    }
    for (auto &t : m_io_workers) {
        if (t.joinable()) t.join();
    }
    m_general_workers.clear();
    m_io_workers.clear();

    {
        std::lock_guard<std::mutex> lk(m_general_queue.mtx);
        m_general_queue.jobs.clear();
    }
    {
        std::lock_guard<std::mutex> lk(m_io_queue.mtx);
        m_io_queue.jobs.clear();
    }
    {
        std::lock_guard<std::mutex> lk(m_main_mtx);
        m_main_queue.clear();
    }
}

void JobSystem::submit(JobLane lane,
                       JobPriority prio,
                       const char *name,
                       std::function<void()> fn,
                       JobCounter *counter) {
    if (!fn) return;
    if (counter) counter->add(1);

    if (!m_running.load(std::memory_order_acquire)) {
        fn();
        m_completed_jobs.fetch_add(1, std::memory_order_relaxed);
        if (counter) counter->decrement();
        return;
    }

    LaneQueue &q = (lane == JobLane::IoStreaming) ? m_io_queue : m_general_queue;
    {
        std::lock_guard<std::mutex> lk(q.mtx);
        QueuedJob job;
        job.prio = prio;
        job.seq = q.next_seq++;
        job.name = name ? name : "u2-job";
        job.fn = std::move(fn);
        job.counter = counter;
        q.jobs.push_back(std::move(job));
    }
    q.cv.notify_one();
}

void JobSystem::parallel_for(uint32_t count,
                             uint32_t grain,
                             const char *name,
                             const std::function<void(uint32_t begin, uint32_t end)> &fn) {
    if (count == 0 || !fn) return;
    const uint32_t g = std::max<uint32_t>(1u, grain);
    if (count <= g || !m_running.load(std::memory_order_acquire)) {
        fn(0, count);
        return;
    }

    JobCounter counter;
    for (uint32_t begin = 0; begin < count; begin += g) {
        const uint32_t end = std::min<uint32_t>(count, begin + g);
        submit(
            JobLane::General,
            JobPriority::Normal,
            name,
            [&fn, begin, end]() { fn(begin, end); },
            &counter);
    }
    counter.wait();
}

void JobSystem::enqueue_main_thread(std::function<void()> fn) {
    if (!fn) return;
    std::lock_guard<std::mutex> lk(m_main_mtx);
    m_main_queue.push_back(std::move(fn));
}

uint32_t JobSystem::pump_main_thread(uint32_t max_tasks) {
    std::vector<std::function<void()>> batch;
    {
        std::lock_guard<std::mutex> lk(m_main_mtx);
        if (m_main_queue.empty()) return 0;
        const size_t n = std::min<size_t>(m_main_queue.size(), max_tasks ? max_tasks : m_main_queue.size());
        batch.reserve(n);
        for (size_t i = 0; i < n; ++i) batch.push_back(std::move(m_main_queue[i]));
        m_main_queue.erase(m_main_queue.begin(), m_main_queue.begin() + ptrdiff_t(n));
    }
    for (auto &fn : batch) {
        if (fn) fn();
    }
    return uint32_t(batch.size());
}

void JobSystem::worker_loop(JobLane lane, uint32_t /*index*/) {
    LaneQueue &q = (lane == JobLane::IoStreaming) ? m_io_queue : m_general_queue;
    for (;;) {
        QueuedJob job;
        {
            std::unique_lock<std::mutex> lk(q.mtx);
            q.cv.wait(lk, [&] { return m_stop_requested.load(std::memory_order_acquire) || !q.jobs.empty(); });
            if (m_stop_requested.load(std::memory_order_acquire) && q.jobs.empty()) break;

            // Pick highest priority (lowest numeric value), tie-broken by FIFO sequence.
            auto best = std::min_element(q.jobs.begin(), q.jobs.end(), [](const QueuedJob &a, const QueuedJob &b) {
                if (a.prio != b.prio) return uint8_t(a.prio) < uint8_t(b.prio);
                return a.seq < b.seq;
            });
            job = std::move(*best);
            q.jobs.erase(best);
        }

        if (job.fn) job.fn();
        m_completed_jobs.fetch_add(1, std::memory_order_relaxed);
        if (job.counter) job.counter->decrement();
    }
}

} // namespace u2::engine
