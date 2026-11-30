/*
 * The single EGL entry point the launcher actually dlsyms is
 * eglGetProcAddress; everything else in ctxbridges/egl_loader.c is obtained
 * through it. Exporting one symbol therefore lets us interpose the whole EGL
 * surface, which is how GLMux forces each backend's required API binding.
 */
#define _GNU_SOURCE

#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

#include <EGL/egl.h>
#include <android/log.h>

#include "glmux.h"

#define LOG_TAG "GLMux"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

typedef void (*generic_fn)(void);

static EGLBoolean (*g_real_bind_api)(EGLenum);

int glmux_wants_desktop_api(void);

/* Backend's own eglGetProcAddress, resolved lazily from the EGL provider. */
static generic_fn backend_get_proc_address(const char *name) {
    static generic_fn (*gpa)(const char *);

    if (!gpa) {
        void *h = glmux_egl_handle();
        if (h)
            *(void **)(&gpa) = dlsym(h, "eglGetProcAddress");
    }
    return gpa ? (generic_fn)gpa(name) : NULL;
}

/*
 * The launcher binds EGL_OPENGL_API whenever POJAV_RENDERER starts with
 * "opengles3_desktopgl" and EGL_OPENGL_ES_API otherwise. GLMux declares the
 * desktop id once for the whole package (that is what makes the launcher load
 * Vulkan for Zink), so the binding has to be corrected here per backend.
 */
static EGLBoolean glmux_eglBindAPI(EGLenum api) {
    EGLenum want = glmux_wants_desktop_api() ? EGL_OPENGL_API : EGL_OPENGL_ES_API;

    (void)api;

    if (!g_real_bind_api)
        *(void **)(&g_real_bind_api) = glmux_egl_sym("eglBindAPI");

    if (!g_real_bind_api) {
        LOGI("backend has no eglBindAPI");
        return EGL_FALSE;
    }
    return g_real_bind_api(want);
}

void *glmux_lookup_stub(const char *name) {
    unsigned lo = 0, hi = glmux_entry_count;

    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        int c = strcmp(name, glmux_entries[mid].name);

        if (c == 0)
            return glmux_entries[mid].fn;
        if (c < 0)
            hi = mid;
        else
            lo = mid + 1;
    }
    return NULL;
}

__eglMustCastToProperFunctionPointerType eglGetProcAddress(const char *name) {
    void *stub;

    if (!name || !*name)
        return NULL;

    if (strcmp(name, "eglGetProcAddress") == 0)
        return (__eglMustCastToProperFunctionPointerType)&eglGetProcAddress;
    if (strcmp(name, "eglBindAPI") == 0)
        return (__eglMustCastToProperFunctionPointerType)&glmux_eglBindAPI;

    stub = glmux_lookup_stub(name);
    if (stub)
        return (__eglMustCastToProperFunctionPointerType)stub;

    return (__eglMustCastToProperFunctionPointerType)backend_get_proc_address(name);
}

/* LWJGL builds before 3.3.5 look for glXGetProcAddress and do not fall back
 * to eglGetProcAddress, so both names have to work. */
__eglMustCastToProperFunctionPointerType glXGetProcAddress(const char *name) {
    return eglGetProcAddress(name);
}

__eglMustCastToProperFunctionPointerType glXGetProcAddressARB(const char *name) {
    return eglGetProcAddress(name);
}
