# GLMux

One Android renderer plugin package that carries several OpenGL backends and
switches between them with an environment variable.

Android can run Minecraft: Java Edition only because a translation layer turns
the game's desktop OpenGL calls into something the phone's GPU understands.
Today each of those layers ships as its own plugin APK, so covering "old
version, new version, with shaders, on Adreno, on Mali" means installing
several packages and remembering which one goes with which version.

GLMux keeps them all in a single package:

```
            game (desktop OpenGL calls)
                      │
              GLMux (libGLMux.so)
        ┌─────────────┴─────────────┐
        │  gl* stubs (generated)    │  → dlopen'd backend
        │  eglGetProcAddress        │  → per-backend API binding
        └───────────────────────────┘
   gl4es │ ng │ mg │ ltw │ mobilegl │ zink
```

## How it works

The launcher dlopens `libGLMux.so` twice — once as the EGL library and once as
the GL library. That gives GLMux two hooks:

**GL.** Every `gl*` entry point the game can call is exported from
`libGLMux.so`. Each one is a generated stub that resolves its counterpart in
the active backend on first call and then tail-calls it. `codegen/gen_dispatch.py`
produces them from the Khronos `gl.xml` registry, so the set is complete rather
than hand-picked — a missing entry point would otherwise be an unexplained
crash mid-match.

**EGL.** The launcher's EGL loader dlsyms exactly one symbol,
`eglGetProcAddress`, and obtains the other twenty through it. GLMux therefore
exports that one name and interposes the whole EGL surface. This matters because
the launcher picks `eglBindAPI` from the renderer id it was given, while each
backend needs its own choice: GL4ES-family backends want `EGL_OPENGL_ES_API`
and Zink wants `EGL_OPENGL_API`. GLMux answers with the backend's answer.

## Backends

Only backends that the launcher reaches through the EGL bridge can share a
package, because the launcher installs its bridge based on the renderer id.

| id | Backend | Library | Notes |
|----|---------|---------|-------|
| `gl4es` | gl4es | `libgl4es.so` | OpenGL 2.1, widest compatibility, slowest |
| `ng` | Krypton Wrapper (NG-GL4ES) | `libng_gl4es.so` | gl4es fork with real shader translation, up to 26.x |
| `mg` | MobileGlues | `libmobileglues.so` | purpose-built for Minecraft, shader packs |
| `ltw` | LTW | `libltw.so` | Large Thin Wrapper |
| `mobilegl` | MobileGL | `libMobileGL.so` | desktop OpenGL 4.6, DirectGLES/DirectVulkan |
| `zink` | Kopper Zink | `libglxshim.so` + `libEGL_mesa.so` | GL → Vulkan, needs a decent Vulkan driver |

Deliberately absent: **VirGL**, **Freedreno** and **Panfrost**. The launcher
switches to a non-EGL bridge (`gallium_virgl` uses its own context calls,
`gallium_freedreno`/`panfrost` use the OSMesa bridge) for those, and a package
can only declare one renderer id.

## Why the Zink renderer id

The package advertises `POJAV_RENDERER=opengles3_desktopgl_zink_kopper`. That
looks like it hardcodes Zink, but it is the only exact string that makes the
launcher load Vulkan before opening the renderer library, and Vulkan has to be
loaded that early because the launcher hands the loader address over through
`VULKAN_PTR` at that moment. Backends that do not need Vulkan simply ignore it,
and GLMux fixes up `LIBGL_ES` and `eglBindAPI` per backend in its constructor.

## Selecting a backend

`GLMUX_BACKEND` picks the backend at process start:

```
gl4es | ng | mg | ltw | mobilegl | zink
```

The v1 plugin contract has no way to express a choice, so the default is
compiled in by the `manifestPlaceholders` block in
`android/app/build.gradle.kts`. A v2 config resource will turn this into a
dropdown in the launcher's renderer settings.

Those values must reach the manifest as literal strings. An `android:value`
that points at a string resource is stored by PackageManager as an Integer
resource id rather than the text, which makes the launcher's
`metaData.getString("renderer")` throw, so CI asserts the built APK's
manifest actually contains them.

An unknown or empty value falls back to `gl4es`; the active backend is logged
to logcat under the `GLMux` tag.

## Backend sources

`backend/fetch.sh` clones each backend at a pinned **commit**, shallow, into
`backend/<name>/` (gitignored). Commits rather than tags: gl4es' newest tag is
v1.1.6 from 2024-05 while master already reports 1.1.7 and carries two and a
half years of fixes.

They are not git submodules because several backends need shallow clones and
Mesa alone is measured in gigabytes, which a submodule checkout cannot express.

| Backend | Source | Pinned at |
|---------|--------|-----------|
| gl4es | [ptitSeb/gl4es](https://github.com/ptitSeb/gl4es) | `8b1a3da5` (2026-11-11, reports 1.1.7) |

Rejected on the way: `HolyGL4ES` is a 2022 snapshot (it is what FCL ships as
"Holy-GL4ES", which caps it at 1.21.4), and `PojavLauncherTeam/gl4es-114-extra`
was archived in 2024.

## Build

The native side needs a real x86_64 Linux host with the NDK (Mesa alone rules
out building anywhere else), so CI does it.

```
curl -o codegen/gl.xml \
  https://raw.githubusercontent.com/KhronosGroup/OpenGL-Registry/main/xml/gl.xml
python3 codegen/gen_dispatch.py --xml codegen/gl.xml --out generated
cmake -B build \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-26 -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

CI produces a debug-signed APK from the `build` workflow.

## Status

Early. The shim, the code generator and the packaging contract are in place;
backends are being wired up one at a time, starting with the one that needs the
least from the host.

## Licence

MIT for GLMux's own code. The backends keep their own licences — gl4es,
NG-GL4ES and Mesa are MIT, MobileGlues and MobileGL are LGPL, LTW is LGPL-3.0.
They are linked dynamically, which is what LGPL requires, and nothing is
statically relinked into this library.
