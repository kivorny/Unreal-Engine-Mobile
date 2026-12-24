// Unreal Engine Mobile - interface em C++ (OpenGL ES 2.0).
//
// Adaptacao para mobile da interface que ja existe no editor desktop da
// Epic (o .exe): Project Browser -> Loading -> Editor (menu, toolbar,
// viewport, Outliner, Details, Content Drawer). Igual a Sharp Engine, a
// UI inteira e desenhada em C++; o Java e so a casca (superficie OpenGL +
// toque). Os modulos do motor (Engine/Source) serao ligados por baixo
// desta interface nas proximas etapas; por enquanto Play/Save/Content
// mostram um status honesto em vez de fingir que funcionam.
#include <jni.h>
#include <android/log.h>
#include <GLES2/gl2.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "font.h"

#define LOG_TAG "UnrealEngineMobile"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

// ------------------------------------------------------------------ cores
struct Color { float r, g, b, a; };
static Color Hex(uint32_t rgb, float a = 1.0f) {
    return Color{((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f,
                 (rgb & 0xFF) / 255.0f, a};
}
// Paleta do editor desktop (tema escuro da Epic).
static const Color kBg       = Hex(0x1A1A1A);
static const Color kPanel    = Hex(0x242424);
static const Color kPanel2   = Hex(0x2B2B2B);
static const Color kPanel3   = Hex(0x333333);
static const Color kBorder   = Hex(0x3D3D3D);
static const Color kText     = Hex(0xE6E6E6);
static const Color kDim      = Hex(0x9A9A9A);
static const Color kBlue     = Hex(0x0070E0);  // azul Epic
static const Color kBlueDark = Hex(0x0058B0);
static const Color kGreen    = Hex(0x3FA33F);
static const Color kOrange   = Hex(0xE08A00);
static const Color kWhite    = Hex(0xFFFFFF);

// ------------------------------------------------------------------ estado
enum class Screen { ProjectBrowser, Loading, Editor };

static Screen gScreen = Screen::ProjectBrowser;
static int gSurfaceW = 1280, gSurfaceH = 720;
static float gW = 1280.0f;          // largura no espaco de desenho
static const float kH = 720.0f;     // altura fixa do espaco de desenho

static int gCategory = 0;           // 0 = Games
static int gTemplate = 0;           // 0 Blank, 1 Third, 2 First, 3 TopDown
static bool gBlueprint = true;      // Project Defaults: Blueprint ou C++
static const char* kProjectName = "MeuProjeto";
static double gLoadingStart = 0.0;

static int gSelectedActor = 5;      // Cube
static float gYaw = 0.7f, gPitch = 0.38f;  // camera orbital do viewport
static std::string gStatus;

static double NowSeconds() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

// ------------------------------------------------------- batch de desenho
struct Vertex { float x, y, u, v, r, g, b, a; };
static std::vector<Vertex> gColorVerts;
static std::vector<Vertex> gTextVerts;

static void PushTri(std::vector<Vertex>& out, float x1, float y1, float x2,
                    float y2, float x3, float y3, Color c,
                    float u1 = 0, float v1 = 0, float u2 = 0, float v2 = 0,
                    float u3 = 0, float v3 = 0) {
    out.push_back(Vertex{x1, y1, u1, v1, c.r, c.g, c.b, c.a});
    out.push_back(Vertex{x2, y2, u2, v2, c.r, c.g, c.b, c.a});
    out.push_back(Vertex{x3, y3, u3, v3, c.r, c.g, c.b, c.a});
}

static void Rect(float x, float y, float w, float h, Color c) {
    PushTri(gColorVerts, x, y, x + w, y, x, y + h, c);
    PushTri(gColorVerts, x + w, y, x + w, y + h, x, y + h, c);
}

static void RectGrad(float x, float y, float w, float h, Color top, Color bottom) {
    auto v = [&](float px, float py, Color c) {
        gColorVerts.push_back(Vertex{px, py, 0, 0, c.r, c.g, c.b, c.a});
    };
    v(x, y, top); v(x + w, y, top); v(x, y + h, bottom);
    v(x + w, y, top); v(x + w, y + h, bottom); v(x, y + h, bottom);
}

static void Outline(float x, float y, float w, float h, float t, Color c) {
    Rect(x, y, w, t, c);
    Rect(x, y + h - t, w, t, c);
    Rect(x, y, t, h, c);
    Rect(x + w - t, y, t, h, c);
}

static void Line(float x1, float y1, float x2, float y2, float t, Color c) {
    float dx = x2 - x1, dy = y2 - y1;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.001f) return;
    float nx = -dy / len * t * 0.5f, ny = dx / len * t * 0.5f;
    PushTri(gColorVerts, x1 + nx, y1 + ny, x2 + nx, y2 + ny, x1 - nx, y1 - ny, c);
    PushTri(gColorVerts, x2 + nx, y2 + ny, x2 - nx, y2 - ny, x1 - nx, y1 - ny, c);
}

static void Circle(float cx, float cy, float r, Color c) {
    const int kSeg = 40;
    for (int i = 0; i < kSeg; i++) {
        float a1 = i * 6.2831853f / kSeg, a2 = (i + 1) * 6.2831853f / kSeg;
        PushTri(gColorVerts, cx, cy, cx + std::cos(a1) * r, cy + std::sin(a1) * r,
                cx + std::cos(a2) * r, cy + std::sin(a2) * r, c);
    }
}

static void Ring(float cx, float cy, float r, float t, Color c) {
    const int kSeg = 48;
    for (int i = 0; i < kSeg; i++) {
        float a1 = i * 6.2831853f / kSeg, a2 = (i + 1) * 6.2831853f / kSeg;
        Line(cx + std::cos(a1) * r, cy + std::sin(a1) * r,
             cx + std::cos(a2) * r, cy + std::sin(a2) * r, t, c);
    }
}

// Logo da Unreal desenhada: circulo com o U dentro (referencia visual da
// marca; o icone do app usa a geometria oficial).
static void DrawLogo(float cx, float cy, float r, Color c) {
    Ring(cx, cy, r, std::max(2.0f, r * 0.07f), c);
    float t = r * 0.30f;                    // espessura do U
    float x1 = cx - r * 0.42f, x2 = cx + r * 0.42f;
    float yTop = cy - r * 0.52f, yBot = cy + r * 0.34f;
    Line(x1, yTop, x1, yBot, t, c);
    Line(x2, yTop, x2, yBot, t, c);
    // Base curva do U.
    const int kSeg = 20;
    for (int i = 0; i < kSeg; i++) {
        float a1 = 3.14159265f * i / kSeg, a2 = 3.14159265f * (i + 1) / kSeg;
        Line(cx - std::cos(a1) * r * 0.42f, yBot + std::sin(a1) * r * 0.30f,
             cx - std::cos(a2) * r * 0.42f, yBot + std::sin(a2) * r * 0.30f, t, c);
    }
    // Pontas inclinadas do U oficial.
    Line(x1, yTop, x1 - r * 0.20f, yTop - r * 0.16f, t * 0.8f, c);
    Line(x2, yTop, x2 + r * 0.20f, yTop - r * 0.16f, t * 0.8f, c);
}

// ------------------------------------------------------------------- texto
static const int kAtlasCols = 16;
static const int kGlyphCount = 191;
static const int kAtlasRows = (kGlyphCount + kAtlasCols - 1) / kAtlasCols;

static int DecodeUtf8(const char*& p) {
    unsigned char c = (unsigned char)*p++;
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0 && (*p & 0xC0) == 0x80) {
        int cp = ((c & 0x1F) << 6) | (*p++ & 0x3F);
        return cp;
    }
    if ((c & 0xF0) == 0xE0 && (*p & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80) {
        int cp = ((c & 0x0F) << 12) | ((*p & 0x3F) << 6) | (p[1] & 0x3F);
        p += 2;
        return cp;
    }
    return '?';
}

static float TextWidth(const char* s, float size) {
    float scale = size / kFontCellH, w = 0;
    const char* p = s;
    while (*p) w += kFontAdv[FontGlyphIndex(DecodeUtf8(p))] * scale;
    return w;
}

static void Text(float x, float y, float size, Color c, const char* s) {
    float scale = size / kFontCellH;
    float gw = kFontCellW * scale, gh = kFontCellH * scale;
    float texW = kAtlasCols * kFontCellW, texH = kAtlasRows * kFontCellH;
    float cx = x;
    const char* p = s;
    while (*p) {
        int idx = FontGlyphIndex(DecodeUtf8(p));
        float u0 = (idx % kAtlasCols) * kFontCellW / texW;
        float v0 = (idx / kAtlasCols) * kFontCellH / texH;
        float u1 = u0 + kFontCellW / texW, v1 = v0 + kFontCellH / texH;
        PushTri(gTextVerts, cx, y, cx + gw, y, cx, y + gh, c,
                u0, v0, u1, v0, u0, v1);
        PushTri(gTextVerts, cx + gw, y, cx + gw, y + gh, cx, y + gh, c,
                u1, v0, u1, v1, u0, v1);
        cx += kFontAdv[idx] * scale;
    }
}

static void TextCenter(float cx, float y, float size, Color c, const char* s) {
    Text(cx - TextWidth(s, size) * 0.5f, y, size, c, s);
}

// ------------------------------------------------------------- hit regions
enum HitId {
    HIT_NONE = 0, HIT_CATEGORY, HIT_CARD, HIT_BLUEPRINT, HIT_CPP, HIT_CREATE,
    HIT_MENU, HIT_SAVE, HIT_SELECTION, HIT_PLAY, HIT_PLATFORMS, HIT_BACK,
    HIT_OUTLINER, HIT_CONTENT, HIT_VIEWPORT
};
struct Hit { float x, y, w, h; int id; int param; };
static std::vector<Hit> gHits;   // reconstruido a cada frame

static void AddHit(float x, float y, float w, float h, int id, int param = 0) {
    gHits.push_back(Hit{x, y, w, h, id, param});
}

// --------------------------------------------------------------------- GL
static GLuint gProgram = 0, gFontTex = 0;
static GLint gAttrPos = -1, gAttrUv = -1, gAttrColor = -1;
static GLint gUniSize = -1, gUniUseTex = -1, gUniTex = -1;

static GLuint CompileShader(GLenum type, const char* src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
        LOGI("Shader erro: %s", log);
    }
    return sh;
}

static void InitGL() {
    const char* vs =
        "attribute vec2 aPos; attribute vec2 aUv; attribute vec4 aColor;\n"
        "uniform vec2 uSize; varying vec2 vUv; varying vec4 vColor;\n"
        "void main(){ vUv=aUv; vColor=aColor;\n"
        " gl_Position=vec4(aPos.x/uSize.x*2.0-1.0, 1.0-aPos.y/uSize.y*2.0, 0.0, 1.0); }";
    const char* fs =
        "precision mediump float; varying vec2 vUv; varying vec4 vColor;\n"
        "uniform sampler2D uTex; uniform float uUseTex;\n"
        "void main(){ vec4 c=vColor;\n"
        " if(uUseTex>0.5) c.a*=texture2D(uTex,vUv).a;\n"
        " gl_FragColor=c; }";
    gProgram = glCreateProgram();
    glAttachShader(gProgram, CompileShader(GL_VERTEX_SHADER, vs));
    glAttachShader(gProgram, CompileShader(GL_FRAGMENT_SHADER, fs));
    glLinkProgram(gProgram);
    gAttrPos = glGetAttribLocation(gProgram, "aPos");
    gAttrUv = glGetAttribLocation(gProgram, "aUv");
    gAttrColor = glGetAttribLocation(gProgram, "aColor");
    gUniSize = glGetUniformLocation(gProgram, "uSize");
    gUniUseTex = glGetUniformLocation(gProgram, "uUseTex");
    gUniTex = glGetUniformLocation(gProgram, "uTex");

    // Atlas da fonte embutida (GL_ALPHA).
    int texW = kAtlasCols * kFontCellW, texH = kAtlasRows * kFontCellH;
    std::vector<unsigned char> atlas(texW * texH, 0);
    for (int i = 0; i < kGlyphCount; i++) {
        int gx = (i % kAtlasCols) * kFontCellW;
        int gy = (i / kAtlasCols) * kFontCellH;
        const unsigned char* src = FontData() + i * kFontCellW * kFontCellH;
        for (int row = 0; row < kFontCellH; row++)
            std::memcpy(&atlas[(gy + row) * texW + gx],
                        src + row * kFontCellW, kFontCellW);
    }
    glGenTextures(1, &gFontTex);
    glBindTexture(GL_TEXTURE_2D, gFontTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, texW, texH, 0, GL_ALPHA,
                 GL_UNSIGNED_BYTE, atlas.data());
    LOGI("UI C++ inicializada");
}

static void FlushBatch(const std::vector<Vertex>& verts, bool textured) {
    if (verts.empty()) return;
    glUniform1f(gUniUseTex, textured ? 1.0f : 0.0f);
    const char* base = reinterpret_cast<const char*>(verts.data());
    glVertexAttribPointer(gAttrPos, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), base);
    glVertexAttribPointer(gAttrUv, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          base + sizeof(float) * 2);
    glVertexAttribPointer(gAttrColor, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          base + sizeof(float) * 4);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts.size());
}

// ---------------------------------------------------------- Project Browser
static const char* kCategories[] = {
    "Games", "Film, Video and Live Events", "Architecture",
    "Automotive Product Design", "Simulations"
};
struct Template { const char* name; const char* desc1; const char* desc2; int kind; };
static const Template kTemplates[] = {
    {"Blank", "Projeto vazio, sem", "conteudo inicial.", 0},
    {"Third Person", "Personagem em terceira", "pessoa com camera.", 1},
    {"First Person", "Camera em primeira", "pessoa, estilo FPS.", 2},
    {"Top Down", "Camera de cima, clique", "para mover.", 3},
};

static void DrawThumb(float x, float y, float w, float h, int kind) {
    RectGrad(x, y, w, h, Hex(0x3A5A78), Hex(0x8FA8BC));       // ceu
    float horizon = y + h * 0.62f;
    Rect(x, horizon, w, h * 0.38f, Hex(0x4A4A4A));            // chao
    for (int i = 0; i <= 6; i++) {                            // grade
        float gx = x + w * i / 6.0f;
        Line(x + w * 0.5f + (gx - x - w * 0.5f) * 0.25f, horizon,
             gx, y + h, 1.0f, Hex(0x666666));
    }
    Line(x, horizon, x + w, horizon, 1.0f, Hex(0x777777));
    float cx = x + w * 0.5f;
    if (kind == 1) {          // Third Person: capsula do personagem
        Circle(cx, horizon - h * 0.30f, h * 0.10f, Hex(0xD8D8D8));
        Rect(cx - h * 0.09f, horizon - h * 0.22f, h * 0.18f, h * 0.26f, Hex(0xB8B8B8));
    } else if (kind == 2) {   // First Person: mira
        Ring(cx, y + h * 0.42f, h * 0.13f, 2.0f, kWhite);
        Line(cx - h * 0.20f, y + h * 0.42f, cx - h * 0.05f, y + h * 0.42f, 2.0f, kWhite);
        Line(cx + h * 0.05f, y + h * 0.42f, cx + h * 0.20f, y + h * 0.42f, 2.0f, kWhite);
    } else if (kind == 3) {   // Top Down: circulo visto de cima
        Circle(cx, horizon + h * 0.10f, h * 0.13f, Hex(0xD8D8D8));
        Ring(cx, horizon + h * 0.10f, h * 0.22f, 2.0f, Hex(0xAAAAAA));
    } else {                  // Blank: cubo
        float s = h * 0.16f, cy = horizon - s * 0.6f;
        Outline(cx - s, cy - s, s * 2, s * 2, 2.0f, Hex(0xE0E0E0));
        Outline(cx - s * 0.55f, cy - s * 1.45f, s * 2, s * 2, 2.0f, Hex(0xAAAAAA));
        Line(cx - s, cy - s, cx - s * 0.55f, cy - s * 1.45f, 2.0f, Hex(0xCCCCCC));
        Line(cx + s, cy - s, cx + s * 1.45f, cy - s * 1.45f, 2.0f, Hex(0xCCCCCC));
        Line(cx + s, cy + s, cx + s * 1.45f, cy + s * 0.55f, 2.0f, Hex(0xCCCCCC));
    }
}

static void DrawProjectBrowser() {
    Rect(0, 0, gW, kH, kBg);
    // Barra superior.
    Rect(0, 0, gW, 64, kPanel);
    Line(0, 64, gW, 64, 1, kBorder);
    DrawLogo(40, 32, 21, kWhite);
    Text(76, 18, 28, kText, "Unreal Engine");
    Text(gW - TextWidth("5.x Mobile", 22) - 24, 22, 22, kDim, "5.x Mobile");

    // Coluna esquerda.
    float sideW = 300;
    Rect(0, 64, sideW, 556, Hex(0x1F1F1F));
    Line(sideW, 64, sideW, 620, 1, kBorder);
    Text(20, 80, 20, kDim, "RECENT PROJECTS");
    Rect(16, 112, sideW - 32, 92, kPanel2);
    Outline(16, 112, sideW - 32, 92, 1, kBorder);
    TextCenter(sideW / 2, 138, 20, kDim, "Nenhum projeto ainda");
    TextCenter(sideW / 2, 166, 17, Hex(0x777777), "Crie o primeiro ao lado");
    Text(20, 228, 20, kDim, "NEW PROJECT");
    for (int i = 0; i < 5; i++) {
        float y = 260 + i * 56;
        if (i == gCategory) {
            Rect(0, y, sideW, 52, kBlueDark);
            Rect(0, y, 4, 52, kBlue);
        }
        Text(24, y + 14, 21, i == gCategory ? kWhite : kText, kCategories[i]);
        AddHit(0, y, sideW, 52, HIT_CATEGORY, i);
    }

    // Area principal.
    float mainX = sideW, mainW = gW - sideW;
    Text(mainX + 28, 84, 30, kText, kCategories[gCategory]);
    if (gCategory != 0) {
        float bw = mainW - 80, bh = 150, bx = mainX + 40, by = 180;
        Rect(bx, by, bw, bh, kPanel2);
        Outline(bx, by, bw, bh, 1, kBorder);
        TextCenter(bx + bw / 2, by + 38, 23, kText,
                   "Templates desta categoria foram removidos");
        TextCenter(bx + bw / 2, by + 72, 23, kText,
                   "na limpeza mobile do repositorio.");
        TextCenter(bx + bw / 2, by + 108, 19, kDim,
                   "Use a categoria Games para criar um projeto.");
    } else {
        float gap = 20;
        float cardW = (mainW - gap * 5) / 4.0f;
        float cardY = 132, cardH = 296;
        for (int i = 0; i < 4; i++) {
            float x = mainX + gap + i * (cardW + gap);
            Rect(x, cardY, cardW, cardH, kPanel2);
            DrawThumb(x + 8, cardY + 8, cardW - 16, 140, kTemplates[i].kind);
            Text(x + 14, cardY + 162, 23, kText, kTemplates[i].name);
            Text(x + 14, cardY + 198, 18, kDim, kTemplates[i].desc1);
            Text(x + 14, cardY + 222, 18, kDim, kTemplates[i].desc2);
            if (i == gTemplate) Outline(x, cardY, cardW, cardH, 3, kBlue);
            else Outline(x, cardY, cardW, cardH, 1, kBorder);
            AddHit(x, cardY, cardW, cardH, HIT_CARD, i);
        }
        // Project Defaults.
        float dy = 456;
        Text(mainX + 28, dy, 22, kText, "Project Defaults");
        float segX = mainX + 28, segY = dy + 40;
        Rect(segX, segY, 170, 44, gBlueprint ? kBlue : kPanel3);
        TextCenter(segX + 85, segY + 11, 21, kWhite, "Blueprint");
        AddHit(segX, segY, 170, 44, HIT_BLUEPRINT);
        Rect(segX + 174, segY, 170, 44, !gBlueprint ? kBlue : kPanel3);
        TextCenter(segX + 174 + 85, segY + 11, 21, kWhite, "C++");
        AddHit(segX + 174, segY, 170, 44, HIT_CPP);
        Text(segX + 380, segY + 11, 21, kDim, "Target Platform:");
        Text(segX + 380 + TextWidth("Target Platform: ", 21), segY + 11, 21,
             kText, "Android (arm64)");
        Text(mainX + 28, segY + 62, 18, kDim,
             "Starter Content e Raytracing ficam desligados no mobile.");
    }

    // Barra inferior: nome, local e Create.
    Rect(0, 620, gW, 100, kPanel);
    Line(0, 620, gW, 620, 1, kBorder);
    Text(24, 636, 18, kDim, "Project Name");
    Rect(24, 660, 280, 44, kPanel2);
    Outline(24, 660, 280, 44, 1, kBorder);
    Text(38, 671, 21, kText, kProjectName);
    Text(336, 636, 18, kDim, "Location");
    float locW = gW - 336 - 220;
    Rect(336, 660, locW, 44, kPanel2);
    Outline(336, 660, locW, 44, 1, kBorder);
    Text(350, 671, 20, kText, "/storage/emulated/0/UnrealProjects");
    float btnX = gW - 196;
    Rect(btnX, 652, 172, 52, kBlue);
    TextCenter(btnX + 86, 666, 24, kWhite, "Create");
    AddHit(btnX, 652, 172, 52, HIT_CREATE);
}

// ----------------------------------------------------------------- Loading
static void DrawLoading() {
    Rect(0, 0, gW, kH, Hex(0x101010));
    DrawLogo(gW / 2, 252, 92, kWhite);
    TextCenter(gW / 2, 378, 44, kWhite, "UNREAL ENGINE");
    TextCenter(gW / 2, 434, 20, kDim, "Mobile");
    double t = (NowSeconds() - gLoadingStart) / 1.8;
    if (t > 1.0) t = 1.0;
    float bw = 520, bx = (gW - bw) / 2, by = 510;
    Rect(bx, by, bw, 10, kPanel3);
    Rect(bx, by, bw * (float)t, 10, kBlue);
    TextCenter(gW / 2, by + 28, 20, kDim,
               t < 0.55 ? "Loading..." : "Compiling shaders...");
    if (t >= 1.0) {
        gScreen = Screen::Editor;
        gStatus = "Projeto criado (interface adaptada; runtime ainda nao ligado)";
    }
}

// ------------------------------------------------------------------ Editor
struct ActorInfo {
    const char* name; const char* cls;
    const char* loc; const char* rot; const char* scale; const char* mobility;
};
static const ActorInfo kActors[] = {
    {"World", "World", "0, 0, 0", "0, 0, 0", "1, 1, 1", "Static"},
    {"Floor", "StaticMeshActor", "0, 0, 0", "0, 0, 0", "10, 10, 1", "Static"},
    {"PlayerStart", "PlayerStart", "0, 0, 100", "0, 0, 0", "1, 1, 1", "Static"},
    {"DirectionalLight", "DirectionalLight", "0, 0, 500", "-50, -40, 0", "1, 1, 1", "Movable"},
    {"SkyAtmosphere", "SkyAtmosphere", "0, 0, 0", "0, 0, 0", "1, 1, 1", "Static"},
    {"Cube", "StaticMeshActor", "0, 0, 50", "0, 0, 0", "1, 1, 1", "Movable"},
};
static const int kActorCount = 6;

// Projecao simples da grade/cubo do viewport (camera orbital).
struct Proj { float x, y, vx, vy, vw, vh, scale; };
static bool Project(const Proj& p, float wx, float wy, float wz,
                    float& sx, float& sy) {
    float cy = std::cos(gYaw), syaw = std::sin(gYaw);
    float x1 = wx * cy - wz * syaw;
    float z1 = wx * syaw + wz * cy;
    float cp = std::cos(gPitch), sp = std::sin(gPitch);
    float y2 = wy * cp - z1 * sp;
    float z2 = wy * sp + z1 * cp;
    float dist = 26.0f + z2;
    if (dist < 1.0f) return false;
    float f = p.scale / dist;
    sx = p.x + x1 * f;
    sy = p.y - y2 * f;
    return sx > p.vx - 80 && sx < p.vx + p.vw + 80 &&
           sy > p.vy - 80 && sy < p.vy + p.vh + 80;
}
// Recorta o segmento para dentro do retangulo do viewport (sem isso as
// linhas da grade vazam por cima do menu e da toolbar).
static bool ClipToViewport(const Proj& p, float& x1, float& y1,
                           float& x2, float& y2) {
    float dx = x2 - x1, dy = y2 - y1;
    float t0 = 0.0f, t1 = 1.0f;
    auto clip = [&](float pp, float q) {
        if (std::fabs(pp) < 0.0001f) return q >= 0;
        float r = q / pp;
        if (pp < 0) { if (r > t1) return false; if (r > t0) t0 = r; }
        else { if (r < t0) return false; if (r < t1) t1 = r; }
        return true;
    };
    if (!clip(-dx, x1 - p.vx) || !clip(dx, p.vx + p.vw - x1) ||
        !clip(-dy, y1 - p.vy) || !clip(dy, p.vy + p.vh - y1))
        return false;
    float nx1 = x1 + dx * t0, ny1 = y1 + dy * t0;
    x2 = x1 + dx * t1; y2 = y1 + dy * t1;
    x1 = nx1; y1 = ny1;
    return true;
}

static void Line3D(const Proj& p, float ax, float ay, float az,
                   float bx, float by, float bz, float t, Color c) {
    float x1, y1, x2, y2;
    if (Project(p, ax, ay, az, x1, y1) && Project(p, bx, by, bz, x2, y2) &&
        ClipToViewport(p, x1, y1, x2, y2))
        Line(x1, y1, x2, y2, t, c);
}

static void DrawViewport(float vx, float vy, float vw, float vh) {
    RectGrad(vx, vy, vw, vh, Hex(0x2E4A63), Hex(0x9DB4C4));   // ceu
    Rect(vx, vy + vh * 0.44f, vw, vh * 0.56f, Hex(0x555555)); // chao base
    Proj p{vx + vw / 2, vy + vh * 0.64f, vx, vy, vw, vh, vh * 1.7f};
    // Grade do chao (plano XZ, Y para cima).
    for (int i = -8; i <= 8; i++) {
        Color c = (i == 0) ? Hex(0x888888) : Hex(0x6E6E6E);
        Line3D(p, (float)i, 0, -8, (float)i, 0, 8, 1, c);
        Line3D(p, -8, 0, (float)i, 8, 0, (float)i, 1, c);
    }
    // Eixos: X vermelho, Z verde.
    Line3D(p, 0, 0.02f, 0, 6, 0.02f, 0, 2.5f, Hex(0xD43A2F));
    Line3D(p, 0, 0.02f, 0, 0, 0.02f, 6, 2.5f, Hex(0x3FA33F));
    // Cubo em wireframe (laranja quando selecionado, como no editor).
    Color cube = (gSelectedActor == 5) ? kOrange : Hex(0xE8E8E8);
    float s = 1.3f;
    const float v[8][3] = {{-s,0,-s},{s,0,-s},{s,0,s},{-s,0,s},
                           {-s,2*s,-s},{s,2*s,-s},{s,2*s,s},{-s,2*s,s}};
    const int e[12][2] = {{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},
                          {0,4},{1,5},{2,6},{3,7}};
    for (auto& ed : e)
        Line3D(p, v[ed[0]][0], v[ed[0]][1], v[ed[0]][2],
               v[ed[1]][0], v[ed[1]][1], v[ed[1]][2], 2.0f, cube);
    // Gizmo de eixos no canto.
    float gx = vx + vw - 52, gy = vy + 52;
    Circle(gx, gy, 34, Hex(0x000000, 0.35f));
    float cy = std::cos(gYaw), syaw = std::sin(gYaw);
    float cp = std::cos(gPitch), sp = std::sin(gPitch);
    auto axis = [&](float ax, float ay, float az, Color c, const char* label) {
        float x1 = ax * cy - az * syaw, z1 = ax * syaw + az * cy;
        float y2 = ay * cp - z1 * sp;
        Line(gx, gy, gx + x1 * 26, gy - y2 * 26, 2.5f, c);
        Text(gx + x1 * 26 - 6, gy - y2 * 26 - 9, 16, c, label);
    };
    axis(1, 0, 0, Hex(0xD43A2F), "X");
    axis(0, 1, 0, Hex(0x3A7BD4), "Y");
    axis(0, 0, 1, Hex(0x3FA33F), "Z");
    Text(vx + 14, vy + 10, 19, kWhite, "Perspective");
    Text(vx + 14, vy + vh - 34, 17, Hex(0xFFFFFF, 0.75f),
         "Arraste para orbitar a camera");
    AddHit(vx, vy, vw, vh, HIT_VIEWPORT);
}

static void DrawEditor() {
    Rect(0, 0, gW, kH, kBg);
    // Menu.
    Rect(0, 0, gW, 40, kPanel);
    const char* menus[] = {"File", "Edit", "Window", "Tools", "Build", "Help"};
    float mx = 16;
    for (int i = 0; i < 6; i++) {
        float w = TextWidth(menus[i], 20);
        Text(mx, 10, 20, kText, menus[i]);
        AddHit(mx - 8, 0, w + 16, 40, HIT_MENU, i);
        mx += w + 30;
    }
    char title[128];
    std::snprintf(title, sizeof(title), "%s - Unreal Editor", kProjectName);
    Text(gW - TextWidth(title, 19) - 18, 11, 19, kDim, title);
    Line(0, 40, gW, 40, 1, kBorder);

    // Toolbar.
    Rect(0, 40, gW, 56, kPanel2);
    Line(0, 96, gW, 96, 1, kBorder);
    auto toolBtn = [&](float x, float w, const char* label, Color bg,
                       int id, Color fg = kText) {
        Rect(x, 48, w, 40, bg);
        Outline(x, 48, w, 40, 1, kBorder);
        TextCenter(x + w / 2, 58, 20, fg, label);
        AddHit(x, 48, w, 40, id);
    };
    toolBtn(16, 104, "Save", kPanel3, HIT_SAVE);
    toolBtn(132, 150, "Selection", kPanel3, HIT_SELECTION);
    // Play verde no centro, como no editor desktop.
    float playX = gW / 2 - 70;
    Rect(playX, 46, 140, 44, kGreen);
    // Triangulo do play.
    PushTri(gColorVerts, playX + 34, 57, playX + 34, 79, playX + 54, 68, kWhite);
    Text(playX + 64, 57, 22, kWhite, "Play");
    AddHit(playX, 46, 140, 44, HIT_PLAY);
    toolBtn(gW - 392, 210, "Platforms: Android", kPanel3, HIT_PLATFORMS);
    toolBtn(gW - 166, 150, "Voltar", kPanel3, HIT_BACK);

    float rightW = 300, rightX = gW - rightW;
    float contentY = 610;
    DrawViewport(0, 96, rightX, contentY - 96);

    // Outliner.
    Rect(rightX, 96, rightW, 252, kPanel);
    Line(rightX, 96, rightX, contentY, 1, kBorder);
    Text(rightX + 16, 106, 20, kText, "Outliner");
    for (int i = 0; i < kActorCount; i++) {
        float y = 138 + i * 34;
        float indent = (i == 0) ? 16 : 40;
        if (i == gSelectedActor) Rect(rightX, y - 3, rightW, 32, kBlueDark);
        Text(rightX + indent, y + 2, 19,
             i == gSelectedActor ? kWhite : kText, kActors[i].name);
        AddHit(rightX, y - 3, rightW, 32, HIT_OUTLINER, i);
    }
    // Details.
    float detY = 348;
    Rect(rightX, detY, rightW, contentY - detY, kPanel);
    Line(rightX, detY, gW, detY, 1, kBorder);
    Text(rightX + 16, detY + 10, 20, kText, "Details");
    const ActorInfo& a = kActors[gSelectedActor];
    Text(rightX + 16, detY + 44, 21, kWhite, a.name);
    Text(rightX + 16 + TextWidth(a.name, 21) + 10, detY + 47, 17, kDim, a.cls);
    auto field = [&](float y, const char* label, const char* value) {
        Text(rightX + 16, y, 18, kDim, label);
        Text(rightX + 130, y, 18, kText, value);
    };
    field(detY + 84, "Location", a.loc);
    field(detY + 114, "Rotation", a.rot);
    field(detY + 144, "Scale", a.scale);
    field(detY + 174, "Mobility", a.mobility);
    Text(rightX + 16, detY + 212, 16, Hex(0x777777),
         "Valores de exemplo ate ligar");
    Text(rightX + 16, detY + 234, 16, Hex(0x777777),
         "os modulos da Engine.");

    // Content Drawer.
    Rect(0, contentY, gW, kH - contentY, kPanel);
    Line(0, contentY, gW, contentY, 1, kBorder);
    Text(16, contentY + 10, 20, kText, "Content Drawer");
    Text(220, contentY + 13, 17, kDim, "/Game");
    const char* folders[] = {"Maps", "Blueprints", "Materials", "Meshes", "Audio"};
    for (int i = 0; i < 5; i++) {
        float x = 16 + i * 150, y = contentY + 44;
        Rect(x, y + 8, 52, 38, Hex(0xC9A227));            // pasta
        Rect(x, y, 24, 10, Hex(0xC9A227));
        Text(x + 62, y + 16, 19, kText, folders[i]);
        AddHit(x, y, 146, 52, HIT_CONTENT, i);
    }
    if (!gStatus.empty())
        Text(gW - TextWidth(gStatus.c_str(), 17) - 16, contentY + 72, 17,
             Hex(0xE8C86A), gStatus.c_str());
}

// ------------------------------------------------------------------- toque
static bool gTouchDown = false;
static float gLastTouchX = 0, gLastTouchY = 0;
static bool gOrbiting = false;

static void OnHit(int id, int param) {
    switch (id) {
        case HIT_CATEGORY: gCategory = param; break;
        case HIT_CARD: gTemplate = param; break;
        case HIT_BLUEPRINT: gBlueprint = true; break;
        case HIT_CPP: gBlueprint = false; break;
        case HIT_CREATE:
            if (gCategory == 0) {
                gScreen = Screen::Loading;
                gLoadingStart = NowSeconds();
            }
            break;
        case HIT_MENU:
            gStatus = "Menu ainda nao ligado aos modulos da Engine";
            break;
        case HIT_SAVE:
            gStatus = "Save ainda nao grava em disco (runtime nao ligado)";
            break;
        case HIT_SELECTION:
            gStatus = "Modo Selection (adaptacao da toolbar do editor)";
            break;
        case HIT_PLAY:
            gStatus = "Play ainda nao roda: runtime da Engine nao ligado";
            break;
        case HIT_PLATFORMS:
            gStatus = "Plataforma alvo: Android (arm64)";
            break;
        case HIT_BACK:
            gScreen = Screen::ProjectBrowser;
            break;
        case HIT_OUTLINER:
            gSelectedActor = param;
            break;
        case HIT_CONTENT:
            gStatus = "Content ainda nao le o disco (assets nao ligados)";
            break;
        default: break;
    }
}

static void HandleTouch(int action, float px, float py) {
    // Converte pixels da superficie para o espaco de desenho (altura 720).
    float x = px * gW / (float)gSurfaceW;
    float y = py * kH / (float)gSurfaceH;
    if (action == 0) {  // down
        gTouchDown = true;
        gOrbiting = false;
        gLastTouchX = x; gLastTouchY = y;
        for (int i = (int)gHits.size() - 1; i >= 0; i--) {
            const Hit& h = gHits[i];
            if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) {
                if (h.id == HIT_VIEWPORT) gOrbiting = true;
                else OnHit(h.id, h.param);
                break;
            }
        }
    } else if (action == 2) {  // move
        if (gTouchDown && gOrbiting) {
            gYaw += (x - gLastTouchX) * 0.008f;
            gPitch += (y - gLastTouchY) * 0.006f;
            if (gPitch < 0.12f) gPitch = 0.12f;
            if (gPitch > 1.35f) gPitch = 1.35f;
        }
        gLastTouchX = x; gLastTouchY = y;
    } else {  // up / cancel
        gTouchDown = false;
        gOrbiting = false;
    }
}

// --------------------------------------------------------------------- JNI
extern "C" {

JNIEXPORT void JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeInit(JNIEnv*, jobject) {
    InitGL();
}

JNIEXPORT void JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeResize(
        JNIEnv*, jobject, jint w, jint h) {
    gSurfaceW = w > 0 ? w : 1280;
    gSurfaceH = h > 0 ? h : 720;
    gW = kH * (float)gSurfaceW / (float)gSurfaceH;
    glViewport(0, 0, gSurfaceW, gSurfaceH);
}

JNIEXPORT void JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeDraw(JNIEnv*, jobject) {
    glClearColor(kBg.r, kBg.g, kBg.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(gProgram);
    glUniform2f(gUniSize, gW, kH);
    glUniform1i(gUniTex, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, gFontTex);
    glEnableVertexAttribArray(gAttrPos);
    glEnableVertexAttribArray(gAttrUv);
    glEnableVertexAttribArray(gAttrColor);

    gColorVerts.clear();
    gTextVerts.clear();
    gHits.clear();
    switch (gScreen) {
        case Screen::ProjectBrowser: DrawProjectBrowser(); break;
        case Screen::Loading: DrawLoading(); break;
        case Screen::Editor: DrawEditor(); break;
    }
    FlushBatch(gColorVerts, false);
    FlushBatch(gTextVerts, true);

    glDisableVertexAttribArray(gAttrPos);
    glDisableVertexAttribArray(gAttrUv);
    glDisableVertexAttribArray(gAttrColor);
}

JNIEXPORT void JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeTouch(
        JNIEnv*, jobject, jint action, jfloat x, jfloat y) {
    HandleTouch(action, x, y);
}

JNIEXPORT jboolean JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeBack(JNIEnv*, jobject) {
    if (gScreen != Screen::ProjectBrowser) {
        gScreen = Screen::ProjectBrowser;
        return JNI_TRUE;
    }
    return JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeVersion(
        JNIEnv* env, jobject) {
    return env->NewStringUTF("0.2.0 (UI C++ adaptada do editor desktop)");
}

}  // extern "C"
