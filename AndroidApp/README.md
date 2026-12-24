# Unreal Engine Mobile - AndroidApp

Base Gradle do app Android (APK) do Unreal Engine Mobile: tela inicial
landscape em tela cheia e biblioteca nativa C++ via CMake/NDK, pronta para
receber a integracao dos modulos do motor em `Engine/Source`.

## Build

No GitHub Actions, o workflow **Build APK** gera o APK debug a cada push na
branch `release` e publica como artefato `UnrealEngineMobile-debug-apk`.

Local (com JDK 17, Android SDK 34 e NDK 26.3):

```sh
gradle :app:assembleDebug
```

O APK sai em `app/build/outputs/apk/debug/app-debug.apk`.

Sem NDK instalado, da para compilar so a parte Java:

```sh
gradle :app:assembleDebug -PskipNative
```

- Package: `com.kivorny.unrealenginemobile`
- minSdk 26, targetSdk 34, ABI `arm64-v8a`
