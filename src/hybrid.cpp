#include "hybrid.hpp"
#include "config.h"
#include "ocl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

using namespace std;

extern void bfWriteKeyFoundFile(const unsigned char *cw);

static uint64_t getTicksMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

string findKernelPath() {
    const char *candidates[] = {
        "src/aycwabtu.cl",
        "../src/aycwabtu.cl",
        "aycwabtu.cl",
        nullptr
    };
    for (int i = 0; candidates[i]; i++) {
        FILE *f = fopen(candidates[i], "r");
        if (f) { fclose(f); return candidates[i]; }
    }
    return "";
}

string loadKernelSource(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return "";
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    string src(sz, '\0');
    fread(&src[0], 1, sz, f);
    fclose(f);
    return src;
}

#ifdef HAVE_OPENCL

/* ==========================================================================
   Phase B - experimental bitsliced kernel (src/aycwabtu_bs.cl), host side
   ==========================================================================

   Loaded and built at runtime as a SECOND OpenCL program, next to the
   scalar program that ocl_init() already built in src/ocl.cpp.  It is
   disabled by default and only built/dispatched when AYCWABTU_OCL_BS=1
   is set in the environment; without that flag the search is bit-identical
   to the plain scalar path.

   Contract highlights (Phase B shared contract / plan.md B4+B5):
     - lane width is a BUILD-time choice: the program is compiled with
       -D AYCWABTU_BS_LANES=32|64|128 (32 -> uint, 64 -> ulong,
       128 -> uint4 inside the kernel)
     - one work-item = one outer key, exactly like aycwabtu_search, so the
       host reuses the scalar launch geometry: wg 128, sub-dispatches of at
       most ocl.itemsCap work-items, double-buffered `found` with look-ahead
       pipelining, and the same CPU verifyCw() gate on any reported winner
     - kernel entry point: aycwabtu_bs_search; identical buffer layout and
       atomic_cmpxchg found-protocol as the scalar kernel
     - inner_start/inner_count are passed through unchanged; the kernel
       batches the inner keys into LANES-wide lane groups internally

   Failure policy (never fatal): a missing file, unreadable source, failed
   build or missing kernel symbol logs ONE line and the run continues on
   the scalar kernel.  A runtime OpenCL error mid-search additionally
   disables the bitsliced kernel for the rest of the run and retries the
   current chunk on the scalar kernel, so no outer keys are skipped. */

struct BsContext {
    cl_program program = nullptr;
    cl_kernel  kernel  = nullptr;
    cl_mem     buf_probe = nullptr;
    cl_mem     buf_found[2] = {nullptr, nullptr};
    uint32_t   lanes = 0;     /* lane width the program was built with */
    bool       ready = false;
    bool       error = false; /* sticky: set on any OpenCL API failure */
};

/* Gate: -B / --bitsliced or AYCWABTU_OCL_BS=1 enables the bitsliced
   kernel (default OFF). */
static bool bs_requested(const Settings& settings) {
    if (settings.gpuBitsliced) return true;
    const char *env = std::getenv("AYCWABTU_OCL_BS");
    return env && env[0] == '1' && env[1] == '\0';
}

/* Same path-search pattern as findKernelPath() above (src/, ../src/, cwd). */
static string findBsKernelPath() {
    const char *candidates[] = {
        "src/aycwabtu_bs.cl",
        "../src/aycwabtu_bs.cl",
        "aycwabtu_bs.cl",
        nullptr
    };
    for (int i = 0; candidates[i]; i++) {
        FILE *f = fopen(candidates[i], "r");
        if (f) { fclose(f); return candidates[i]; }
    }
    return "";
}

/* B5 lane-width selection (does not print; the caller logs the outcome):
     - GPU devices default to 32 lanes: ~100-160 lane-words per work-item
       stays within the register budget for the bitsliced state
     - OpenCL CPU devices default to 128 lanes (maps onto host SIMD width)
     - AYCWABTU_OCL_LANES=32|64|128 overrides; any other value is a usage
       error, same policy as AYCWABTU_OCL_NGROUPS_CAP in ocl.cpp. */
static uint32_t selectLanes(cl_device_id device, const char **laneSrc) {
    uint32_t lanes = 32;
    *laneSrc = "GPU device default";

    cl_device_type dtype = 0;
    if (device &&
        clGetDeviceInfo(device, CL_DEVICE_TYPE, sizeof(dtype), &dtype,
                        nullptr) == CL_SUCCESS &&
        (dtype & CL_DEVICE_TYPE_CPU)) {
        lanes = 128;
        *laneSrc = "CPU device default";
    }

    const char *env = std::getenv("AYCWABTU_OCL_LANES");
    if (env && env[0]) {
        char *end = nullptr;
        long v = std::strtol(env, &end, 10);
        if (end == env || *end != '\0' || (v != 32 && v != 64 && v != 128)) {
            std::cerr << "Error: AYCWABTU_OCL_LANES must be 32, 64 or 128 (got \""
                      << env << "\")" << std::endl;
            exit(ERR_USAGE);
        }
        lanes = (uint32_t)v;
        *laneSrc = "AYCWABTU_OCL_LANES override";
    }
    return lanes;
}

static void bs_cleanup(BsContext& bs) {
    if (bs.buf_probe) { clReleaseMemObject(bs.buf_probe); bs.buf_probe = nullptr; }
    for (int i = 0; i < 2; i++) {
        if (bs.buf_found[i]) { clReleaseMemObject(bs.buf_found[i]); bs.buf_found[i] = nullptr; }
    }
    if (bs.kernel)  { clReleaseKernel(bs.kernel); bs.kernel = nullptr; }
    if (bs.program) { clReleaseProgram(bs.program); bs.program = nullptr; }
    bs.ready = false;
}

/* Load + build src/aycwabtu_bs.cl against the device/context/queue that
   ocl_init() already created.  Returns true when the bitsliced kernel is
   ready to dispatch; on any failure logs one line and returns false, and
   the caller simply keeps using the scalar kernel. */
static bool bs_init(OclContext& ocl, BsContext& bs) {
    bs.ready = false;
    bs.error = false;

    string path = findBsKernelPath();
    if (path.empty()) {
        std::cout << "OpenCL BS: src/aycwabtu_bs.cl not found - staying on the scalar kernel"
                  << std::endl;
        return false;
    }

    string src = loadKernelSource(path.c_str());
    if (src.empty()) {
        std::cout << "OpenCL BS: failed to read " << path
                  << " - staying on the scalar kernel" << std::endl;
        return false;
    }

    /* Lane width is a build-time option (B5). */
    const char *laneSrc = nullptr;
    uint32_t lanes = selectLanes(ocl.device, &laneSrc);

    char opts[64];
    snprintf(opts, sizeof(opts), "-cl-std=CL1.2 -DAYCWABTU_BS_LANES=%u", lanes);

    /* Announce the compile BEFORE it starts: building the bitsliced
       program can take a while (and is silent otherwise), which looks
       exactly like a hung search when only the OpenCL banner has been
       printed so far. */
    std::cout << "OpenCL BS: compiling " << path << " (LANES=" << lanes
              << ")..." << std::endl;
    uint64_t bsBuildT0 = getTicksMs();

    cl_int err;
    const char *sources[] = { src.c_str() };
    size_t lengths[] = { src.size() };
    bs.program = clCreateProgramWithSource(ocl.context, 1, sources, lengths, &err);
    if (err != CL_SUCCESS) {
        std::cerr << "OpenCL BS: clCreateProgramWithSource failed (" << err
                  << ") - staying on the scalar kernel" << std::endl;
        return false;
    }

    err = clBuildProgram(bs.program, 1, &ocl.device, opts, nullptr, nullptr);
    if (err != CL_SUCCESS) {
        std::cerr << "OpenCL BS: build of " << path << " failed (err " << err
                  << ") - staying on the scalar kernel" << std::endl;
        /* The build log is intentionally suppressed (one-line policy);
           set AYCWABTU_OCL_BS_VERBOSE=1 to dump it while debugging the
           experimental kernel. */
        const char *verbose = std::getenv("AYCWABTU_OCL_BS_VERBOSE");
        if (verbose && verbose[0] && verbose[0] != '0') {
            size_t log_size = 0;
            clGetProgramBuildInfo(bs.program, ocl.device, CL_PROGRAM_BUILD_LOG,
                                  0, nullptr, &log_size);
            if (log_size > 0) {
                std::vector<char> log(log_size + 1);
                clGetProgramBuildInfo(bs.program, ocl.device, CL_PROGRAM_BUILD_LOG,
                                      log_size, log.data(), nullptr);
                log[log_size] = '\0';
                std::cerr << "OpenCL BS build log:\n" << log.data() << std::endl;
            }
        }
        clReleaseProgram(bs.program);
        bs.program = nullptr;
        return false;
    }

    bs.kernel = clCreateKernel(bs.program, "aycwabtu_bs_search", &err);
    if (err != CL_SUCCESS) {
        std::cerr << "OpenCL BS: kernel aycwabtu_bs_search not found in " << path
                  << " (err " << err << ") - staying on the scalar kernel" << std::endl;
        bs_cleanup(bs);
        return false;
    }

    bs.lanes = lanes;
    bs.ready = true;
    std::cout << "OpenCL BS: bitsliced kernel ready (" << path
              << "), lane width " << lanes << " (" << laneSrc
              << "), built in " << (getTicksMs() - bsBuildT0) / 1000.0
              << " s" << std::endl;
    return true;
}

/* Convert the kernel-found u32 pair into the 8-byte CW.  Duplicated from
   ocl.cpp's static unpack_cw (that file is out of scope for this change);
   the layout matches what both kernels write into found[1..2]. */
static void bs_unpack_cw(uint32_t hi, uint32_t lo, uint8_t cw[8]) {
    cw[0] = (hi >> 24) & 0xFF;
    cw[1] = (hi >> 16) & 0xFF;
    cw[2] = (hi >>  8) & 0xFF;
    cw[3] = (hi)       & 0xFF;
    cw[4] = (lo >> 24) & 0xFF;
    cw[5] = (lo >> 16) & 0xFF;
    cw[6] = (lo >>  8) & 0xFF;
    cw[7] = (lo)       & 0xFF;
}

/* Work-group size: mirrors the scalar path (ocl.cpp wg_size). */
static const size_t BS_WG_SIZE = 128;

/* Mirror of ocl_search() from src/ocl.cpp for the bitsliced kernel, with
   the IDENTICAL outer-key launch geometry (B4): wg 128, sub-dispatches of
   at most ocl.itemsCap work-items, double-buffered `found` with the same
   look-ahead pipelining, and the same CPU-verify gate (verifyCw) on any
   reported winner.  Duplicated rather than shared because ocl.cpp is not
   part of this change.  inner_start/inner_count are passed through
   unchanged; the kernel handles LANES-wide batching internally. */
static bool bs_search(BsContext& bs, OclContext& ocl,
                      const uint8_t probedata[48],
                      uint32_t key_start, uint32_t key_count,
                      uint32_t inner_start, uint32_t inner_count,
                      uint8_t cw_out[8],
                      const std::atomic<int>* abortFlag,
                      uint32_t* keysProcessed) {
    if (!bs.ready) return false;

    cl_int err;

    /* Buffers created lazily on first call, cached in BsContext, reused
       across calls; released in bs_cleanup. */
    if (!bs.buf_probe) {
        bs.buf_probe = clCreateBuffer(ocl.context,
            CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR,
            48, (void*)probedata, &err);
        if (err != CL_SUCCESS) {
            std::cerr << "OpenCL BS error: clCreateBuffer(probe) failed ("
                      << err << ")" << std::endl;
            bs.error = true;
            if (keysProcessed) *keysProcessed = 0;
            return false;
        }
    }
    for (int i = 0; i < 2; i++) {
        if (!bs.buf_found[i]) {
            uint32_t found_init[3] = { 0, 0, 0 };
            bs.buf_found[i] = clCreateBuffer(ocl.context,
                CL_MEM_READ_WRITE | CL_MEM_COPY_HOST_PTR,
                sizeof(found_init), found_init, &err);
            if (err != CL_SUCCESS) {
                std::cerr << "OpenCL BS error: clCreateBuffer(found[" << i
                          << "]) failed (" << err << ")" << std::endl;
                bs.error = true;
                if (keysProcessed) *keysProcessed = 0;
                return false;
            }
        }
    }

    /* Constant kernel args - set once per call. */
    clSetKernelArg(bs.kernel, 0, sizeof(cl_mem), &bs.buf_probe);
    clSetKernelArg(bs.kernel, 4, sizeof(uint32_t), &inner_start);
    clSetKernelArg(bs.kernel, 5, sizeof(uint32_t), &inner_count);

    /* Same A5 pipelining as ocl_search: prologue sub-dispatch, then a
       look-ahead loop that keeps one sub-dispatch queued while the host
       waits for the previous read.  Sub-dispatch n uses buffer n % 2. */
    uint32_t found_init[3] = { 0, 0, 0 };
    uint32_t found_out[2][3] = {};
    cl_event read_events[2] = { nullptr, nullptr };

    auto enqueue_subdispatch = [&](uint32_t chunk_start, uint32_t chunk,
                                   int buf_idx) -> bool {
        err = clEnqueueWriteBuffer(ocl.queue, bs.buf_found[buf_idx], CL_FALSE, 0,
                                   sizeof(found_init), found_init,
                                   0, nullptr, nullptr);
        if (err != CL_SUCCESS) {
            std::cerr << "OpenCL BS error: clEnqueueWriteBuffer failed ("
                      << err << ")" << std::endl;
            bs.error = true;
            return false;
        }

        clSetKernelArg(bs.kernel, 1, sizeof(cl_mem), &bs.buf_found[buf_idx]);
        clSetKernelArg(bs.kernel, 2, sizeof(uint32_t), &chunk_start);
        clSetKernelArg(bs.kernel, 3, sizeof(uint32_t), &chunk);

        size_t global_size = ((chunk + BS_WG_SIZE - 1) / BS_WG_SIZE) * BS_WG_SIZE;
        err = clEnqueueNDRangeKernel(ocl.queue, bs.kernel, 1, nullptr,
                                     &global_size, &BS_WG_SIZE, 0, nullptr, nullptr);
        if (err != CL_SUCCESS) {
            std::cerr << "OpenCL BS error: clEnqueueNDRangeKernel failed ("
                      << err << ")" << std::endl;
            bs.error = true;
            return false;
        }

        err = clEnqueueReadBuffer(ocl.queue, bs.buf_found[buf_idx], CL_FALSE, 0,
                                  sizeof(found_out[buf_idx]), found_out[buf_idx],
                                  0, nullptr, &read_events[buf_idx]);
        if (err != CL_SUCCESS) {
            std::cerr << "OpenCL BS error: clEnqueueReadBuffer failed ("
                      << err << ")" << std::endl;
            bs.error = true;
            return false;
        }
        return true;
    };

    uint32_t num_sd = (key_count + ocl.itemsCap - 1) / ocl.itemsCap;

    if (num_sd > 0) {
        uint32_t c = (key_count < ocl.itemsCap) ? key_count : ocl.itemsCap;
        if (!enqueue_subdispatch(key_start, c, 0)) {
            if (keysProcessed) *keysProcessed = 0;
            return false;
        }
    }

    uint32_t offset = 0;
    uint32_t sd_idx = 0;
    while (sd_idx < num_sd) {
        if (abortFlag && abortFlag->load(std::memory_order_relaxed) != 0) {
            break;
        }

        int cur_buf = sd_idx % 2;

        if (sd_idx + 1 < num_sd) {
            uint32_t next_offset = (sd_idx + 1) * ocl.itemsCap;
            uint32_t remaining = key_count - next_offset;
            uint32_t next_chunk = (remaining < ocl.itemsCap) ? remaining : ocl.itemsCap;
            if (!enqueue_subdispatch(key_start + next_offset, next_chunk,
                                     (sd_idx + 1) % 2)) {
                if (keysProcessed) *keysProcessed = offset;
                clFinish(ocl.queue);
                return false;
            }
        }

        if (read_events[cur_buf]) {
            err = clWaitForEvents(1, &read_events[cur_buf]);
            if (err != CL_SUCCESS) {
                std::cerr << "OpenCL BS error: clWaitForEvents failed ("
                          << err << ")" << std::endl;
                bs.error = true;
                if (keysProcessed) *keysProcessed = offset;
                return false;
            }
            clReleaseEvent(read_events[cur_buf]);
            read_events[cur_buf] = nullptr;
        }

        uint32_t sd_offset = sd_idx * ocl.itemsCap;
        uint32_t sd_chunk = (key_count - sd_offset < ocl.itemsCap)
                                ? (key_count - sd_offset) : ocl.itemsCap;

        if (found_out[cur_buf][0] != 0) {
            uint8_t temp_cw[8];
            bs_unpack_cw(found_out[cur_buf][1], found_out[cur_buf][2], temp_cw);
            /* CPU-verify: reject any fabricated winner, same gate as scalar. */
            if (verifyCw(probedata, temp_cw)) {
                memcpy(cw_out, temp_cw, 8);
                if (keysProcessed) *keysProcessed = sd_offset + sd_chunk;
                clFinish(ocl.queue);
                return true;
            }
            /* False positive: not accepted, no retry - move on. */
        }

        offset = sd_offset + sd_chunk;
        sd_idx++;
    }

    clFinish(ocl.queue);
    for (int i = 0; i < 2; i++) {
        if (read_events[i]) { clReleaseEvent(read_events[i]); read_events[i] = nullptr; }
    }

    if (keysProcessed) *keysProcessed = offset;
    return false;
}

/* Route one outer-key chunk to the bitsliced kernel when it is available,
   else to the scalar kernel.  If the bitsliced kernel hits an OpenCL
   error mid-search, disable it for the rest of the run and RETRY the same
   chunk on the scalar kernel, so no outer keys are skipped. */
static bool gpuDispatch(OclContext& ocl, BsContext& bs,
                        const uint8_t probedata[48],
                        uint32_t key_start, uint32_t key_count,
                        uint8_t cw_out[8],
                        const std::atomic<int>* abortFlag,
                        uint32_t* keysProcessed) {
    if (bs.ready) {
        bool found = bs_search(bs, ocl, probedata, key_start, key_count,
                               0, 65536, cw_out, abortFlag, keysProcessed);
        if (!bs.error) return found;
        std::cerr << "OpenCL BS: disabling bitsliced kernel after runtime error - "
                     "continuing on the scalar kernel" << std::endl;
        bs_cleanup(bs);
        /* fall through: retry this chunk on the scalar kernel */
    }
    return ocl_search(ocl, probedata, key_start, key_count,
                      0, 65536, cw_out, abortFlag, keysProcessed);
}

static void gpuChunkWorker(WorkCoordinator* coordinator,
                           OclContext* ocl,
                           BsContext* bs,
                           const uint8_t probe[48],
                           uint32_t gpuChunkSize,
                           bool isBenchmark) {
    uint32_t chunkStart = 0;
    uint32_t count = 0;

    while (coordinator->getNextChunk(gpuChunkSize, chunkStart, count)) {
        uint8_t cw_out[8] = {0};
        uint32_t keysProcessed = 0;
        uint64_t chunkT0 = getTicksMs();
        bool found = gpuDispatch(*ocl, *bs, probe, chunkStart, count,
                                cw_out,
                                &coordinator->keyFound,
                                &keysProcessed);

        coordinator->gpuKeysDone.fetch_add((uint64_t)keysProcessed * 65536,
                                           std::memory_order_relaxed);

        if (ocl->error) {
            std::cerr << "\n[GPU] OpenCL error - GPU worker stopping. "
                      << "CPU threads continue alone.\n";
            return;
        }

        /* Bench-grade accounting: find-free chunks only (the found chunk
           early-exits and would inflate any rate computed over it). */
        if (!found) {
            uint64_t chunkMs = getTicksMs() - chunkT0;
            coordinator->gpuBenchKeys.fetch_add(
                (uint64_t)keysProcessed * 65536, std::memory_order_relaxed);
            coordinator->gpuBenchMs.fetch_add(chunkMs,
                                               std::memory_order_relaxed);
        }

        if (found) {
            /* ocl_search already verified cw_out against all 3 packets */
            if (coordinator->claimFound(999 /* GPU ID */, cw_out)) {
                printf("\n[GPU] key candidate successfully decrypted three packets\n");
                printf("KEY FOUND!!!    %02X %02X %02X [%02X]  %02X %02X %02X [%02X]\n",
                       cw_out[0], cw_out[1], cw_out[2], cw_out[3],
                       cw_out[4], cw_out[5], cw_out[6], cw_out[7]);
                printf("CPU verify: all 3 packets decrypted to 0x000001 - accepting key\n");
                if (!isBenchmark) {
                    bfWriteKeyFoundFile(cw_out);
                }
            }
            return;
        }

        if (coordinator->keyFound.load(std::memory_order_relaxed) != 0) {
            break;
        }
    }
}

#endif /* HAVE_OPENCL */

bool runHybridSearch(const Settings& settings,
                     const BSDriver* cpuDriver,
                     const unsigned char probedata[3][16],
                     uint32_t keyStart,
                     uint32_t keyStop,
                     bool isBenchmark,
                     bool isSelfTest,
                     uint8_t* foundCwOut) {
#ifndef HAVE_OPENCL
    (void)settings; (void)cpuDriver; (void)probedata;
    (void)keyStart; (void)keyStop; (void)isBenchmark;
    (void)isSelfTest; (void)foundCwOut;
    cerr << "Error: GPU (OpenCL) support was not compiled into this build.\n"
         << "       Rebuild on a machine with an OpenCL toolchain or run in CPU mode.\n";
    if (isSelfTest) return false;
    exit(ERR_FATAL);
#else
    string kernelPath = findKernelPath();
    if (kernelPath.empty()) {
        cerr << "Error: cannot find OpenCL kernel source (aycwabtu.cl)" << endl;
        cerr << "Searched: src/aycwabtu.cl, ../src/aycwabtu.cl, aycwabtu.cl" << endl;
        if (isSelfTest) return false;
        exit(ERR_FATAL);
    }
    if (!isBenchmark && !isSelfTest) {
        cout << "Loading kernel from: " << kernelPath << endl;
    }

    string kernelSrc = loadKernelSource(kernelPath.c_str());
    if (kernelSrc.empty()) {
        cerr << "Error: failed to read kernel source" << endl;
        if (isSelfTest) return false;
        exit(ERR_FATAL);
    }

    OclContext ocl;
    if (!ocl_init(ocl, kernelSrc.c_str())) {
        cerr << "Error: OpenCL initialization failed" << endl;
        if (isSelfTest) return false;
        exit(ERR_FATAL);
    }

    /* Phase B: optionally load + build the experimental bitsliced kernel
       (default OFF; AYCWABTU_OCL_BS=1 or -B).  bs_init() is never fatal: on a
       missing file or failed build it logs one line and we simply keep
       dispatching the scalar kernel ocl_init() already built. */
    BsContext bs;
    if (bs_requested(settings)) {
        bs_init(ocl, bs);
    }

    uint8_t probe[48];
    memcpy(probe, probedata, 48);

    uint64_t totalOuterKeys = (uint64_t)keyStop - keyStart + 1;
    uint32_t gpuChunkSize = 262144;
    char* env_chunk = std::getenv("AYCWABTU_GPU_CHUNK_SIZE");
    if (env_chunk && env_chunk[0]) {
        long cs = std::atol(env_chunk);
        if (cs >= 1) gpuChunkSize = (uint32_t)cs;
    } else {
        if (totalOuterKeys <= 128) {
            gpuChunkSize = 16;
        } else if (totalOuterKeys <= 65536) {
            gpuChunkSize = 512;
        }
    }

    if (!isSelfTest) {
        cout << "Hybrid search: keys " << hex << keyStart << " .. " << keyStop << dec
             << " (" << settings.numThreads << " CPU thread"
             << (settings.numThreads > 1 ? "s" : "") << " + GPU)" << endl;
        cout << "GPU chunk size: " << gpuChunkSize << " outer keys per launch" << endl;
    }

    WorkCoordinator coordinator;
    coordinator.keyStart = keyStart;
    coordinator.keyStop  = keyStop;
    coordinator.nextKey.store(keyStart);
    coordinator.keyFound.store(0);

    int numCpuThreads = settings.numThreads > 0 ? settings.numThreads : 1;
    vector<thread> threads;
    threads.reserve(numCpuThreads + 1);

    /* Spawn GPU worker */
    threads.emplace_back(gpuChunkWorker, &coordinator, &ocl, &bs,
                         probe, gpuChunkSize, isBenchmark);

    /* Spawn CPU workers */
    for (int t = 0; t < numCpuThreads; t++) {
        threads.emplace_back(cpuDriver->bruteForceChunkWorker,
                             &coordinator, t, numCpuThreads,
                             probedata, isBenchmark);
    }

    uint64_t startTime = getTicksMs();
    uint64_t totalCandidateKeys = totalOuterKeys * 65536ULL;
    const char prop[] = "|/-\\";
    int tick = 0;
    bool showedProgress = false;

    /* Monitor progress from main thread while workers are running */
    while (coordinator.keyFound.load(std::memory_order_relaxed) == 0 &&
           coordinator.nextKey.load(std::memory_order_relaxed) <= keyStop) {
        this_thread::sleep_for(chrono::milliseconds(200));

        uint64_t now = getTicksMs();
        double elapsed = (now - startTime) / 1000.0;
        if (elapsed <= 0.0) continue;

        uint64_t cpuDone = coordinator.cpuKeysDone.load(std::memory_order_relaxed);
        uint64_t gpuDone = coordinator.gpuKeysDone.load(std::memory_order_relaxed);
        uint64_t totalDone = cpuDone + gpuDone;

        /* GPU rate from bench-grade (find-free-chunk) accounting; 0.0 until
           the first full chunk completes - the coverage counter would report
           inflated rates while a found chunk collapses via early exit. */
        uint64_t bK = coordinator.gpuBenchKeys.load(std::memory_order_relaxed);
        uint64_t bMs = coordinator.gpuBenchMs.load(std::memory_order_relaxed);
        double cpuMcw = (cpuDone / elapsed) / 1e6;
        double gpuMcw = bMs > 0 ? (bK / (double)bMs) / 1000.0 : 0.0;
        double totalMcw = cpuMcw + gpuMcw;
        double pctDone = totalCandidateKeys > 0 ? (totalDone * 100.0) / totalCandidateKeys : 0.0;
        if (pctDone > 100.0) pctDone = 100.0;

        uint64_t curKey = coordinator.nextKey.load(std::memory_order_relaxed);
        if (curKey > keyStop) curKey = keyStop;

        if (!isSelfTest) {
            printf("\r%c [CPU+GPU] %.1f%% done | CPU: %.1f Mcw/s (%d th), GPU: %.1f Mcw/s | Total: %.1f Mcw/s | key %08X .. ",
                   prop[(tick++) & 3], pctDone, cpuMcw, numCpuThreads, gpuMcw, totalMcw, (uint32_t)curKey);
            fflush(stdout);
            showedProgress = true;
        }
    }

    /* Wait for all workers to finish */
    for (auto& t : threads) {
        if (t.joinable()) t.join();
    }

    if (showedProgress) {
        printf("\n");
        fflush(stdout);
    }

    ocl_cleanup(ocl);
    bs_cleanup(bs);

    bool found = (coordinator.keyFound.load() != 0);
    if (found) {
        if (foundCwOut) {
            coordinator.getFoundCw(foundCwOut);
        }
        uint64_t endTime = getTicksMs();
        double totalElapsed = (endTime - startTime) / 1000.0;
        if (totalElapsed > 0.0 && isBenchmark) {
            uint64_t cpuDone = coordinator.cpuKeysDone.load();
            uint64_t bK = coordinator.gpuBenchKeys.load();
            uint64_t bMs = coordinator.gpuBenchMs.load();
            /* GPU rate from find-free chunks only; 0.0 when the demo key
               sat in the very first chunk (nothing was sustained). */
            double gpuMcw = bMs > 0 ? (bK / (double)bMs) / 1000.0 : 0.0;
            double cpuMcw = (cpuDone / totalElapsed) / 1e6;
            printf("Benchmark complete in %.2f s: %.1f Mcw/s (CPU: %.1f Mcw/s, GPU: %.1f Mcw/s)\n",
                   totalElapsed, cpuMcw + gpuMcw, cpuMcw, gpuMcw);
        }
        return true;
    }

    if (!isSelfTest) {
        printf("\nStop key reached. No key found\n");
    }
    return false;
#endif
}

bool runGpuSearch(const Settings& settings,
                  const unsigned char probedata[3][16],
                  uint32_t keyStart,
                  uint32_t keyStop,
                  bool isBenchmark,
                  bool isSelfTest,
                  uint8_t* foundCwOut) {
#ifndef HAVE_OPENCL
    (void)settings; (void)probedata; (void)keyStart;
    (void)keyStop; (void)isBenchmark; (void)isSelfTest; (void)foundCwOut;
    cerr << "Error: GPU (OpenCL) support was not compiled into this build.\n"
         << "       Rebuild on a machine with an OpenCL toolchain or run in CPU mode.\n";
    if (isSelfTest) return false;
    exit(ERR_FATAL);
#else
    string kernelPath = findKernelPath();
    if (kernelPath.empty()) {
        cerr << "Error: cannot find OpenCL kernel source (aycwabtu.cl)" << endl;
        cerr << "Searched: src/aycwabtu.cl, ../src/aycwabtu.cl, aycwabtu.cl" << endl;
        if (isSelfTest) return false;
        exit(ERR_FATAL);
    }
    if (!isBenchmark && !isSelfTest) {
        cout << "Loading kernel from: " << kernelPath << endl;
    }

    string kernelSrc = loadKernelSource(kernelPath.c_str());
    if (kernelSrc.empty()) {
        cerr << "Error: failed to read kernel source" << endl;
        if (isSelfTest) return false;
        exit(ERR_FATAL);
    }

    OclContext ocl;
    if (!ocl_init(ocl, kernelSrc.c_str())) {
        cerr << "Error: OpenCL initialization failed" << endl;
        if (isSelfTest) return false;
        exit(ERR_FATAL);
    }

    /* Phase B: optionally load + build the experimental bitsliced kernel
       (default OFF; AYCWABTU_OCL_BS=1, or the -B flag).  Non-fatal: on failure we keep the
       scalar kernel. */
    BsContext bs;
    if (bs_requested(settings)) {
        bs_init(ocl, bs);
    }

    uint8_t probe[48];
    memcpy(probe, probedata, 48);

    uint32_t chunkSize = 262144;
    char* env_chunk = std::getenv("AYCWABTU_GPU_CHUNK_SIZE");
    if (env_chunk && env_chunk[0]) {
        long cs = std::atol(env_chunk);
        if (cs >= 1) chunkSize = (uint32_t)cs;
    }

    if (!isSelfTest) {
        cout << "GPU search: keys " << hex << keyStart << " .. " << keyStop << dec << endl;
        cout << "Chunk size: " << chunkSize << " outer keys per launch" << endl;
    }

    uint64_t outerKeysDone = 0;
    uint64_t totalOuterKeys = (uint64_t)keyStop - keyStart + 1;

    /* Honest rate accounting.  A chunk whose sub-dispatch reports a
       CPU-verified key ends EARLY: once found[0] is set the kernel's
       early-exit makes every remaining work-item return without doing
       its inner loop, so the chunk's wall time says nothing about
       sustained throughput.  This matters for -b: the internal demo key
       (00 11 22 33 44 00 00 44, outer key 00112233) sits INSIDE the
       benchmark range (00111500..FFFFFFFF), so the first chunk always
       reports a find; crediting it in full produced physically
       impossible rates (measured on RX 6600: 2863311 Mcw/s bitsliced,
       5812 Mcw/s scalar).  Only find-free chunks contribute to
       benchKeys/benchTimeMs; outerKeysDone still tracks coverage for
       the percent-done readout. */
    uint64_t benchKeys = 0;       /* candidate CWs in find-free chunks */
    uint64_t benchTimeMs = 0;     /* wall time of those chunks */

    for (uint64_t cur = keyStart; cur <= (uint64_t)keyStop; ) {
        uint32_t chunkStart = (uint32_t)cur;
        uint64_t remaining  = (uint64_t)keyStop - cur + 1;
        uint32_t count = (remaining < (uint64_t)chunkSize) ? (uint32_t)remaining : chunkSize;

        uint8_t cw_out[8] = {0};
        uint32_t keysProcessed = 0;
        uint64_t chunkT0 = getTicksMs();
        bool found = gpuDispatch(ocl, bs, probe, chunkStart, count,
                                 cw_out,
                                 nullptr,
                                 &keysProcessed);
        uint64_t chunkMs = getTicksMs() - chunkT0;

        outerKeysDone += keysProcessed;
        cur += keysProcessed;
        if (!found) {
            benchKeys += (uint64_t)keysProcessed * 65536ULL;
            benchTimeMs += chunkMs;
        }

        if (ocl.error) {
            std::cerr << "\nOpenCL error during GPU search - aborting.\n";
            bs_cleanup(bs);
            ocl_cleanup(ocl);
            return false;
        }

        /* CW per millisecond -> Mcw/s; 0 until the first find-free chunk
           has completed. */
        float mcwPerSec = benchTimeMs > 0
            ? (float)((double)benchKeys / (double)benchTimeMs) / 1000.0f
            : 0.0f;
        float pctDone = totalOuterKeys
            ? (outerKeysDone * 100.0f) / totalOuterKeys : 0.0f;

        if (!isSelfTest) {
            printf("\rGPU: %.1f%% done, %.1f Mcw/s, key %08X .. ",
                   pctDone, mcwPerSec, chunkStart + count);
            fflush(stdout);
        }

        if (found) {
            printf("\n\nGPU reports KEY FOUND: %02X %02X %02X [%02X]  %02X %02X %02X [%02X]\n",
                   cw_out[0], cw_out[1], cw_out[2], cw_out[3],
                   cw_out[4], cw_out[5], cw_out[6], cw_out[7]);

            if (verifyCw(probe, cw_out)) {
                printf("CPU verify: all 3 packets decrypted to 0x000001 - accepting key\n");
                if (!isBenchmark) {
                    bfWriteKeyFoundFile(cw_out);
                }
                if (foundCwOut) {
                    memcpy(foundCwOut, cw_out, 8);
                }
                if (isBenchmark && !isSelfTest) {
                    /* A benchmark measures sustained throughput, and the
                       demo key is an incidental find inside its range:
                       report it, do NOT credit its (early-exited) chunk
                       to the rate, and keep searching so the printed
                       rate converges on the real steady rate.  Interrupt
                       (Ctrl-C) or a -o stop key ends the benchmark.
                       The -s self-test passes isSelfTest=true and still
                       exits here as before. */
                    printf("Benchmark mode: continuing past found key "
                           "to measure the sustained rate (interrupt to stop)\n");
                } else {
                    bs_cleanup(bs);
                    ocl_cleanup(ocl);
                    return true;
                }
            } else {
                printf("CPU verify failed on GPU-reported key - not accepted (no retry)\n");
            }
        }
    }

    if (!isSelfTest) {
        printf("\nGPU search complete. No key found.\n");
    }
    bs_cleanup(bs);
    ocl_cleanup(ocl);
    return false;
#endif
}
