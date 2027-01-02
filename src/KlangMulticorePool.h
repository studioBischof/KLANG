#pragma once

// Persistent worker pool for the optional multicore voice path.
// Header-only to avoid touching the CMake source list.
//
// The audio thread never allocates or locks here: it only publishes a job
// (function pointer + context + task count), bumps chunkGeneration and waits
// on atomics. Workers spin for the duration of one audio block and sleep on a
// condition variable between blocks. Thread creation happens exclusively on
// the message thread (prepareToPlay / setMulticoreConfig).

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

#if defined(_MSC_VER) || defined(__x86_64__) || defined(__i386__)
 #if defined(_MSC_VER)
  #include <intrin.h>
  #define KLANG_MULTICORE_PAUSE() _mm_pause()
 #else
  #include <immintrin.h>
  #define KLANG_MULTICORE_PAUSE() _mm_pause()
 #endif
#else
 #define KLANG_MULTICORE_PAUSE() std::this_thread::yield()
#endif

namespace klang
{
class MulticorePool
{
public:
    struct Job
    {
        void (*run)(void* ctx, int taskIndex) = nullptr;
        void* ctx = nullptr;
        int taskCount = 0;
    };

    MulticorePool() = default;

    ~MulticorePool()
    {
        stop();
    }

    MulticorePool(const MulticorePool&) = delete;
    MulticorePool& operator=(const MulticorePool&) = delete;

    int capacity() const noexcept
    {
        return capacityCount.load(std::memory_order_acquire);
    }

    // Message-thread only: make sure at least `workers` worker threads exist.
    // Existing threads are reused; nothing is ever called from the audio thread.
    void ensureCapacity(int workers)
    {
        workers = std::max(0, workers);
        std::lock_guard<std::mutex> lock(lifecycleMutex);

        if (stopRequested.load(std::memory_order_acquire))
            return;

        while ((int) threads.size() < workers)
        {
            const int index = (int) threads.size();
            threads.emplace_back([this, index] { workerLoop(index); });
        }

        capacityCount.store((int) threads.size(), std::memory_order_release);
    }

    // Message-thread only, with audio processing stopped.
    void stop()
    {
        std::lock_guard<std::mutex> lock(lifecycleMutex);

        stopRequested.store(true, std::memory_order_release);
        sessionActive.store(false, std::memory_order_release);
        {
            std::lock_guard<std::mutex> cvLock(cvMutex);
        }
        cv.notify_all();

        for (auto& t : threads)
            if (t.joinable())
                t.join();

        threads.clear();
        capacityCount.store(0, std::memory_order_release);
        sessionWorkerLimit.store(0, std::memory_order_release);
        sessionActive.store(false, std::memory_order_release);
        stopRequested.store(false, std::memory_order_release);
    }

    // Audio thread: start one block session. Returns false if no worker can
    // participate (the caller then uses the single-thread path).
    bool beginBlock(int requestedWorkerLimit)
    {
        const int limit = std::min(
            std::max(0, requestedWorkerLimit), capacity());
        if (limit <= 0)
            return false;

        sessionWorkerLimit.store(limit, std::memory_order_release);
        blockChunkBase.store(chunkGeneration.load(std::memory_order_relaxed),
                             std::memory_order_release);
        blockGeneration.fetch_add(1, std::memory_order_acq_rel);
        sessionActive.store(true, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lock(cvMutex);
        }
        cv.notify_all();
        return true;
    }

    // Audio thread: between two chunks main publishes a job. The main thread
    // runs mainTaskIndex itself (or none when < 0) and waits until workers
    // have claimed and finished every other task.
    void runChunkTasks(const Job& job, int mainTaskIndex)
    {
        if (job.run == nullptr || job.taskCount <= 0)
            return;

        if (mainTaskIndex < 0 || mainTaskIndex >= job.taskCount)
            mainTaskIndex = -1;

        jobRun.store(job.run, std::memory_order_relaxed);
        jobCtx.store(job.ctx, std::memory_order_relaxed);
        jobTaskCount.store(job.taskCount, std::memory_order_relaxed);
        mainTaskIndexValue.store(mainTaskIndex, std::memory_order_relaxed);

        nextTask.store(0, std::memory_order_relaxed);
        remainingTasks.store(job.taskCount - (mainTaskIndex >= 0 ? 1 : 0),
                             std::memory_order_release);
        chunkFinished.store(0, std::memory_order_relaxed);

        const int limit = sessionWorkerLimit.load(std::memory_order_acquire);
        chunkGeneration.fetch_add(1, std::memory_order_acq_rel);

        if (mainTaskIndex >= 0)
            job.run(job.ctx, mainTaskIndex);

        int spins = 0;

        while (remainingTasks.load(std::memory_order_acquire) != 0
               || chunkFinished.load(std::memory_order_acquire) < limit)
        {
            // The audio thread must not yield while waiting for a short
            // microsecond-scale task; keep it in a tight pause loop and only
            // yield after a very long stall as a safety valve.
            if (++spins < 250000)
                KLANG_MULTICORE_PAUSE();
            else
            {
                spins = 0;
                std::this_thread::yield();
            }
        }
    }

    // Audio thread: end the block session; workers go back to sleep on the
    // condition variable.
    void endBlock()
    {
        sessionActive.store(false, std::memory_order_release);
    }

private:
    void workerLoop(int index)
    {
        std::uint64_t seenBlock = 0;
        std::uint64_t seenChunk = 0;
        int idleSpins = 0;

        for (;;)
        {
            {
                std::unique_lock<std::mutex> lock(cvMutex);
                cv.wait(lock, [this, index, &seenBlock]
                {
                    if (stopRequested.load(std::memory_order_acquire))
                        return true;

                    if (! sessionActive.load(std::memory_order_acquire))
                        return false;

                    if (index >= sessionWorkerLimit.load(
                                     std::memory_order_acquire))
                        return false;

                    return blockGeneration.load(std::memory_order_acquire)
                           != seenBlock;
                });

                if (stopRequested.load(std::memory_order_acquire))
                    return;

                seenBlock = blockGeneration.load(std::memory_order_acquire);
                seenChunk = blockChunkBase.load(std::memory_order_acquire);
            }

            for (;;)
            {
                if (stopRequested.load(std::memory_order_acquire))
                    return;

                if (! sessionActive.load(std::memory_order_acquire))
                    break;

                if (index >= sessionWorkerLimit.load(std::memory_order_acquire))
                    break;

                const std::uint64_t chunk =
                    chunkGeneration.load(std::memory_order_acquire);

                if (chunk == seenChunk)
                {
                    if (++idleSpins < 8192)
                        KLANG_MULTICORE_PAUSE();
                    else
                    {
                        idleSpins = 0;
                        std::this_thread::yield();
                    }
                    continue;
                }
                idleSpins = 0;

                seenChunk = chunk;

                auto run = jobRun.load(std::memory_order_relaxed);
                void* ctx = jobCtx.load(std::memory_order_relaxed);
                const int count =
                    jobTaskCount.load(std::memory_order_relaxed);
                const int mainTask =
                    mainTaskIndexValue.load(std::memory_order_relaxed);

                if (run != nullptr)
                {
                    for (;;)
                    {
                        const int idx =
                            nextTask.fetch_add(1, std::memory_order_acq_rel);
                        if (idx >= count)
                            break;

                        if (idx == mainTask)
                            continue;

                        run(ctx, idx);
                        remainingTasks.fetch_sub(1,
                                                 std::memory_order_acq_rel);
                    }
                }

                chunkFinished.fetch_add(1, std::memory_order_acq_rel);
            }
        }
    }

    std::mutex lifecycleMutex;
    std::mutex cvMutex;
    std::condition_variable cv;
    std::vector<std::thread> threads;

    std::atomic<bool> stopRequested{ false };
    std::atomic<bool> sessionActive{ false };
    alignas(64) std::atomic<int> capacityCount{ 0 };
    alignas(64) std::atomic<int> sessionWorkerLimit{ 0 };

    alignas(64) std::atomic<std::uint64_t> blockGeneration{ 0 };
    alignas(64) std::atomic<std::uint64_t> blockChunkBase{ 0 };
    alignas(64) std::atomic<std::uint64_t> chunkGeneration{ 0 };

    // Hot per-chunk handoff fields on separate cache lines: main and workers
    // hammer these every 16 samples.
    alignas(64) std::atomic<void (*)(void*, int)> jobRun{ nullptr };
    alignas(64) std::atomic<void*> jobCtx{ nullptr };
    alignas(64) std::atomic<int> jobTaskCount{ 0 };
    alignas(64) std::atomic<int> mainTaskIndexValue{ -1 };
    alignas(64) std::atomic<int> nextTask{ 0 };
    alignas(64) std::atomic<int> remainingTasks{ 0 };
    alignas(64) std::atomic<int> chunkFinished{ 0 };
};
} // namespace klang
