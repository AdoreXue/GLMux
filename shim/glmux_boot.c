/*
 * Backend selection and loading.
 *
 * Runs from a library constructor, i.e. after the launcher has already called
 * its own pojavInitOpenGL()/load_vulkan() but before gl_init_context() reads
 * LIBGL_ES. That ordering is what lets us fix up the environment the launcher
 * set for "its" renderer into the one our chosen backend actually wants.
 */
#define _GNU_SOURCE

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <android/log.h>

#include "glmux.h"

#define LOG_TAG "GLMux"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

/* eglGetProcAddress returns a function pointer, not void. */
typedef void (*glmux_fnptr)(void);
typedef glmux_fnptr (*get_proc_addr_fn)(const char *);

#define GLMUX_MAX_ENV 6

typedef struct {
    const char *id;
    const char *summary;
    const char *gl_lib;     /* NULL => same library as egl_lib */
    const char *egl_lib;    /* NULL => system libEGL.so */
    int gles_version;       /* exported to the launcher as LIBGL_ES */
    int wants_desktop_api;  /* eglBindAPI(EGL_OPENGL_API) at context creation */
    const char *env[GLMUX_MAX_ENV][2];
} glmux_backend_desc;

/*
 * Every backend here is reachable through the launcher's EGL bridge, which is
 * why one package can carry all of them. Freedreno/Panfrost/VirGL are absent
 * on purpose: the launcher installs a different, non-EGL bridge for those.
 */
static const glmux_backend_desc g_backends[] = {
    { "gl4es", "Holy GL4ES", "libgl4es_114.so", NULL, 2, 0,
      { { "LIBGL_GL", "21" }, { "LIBGL_NOERROR", "1" }, { NULL, NULL } } },

    { "ng", "Krypton Wrapper (NG-GL4ES)", "libng_gl4es.so", NULL, 3, 0,
      { { "LIBGL_GL", "31" }, { "LIBGL_NOERROR", "1" }, { NULL, NULL } } },

    { "mg", "MobileGlues", "libmobileglues.so", "libmobileglues.so", 3, 0,
      { { NULL, NULL } } },

    { "ltw", "LTW", "libltw.so", "libltw.so", 3, 0,
      { { NULL, NULL } } },

    { "mobilegl", "MobileGL", "libMobileGL.so", "libMobileGL.so", 3, 0,
      { { NULL, NULL } } },

    /* Zink keeps its EGL in Mesa and its GL entry points behind glxshim. */
    { "zink", "Kopper Zink", "libglxshim.so", "libEGL_mesa.so", 3, 1,
      { { "GALLIUM_DRIVER", "zink" },
        { "MESA_ANDROID_NO_KMS_SWRAST", "1" },
        { "MESA_LOADER_DRIVER_OVERRIDE", "zink" },
        { NULL, NULL } } },
};

static const glmux_backend_desc *g_active;
static void *g_gl_handle;
static void *g_egl_handle;
static get_proc_addr_fn g_egl_get_proc;
static char g_lib_dir[512];

static void self_dir(char *buf, size_t n) {
    Dl_info info;
    if (dladdr((void *)(size_t)&self_dir, &info) && info.dli_fname) {
        snprintf(buf, n, "%s", info.dli_fname);
        char *slash = strrchr(buf, '/');
        if (slash) {
            *slash = '\0';
            return;
        }
    }
    buf[0] = '\0';
}

static void apply_env(const glmux_backend_desc *b) {
    char v[16];

    /* Override the value the launcher derived from its own renderer id. */
    snprintf(v, sizeof v, "%d", b->gles_version);
    setenv("LIBGL_ES", v, 1);

    for (int i = 0; i < GLMUX_MAX_ENV && b->env[i][0]; i++)
        setenv(b->env[i][0], b->env[i][1], 1);
}

static void *open_lib(const char *name) {
    char path[600];
    void *h;

    if (!name)
        return NULL;

    /* Absolute first: Android linker namespaces make a bare soname from
     * another package's directory unreliable. */
    if (g_lib_dir[0]) {
        snprintf(path, sizeof path, "%s/%s", g_lib_dir, name);
        h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (h)
            return h;
    }
    return dlopen(name, RTLD_NOW | RTLD_LOCAL);
}

__attribute__((constructor)) static void glmux_boot(void) {
    const char *want = getenv("GLMUX_BACKEND");
    const size_t n = sizeof g_backends / sizeof g_backends[0];

    if (!want || !*want)
        want = "gl4es";

    self_dir(g_lib_dir, sizeof g_lib_dir);

    g_active = &g_backends[0];
    for (size_t i = 0; i < n; i++) {
        if (strcmp(g_backends[i].id, want) == 0) {
            g_active = &g_backends[i];
            break;
        }
    }
    if (strcmp(g_active->id, want) != 0)
        LOGE("unknown GLMUX_BACKEND '%s', falling back to '%s'",
             want, g_active->id);

    apply_env(g_active);

    g_gl_handle = open_lib(g_active->gl_lib);
    if (!g_gl_handle) {
        /* Capture now: a later dlopen would overwrite the error text. */
        char err[256];
        const char *e = dlerror();
        snprintf(err, sizeof err, "%s", e ? e : "unknown");
        g_gl_handle = open_lib(g_active->egl_lib);
        if (!g_gl_handle)
            LOGE("backend '%s': %s failed to load (%s)",
                 g_active->id, g_active->gl_lib ? g_active->gl_lib : "(null)", err);
    }

    g_egl_handle = open_lib(g_active->egl_lib ? g_active->egl_lib : "libEGL.so");
    if (g_egl_handle)
        *(void **)(&g_egl_get_proc) = dlsym(g_egl_handle, "eglGetProcAddress");

    if (g_gl_handle)
        LOGI("backend '%s' ready (gl=%p egl=%p gpa=%p)",
             g_active->id, g_gl_handle, g_egl_handle, (void *)g_egl_get_proc);
    else
        LOGE("backend '%s' has no usable library", g_active->id);
}

const char *glmux_backend_id(void) { return g_active ? g_active->id : "?"; }
void *glmux_gl_handle(void) { return g_gl_handle; }
void *glmux_egl_handle(void) { return g_egl_handle; }

int glmux_wants_desktop_api(void) {
    return g_active ? g_active->wants_desktop_api : 0;
}

void glmux_missing(const char *name) {
    LOGE("backend '%s' is missing entry point '%s'",
         glmux_backend_id(), name);
    abort();
}

void *glmux_sym(const char *name) {
    void *p = NULL;

    if (g_gl_handle)
        p = dlsym(g_gl_handle, name);

    if (!p && g_egl_get_proc)
        *(void **)(&p) = g_egl_get_proc(name);

    if (!p)
        glmux_missing(name);

    return p;
}

void *glmux_egl_sym(const char *name) {
    void *p = NULL;

    if (g_egl_handle)
        p = dlsym(g_egl_handle, name);
    if (!p && g_egl_get_proc)
        *(void **)(&p) = g_egl_get_proc(name);
    if (!p && g_gl_handle)
        p = dlsym(g_gl_handle, name);

    return p;
}
