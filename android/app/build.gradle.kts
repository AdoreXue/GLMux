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
