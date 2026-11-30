/*
 * GLMux - one Android renderer package, several OpenGL backends.
 *
 * The launcher dlopens this library twice: once as the "EGL library"
 * (through POJAVEXEC_EGL) and once as the "GL library"
 * (-Dorg.lwjgl.opengl.libname). Every GL entry point exported from here
 * forwards into whichever backend GLMUX_BACKEND selected.
 */
#ifndef GLMUX_H
#define GLMUX_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Resolve one GL entry point in the active backend. Aborts with a readable
 * message when the backend genuinely lacks the symbol, because returning NULL
 * would only produce a SIGSEGV at the call site with no context. */
void *glmux_sym(const char *name);

/* Resolve an EGL-level symbol in the backend's EGL provider. */
void *glmux_egl_sym(const char *name);

/* Active backend descriptor, valid after library load. */
const char *glmux_backend_id(void);
void *glmux_gl_handle(void);
void *glmux_egl_handle(void);

/* 1 when the active backend expects EGL_OPENGL_API instead of EGL_OPENGL_ES_API. */
int glmux_wants_desktop_api(void);

/* Generated table: name -> stub, sorted by name for binary search. */
struct glmux_entry {
    const char *name;
    void *fn;
};
extern const struct glmux_entry glmux_entries[];
extern const unsigned glmux_entry_count;

/* Binary search the generated table. Returns NULL for unknown names. */
void *glmux_lookup_stub(const char *name);

#ifdef __cplusplus
}
#endif

#endif /* GLMUX_H */
