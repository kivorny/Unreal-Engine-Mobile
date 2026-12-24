# Unreal Engine Mobile - AndroidApp

App Android (APK) do Unreal Engine Mobile. A interface e toda em C++
(OpenGL ES 2.0), igual a Sharp Engine: o Java e so a casca (superficie
OpenGL em tela cheia landscape + repasse de toque e botao voltar).

A UI adapta para mobile apenas a interface que ja existe no editor
desktop da Epic (o .exe), sem inventar telas novas:

- **Project Browser**: barra superior com a logo, Recent Projects,
  categorias de New Project (Games, Film Video and Live Events,
  Architecture, Automotive Product Design, Simulations), cards de
  template (Blank, Third Person, First Person, Top Down), Project
  Defaults com Blueprint/C++ e Target Platform Android (arm64), e a
  barra inferior com Project Name, Location e o botao Create. As
  categorias que nao sao Games avisam que os templates foram removidos
  na limpeza mobile do repositorio.
- **Loading**: logo, UNREAL ENGINE e barra de progresso, como a tela de
  abertura do editor desktop.
- **Editor**: menu (File, Edit, Window, Tools, Build, Help), toolbar com
  Save, Selection, Play e Platforms, viewport central com grade e cubo
  (arrastar orbita a camera), Outliner, Details e Content Drawer,
  adaptados ao toque. O botao voltar do Android retorna ao Project
  Browser.

Codigo da interface: `app/src/main/cpp/main.cpp` (fonte bitmap embutida
em `font.h`, gerada da DejaVu Sans, licenca livre). Casca Java:
`app/src/main/java/com/kivorny/unrealenginemobile/MainActivity.java`.

Estado honesto: esta etapa e a interface adaptada. Os modulos do motor
em `Engine/Source` ainda serao ligados por baixo dela; ate la, Play,
Save e Content Drawer mostram um status dizendo que o runtime e o disco
ainda nao estao ligados, em vez de fingir que funcionam.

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
- Versao nativa: `0.2.0 (UI C++ adaptada do editor desktop)`

O icone do app usa a logo oficial da Unreal Engine (Epic Games), na
geometria exata do SVG oficial de branding
(https://www.unrealengine.com/en-US/branding), em branco sobre fundo preto,
centrada no icone adaptativo. Unreal Engine e sua logo sao marcas da Epic
Games.
