#include <iostream>
#include <thread>
#include <vector>
#include <chrono>

//#include <cuda.h>
//#pragma once

typedef int CUdevice;
typedef struct CUctx_st* CUcontext;

typedef enum {
    CUDA_SUCCESS = 0,
    CUDA_ERROR_OUT_OF_MEMORY   = 2,
    CUDA_ERROR_INVALID_CONTEXT = 201
} CUresult;

// cuInit
extern "C" CUresult cuInit(unsigned int Flags);

// cuDeviceGetCount
extern "C" CUresult cuDeviceGetCount(int* count);

// cuDeviceGet
extern "C" CUresult cuDeviceGet(CUdevice* device, int ordinal);

// cuDeviceGetName
extern "C" CUresult cuDeviceGetName(char* name, int len, CUdevice dev);

// cuDeviceComputeCapability
extern "C" CUresult cuDeviceComputeCapability(int *major, int *minor, CUdevice dev);

// cuCtxCreate / cuCtxDestroy
extern "C" CUresult cuCtxCreate(CUcontext* pctx, unsigned int flags, CUdevice dev);
extern "C" CUresult cuCtxSetCurrent(CUcontext ctx);
extern "C" CUresult cuCtxDestroy(CUcontext ctx);

// mem
extern "C" CUresult cuMemGetInfo(size_t* freeMem, size_t* totalMem);


// NVIDIA GeForce RTX 2060 SUPER
#define DO_SEQ     1
#define DO_THREADS (3)
#if DO_SEQ
constexpr int sleep = 0;
//constexpr int N = 50;
constexpr int N = 51;   // 8GB * 1024 / 51 -> 160.62745[MB/ctx]
//constexpr int N = 52; // CUDA_ERROR_OUT_OF_MEMORY   = 2
#else
constexpr int sleep = 250;
//constexpr int N = 1;  //   80msec
//constexpr int N = 5;  //  250msec
//constexpr int N = 10; //  550msec
//constexpr int N = 15; //  950msec
//constexpr int N = 20; // 1400msec
//constexpr int N = 25; // 2000msec
//constexpr int N = 30; // 2700msec
//constexpr int N = 40; // 4000msec
//constexpr int N = 50; // 5500msec
constexpr int N = 51; // with sleep
//constexpr int N = 52; // with sleep: CUDA_ERROR_OUT_OF_MEMORY   = 2
//constexpr int N = 60; // 6900msec
//constexpr int N = 61; // 9100msec
//constexpr int N = 62; // 9100msec
//constexpr int N = 63; // 9300msec
//constexpr int N = 64; // failed
#endif

#if DO_THREADS
CUcontext ctxs[N+(DO_THREADS-1)];
#else
CUcontext ctxs[N];
#endif

int init(int i) {
    CUresult res;

    std::this_thread::sleep_for(std::chrono::milliseconds(sleep*i));

    // --- Driver API 初期化 ---
    res = cuInit(0);
    if (res != CUDA_SUCCESS) {
        std::cerr << "cuInit failed: " << res << std::endl;
        return 1;
    }

    // --- デバイス数取得 ---
    int count = 0;
    res = cuDeviceGetCount(&count);
    if (res != CUDA_SUCCESS) {
        std::cerr << "cuDeviceGetCount failed: " << res << std::endl;
        return 1;
    }

    std::cout << "[" << i << "] ";
    std::cout << "CUDA devices: " << count << std::endl;
    if (count == 0) return 0;

    // --- 0番目のデバイスを取得 ---
    CUdevice dev;
    res = cuDeviceGet(&dev, 0);
    if (res != CUDA_SUCCESS) {
        std::cerr << "cuDeviceGet failed: " << res << std::endl;
        return 1;
    }

    char name[256];
    cuDeviceGetName(name, sizeof(name), dev);
    std::cout << "[" << i << "] ";
    std::cout << "Using device 0: " << name << std::endl;

    int major, minor;
    cuDeviceComputeCapability(&major, &minor, dev);
    std::cout << "[" << i << "] ";
    std::cout << "Compute SM: " << major << "." << minor << std::endl;

    // --- コンテキスト生成 ---
    CUcontext ctx;
    res = cuCtxCreate(&ctx, 0, dev);
    if (res != CUDA_SUCCESS) {
        std::cerr << "[" << i << "] ";
        std::cerr << "cuCtxCreate failed: " << res << std::endl;
        return 1;
    }

    size_t freeMem;
    size_t totalMem;
    cuMemGetInfo(&freeMem, &totalMem);

    ctxs[i] = ctx;
    std::cout << "[" << i << "] ";
    std::cout << "Context created: " << ctxs[i] << ", " << freeMem / (1024 * 1024) << "/" << totalMem / (1024 * 1024) << std::endl;

    return 0;
}

int main() {
    CUresult res;

    // 各スレッドの処理時間（ナノ秒）
#if DO_THREADS
    std::vector<long long> durations_ns(N+(DO_THREADS-1));
#else
    std::vector<long long> durations_ns(N);
#endif

#if DO_SEQ
#if DO_THREADS
    for (int i = 0; i < (N+(DO_THREADS-1))/DO_THREADS; ++i) {
        std::vector<std::thread> threads;
        threads.reserve(DO_THREADS);
        for (int t = 0; t < DO_THREADS; ++t) {
            threads.emplace_back([i, t, &durations_ns]() {
                auto start = std::chrono::steady_clock::now();

                int result = init(i*DO_THREADS+t);
                (void)result;

                auto end = std::chrono::steady_clock::now();
                auto diff = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

                durations_ns[i*DO_THREADS+t] = diff;
            });
        }
        for (auto &t : threads) {
            t.join();
        }
    }
#else
    for (int i = 0; i < N; ++i) {
        auto start = std::chrono::steady_clock::now();

        int result = init(i);
        (void)result;

        auto end = std::chrono::steady_clock::now();
        auto diff = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

        durations_ns[i] = diff;
    }
#endif
#else
    std::vector<std::thread> threads;
    threads.reserve(N);

    for (int i = 0; i < N; ++i) {
        threads.emplace_back([i, &durations_ns]() {
            auto start = std::chrono::steady_clock::now();

            int result = init(i);
            (void)result;

            auto end = std::chrono::steady_clock::now();
            auto diff = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count();

            durations_ns[i] = diff;
        });
    }
    for (auto &t : threads) {
        t.join();
    }
#endif

    // 表示は msec に変換
    for (int i = 0; i < N; ++i) {
        // --- コンテキスト破棄 ---
        cuCtxSetCurrent(ctxs[i]);
        res = cuCtxDestroy(ctxs[i]);
        if (res != CUDA_SUCCESS) {
            std::cerr << "[" << i << "] ";
            std::cerr << "cuCtxDestroy failed: " << res << ", " << ctxs[i] << std::endl;
            return 1;
        }

        double msec = durations_ns[i] / 1000000.0;
        std::cout << "thread " << i << ": " << msec << " ms\n";
    }

    return 0;
}
