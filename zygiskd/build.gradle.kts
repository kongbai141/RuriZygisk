plugins {
    alias(libs.plugins.agp.lib)
}

val minAPatchVersion: Int by rootProject.extra
val minKsuVersion: Int by rootProject.extra
val minMagiskVersion: Int by rootProject.extra
val verCode: Int by rootProject.extra
val verName: String by rootProject.extra
val commitHash: String by rootProject.extra
val androidMinSdkVersion: Int by rootProject.extra

android {
    buildFeatures {
        buildConfig = false
    }
    androidResources.enable = false
}

// AGP 9 removed `android.ndkDirectory`; resolve the NDK lazily through the provider.
val ndkDirProvider = androidComponents.sdkComponents.ndkDirectory

// Android ABI -> Rust target triple. cargo-ndk accepts the ABI names directly for `-t`;
// the triple is only needed to locate the compiled binary inside the target directory.
val abiToTriple = linkedMapOf(
    "arm64-v8a" to "aarch64-linux-android",
)

listOf("Debug", "Release").forEach { variantCap ->
    val profileName = variantCap.lowercase()
    val isRelease = profileName == "release"

    tasks.register("buildAndStrip$variantCap") {
        group = "rust"
        doLast {
            val ndkFile = ndkDirProvider.get().asFile
            val prebuilt = File(ndkFile, "toolchains/llvm/prebuilt").listFiles()?.firstOrNull()
                ?: error("NDK LLVM toolchain not found under $ndkFile")
            val binDir = File(prebuilt, "bin")
            val isWin = prebuilt.name.contains("windows")
            val exeExt = if (isWin) ".exe" else ""
            val clangExt = if (isWin) ".cmd" else ""
            val strip = File(binDir, "llvm-strip$exeExt")
            val objcopy = File(binDir, "llvm-objcopy$exeExt")
            val ar = File(binDir, "llvm-ar$exeExt")
            val clangAarch64 = File(binDir, "aarch64-linux-android${androidMinSdkVersion}-clang$clangExt")

            val targetDir = layout.buildDirectory.dir("rust/target").get().asFile
            val outJniDir = layout.buildDirectory.dir("intermediates/rust/$profileName/jniLibs").get().asFile
            val symbolDir = layout.buildDirectory.dir("symbols/$profileName").get().asFile

            val cargoArgs = mutableListOf(
                "cargo", "build",
                "--target", "aarch64-linux-android",
                "--target-dir", targetDir.absolutePath
            )
            if (isRelease) cargoArgs += "--release"

            providers.exec {
                workingDir = projectDir
                environment("ANDROID_NDK_HOME", ndkFile.absolutePath)
                environment("CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER", clangAarch64.absolutePath)
                environment("CC_aarch64_linux_android", clangAarch64.absolutePath)
                environment("AR_aarch64_linux_android", ar.absolutePath)
                environment("MIN_APATCH_VERSION", minAPatchVersion.toString())
                environment("MIN_KSU_VERSION", minKsuVersion.toString())
                environment("MIN_MAGISK_VERSION", minMagiskVersion.toString())
                environment("ZKSU_VERSION", "$verName-$verCode-$commitHash-$profileName")
                commandLine(cargoArgs)
            }.result.get().assertNormalExitValue()

            // Strip each binary, keeping a detached debug-symbol file linked back via gnu-debuglink.
            abiToTriple.forEach { (abi, triple) ->
                val built = File(targetDir, "$triple/$profileName/zygiskd")
                if (!built.exists()) error("zygiskd binary not found for $abi at $built")

                val abiDir = File(outJniDir, abi).apply { mkdirs() }
                built.copyTo(File(abiDir, "zygiskd"), overwrite = true)

                val symbolPath = File(symbolDir, "$abi/zygiskd.debug")
                symbolPath.parentFile.mkdirs()
                providers.exec { workingDir = abiDir; commandLine(objcopy.absolutePath, "--only-keep-debug", "zygiskd", symbolPath.absolutePath) }.result.get().assertNormalExitValue()
                providers.exec { workingDir = abiDir; commandLine(strip.absolutePath, "--strip-all", "zygiskd") }.result.get().assertNormalExitValue()
                providers.exec { workingDir = abiDir; commandLine(objcopy.absolutePath, "--add-gnu-debuglink", symbolPath.absolutePath, "zygiskd") }.result.get().assertNormalExitValue()
            }
        }
    }
}
