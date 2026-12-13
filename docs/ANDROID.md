# K Player para Android

[English](#english) · [Voltar ao README](../README.pt-BR.md)

## Português

A edição Android é um aplicativo separado, feito com Kotlin, Jetpack Compose e Media3. A versão interna do APK está em [`android/app/build.gradle.kts`](../android/app/build.gradle.kts). Ela tem seu próprio número de versão e seus próprios controles.

O projeto exige Android 8.0 ou superior (API 26). Para compilar, use JDK 17, Android SDK 35 e Gradle 8.10.2.

```bash
cd android
gradle assembleRelease --no-daemon
```

O APK é gerado em `android/app/build/outputs/apk/release/app-release.apk`. O [workflow Android](../.github/workflows/android-build.yml) gera um APK e um SHA-256 como artefatos do Actions. Se houver um APK anexado à [release do GitHub](https://github.com/kaiaum01/KPlayer/releases/latest), ele também pode ser baixado por lá.

Ao abrir o aplicativo, permita o acesso aos arquivos de áudio e vídeo para que o Android possa listar sua biblioteca local. Para instalar a edição R36S, consulte o [guia do console](INSTALL.md#português).

## English

The Android app is a separate Kotlin, Jetpack Compose and Media3 project. Its APK version is defined in [`android/app/build.gradle.kts`](../android/app/build.gradle.kts). It requires Android 8.0 or newer.

Build with JDK 17, Android SDK 35 and Gradle 8.10.2. Run `gradle assembleRelease --no-daemon` from `android/` and find the output at `android/app/build/outputs/apk/release/app-release.apk`. The [Android workflow](../.github/workflows/android-build.yml) provides the APK and SHA-256 as Actions artifacts.
