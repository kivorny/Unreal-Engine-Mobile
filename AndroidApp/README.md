# Unreal Engine Mobile - AndroidApp

App Android (APK) do Unreal Engine Mobile. A interface e toda em C++
(OpenGL ES 2.0), igual a Sharp Engine: o Java e so a casca (superficie
OpenGL em tela cheia landscape + repasse de toque e botao voltar).

O `main.cpp` foi refeito do zero, limpo e simples, adaptando para mobile
a interface que ja existe no editor desktop da Epic (o .exe), sem excesso
de menus e caixas:

- **Project Browser**: logo oficial na barra superior, titulo "Novo
  Projeto", 4 cards grandes de template (Blank, Third Person, First
  Person, Top Down) com miniatura e selecao azul, nome do projeto,
  escolha Blueprint/C++ e botao Create grande.
- **Loading**: logo oficial grande e centrada, com barra de progresso.
- **Editor**: barra superior unica (Voltar, nome do projeto, logo
  oficial, Save, Play), viewport grande com grade, cubo solido e camera
  orbital por arrastar, painel direito unico com Outliner e Details
  compacto, e botao Content sobre o viewport. O botao voltar do Android
  retorna ao Project Browser.

## Logo oficial exata

A logo usada na interface e no icone e a oficial, sem redesenho: os
paths do SVG de branding da Epic Games
(https://www.unrealengine.com/en-US/branding, obtido via Wikimedia
Commons) estao embutidos em `app/src/main/cpp/logo_oficial.h`, com o
viewBox original (531.63 x 645.62). O C++ faz parse dos paths, achata as
curvas cubicas e preenche com even-odd via stencil buffer, sempre na
proporcao exata, em branco sobre fundo escuro. Unreal Engine e sua logo
sao marcas da Epic Games.

Codigo da interface: `app/src/main/cpp/main.cpp` (fonte bitmap embutida
em `font.h`, gerada da DejaVu Sans, licenca livre; logo em
`logo_oficial.h`). Casca Java:
`app/src/main/java/com/kivorny/unrealenginemobile/MainActivity.java`
(superficie com stencil de 8 bits para o preenchimento da logo).

Estado honesto: esta etapa e a interface adaptada. Os modulos do motor
em `Engine/Source` ainda serao ligados por baixo dela; ate la, Play,
Save e Content mostram um status dizendo que o runtime e o disco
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
- Versao nativa: `0.4.0 (main refeito, logo oficial exata)`
