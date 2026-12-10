/* ocl_bs_compile - minimal standalone build-check for the bitsliced
 * OpenCL kernel program src/aycwabtu_bs.cl (Phase B validation).
 *
 * Loads src/aycwabtu_bs.cl from disk (same as the runtime host loads the
 * scalar program), builds it for AYCWABTU_BS_LANES = 32 / 64 / 128 on the
 * default device (first GPU, else first device of the first platform),
 * prints per-lane build result + kernel resource usage, and exits nonzero
 * if any lane width fails to build or the aycwabtu_bs_search entry point
 * is missing.
 *
 * Build (repo root, same OpenCL include/lib flags as the ocl-tools):
 *   Linux:   g++ -O2 -std=c++17 -I src tools/ocl_bs_compile.cpp -o ocl_bs_compile -lOpenCL
 *   macOS:   g++ -O2 -std=c++17 -I src tools/ocl_bs_compile.cpp -o ocl_bs_compile -framework OpenCL
 * Run:      ./ocl_bs_compile [path/to/aycwabtu_bs.cl]
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <fstream>
#include <vector>

#ifdef __APPLE__
#include <OpenCL/cl.h>
#else
#include <CL/cl.h>
#endif

static std::string load_source(const char *path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        std::fprintf(stderr, "error: cannot open %s\n", path);
        exit(2);
    }
    return std::string(std::istreambuf_iterator<char>(file),
                       std::istreambuf_iterator<char>());
}

static const char *clstr(cl_int err)
{
    switch (err) {
    case CL_SUCCESS: return "CL_SUCCESS";
    case CL_BUILD_PROGRAM_FAILURE: return "CL_BUILD_PROGRAM_FAILURE";
    case CL_COMPILER_NOT_AVAILABLE: return "CL_COMPILER_NOT_AVAILABLE";
    case CL_OUT_OF_RESOURCES: return "CL_OUT_OF_RESOURCES";
    case CL_INVALID_VALUE: return "CL_INVALID_VALUE";
    default: return "cl error";
    }
}

int main(int argc, char **argv)
{
    const char *path = (argc > 1) ? argv[1] : "src/aycwabtu_bs.cl";
    std::string src = load_source(path);
    std::fprintf(stderr, "loaded %s (%zu bytes)\n", path, src.size());

    cl_platform_id platforms[16];
    cl_uint nplat = 0;
    cl_int err = clGetPlatformIDs(16, platforms, &nplat);
    if (err != CL_SUCCESS || nplat == 0) {
        std::fprintf(stderr, "error: no OpenCL platforms\n");
        return 2;
    }

    cl_device_id device = nullptr;
    cl_platform_id devplat = nullptr;
    const char *devkind = "none";
    for (cl_uint p = 0; p < nplat && !device; p++) {
        cl_device_id devs[8];
        cl_uint ndev = 0;
        if (clGetDeviceIDs(platforms[p], CL_DEVICE_TYPE_GPU, 8, devs,
                           &ndev) == CL_SUCCESS && ndev > 0) {
            device = devs[0];
            devplat = platforms[p];
            devkind = "GPU";
        }
    }
    if (!device) {
        for (cl_uint p = 0; p < nplat && !device; p++) {
            cl_device_id devs[8];
            cl_uint ndev = 0;
            if (clGetDeviceIDs(platforms[p], CL_DEVICE_TYPE_DEFAULT, 8, devs,
                               &ndev) == CL_SUCCESS && ndev > 0) {
                device = devs[0];
                devplat = platforms[p];
                devkind = "default";
            }
        }
    }
    if (!device) {
        std::fprintf(stderr, "error: no OpenCL device\n");
        return 2;
    }

    char name[256] = {0}, vendor[256] = {0}, version[256] = {0};
    clGetDeviceInfo(device, CL_DEVICE_NAME, sizeof(name), name, nullptr);
    clGetDeviceInfo(device, CL_DEVICE_VENDOR, sizeof(vendor), vendor, nullptr);
    clGetDeviceInfo(device, CL_DEVICE_VERSION, sizeof(version), version, nullptr);
    std::printf("device: %s (%s) [%s], %s type\n", name, vendor, version,
                devkind);

    cl_context ctx = clCreateContext(nullptr, 1, &device, nullptr, nullptr,
                                     &err);
    if (err != CL_SUCCESS) {
        std::fprintf(stderr, "error: clCreateContext: %s\n", clstr(err));
        return 2;
    }

    int rc = 0;
    static const int lanes_list[3] = {32, 64, 128};

    for (int li = 0; li < 3; li++) {
        int lanes = lanes_list[li];
        const char *srcptr = src.c_str();
        cl_program prog = clCreateProgramWithSource(ctx, 1, &srcptr, nullptr,
                                                    &err);
        if (err != CL_SUCCESS) {
            std::printf("LANES=%-3d : clCreateProgramWithSource: %s\n",
                        lanes, clstr(err));
            rc = 1;
            continue;
        }

        char opts[128];
        std::snprintf(opts, sizeof(opts), "-cl-std=CL1.2 -D AYCWABTU_BS_LANES=%d",
                      lanes);
        err = clBuildProgram(prog, 1, &device, opts, nullptr, nullptr);

        char status = 'F';
        if (err == CL_SUCCESS) {
            cl_build_status bs = CL_BUILD_NONE;
            clGetProgramBuildInfo(prog, device, CL_PROGRAM_BUILD_STATUS,
                                  sizeof(bs), &bs, nullptr);
            status = (bs == CL_BUILD_SUCCESS) ? 'F' : 'f';
        }

        if (err != CL_SUCCESS) {
            std::printf("LANES=%-3d : BUILD FAILED (%s), options \"%s\"\n",
                        lanes, clstr(err), opts);
            size_t logsz = 0;
            clGetProgramBuildInfo(prog, device, CL_PROGRAM_BUILD_LOG, 0,
                                  nullptr, &logsz);
            if (logsz > 1) {
                std::vector<char> log(logsz + 1, 0);
                clGetProgramBuildInfo(prog, device, CL_PROGRAM_BUILD_LOG,
                                      logsz, log.data(), nullptr);
                std::printf("---- build log ----\n%s--------------------\n",
                            log.data());
            }
            rc = 1;
            clReleaseProgram(prog);
            continue;
        }

        /* entry point must exist */
        cl_kernel kern = clCreateKernel(prog, "aycwabtu_bs_search", &err);
        if (err != CL_SUCCESS) {
            std::printf("LANES=%-3d : build ok, but aycwabtu_bs_search "
                        "kernel missing (%s)\n", lanes, clstr(err));
            rc = 1;
            clReleaseProgram(prog);
            continue;
        }

        size_t wg = 0;
        clGetKernelWorkGroupInfo(kern, device, CL_KERNEL_WORK_GROUP_SIZE,
                                 sizeof(wg), &wg, nullptr);

        /* private memory (scratch) per work-item; query may be unsupported
           on OpenCL 1.2 - report only when the device answers */
        cl_ulong priv = 0;
        bool havepriv = false;
#if defined(CL_KERNEL_PRIVATE_MEM_SIZE)
        if (clGetKernelWorkGroupInfo(kern, device,
                                     (cl_kernel_work_group_info)
                                         CL_KERNEL_PRIVATE_MEM_SIZE,
                                     sizeof(priv), &priv,
                                     nullptr) == CL_SUCCESS &&
            priv != 0)
            havepriv = true;
#endif

        if (havepriv)
            std::printf("LANES=%-3d : BUILD OK; max work-group %zu; "
                        "private mem %llu B/work-item\n",
                        lanes, wg, (unsigned long long)priv);
        else
            std::printf("LANES=%-3d : BUILD OK; max work-group %zu; "
                        "private mem not reported\n",
                        lanes, wg);
        (void)status;
        clReleaseKernel(kern);
        clReleaseProgram(prog);
    }

    clReleaseContext(ctx);
    if (rc == 0)
        std::printf("all lane widths built clean\n");
    else
        std::printf("BUILD CHECK FAILED\n");
    return rc;
}
