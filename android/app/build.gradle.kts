plugins {
    id("com.android.application")
}

/*
 * The native library is built by CMake in CI and dropped into jniLibs/, so
 * Gradle never touches the NDK. That keeps the native build (six backends, a
 * generated dispatch table, Mesa's meson) independent of AGP's NDK pinning.
 */
android {
    namespace = "io.github.adorexue.glmux"
    compileSdk = 35

    defaultConfig {
        applicationId = "io.github.adorexue.glmux"
        minSdk = 26
        targetSdk = 35
        versionCode = 1
        versionName = "0.1.0"

        ndk {
            abiFilters += "arm64-v8a"
        }

        /*
         * Renderer-plugin metadata. These have to be literal strings baked in
         * by the manifest merger: an android:value that references a resource
         * is stored by PackageManager as an Integer resource id, and the
         * launcher's metaData.getString(...) would then throw.
         *
         * GLMUX_BACKEND picks the backend inside the package:
         *   gl4es | ng | mg | ltw | mobilegl | zink
         * A v2 config resource will turn this into a dropdown; v1 has no way
         * to express a choice, so the default is compiled in here.
         */
        manifestPlaceholders["des"] = "GLMux (OpenGL 4.6)"
        manifestPlaceholders["renderer"] = "GLMux:libGLMux.so:libGLMux.so"
        manifestPlaceholders["boatEnv"] = "LIBGL_ES=3"
        manifestPlaceholders["pojavEnv"] = listOf(
            "POJAV_RENDERER=opengles3_desktopgl_zink_kopper",
            "POJAVEXEC_EGL=libGLMux.so",
            "LIBGL_EGL=libGLMux.so",
            "LIBGL_ES=3",
            "GLMUX_BACKEND=gl4es",
        ).joinToString(":")
        manifestPlaceholders["minMCVer"] = ""
        manifestPlaceholders["maxMCVer"] = ""
    }

    buildTypes {
        release {
            isMinifyEnabled = false
        }
    }

    /*
     * useLegacyPackaging keeps the .so files as real files in
     * nativeLibraryDir instead of leaving them inside the APK's zip. Both
     * FCL and Zalith resolve renderer libraries by absolute path, so the
     * extracted form is mandatory.
     */
    packaging {
        jniLibs {
            useLegacyPackaging = true
        }
    }

    sourceSets["main"].jniLibs.srcDirs("src/main/jniLibs")
}
