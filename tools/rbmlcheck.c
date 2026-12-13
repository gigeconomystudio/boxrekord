/* rbmlcheck: can rekordbox's own onnxruntime + DirectML run on this GPU under
 * Proton (DirectML -> D3D12 -> vkd3d-proton -> Vulkan)? STEMS (Demucs3.dll)
 * uses exactly this stack. Runs one ONNX model on CPU and on each DML device
 * and compares outputs.
 * Build: x86_64-w64-mingw32-gcc -O2 -Iinclude -o rbmlcheck.exe rbmlcheck.c
 * Run (cwd = rekordbox install dir): rbmlcheck.exe <onnxruntime.dll> <model.onnx> [iterations] */
#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "onnxruntime_c_api.h"

typedef const OrtApiBase *(ORT_API_CALL *GetApiBase_t)(void);
typedef OrtStatus *(ORT_API_CALL *AppendDML_t)(OrtSessionOptions *, int);
static const OrtApi *api;

static int check(OrtStatus *st, const char *what)
{
    if (!st) return 1;
    printf("  %s failed: %s\n", what, api->GetErrorMessage(st));
    api->ReleaseStatus(st);
    return 0;
}

static double now(void){ LARGE_INTEGER f,c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (double)c.QuadPart/f.QuadPart; }

/* returns number of output floats copied into out (first output), -1 on failure */
static long run(OrtEnv *env, const wchar_t *model, AppendDML_t dml, int device, int iters, float *out, long outmax)
{
    OrtSessionOptions *so; OrtSession *s = NULL; OrtAllocator *alloc; OrtMemoryInfo *mi;
    size_t nin, nout, i; long count = -1;
    api->CreateSessionOptions(&so);
    if (device >= 0)
    {
        api->DisableMemPattern(so);
        api->SetSessionExecutionMode(so, ORT_SEQUENTIAL);
        if (!check(dml(so, device), "AppendExecutionProvider_DML")) goto done;
    }
    double t0 = now();
    if (!check(api->CreateSession(env, model, so, &s), "CreateSession")) goto done;
    printf("  session created in %.2fs\n", now() - t0);
    api->GetAllocatorWithDefaultOptions(&alloc);
    api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &mi);
    api->SessionGetInputCount(s, &nin); api->SessionGetOutputCount(s, &nout);
    {
        OrtValue *in[16] = {0}, *outv[16] = {0}; char *inn[16], *outn[16]; void *bufs[16] = {0};
        for (i = 0; i < nin && i < 16; i++)
        {
            OrtTypeInfo *ti; const OrtTensorTypeAndShapeInfo *tsi; size_t nd, k, n = 1; int64_t dims[8];
            ONNXTensorElementDataType et;
            api->SessionGetInputName(s, i, alloc, &inn[i]);
            api->SessionGetInputTypeInfo(s, i, &ti);
            api->CastTypeInfoToTensorInfo(ti, &tsi);
            api->GetDimensionsCount(tsi, &nd); api->GetDimensions(tsi, dims, nd); api->GetTensorElementType(tsi, &et);
            printf("  input %s type %d dims", inn[i], et);
            for (k = 0; k < nd; k++) { if (dims[k] <= 0) dims[k] = 1; n *= dims[k]; printf(" %lld", (long long)dims[k]); }
            printf("\n");
            if (et != ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT) { printf("  (non-float input, skipping run)\n"); api->ReleaseTypeInfo(ti); goto done; }
            bufs[i] = calloc(n, sizeof(float));
            for (k = 0; k < n; k++) ((float *)bufs[i])[k] = sinf(k * 0.01f) * 0.5f;   /* deterministic signal */
            api->CreateTensorWithDataAsOrtValue(mi, bufs[i], n * sizeof(float), dims, nd, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in[i]);
            api->ReleaseTypeInfo(ti);
        }
        for (i = 0; i < nout && i < 16; i++) api->SessionGetOutputName(s, i, alloc, &outn[i]);
        double best = 1e9; int it;
        for (it = 0; it < iters; it++)
        {
            for (i = 0; i < nout; i++) if (outv[i]) { api->ReleaseValue(outv[i]); outv[i] = NULL; }
            t0 = now();
            if (!check(api->Run(s, NULL, (const char *const *)inn, (const OrtValue *const *)in, nin,
                                (const char *const *)outn, nout, outv), "Run")) goto done;
            double t = now() - t0; if (t < best) best = t;
        }
        {
            OrtTensorTypeAndShapeInfo *oi; size_t n; float *p;
            api->GetTensorTypeAndShape(outv[0], &oi); api->GetTensorShapeElementCount(oi, &n);
            api->GetTensorMutableData(outv[0], (void **)&p);
            count = (long)(n < (size_t)outmax ? n : (size_t)outmax);
            memcpy(out, p, count * sizeof(float));
            printf("  output %s: %zu values, first %g, best run %.1f ms\n", outn[0], n, p[0], best * 1000);
            api->ReleaseTensorTypeAndShapeInfo(oi);
        }
    }
done:
    if (s) api->ReleaseSession(s);
    api->ReleaseSessionOptions(so);
    return count;
}

int wmain(int argc, wchar_t **argv)
{
    static float cpu[1 << 20], gpu[1 << 20];
    if (argc < 3) { printf("usage: rbmlcheck <onnxruntime.dll> <model.onnx> [iters]\n"); return 2; }
    int iters = argc > 3 ? _wtoi(argv[3]) : 5;
    {   /* DirectML.dll is delay-loaded by onnxruntime from the standard search path; rekordbox finds it
         * because rekordbox.exe lives in the same folder. Do the same for this probe. */
        wchar_t dir[MAX_PATH], *slash;
        lstrcpynW(dir, argv[1], MAX_PATH);
        if ((slash = wcsrchr(dir, L'\\'))) { *slash = 0; SetDllDirectoryW(dir); }
    }
    HMODULE ort = LoadLibraryExW(argv[1], NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!ort) { printf("LoadLibrary onnxruntime failed %lu\n", GetLastError()); return 1; }
    GetApiBase_t gab = (GetApiBase_t)GetProcAddress(ort, "OrtGetApiBase");
    AppendDML_t dml = (AppendDML_t)GetProcAddress(ort, "OrtSessionOptionsAppendExecutionProvider_DML");
    printf("onnxruntime %s, DML entry %s\n", gab()->GetVersionString(), dml ? "present" : "MISSING");
    api = gab()->GetApi(ORT_API_VERSION);
    OrtEnv *env; api->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "rbmlcheck", &env);

    printf("== CPU ==\n");
    long nc = run(env, argv[2], dml, -1, iters, cpu, 1 << 20);
    int dev, ok = 0;
    for (dev = 0; dev < 2 && dml; dev++)
    {
        printf("== DirectML device %d ==\n", dev);
        long ng = run(env, argv[2], dml, dev, iters, gpu, 1 << 20);
        if (ng > 0 && nc > 0)
        {
            double maxd = 0; long k;
            for (k = 0; k < ng && k < nc; k++) { double d = fabs(cpu[k] - gpu[k]); if (d > maxd) maxd = d; }
            printf("  max |cpu-gpu| = %g -> %s\n", maxd, maxd < 1e-2 ? "MATCH" : "MISMATCH");
            if (maxd < 1e-2) ok++;
        }
    }
    api->ReleaseEnv(env);
    printf("RESULT: %s\n", ok ? "DirectML works" : "DirectML NOT working");
    return ok ? 0 : 1;
}
