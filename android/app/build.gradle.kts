plugins {
  id("com.android.application")
  id("org.jetbrains.kotlin.android")
}

android {
  namespace = "com.ie10.voxel"
  compileSdk = 36
  buildToolsVersion = "36.0.0"
  ndkVersion = "28.2.13676358"

  defaultConfig {
    applicationId = "com.ie10.voxel.chronicles"
    minSdk = 33
    targetSdk = 36
    versionCode = 400
    versionName = "4.0.0-vulkan"

    ndk {
      abiFilters += listOf("arm64-v8a")
    }

    externalNativeBuild {
      cmake {
        cppFlags += listOf("-std=c++20")
        arguments += listOf(
          "-DANDROID_STL=c++_static",
          "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON",
        )
      }
    }
  }

  signingConfigs {
    create("releaseSign") {
      val ksPath = System.getenv("IE10_KEYSTORE_PATH")
      if (!ksPath.isNullOrBlank() && file(ksPath).exists()) {
        storeFile = file(ksPath)
        storePassword = System.getenv("IE10_KEYSTORE_PASS") ?: "ie10voxel2026"
        keyAlias = System.getenv("IE10_KEY_ALIAS") ?: "ie10vulkan"
        keyPassword = System.getenv("IE10_KEY_PASS") ?: "ie10voxel2026"
      } else {
        initWith(getByName("debug"))
      }
    }
  }

  buildTypes {
    release {
      isMinifyEnabled = false
      isShrinkResources = false
      signingConfig = signingConfigs.getByName("releaseSign")
    }
    debug {
      isDebuggable = true
    }
  }

  externalNativeBuild {
    cmake {
      path = file("src/main/cpp/CMakeLists.txt")
      version = "3.31.6"
    }
  }

  packaging {
    jniLibs {
      // Required for Android 15/16/17 16 KB memory page-size uncompressed aligned .so loading!
      useLegacyPackaging = false
    }
  }

  compileOptions {
    sourceCompatibility = JavaVersion.VERSION_17
    targetCompatibility = JavaVersion.VERSION_17
  }
  kotlinOptions {
    jvmTarget = "17"
  }
}

dependencies {
  // Zero external bloat: 100% native Android API 33-36 platform SDK + C++20 Vulkan 1.3 + AAudio!
}
