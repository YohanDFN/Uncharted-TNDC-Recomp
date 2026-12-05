#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace u2::engine {

enum class CpuProfile : uint8_t {
    Ps4Baseline = 0, // Matches PS4 retail: 6 NdJobWorkerThread + 2 I/O workers
    PcBalanced = 1,  // Leaves 2 hardware threads for OS/GPU/Main, min 6 workers
    PcMax = 2        // Uses all detected hardware threads up to max_workers
};

enum class JobLane : uint8_t {
    General = 0,     // NdJobWorkerThread 0..N-1 (gameplay, anim, DC, render prep)
    IoStreaming = 1, // Async PSARC/PAK/decompress (SceFiosIO/Zlib equivalent)
    FrameSub = 2     // Frame submission / GPU prep tasks
};

enum class JobPriority : uint8_t {
    High = 0,
    Normal = 1,
    Low = 2
};

struct JobSystemConfig {
    CpuProfile profile = CpuProfile::Ps4Baseline;
    uint32_t worker_count = 0;    // 0 = auto from profile (Ps4Baseline -> 6)
    uint32_t max_workers = 64;    // Hard upper cap for high-core PC CPUs
    uint32_t io_worker_count = 0; // 0 = auto from profile (Ps4Baseline -> 2)
    uint32_t hardware_threads = 0; // 0 = std::thread::hardware_concurrency()
    bool enable_alloc_stack = false;
};

struct JobSystemResolvedConfig {
    CpuProfile profile = CpuProfile::Ps4Baseline;
    uint32_t general_workers = 6;
    uint32_t io_workers = 2;
    uint32_t hardware_threads = 8;
    uint32_t max_workers = 64;
};

JobSystemResolvedConfig u2_native_ResolveJobSystemConfig(const JobSystemConfig &requested);
JobSystemConfig u2_native_LoadJobSystemConfigFromEnv(const JobSystemConfig &base = {});
const char *u2_native_CpuProfileName(CpuProfile profile);

class JobCounter {
public:
    explicit JobCounter(uint32_t initial = 0) : m_remaining(initial) {}

    void add(uint32_t n = 1) { m_remaining.fetch_add(n, std::memory_order_relaxed); }
    void decrement();
    void wait();
    uint32_t remaining() const { return m_remaining.load(std::memory_order_acquire); }

private:
    std::atomic<uint32_t> m_remaining{0};
    std::mutex m_mtx;
    std::condition_variable m_cv;
};

class JobSystem {
public:
    JobSystem() = default;
    ~JobSystem() { shutdown(); }

    JobSystem(const JobSystem &) = delete;
    JobSystem &operator=(const JobSystem &) = delete;

    bool init(const JobSystemConfig &cfg = {});
    void shutdown();
    bool is_running() const { return m_running.load(std::memory_order_acquire); }

    void submit(JobLane lane,
                JobPriority prio,
                const char *name,
                std::function<void()> fn,
                JobCounter *counter = nullptr);

    void parallel_for(uint32_t count,
                      uint32_t grain,
                      const char *name,
                      const std::function<void(uint32_t begin, uint32_t end)> &fn);

    void enqueue_main_thread(std::function<void()> fn);
    uint32_t pump_main_thread(uint32_t max_tasks = 64);

    const JobSystemResolvedConfig &resolved_config() const { return m_resolved; }
    uint32_t general_worker_count() const { return uint32_t(m_general_workers.size()); }
    uint32_t io_worker_count() const { return uint32_t(m_io_workers.size()); }
    uint64_t completed_jobs() const { return m_completed_jobs.load(std::memory_order_relaxed); }

private:
    struct QueuedJob {
        JobPriority prio = JobPriority::Normal;
        uint64_t seq = 0;
        std::string name;
        std::function<void()> fn;
        JobCounter *counter = nullptr;
    };

    struct LaneQueue {
        std::mutex mtx;
        std::condition_variable cv;
        std::vector<QueuedJob> jobs;
        uint64_t next_seq = 0;
    };

    void worker_loop(JobLane lane, uint32_t index);

    std::atomic<bool> m_running{false};
    std::atomic<bool> m_stop_requested{false};
    std::atomic<uint64_t> m_completed_jobs{0};
    JobSystemResolvedConfig m_resolved{};

    LaneQueue m_general_queue;
    LaneQueue m_io_queue;
    std::vector<std::thread> m_general_workers;
    std::vector<std::thread> m_io_workers;

    std::mutex m_main_mtx;
    std::vector<std::function<void()>> m_main_queue;
};

} // namespace u2::engine
