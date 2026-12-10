/*
 * tools/aycwabtu_bs_test.cpp - Phase B6 GATING HARNESS for the bitsliced
 * CSA brute-force OpenCL kernel src/aycwabtu_bs.cl.
 *
 * Standalone OpenCL host program.  It verifies the bitsliced kernel against
 * the CPU CSA implementation (libdvbcsa, the repo's reference oracle) BEFORE
 * the kernel is allowed to be used for real searches.  It deliberately has no
 * dependency on hybrid.cpp / ocl.cpp internals; only the prebuilt libdvbcsa
 * objects are linked for the CPU oracle (craft + verify).
 *
 * SHARED CONTRACT under test (src/aycwabtu_bs.cl):
 *   - separate program file, loaded at runtime from disk,
 *   - built with -D AYCWABTU_BS_LANES=32|64|128 (word type uint|ulong|uint4),
 *   - kernel signature (mirrors scalar aycwabtu_search buffer conventions):
 *       __kernel void aycwabtu_bs_search(
 *           __global const u8  *probedata,   // 3 x 16 bytes encrypted TS payload
 *           __global volatile u32 *found,   // [flag, cw_hi, cw_lo]; atomic_cmpxchg
 *           u32 key_start, u32 key_count,   // outer_key = key_start + gid; gid>=count -> return
 *           u32 inner_start, u32 inner_count) // LANES inner keys per iteration, masked
 *   - one work-item = one outer key; iteration k covers inner keys
 *     [inner_start + k*LANES, ... + LANES), lane i = i-th of them,
 *   - early exit when found[0] != 0,
 *   - full scalar 3-packet verification on a quick-check hit, then the same
 *     atomic_cmpxchg protocol as the scalar kernel (found[1]=cw[0..3],
 *     found[2]=cw[4..7], big-endian packed - see aycwabtu.cl).
 *
 * SECTIONS
 *   0  CPU oracle self-check (libdvbcsa encrypt/decrypt round-trip)
 *   1  build check for every requested LANES value (default 32,64,128),
 *      incl. kernel arg-count sanity and private-memory report
 *   2  known-key test: 3x16 crafted ciphertext for CW 7F FA E9 62 A0 24 86 4A
 *      (outer 0x7FFAE9A0, inner 0x2486) - kernel must report exactly that CW.
 *      Additionally uses test/Testfile_CW_7FFAE9A02486.ts if present
 *      (same file the production `-s` self-test uses).
 *   3  negative tests: ranges guaranteed NOT to contain the key -> no find,
 *      clean return (also exercises gid >= key_count masking with key_count=0)
 *   4  randomized differential: N (default 64) random (outer,inner) pairs;
 *      for each, 3 packets are crafted with the CPU implementation from PES
 *      plaintext that decrypts for exactly that CW.  The kernel is launched
 *      over LANES-sized windows placing the key on lane 0, a middle lane and
 *      lane LANES-1, plus an inner_count that is NOT a multiple of LANES
 *      (inactive-lane masking).  Windows that do not contain the key
 *      (wrong inner window, wrong outer window) must stay silent.
 *   5  full-space lane sweep at small scale: one outer key, full 65536-key
 *      inner range, single planted key must be found and reported exactly.
 *
 * EXIT CODES
 *   0   all sections PASS
 *   1   at least one section FAILED (details printed)
 *   77  SKIP: src/aycwabtu_bs.cl not found (kernel not written yet)
 *
 * COMPILE (from the repository root; the libdvbcsa objects are the same ones
 * the makefile already builds for the main binary):
 *
 *   make obj/libdvbcsa/dvbcsa_algo.o obj/libdvbcsa/dvbcsa_block.o \
 *        obj/libdvbcsa/dvbcsa_key.o  obj/libdvbcsa/dvbcsa_stream.o
 *   g++ -O2 -std=c++17 -DHAVE_OPENCL -I src/libdvbcsa/dvbcsa \
 *       -o tools/aycwabtu_bs_test tools/aycwabtu_bs_test.cpp \
 *       obj/libdvbcsa/dvbcsa_algo.o obj/libdvbcsa/dvbcsa_block.o \
 *       obj/libdvbcsa/dvbcsa_key.o obj/libdvbcsa/dvbcsa_stream.o \
 *       -lOpenCL
 *
 * (The makefile target added by the parent session links the same objects.)
 *
 * USAGE
 *   tools/aycwabtu_bs_test [--platform <substr>] [--device <idx>] [--list]
 *       [--lanes 32,64,128] [--wg 64] [--n 64] [--seed 1]
 *
 * Device defaults: prefer the first platform exposing a GPU (ROCm's
 * "AMD Accelerated Parallel Processing" on this machine, AMD RX 6600), first
 * GPU device, work-group size 64.
 */

/* Contract: OpenCL 1.2 only - pin the header target so no 2.x/3.x-only
   APIs sneak in and the deprecated-alias warnings stay quiet.            */
#define CL_TARGET_OPENCL_VERSION 120
#include <CL/cl.h>
#include "dvbcsa.h"              /* -I src/libdvbcsa/dvbcsa */

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

/* ------------------------------------------------------------------ */
/* exit codes                                                           */
/* ------------------------------------------------------------------ */
#define EXIT_PASS 0
#define EXIT_FAIL 1
#define EXIT_SKIP 77

/* known-key constants (test/Testfile_CW_7FFAE9A02486.ts)               */
static const uint8_t  KNOWN_CW[8]   = {0x7F, 0xFA, 0xE9, 0x62, 0xA0, 0x24, 0x86, 0x4A};
static const uint32_t KNOWN_OUTER   = 0x7FFAE9A0u;   /* bytes 0,1,2,4    */
static const uint32_t KNOWN_INNER   = 0x2486u;       /* bytes 5,6        */

static const char *KERNEL_NAME = "aycwabtu_bs_search";
static const int   KERNEL_NUM_ARGS_EXPECTED = 6;

/* ------------------------------------------------------------------ */
/* misc helpers                                                        */
/* ------------------------------------------------------------------ */
static std::chrono::steady_clock::time_point now() {
    return std::chrono::steady_clock::now();
}
static double msSince(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(now() - t0).count();
}

static std::string cwStr(const uint8_t cw[8]) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%02X %02X %02X %02X %02X %02X %02X %02X",
             cw[0], cw[1], cw[2], cw[3], cw[4], cw[5], cw[6], cw[7]);
    return std::string(buf);
}

static std::string lower(std::string s) {
    for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32;
    return s;
}

static bool clOk(cl_int err, const char* what) {
    if (err == CL_SUCCESS) return true;
    printf("  OpenCL error %d (%s) in %s\n", (int)err,
           err == CL_INVALID_VALUE          ? "CL_INVALID_VALUE" :
           err == CL_OUT_OF_HOST_MEMORY     ? "CL_OUT_OF_HOST_MEMORY" :
           err == CL_OUT_OF_RESOURCES       ? "CL_OUT_OF_RESOURCES" :
           err == CL_INVALID_DEVICE         ? "CL_INVALID_DEVICE" :
           err == CL_BUILD_PROGRAM_FAILURE  ? "CL_BUILD_PROGRAM_FAILURE" :
           err == CL_INVALID_KERNEL_NAME    ? "CL_INVALID_KERNEL_NAME" :
           err == CL_INVALID_KERNEL_ARGS    ? "CL_INVALID_KERNEL_ARGS" :
           err == CL_INVALID_WORK_GROUP_SIZE? "CL_INVALID_WORK_GROUP_SIZE" :
                                              "see cl.h", what);
    return false;
}

/* ------------------------------------------------------------------ */
/* CW <-> (outer, inner) mapping (mirrors build_cw in aycwabtu.cl)      */
/* ------------------------------------------------------------------ */
static void cwFromOuterInner(uint32_t outer, uint32_t inner, uint8_t cw[8]) {
    cw[0] = (uint8_t)(outer >> 24);
    cw[1] = (uint8_t)(outer >> 16);
    cw[2] = (uint8_t)(outer >> 8);
    cw[3] = (uint8_t)(cw[0] + cw[1] + cw[2]);       /* checksum            */
    cw[4] = (uint8_t)(outer);
    cw[5] = (uint8_t)(inner >> 8);
    cw[6] = (uint8_t)(inner);
    cw[7] = (uint8_t)(cw[4] + cw[5] + cw[6]);       /* checksum            */
}

/* found[] -> 8-byte CW (same packing as the scalar kernel writes)      */
static void foundToCw(const uint32_t found[3], uint8_t cw[8]) {
    cw[0] = (uint8_t)(found[1] >> 24); cw[1] = (uint8_t)(found[1] >> 16);
    cw[2] = (uint8_t)(found[1] >> 8);  cw[3] = (uint8_t)(found[1]);
    cw[4] = (uint8_t)(found[2] >> 24); cw[5] = (uint8_t)(found[2] >> 16);
    cw[6] = (uint8_t)(found[2] >> 8);  cw[7] = (uint8_t)(found[2]);
}

/* ------------------------------------------------------------------ */
/* CPU oracle: libdvbcsa (same usage pattern as ocl.hpp verifyCw)        */
/* ------------------------------------------------------------------ */

/* Craft 3 x 16 bytes of ciphertext for `cw` from valid PES plaintext
   (00 00 01 ...).  Uses dvbcsa_encrypt, the exact inverse of the decrypt
   the kernel implements (kernel csa_decrypt_packet is an exact port of
   dvbcsa_decrypt with len=16).                                        */
static void craftProbe(std::mt19937_64& rng, const uint8_t cw[8],
                       uint8_t probe[48]) {
    dvbcsa_key_t key;
    dvbcsa_key_set(cw, &key);
    for (int p = 0; p < 3; p++) {
        uint8_t pkt[16];
        pkt[0] = 0x00; pkt[1] = 0x00; pkt[2] = 0x01;   /* PES start code  */
        for (int i = 3; i < 16; i++)
            pkt[i] = (uint8_t)(rng() & 0xFF);
        dvbcsa_encrypt(&key, pkt, 16);
        memcpy(probe + p * 16, pkt, 16);
    }
}

/* CPU-side verification: decrypt all three probe packets with libdvbcsa
   and require the 0x000001 PES start code in each.                     */
static bool cpuVerifyProbe(const uint8_t probe[48], const uint8_t cw[8]) {
    dvbcsa_key_t key;
    dvbcsa_key_set(cw, &key);
    for (int p = 0; p < 3; p++) {
        uint8_t data[16];
        memcpy(data, probe + p * 16, 16);
        dvbcsa_decrypt(&key, data, 16);
        if (data[0] != 0x00 || data[1] != 0x00 || data[2] != 0x01)
            return false;
    }
    return true;
}

/* ------------------------------------------------------------------ */
/* TS file extraction (minimal port of ayc_read_ts in src/ts.c for the  */
/* known-key probe; only used when test/Testfile_CW_7FFAE9A02486.ts     */
/* is reachable).                                                       */
/* ------------------------------------------------------------------ */
static const char* TS_CANDIDATES[] = {
    "test/Testfile_CW_7FFAE9A02486.ts",
    "../test/Testfile_CW_7FFAE9A02486.ts",
    "Testfile_CW_7FFAE9A02486.ts",
    nullptr,
};

static bool extractTsProbedata(const char* path, uint8_t probedata[48],
                               std::string* err) {
    FILE* f = fopen(path, "rb");
    if (!f) { *err = "cannot open file"; return false; }
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len < 0 || len % 188 != 0) {
        fclose(f); *err = "file size is not a multiple of 188 (not a TS file)";
        return false;
    }

    int lockpid = 0, lockparity = 2, probecount = 0;
    uint8_t buf[188];
    while (fread(buf, 1, 188, f) == 188 && probecount < 3) {
        if (buf[0] != 0x47) continue;
        int pid     = 0x1FFF & ((buf[1] << 8) | buf[2]);
        int pusi    = (buf[1] >> 6) & 1;
        int crypted = buf[3] >> 7;
        int parity  = (buf[3] >> 6) & 1;
        const uint8_t* data = nullptr;
        switch ((buf[3] >> 4) & 3) {
            case 1: data = buf + 4; break;                          /* payload only   */
            case 3:                                                  /* adapt + payload */
                if (buf[4] < 188 - 4 - 1 - 16)
                    data = buf + 4 + buf[4] + 1;
                break;
            default: break;                                          /* no payload     */
        }
        if (!data || !crypted || !pusi) continue;
        if (pid < 0x0020 || pid > 0x1FFE) continue;
        if (lockpid != 0 && lockpid != pid) continue;
        if (lockpid == 0) lockpid = pid;
        if (lockparity != 2 && lockparity != parity) {
            fclose(f);
            *err = "key period changed before 3 packets were collected";
            return false;
        }
        if (lockparity == 2) lockparity = parity;
        memcpy(probedata + probecount * 16, data, 16);
        probecount++;
    }
    fclose(f);
    if (probecount < 3) {
        *err = "fewer than 3 usable encrypted PUSI packets found";
        return false;
    }
    return true;
}

/* ------------------------------------------------------------------ */
/* OpenCL context                                                       */
/* ------------------------------------------------------------------ */
struct TestCtx {
    cl_platform_id platform = nullptr;
    cl_device_id   device   = nullptr;
    cl_context     context  = nullptr;
    cl_command_queue queue  = nullptr;
    cl_mem buf_probe = nullptr;     /* 48 bytes                        */
    cl_mem buf_found = nullptr;     /* 3 x u32                        */
    size_t wg = 64;
    std::string platformName, deviceName;
};

struct BsKern {
    cl_program program = nullptr;
    cl_kernel  kernel  = nullptr;
    int lanes = 0;
    cl_uint numArgs = 0;
    size_t wgMax = 0, prefMult = 0, localMem = 0;
    cl_ulong privMem = 0;
    bool havePrivMem = false;
};

static bool findKernelFile(std::string& path) {
    const char* candidates[] = {
        "src/aycwabtu_bs.cl",
        "../src/aycwabtu_bs.cl",
        "aycwabtu_bs.cl",
        nullptr
    };
    for (int i = 0; candidates[i]; i++) {
        FILE* f = fopen(candidates[i], "r");
        if (f) { fclose(f); path = candidates[i]; return true; }
    }
    printf("aycwabtu_bs_test: searched %s, %s, %s\n",
           candidates[0], candidates[1], candidates[2]);
    return false;
}

static std::string loadFile(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return "";
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::string src((size_t)sz, '\0');
    if (sz > 0 && fread(&src[0], 1, (size_t)sz, f) != (size_t)sz) {
        fclose(f); return "";
    }
    fclose(f);
    return src;
}

/* Enumerate platforms/devices; optionally list; pick per filters.
   Default: first platform with a GPU, its first GPU device.            */
static bool pickDevice(const std::string& platFilter, int devIndex,
                       bool listOnly, TestCtx& ctx) {
    cl_int err;
    cl_uint nplat = 0;
    err = clGetPlatformIDs(0, nullptr, &nplat);
    if (err != CL_SUCCESS || nplat == 0) {
        printf("FAIL: no OpenCL platforms found (clGetPlatformIDs err=%d, n=%u)\n",
               (int)err, nplat);
        return false;
    }
    std::vector<cl_platform_id> plats(nplat);
    clGetPlatformIDs(nplat, plats.data(), nullptr);

    struct Cand { cl_platform_id p; cl_device_id d; bool isGpu; std::string pname, dname; };
    std::vector<Cand> all;

    for (cl_uint pi = 0; pi < nplat; pi++) {
        char pname[256] = {0};
        clGetPlatformInfo(plats[pi], CL_PLATFORM_NAME, sizeof(pname), pname, nullptr);
        cl_uint ndev = 0;
        if (clGetDeviceIDs(plats[pi], CL_DEVICE_TYPE_ALL, 0, nullptr, &ndev)
                != CL_SUCCESS || ndev == 0) {
            if (listOnly)
                printf("platform %u: \"%s\" (no devices)\n", pi, pname);
            continue;
        }
        std::vector<cl_device_id> devs(ndev);
        clGetDeviceIDs(plats[pi], CL_DEVICE_TYPE_ALL, ndev, devs.data(), nullptr);
        for (cl_uint di = 0; di < ndev; di++) {
            char dname[256] = {0};
            cl_device_type dtype = 0;
            clGetDeviceInfo(devs[di], CL_DEVICE_NAME, sizeof(dname), dname, nullptr);
            clGetDeviceInfo(devs[di], CL_DEVICE_TYPE, sizeof(dtype), &dtype, nullptr);
            bool isGpu = (dtype & CL_DEVICE_TYPE_GPU) != 0;
            all.push_back({plats[pi], devs[di], isGpu, pname, dname});
            if (listOnly) {
                cl_uint cu = 0;
                clGetDeviceInfo(devs[di], CL_DEVICE_MAX_COMPUTE_UNITS, sizeof(cu), &cu, nullptr);
                printf("platform %u device %u: \"%s\" :: \"%s\" (%s, %u CUs)\n",
                       pi, di, pname, dname, isGpu ? "GPU" : "not-GPU", cu);
            }
        }
    }
    if (listOnly) return false;   /* caller exits 0 */

    /* select platform */
    cl_platform_id plat = nullptr;
    std::string platName;
    if (!platFilter.empty()) {
        std::string lf = lower(platFilter);
        for (auto& c : all)
            if (lower(c.pname).find(lf) != std::string::npos) {
                plat = c.p; platName = c.pname; break;
            }
        if (!plat) {
            printf("FAIL: no OpenCL platform matches --platform \"%s\"\n",
                   platFilter.c_str());
            return false;
        }
    } else {
        for (auto& c : all)
            if (c.isGpu) { plat = c.p; platName = c.pname; break; }
        if (!plat && !all.empty()) { plat = all[0].p; platName = all[0].pname; }
    }
    if (!plat) {
        printf("FAIL: no OpenCL devices available at all\n");
        return false;
    }

    /* select device on that platform */
    const Cand* pick = nullptr;
    std::vector<const Cand*> onPlat;
    for (auto& c : all) if (c.p == plat) onPlat.push_back(&c);
    if (devIndex >= 0) {
        if ((size_t)devIndex >= onPlat.size()) {
            printf("FAIL: --device %d out of range (platform \"%s\" has %zu devices)\n",
                   devIndex, platName.c_str(), onPlat.size());
            return false;
        }
        pick = onPlat[devIndex];
    } else {
        for (auto* c : onPlat) if (c->isGpu) { pick = c; break; }
        if (!pick) pick = onPlat[0];
    }

    ctx.platform = pick->p;
    ctx.device   = pick->d;
    ctx.platformName = pick->pname;
    ctx.deviceName   = pick->dname;
    return true;
}

static bool initContext(TestCtx& ctx) {
    cl_int err;
    ctx.context = clCreateContext(nullptr, 1, &ctx.device, nullptr, nullptr, &err);
    if (!clOk(err, "clCreateContext")) return false;
    ctx.queue = clCreateCommandQueue(ctx.context, ctx.device, 0, &err);
    if (!clOk(err, "clCreateCommandQueue")) return false;

    uint8_t probe_zero[48] = {0};
    ctx.buf_probe = clCreateBuffer(ctx.context,
        CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR, 48, probe_zero, &err);
    if (!clOk(err, "clCreateBuffer(probe)")) return false;

    uint32_t found_zero[3] = {0, 0, 0};
    ctx.buf_found = clCreateBuffer(ctx.context,
        CL_MEM_READ_WRITE | CL_MEM_COPY_HOST_PTR, 12, found_zero, &err);
    if (!clOk(err, "clCreateBuffer(found)")) return false;
    return true;
}

static bool buildBsKernel(TestCtx& ctx, const std::string& source,
                          int lanes, BsKern& K) {
    cl_int err;
    K.lanes = lanes;
    const char* src = source.c_str();
    size_t len = source.size();
    K.program = clCreateProgramWithSource(ctx.context, 1, &src, &len, &err);
    if (!clOk(err, "clCreateProgramWithSource")) return false;

    char options[128];
    snprintf(options, sizeof(options),
             "-cl-std=CL1.2 -DAYCWABTU_BS_LANES=%d", lanes);
    err = clBuildProgram(K.program, 1, &ctx.device, options, nullptr, nullptr);
    if (err != CL_SUCCESS) {
        printf("  LANES=%d: build FAILED (%d) with options \"%s\"\n",
               lanes, (int)err, options);
        size_t logsz = 0;
        clGetProgramBuildInfo(K.program, ctx.device, CL_PROGRAM_BUILD_LOG,
                              0, nullptr, &logsz);
        if (logsz > 1) {
            std::vector<char> log(logsz + 1, 0);
            clGetProgramBuildInfo(K.program, ctx.device, CL_PROGRAM_BUILD_LOG,
                                  logsz, log.data(), nullptr);
            printf("  ---- build log begin ----\n%s  ---- build log end ----\n",
                   log.data());
        }
        return false;
    }

    K.kernel = clCreateKernel(K.program, KERNEL_NAME, &err);
    if (err != CL_SUCCESS) {
        printf("  LANES=%d: kernel \"%s\" not found (clCreateKernel err=%d)\n"
               "  CONTRACT DEVIATION: the program must define __kernel void %s\n",
               lanes, KERNEL_NAME, (int)err, KERNEL_NAME);
        return false;
    }

    err = clGetKernelInfo(K.kernel, CL_KERNEL_NUM_ARGS, sizeof(cl_uint),
                          &K.numArgs, nullptr);
    if (!clOk(err, "clGetKernelInfo(CL_KERNEL_NUM_ARGS)")) return false;
    if ((int)K.numArgs != KERNEL_NUM_ARGS_EXPECTED) {
        printf("  LANES=%d: CONTRACT DEVIATION: kernel \"%s\" has %u args, expected %d\n"
               "  (probedata, found, key_start, key_count, inner_start, inner_count)\n",
               lanes, KERNEL_NAME, K.numArgs, KERNEL_NUM_ARGS_EXPECTED);
        return false;
    }

    err = clGetKernelWorkGroupInfo(K.kernel, ctx.device, CL_KERNEL_WORK_GROUP_SIZE,
                                   sizeof(K.wgMax), &K.wgMax, nullptr);
    if (!clOk(err, "CL_KERNEL_WORK_GROUP_SIZE")) return false;
    err = clGetKernelWorkGroupInfo(K.kernel, ctx.device,
                                   CL_KERNEL_PREFERRED_WORK_GROUP_SIZE_MULTIPLE,
                                   sizeof(K.prefMult), &K.prefMult, nullptr);
    if (!clOk(err, "CL_KERNEL_PREFERRED_WORK_GROUP_SIZE_MULTIPLE")) return false;
    err = clGetKernelWorkGroupInfo(K.kernel, ctx.device, CL_KERNEL_LOCAL_MEM_SIZE,
                                   sizeof(K.localMem), &K.localMem, nullptr);
    if (!clOk(err, "CL_KERNEL_LOCAL_MEM_SIZE")) return false;
    err = clGetKernelWorkGroupInfo(K.kernel, ctx.device, CL_KERNEL_PRIVATE_MEM_SIZE,
                                   sizeof(K.privMem), &K.privMem, nullptr);
    K.havePrivMem = (err == CL_SUCCESS);
    if (!K.havePrivMem)
        printf("  LANES=%d: CL_KERNEL_PRIVATE_MEM_SIZE not available (err=%d)\n",
               lanes, (int)err);
    return true;
}

/* ------------------------------------------------------------------ */
/* one kernel launch + result check                                     */
/* ------------------------------------------------------------------ */
static bool launchSearch(TestCtx& ctx, cl_kernel k, const uint8_t probe[48],
                         uint32_t key_start, uint32_t key_count,
                         uint32_t inner_start, uint32_t inner_count,
                         uint32_t out_found[3], double* ms_out) {
    cl_int err;
    err = clEnqueueWriteBuffer(ctx.queue, ctx.buf_probe, CL_TRUE, 0, 48,
                               probe, 0, nullptr, nullptr);
    if (!clOk(err, "clEnqueueWriteBuffer(probe)")) return false;

    const uint32_t zero[3] = {0, 0, 0};
    err = clEnqueueWriteBuffer(ctx.queue, ctx.buf_found, CL_TRUE, 0, 12,
                               zero, 0, nullptr, nullptr);
    if (!clOk(err, "clEnqueueWriteBuffer(found zeroing)")) return false;

    if (!clOk(clSetKernelArg(k, 0, sizeof(cl_mem), &ctx.buf_probe), "arg0 probedata")) return false;
    if (!clOk(clSetKernelArg(k, 1, sizeof(cl_mem), &ctx.buf_found),  "arg1 found")) return false;
    if (!clOk(clSetKernelArg(k, 2, sizeof(uint32_t), &key_start),   "arg2 key_start")) return false;
    if (!clOk(clSetKernelArg(k, 3, sizeof(uint32_t), &key_count),   "arg3 key_count")) return false;
    if (!clOk(clSetKernelArg(k, 4, sizeof(uint32_t), &inner_start), "arg4 inner_start")) return false;
    if (!clOk(clSetKernelArg(k, 5, sizeof(uint32_t), &inner_count), "arg5 inner_count")) return false;

    size_t gsize = ((uint64_t)key_count + ctx.wg - 1) / ctx.wg * ctx.wg;
    if (gsize == 0) gsize = ctx.wg;

    auto t0 = now();
    err = clEnqueueNDRangeKernel(ctx.queue, k, 1, nullptr, &gsize, &ctx.wg,
                                 0, nullptr, nullptr);
    if (!clOk(err, "clEnqueueNDRangeKernel")) return false;
    err = clFinish(ctx.queue);
    if (!clOk(err, "clFinish")) return false;
    *ms_out = msSince(t0);

    err = clEnqueueReadBuffer(ctx.queue, ctx.buf_found, CL_TRUE, 0, 12,
                              out_found, 0, nullptr, nullptr);
    if (!clOk(err, "clEnqueueReadBuffer(found)")) return false;
    return true;
}

/* Check a launch result.  expectFind=false -> require silence.
   expectCw != nullptr -> require exact CW match (reported CW additionally
   CPU-verified for the diagnostic message when it mismatches).           */
static bool checkResult(const char* tag, bool expectFind,
                        const uint8_t* expectCw, const uint32_t found[3],
                        const uint8_t probe[48]) {
    if (!expectFind) {
        if (found[0] == 0) return true;
        uint8_t got[8];
        foundToCw(found, got);
        printf("    %s: expected NO find, but kernel reported flag=%u CW %s",
               tag, found[0], cwStr(got).c_str());
        if (cpuVerifyProbe(probe, got))
            printf(" (CPU-verifies: probe data is ambiguous - two CWs decrypt it)");
        printf("\n");
        return false;
    }
    if (found[0] == 0) {
        printf("    %s: expected a find, kernel reported none\n", tag);
        return false;
    }
    if (!expectCw) return true;
    uint8_t got[8];
    foundToCw(found, got);
    if (memcmp(got, expectCw, 8) != 0) {
        printf("    %s: CW MISMATCH: expected %s, kernel reported %s",
               tag, cwStr(expectCw).c_str(), cwStr(got).c_str());
        if (cpuVerifyProbe(probe, got))
            printf(" (reported CW CPU-verifies: probe data is ambiguous)");
        printf("\n");
        return false;
    }
    return true;
}

/* ------------------------------------------------------------------ */
/* section bookkeeping                                                  */
/* ------------------------------------------------------------------ */
struct Res { std::string label; bool pass; double ms; };
static std::vector<Res> g_results;

static void finishSection(const std::string& label, bool pass, double ms) {
    printf("  [%s] %s (%.1f ms)\n", pass ? "PASS" : "FAIL", label.c_str(), ms);
    g_results.push_back({label, pass, ms});
}

static void sectionHeader(const std::string& s) {
    printf("\n%s\n", s.c_str());
}

/* global RNG (seeded in main, deterministic default)                   */
static std::mt19937_64 g_rng(1);

/* ================================================================== */
/* Section 0: CPU oracle self-check                                     */
/* ================================================================== */
static bool section0() {
    auto t0 = now();
    bool ok = true;

    /* round-trip on the known key */
    uint8_t probe[48];
    craftProbe(g_rng, KNOWN_CW, probe);
    if (!cpuVerifyProbe(probe, KNOWN_CW)) {
        printf("  libdvbcsa round-trip FAILED for the known CW %s\n",
               cwStr(KNOWN_CW).c_str());
        ok = false;
    }

    /* a few random round-trips */
    for (int i = 0; i < 4 && ok; i++) {
        uint32_t outer = (uint32_t)g_rng();
        uint32_t inner = (uint32_t)(g_rng() & 0xFFFF);
        uint8_t cw[8];
        cwFromOuterInner(outer, inner, cw);
        craftProbe(g_rng, cw, probe);
        if (!cpuVerifyProbe(probe, cw)) {
            printf("  libdvbcsa round-trip FAILED for CW %s (outer=%08X inner=%04X)\n",
                   cwStr(cw).c_str(), outer, inner);
            ok = false;
        }
    }

    /* known-key CW must match its outer/inner decomposition */
    uint8_t cwchk[8];
    cwFromOuterInner(KNOWN_OUTER, KNOWN_INNER, cwchk);
    if (memcmp(cwchk, KNOWN_CW, 8) != 0) {
        printf("  known CW decomposition mismatch: %s != %s\n",
               cwStr(cwchk).c_str(), cwStr(KNOWN_CW).c_str());
        ok = false;
    }

    finishSection("Section 0: CPU oracle self-check (libdvbcsa round-trip)",
                  ok, msSince(t0));
    return ok;
}

/* ================================================================== */
/* Section 2: known-key test                                            */
/* ================================================================== */
static bool section2(TestCtx& ctx, BsKern& K, const uint8_t probe[48],
                     const uint8_t expectCw[8], const char* variant,
                     double* ms_sum) {
    uint32_t found[3];
    double ms;
    /* outer window 0x7FFAE980..0x7FFAE9BF (64 keys, contains 0x7FFAE9A0),
       full inner space - the production self-test geometry              */
    if (!launchSearch(ctx, K.kernel, probe,
                      0x7FFAE980u, 64,
                      0, 65536,
                      found, &ms)) {
        printf("  %s: launch FAILED (OpenCL error)\n", variant);
        return false;
    }
    *ms_sum += ms;
    bool ok = checkResult(variant, true, expectCw, found, probe);
    uint8_t rep[8];
    if (found[0]) foundToCw(found, rep);
    printf("    %s: outer=0x7FFAE980 count=64 inner=0..65536 -> "
           "flag=%u%s%s (%.1f ms)\n", variant, found[0],
           found[0] ? " CW " : "",
           found[0] ? cwStr(rep).c_str() : "", ms);
    return ok;
}

static bool runSection2(TestCtx& ctx, BsKern& K) {
    auto t0 = now();
    double msSum = 0;
    bool ok = true;

    /* 2a: crafted probe for the known CW (always available) */
    uint8_t probe[48];
    craftProbe(g_rng, KNOWN_CW, probe);
    if (!cpuVerifyProbe(probe, KNOWN_CW)) {
        printf("  crafted known-key probe failed CPU verification (oracle bug)\n");
        finishSection("Section 2 [LANES=" + std::to_string(K.lanes) +
                      "]: known-key search", false, msSince(t0));
        return false;
    }
    ok = section2(ctx, K, probe, KNOWN_CW, "crafted-probe", &msSum) && ok;

    /* 2b: real TS file probe (production self-test data), if reachable */
    bool tsProbed = false;
    for (int i = 0; TS_CANDIDATES[i] && !tsProbed; i++) {
        FILE* f = fopen(TS_CANDIDATES[i], "r");
        if (!f) continue;
        fclose(f);
        tsProbed = true;
        std::string err;
        uint8_t tsProbe[48];
        printf("  using TS probe from %s\n", TS_CANDIDATES[i]);
        if (!extractTsProbedata(TS_CANDIDATES[i], tsProbe, &err)) {
            printf("  TS probe extraction failed: %s\n", err.c_str());
            ok = false;
        } else if (!cpuVerifyProbe(tsProbe, KNOWN_CW)) {
            printf("  TS probe does NOT decrypt to PES for the known CW "
                   "(harness or file problem)\n");
            ok = false;
        } else {
            ok = section2(ctx, K, tsProbe, KNOWN_CW, "TS-file-probe", &msSum) && ok;
        }
    }
    if (!tsProbed)
        printf("  (no TS test file reachable; the crafted-probe case "
               "constitutes section 2)\n");

    finishSection("Section 2 [LANES=" + std::to_string(K.lanes) +
                  "]: known-key search", ok, msSince(t0));
    return ok;
}

/* ================================================================== */
/* Section 3: negative tests                                            */
/* ================================================================== */
static bool runSection3(TestCtx& ctx, BsKern& K) {
    auto t0 = now();
    uint8_t probe[48];
    craftProbe(g_rng, KNOWN_CW, probe);
    bool ok = true;
    uint32_t found[3];
    double ms;

    struct Neg { const char* tag; uint32_t ks, kc, is, ic; } cases[] = {
        /* outer range far from the key (byte2 differs), full inner space */
        {"wrong-outer-window", 0x7FFAE800u, 64, 0, 65536},
        /* right outer key, inner window that excludes 0x2486            */
        {"wrong-inner-window", 0x7FFAE9A0u, 1, 0x8000, 0x8000},
        /* key_count=0: every gid must return immediately (masking edge)  */
        {"empty-outer-range",  0x7FFAE9A0u, 0, 0, 65536},
    };
    for (auto& c : cases) {
        if (!launchSearch(ctx, K.kernel, probe, c.ks, c.kc, c.is, c.ic,
                          found, &ms)) {
            printf("  %s: launch FAILED (OpenCL error)\n", c.tag);
            ok = false;
            continue;
        }
        printf("    %s: outer=0x%08X count=%u inner=%u..%u -> flag=%u (%.1f ms)\n",
               c.tag, c.ks, c.kc, c.is, c.is + c.ic, found[0], ms);
        ok = checkResult(c.tag, false, nullptr, found, probe) && ok;
    }

    finishSection("Section 3 [LANES=" + std::to_string(K.lanes) +
                  "]: negative ranges (no find, clean return)", ok, msSince(t0));
    return ok;
}

/* ================================================================== */
/* Section 4: randomized differential vs CPU                            */
/* ================================================================== */
static bool runSection4(TestCtx& ctx, BsKern& K, int N) {
    auto t0 = now();
    const uint32_t L = (uint32_t)K.lanes;
    int fails = 0, launches = 0;
    std::mt19937_64 pairRng(g_rng());   /* keep pair choice deterministic */

    for (int i = 0; i < N; i++) {
        uint32_t outer = (uint32_t)pairRng();
        /* keep inner well inside [0,65536) so all lane offsets/windows fit */
        uint32_t lo = 32 * L, hi = 65536 - 32 * L;
        uint32_t inner = lo + (uint32_t)(pairRng() % (uint64_t)(hi - lo + 1));
        uint8_t cw[8], probe[48];
        cwFromOuterInner(outer, inner, cw);
        craftProbe(pairRng, cw, probe);
        if (!cpuVerifyProbe(probe, cw)) {
            printf("  pair %d: CPU oracle failed to verify its own crafted "
                   "probe - aborting section\n", i);
            finishSection("Section 4 [LANES=" + std::to_string(K.lanes) +
                          "]: randomized differential vs CPU", false, msSince(t0));
            return false;
        }

        /* outer window containing the planted key (5 keys, masks gids) */
        uint32_t ks = (outer >= 4) ? outer - 4 : 0;
        uint32_t kc = (outer >= 4) ? 9 : outer + 5;

        struct Pos { const char* tag; uint32_t is, ic; } posCases[] = {
            {"lane 0",              inner,          2 * L},
            {"middle lane",         inner - L / 2,  2 * L},
            {"last lane",           inner - (L-1),  2 * L},
            {"unaligned inner_count (lane masking)", inner - 3, 2 * L + 5},
        };
        uint32_t found[3];
        double ms;
        for (auto& c : posCases) {
            if (!launchSearch(ctx, K.kernel, probe, ks, kc, c.is, c.ic,
                              found, &ms)) {
                printf("  pair %d %s: launch FAILED (OpenCL error)\n", i, c.tag);
                fails++; launches++;
                continue;
            }
            launches++;
            char tag[96];
            snprintf(tag, sizeof(tag), "pair %d %s (outer=0x%08X inner_start=%u inner_count=%u)",
                     i, c.tag, ks, c.is, c.ic);
            if (!checkResult(tag, true, cw, found, probe)) fails++;
        }

        /* negative: same outer window, inner window that MISSES the key */
        uint32_t neg_is = inner + 12 * L, neg_ic = 4 * L;
        if (!launchSearch(ctx, K.kernel, probe, ks, kc, neg_is, neg_ic,
                          found, &ms)) {
            printf("  pair %d wrong-inner-window: launch FAILED\n", i);
            fails++; launches++;
        } else {
            launches++;
            char tag[96];
            snprintf(tag, sizeof(tag), "pair %d wrong-inner-window (inner=%u..%u)",
                     i, neg_is, neg_is + neg_ic);
            if (!checkResult(tag, false, nullptr, found, probe)) fails++;
        }

        /* negative: outer window that MISSES the key, inner window that
           CONTAINS it (wrong outer keys must stay silent)                */
        uint32_t nks = (outer >= 8) ? outer - 8 : outer + 8;
        uint32_t nkc = 4;
        uint32_t wis = inner - 16 * L, wic = 32 * L;   /* contains inner */
        if (!launchSearch(ctx, K.kernel, probe, nks, nkc, wis, wic,
                          found, &ms)) {
            printf("  pair %d wrong-outer-window: launch FAILED\n", i);
            fails++; launches++;
        } else {
            launches++;
            char tag[96];
            snprintf(tag, sizeof(tag), "pair %d wrong-outer-window (outer=0x%08X count=%u)",
                     i, nks, nkc);
            if (!checkResult(tag, false, nullptr, found, probe)) fails++;
        }

        if ((i + 1) % 16 == 0)
            printf("    ... %d/%d pairs done (%d launches, %d failures so far)\n",
                   i + 1, N, launches, fails);
    }

    bool ok = (fails == 0);
    if (!ok)
        printf("  %d of %d launches in %d pairs FAILED\n", fails, launches, N);
    finishSection("Section 4 [LANES=" + std::to_string(K.lanes) +
                  "]: randomized differential vs CPU (" + std::to_string(N) +
                  " pairs)", ok, msSince(t0));
    return ok;
}

/* ================================================================== */
/* Section 5: full-space lane sweep, small scale                        */
/* ================================================================== */
static bool sweepOne(TestCtx& ctx, BsKern& K, const uint8_t probe[48],
                     uint32_t outer, const uint8_t expectCw[8], const char* tag) {
    uint32_t found[3];
    double ms;
    if (!launchSearch(ctx, K.kernel, probe, outer, 1, 0, 65536, found, &ms)) {
        printf("  %s: launch FAILED (OpenCL error)\n", tag);
        return false;
    }
    double mcwps = ms > 0 ? 65536.0 / ms : 0.0;
    printf("    %s: outer=0x%08X inner=0..65536 -> flag=%u (%.1f ms, %.2f inner-keys/ms)\n",
           tag, outer, found[0], ms, mcwps);
    return checkResult(tag, true, expectCw, found, probe);
}

static bool runSection5(TestCtx& ctx, BsKern& K) {
    auto t0 = now();
    bool ok = true;

    /* known key, crafted probe */
    uint8_t probe[48];
    craftProbe(g_rng, KNOWN_CW, probe);
    ok = sweepOne(ctx, K, probe, KNOWN_OUTER, KNOWN_CW,
                  "known-key sweep") && ok;

    /* one random planted key, full inner space from a single outer key  */
    uint32_t outer = (uint32_t)g_rng();
    uint32_t inner = (uint32_t)(g_rng() & 0xFFFF);
    uint8_t cw[8];
    cwFromOuterInner(outer, inner, cw);
    craftProbe(g_rng, cw, probe);
    if (!cpuVerifyProbe(probe, cw)) {
        printf("  random sweep probe failed CPU verification (oracle bug)\n");
        ok = false;
    } else {
        ok = sweepOne(ctx, K, probe, outer, cw, "random-key sweep") && ok;
    }

    finishSection("Section 5 [LANES=" + std::to_string(K.lanes) +
                  "]: full 65536 inner-key sweep (single planted key)", ok,
                  msSince(t0));
    return ok;
}

/* ================================================================== */
/* main                                                                 */
/* ================================================================== */
static void usage(const char* prog) {
    printf("usage: %s [--platform <substr>] [--device <idx>] [--list]\n"
           "            [--lanes 32,64,128] [--wg <n>] [--n <pairs>] [--seed <n>]\n",
           prog);
}

int main(int argc, char** argv) {
    std::string platFilter;
    int devIndex = -1;
    bool listOnly = false;
    std::vector<int> lanesList = {32, 64, 128};
    size_t wg = 64;
    int npairs = 64;
    uint64_t seed = 1;

    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> const char* {
            if (i + 1 >= argc) { usage(argv[0]); exit(EXIT_FAIL); }
            return argv[++i];
        };
        if (a == "--list") listOnly = true;
        else if (a == "--platform" || a == "-p") platFilter = next();
        else if (a == "--device"   || a == "-d") devIndex = atoi(next());
        else if (a == "--wg")            wg = (size_t)atoi(next());
        else if (a == "--n")              npairs = atoi(next());
        else if (a == "--seed")           seed = strtoull(next(), nullptr, 0);
        else if (a == "--lanes" || a == "-l") {
            lanesList.clear();
            std::string list = next();
            size_t pos = 0;
            while (pos <= list.size()) {
                size_t comma = list.find(',', pos);
                std::string tok = list.substr(pos, comma == std::string::npos
                                                    ? std::string::npos
                                                    : comma - pos);
                int v = atoi(tok.c_str());
                if (v != 32 && v != 64 && v != 128) {
                    printf("FAIL: --lanes value \"%s\" invalid (contract allows 32,64,128)\n",
                           tok.c_str());
                    return EXIT_FAIL;
                }
                lanesList.push_back(v);
                if (comma == std::string::npos) break;
                pos = comma + 1;
            }
            if (lanesList.empty()) { usage(argv[0]); return EXIT_FAIL; }
        }
        else if (a == "--help" || a == "-h") { usage(argv[0]); return EXIT_PASS; }
        else {
            printf("FAIL: unknown argument \"%s\"\n", a.c_str());
            usage(argv[0]);
            return EXIT_FAIL;
        }
    }

    /* --list works even without the kernel (device inventory helper)   */
    if (listOnly) {
        TestCtx listCtx;
        pickDevice(platFilter, devIndex, true, listCtx);
        return EXIT_PASS;
    }

    /* ---- missing kernel file -> SKIP (exit 77) ---- */
    std::string kernelPath;
    if (!findKernelFile(kernelPath)) {
        printf("SKIP: src/aycwabtu_bs.cl not found\n");
        return EXIT_SKIP;
    }
    std::string source = loadFile(kernelPath);
    if (source.empty()) {
        printf("SKIP: src/aycwabtu_bs.cl not found (file exists at %s but "
               "could not be read)\n", kernelPath.c_str());
        return EXIT_SKIP;
    }

    g_rng.seed(seed);

    /* ---- device selection ---- */
    TestCtx ctx;
    ctx.wg = wg;
    if (!pickDevice(platFilter, devIndex, listOnly, ctx)) {
        if (listOnly) return EXIT_PASS;
        return EXIT_FAIL;
    }
    printf("AYCWABTU bitsliced kernel gating harness (Phase B6)\n");
    printf("kernel file : %s (%zu bytes)\n", kernelPath.c_str(), source.size());
    printf("OpenCL platform: %s\n", ctx.platformName.c_str());
    printf("OpenCL device  : %s\n", ctx.deviceName.c_str());
    printf("work-group size: %zu, seed: %llu, N=%d, lanes:",
           ctx.wg, (unsigned long long)seed, npairs);
    for (int v : lanesList) printf(" %d", v);
    printf("\n");
    fflush(stdout);

    if (!initContext(ctx)) {
        printf("FAIL: OpenCL context initialization failed\n");
        return EXIT_FAIL;
    }

    /* device work-group sanity */
    size_t devWgMax = 0;
    clGetDeviceInfo(ctx.device, CL_DEVICE_MAX_WORK_GROUP_SIZE,
                    sizeof(devWgMax), &devWgMax, nullptr);
    if (ctx.wg < 1 || ctx.wg > devWgMax) {
        printf("FAIL: --wg %zu outside device range [1,%zu]\n", ctx.wg, devWgMax);
        return EXIT_FAIL;
    }

    /* ---- Section 0 ---- */
    bool all = section0();
    fflush(stdout);

    /* ---- Section 1: build check ---- */
    sectionHeader("Section 1: build check (contract: -D AYCWABTU_BS_LANES=32|64|128)");
    auto t1 = now();
    std::vector<BsKern> kernels;
    bool sec1 = true;
    for (int lanes : lanesList) {
        BsKern K;
        if (!buildBsKernel(ctx, source, lanes, K)) {
            sec1 = false;
            continue;
        }
        printf("  LANES=%d: build OK, \"%s\" args=%u, private_mem=%s%llu B, "
               "local_mem=%zu B, wg_max=%zu, wg_pref_multiple=%zu\n",
               lanes, KERNEL_NAME, K.numArgs,
               K.havePrivMem ? "" : "n/a(",
               (unsigned long long)(K.havePrivMem ? K.privMem : 0),
               K.localMem, K.wgMax, K.prefMult);
        if (K.havePrivMem)
            printf("           private memory per work-item: %llu B "
                   "(plan B5 guidance: ~100-160 lane-words = 400-640 B at LANES=32)\n",
                   (unsigned long long)K.privMem);
        if (ctx.wg > K.wgMax) {
            printf("  LANES=%d: requested wg=%zu exceeds kernel max wg=%zu - FAIL\n",
                   lanes, ctx.wg, K.wgMax);
            sec1 = false;
            continue;
        }
        kernels.push_back(K);
        fflush(stdout);
    }
    finishSection("Section 1: build check", sec1, msSince(t1));
    all = sec1 && all;
    fflush(stdout);

    /* ---- Sections 2-5 for every successfully built LANES variant ---- */
    for (auto& K : kernels) {
        sectionHeader("Sections 2-5 [LANES=" + std::to_string(K.lanes) + "]");
        bool s2 = runSection2(ctx, K);
        bool s3 = runSection3(ctx, K);
        bool s4 = runSection4(ctx, K, npairs);
        bool s5 = runSection5(ctx, K);
        all = s2 && s3 && s4 && s5 && all;
        fflush(stdout);
    }
    if (kernels.empty()) {
        printf("\nNo LANES variant built - sections 2-5 cannot run.\n");
    }

    /* ---- summary ---- */
    printf("\n----------------------------------------------------------------\n");
    printf("SUMMARY\n");
    for (auto& r : g_results)
        printf("  [%s] %-60s %8.1f ms\n",
               r.pass ? "PASS" : "FAIL", r.label.c_str(), r.ms);
    printf("----------------------------------------------------------------\n");
    if (all) {
        printf("OVERALL: PASS - bitsliced kernel is gated for this device/lanes set\n");
        printf("OVERALL: PASS\n");
        return EXIT_PASS;
    }
    printf("OVERALL: FAIL - bitsliced kernel is NOT allowed for real searches\n");
    printf("OVERALL: FAIL\n");
    return EXIT_FAIL;
}
