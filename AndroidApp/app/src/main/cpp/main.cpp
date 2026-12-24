// Unreal Engine Mobile - interface em C++ (OpenGL ES 2.0).
//
// Versao simples da adaptacao do editor desktop da Epic para mobile:
// Project Browser (escolher template e criar) -> Loading -> Editor
// (viewport, Outliner, Details). Igual a Sharp Engine, a UI inteira e
// desenhada em C++; o Java e so a casca (superficie OpenGL + toque).
// Os modulos do motor (Engine/Source) serao ligados por baixo desta
// interface; por enquanto Play/Save/Content mostram status honesto.
#include <jni.h>
#include <android/log.h>
#include <GLES2/gl2.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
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
static const Color kBg     = Hex(0x161616);
static const Color kPanel  = Hex(0x222222);
static const Color kCard   = Hex(0x262626);
static const Color kCardOn = Hex(0x2E3A47);
static const Color kBorder = Hex(0x3A3A3A);
static const Color kText   = Hex(0xEDEDED);
static const Color kDim    = Hex(0x9E9E9E);
static const Color kBlue   = Hex(0x0070E0);  // azul Epic
static const Color kGreen  = Hex(0x35A852);
static const Color kOrange = Hex(0xE08A00);
static const Color kWhite  = Hex(0xFFFFFF);
static const Color kShadow = Hex(0x000000, 0.35f);

// ------------------------------------------------------------------ estado
enum class Screen { ProjectBrowser, Loading, Editor };

static Screen gScreen = Screen::ProjectBrowser;
static int gSurfaceW = 1280, gSurfaceH = 720;
static float gW = 1280.0f;          // largura no espaco de desenho
static const float kH = 720.0f;     // altura fixa do espaco de desenho

static int gTemplate = 0;           // 0 Blank, 1 Third, 2 First, 3 TopDown
static bool gBlueprint = true;
static const char* kProjectName = "MeuProjeto";
static double gLoadingStart = 0.0;

static int gSelectedActor = 5;      // Cube
static float gYaw = 0.7f, gPitch = 0.38f;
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
static void Quad(float x1, float y1, float x2, float y2,
                 float x3, float y3, float x4, float y4, Color c) {
    PushTri(gColorVerts, x1, y1, x2, y2, x3, y3, c);
    PushTri(gColorVerts, x1, y1, x3, y3, x4, y4, c);
}
static void Rect(float x, float y, float w, float h, Color c) {
    Quad(x, y, x + w, y, x + w, y + h, x, y + h, c);
}
static void RectGrad(float x, float y, float w, float h, Color top, Color bottom) {
    auto v = [&](float px, float py, Color c) {
        gColorVerts.push_back(Vertex{px, py, 0, 0, c.r, c.g, c.b, c.a});
    };
    v(x, y, top); v(x + w, y, top); v(x, y + h, bottom);
    v(x + w, y, top); v(x + w, y + h, bottom); v(x, y + h, bottom);
}
static void Line(float x1, float y1, float x2, float y2, float t, Color c) {
    float dx = x2 - x1, dy = y2 - y1;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.001f) return;
    float nx = -dy / len * t * 0.5f, ny = dx / len * t * 0.5f;
    Quad(x1 + nx, y1 + ny, x2 + nx, y2 + ny, x2 - nx, y2 - ny, x1 - nx, y1 - ny, c);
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
// Retangulo de cantos arredondados (preenchido).
static void RoundedRect(float x, float y, float w, float h, float r, Color c) {
    r = std::min(r, std::min(w, h) * 0.5f);
    Rect(x + r, y, w - 2 * r, h, c);
    Rect(x, y + r, r, h - 2 * r, c);
    Rect(x + w - r, y + r, r, h - 2 * r, c);
    Circle(x + r, y + r, r, c);
    Circle(x + w - r, y + r, r, c);
    Circle(x + r, y + h - r, r, c);
    Circle(x + w - r, y + h - r, r, c);
}
// Contorno arredondado: linhas retas + arcos nos cantos.
static void RoundedOutline(float x, float y, float w, float h, float r,
                           float t, Color c) {
    r = std::min(r, std::min(w, h) * 0.5f);
    Line(x + r, y, x + w - r, y, t, c);
    Line(x + r, y + h, x + w - r, y + h, t, c);
    Line(x, y + r, x, y + h - r, t, c);
    Line(x + w, y + r, x + w, y + h - r, t, c);
    const float corners[4][3] = {  // cx, cy, angulo inicial
        {x + w - r, y + r, -1.5708f}, {x + w - r, y + h - r, 0.0f},
        {x + r, y + h - r, 1.5708f}, {x + r, y + r, 3.1416f}};
    const int kSeg = 10;
    for (auto& cn : corners)
        for (int i = 0; i < kSeg; i++) {
            float a1 = cn[2] + 1.5708f * i / kSeg;
            float a2 = cn[2] + 1.5708f * (i + 1) / kSeg;
            Line(cn[0] + std::cos(a1) * r, cn[1] + std::sin(a1) * r,
                 cn[0] + std::cos(a2) * r, cn[1] + std::sin(a2) * r, t, c);
        }
}
static void Shadow(float x, float y, float w, float h, float r) {
    RoundedRect(x, y + 6, w, h, r, kShadow);
}

// Logo desenhada: circulo com o U dentro (o icone usa a geometria oficial).
static void DrawLogo(float cx, float cy, float r, Color c) {
    Ring(cx, cy, r, std::max(2.0f, r * 0.07f), c);
    float t = r * 0.30f;
    float x1 = cx - r * 0.42f, x2 = cx + r * 0.42f;
    float yTop = cy - r * 0.52f, yBot = cy + r * 0.34f;
    Line(x1, yTop, x1, yBot, t, c);
    Line(x2, yTop, x2, yBot, t, c);
    const int kSeg = 20;
    for (int i = 0; i < kSeg; i++) {
        float a1 = 3.14159265f * i / kSeg, a2 = 3.14159265f * (i + 1) / kSeg;
        Line(cx - std::cos(a1) * r * 0.42f, yBot + std::sin(a1) * r * 0.30f,
             cx - std::cos(a2) * r * 0.42f, yBot + std::sin(a2) * r * 0.30f, t, c);
    }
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
    if ((c & 0xE0) == 0xC0 && (*p & 0xC0) == 0x80)
        return ((c & 0x1F) << 6) | (*p++ & 0x3F);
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
        PushTri(gTextVerts, cx, y, cx + gw, y, cx, y + gh, c, u0, v0, u1, v0, u0, v1);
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
    HIT_NONE = 0, HIT_CARD, HIT_BLUEPRINT, HIT_CPP, HIT_CREATE,
    HIT_SAVE, HIT_PLAY, HIT_BACK, HIT_OUTLINER, HIT_CONTENT, HIT_VIEWPORT
};
struct Hit { float x, y, w, h; int id; int param; };
static std::vector<Hit> gHits;
static void AddHit(float x, float y, float w, float h, int id, int param = 0) {
    gHits.push_back(Hit{x, y, w, h, id, param});
}
// Botao arredondado padrao (alvo de toque grande).
static void Button(float x, float y, float w, float h, const char* label,
                   Color bg, int id, float fontSize = 22) {
    Shadow(x, y, w, h, 14);
    RoundedRect(x, y, w, h, 14, bg);
    TextCenter(x + w / 2, y + (h - fontSize) / 2 - 2, fontSize, kWhite, label);
    AddHit(x, y, w, h, id);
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
    LOGI("UI C++ simples inicializada");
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
struct Template { const char* name; const char* desc; int kind; };
static const Template kTemplates[] = {
    {"Blank", "Projeto vazio", 0},
    {"Third Person", "Camera atras dele", 1},
    {"First Person", "Primeira pessoa (FPS)", 2},
    {"Top Down", "Camera de cima", 3},
};

static void DrawThumb(float x, float y, float w, float h, int kind) {
    RoundedRect(x, y, w, h, 12, Hex(0x3A5A78));
    RectGrad(x, y, w, h * 0.66f, Hex(0x33526E), Hex(0x8FA8BC));  // ceu
    float horizon = y + h * 0.66f;
    Rect(x, horizon, w, h * 0.34f, Hex(0x4C4C4C));               // chao
    for (int i = 0; i <= 6; i++) {                               // grade
        float gx = x + w * i / 6.0f;
        Line(x + w * 0.5f + (gx - x - w * 0.5f) * 0.22f, horizon,
             gx, y + h, 1.0f, Hex(0x6A6A6A));
    }
    for (int i = 1; i <= 2; i++) {
        float gy = horizon + h * 0.34f * i / 3.0f;
        Line(x, gy, x + w, gy, 1.0f, Hex(0x5E5E5E));
    }
    float cx = x + w * 0.5f;
    if (kind == 1) {          // personagem
        Circle(cx, horizon - h * 0.34f, h * 0.11f, Hex(0xE2E2E2));
        RoundedRect(cx - h * 0.10f, horizon - h * 0.25f, h * 0.20f, h * 0.28f,
                    h * 0.08f, Hex(0xBDBDBD));
    } else if (kind == 2) {   // mira
        Ring(cx, y + h * 0.40f, h * 0.15f, 2.5f, kWhite);
        Line(cx - h * 0.24f, y + h * 0.40f, cx - h * 0.06f, y + h * 0.40f, 2.5f, kWhite);
        Line(cx + h * 0.06f, y + h * 0.40f, cx + h * 0.24f, y + h * 0.40f, 2.5f, kWhite);
        Circle(cx, y + h * 0.40f, 3.0f, kWhite);
    } else if (kind == 3) {   // visto de cima
        Ring(cx, horizon + h * 0.12f, h * 0.24f, 2.5f, Hex(0xBBBBBB));
        Circle(cx, horizon + h * 0.12f, h * 0.13f, Hex(0xE2E2E2));
    } else {                  // cubo solido
        float s = h * 0.20f, cy = horizon - s * 0.55f;
        Quad(cx - s, cy - s, cx + s, cy - s, cx + s, cy + s, cx - s, cy + s,
             Hex(0xC9C9C9));                                            // frente
        Quad(cx - s, cy - s, cx - s * 0.45f, cy - s * 1.5f,
             cx + s * 1.55f, cy - s * 1.5f, cx + s, cy - s, Hex(0xE6E6E6));  // topo
        Quad(cx + s, cy - s, cx + s * 1.55f, cy - s * 1.5f,
             cx + s * 1.55f, cy + s * 0.5f, cx + s, cy + s, Hex(0x9A9A9A));  // lado
    }
    RoundedOutline(x, y, w, h, 12, 1.0f, Hex(0x000000, 0.25f));
}

static void DrawProjectBrowser() {
    Rect(0, 0, gW, kH, kBg);
    // Barra superior enxuta.
    DrawLogo(52, 44, 24, kWhite);
    Text(92, 28, 30, kText, "Unreal Engine");
    float pillW = 118;
    RoundedRect(gW - pillW - 40, 20, pillW, 48, 24, kPanel);
    RoundedOutline(gW - pillW - 40, 20, pillW, 48, 24, 1, kBorder);
    TextCenter(gW - pillW / 2 - 40, 32, 21, kDim, "Mobile");

    // Titulo.
    Text(48, 104, 42, kText, "Novo Projeto");
    Text(48, 156, 22, kDim, "Escolha um template para comecar");

    // Cards de template.
    float margin = 48, gap = 20;
    float cardW = (gW - margin * 2 - gap * 3) / 4.0f;
    float cardY = 212, cardH = 316;
    for (int i = 0; i < 4; i++) {
        float x = margin + i * (cardW + gap);
        bool on = (i == gTemplate);
        Shadow(x, cardY, cardW, cardH, 18);
        RoundedRect(x, cardY, cardW, cardH, 18, on ? kCardOn : kCard);
        DrawThumb(x + 14, cardY + 14, cardW - 28, 188, kTemplates[i].kind);
        Text(x + 20, cardY + 220, 27, kText, kTemplates[i].name);
        Text(x + 20, cardY + 260, 19, kDim, kTemplates[i].desc);
        if (on) {
            RoundedOutline(x, cardY, cardW, cardH, 18, 3, kBlue);
            Circle(x + cardW - 34, cardY + 34, 17, kBlue);
            Line(x + cardW - 42, cardY + 34, x + cardW - 36, cardY + 41, 3.5f, kWhite);
            Line(x + cardW - 36, cardY + 41, x + cardW - 25, cardY + 27, 3.5f, kWhite);
        } else {
            RoundedOutline(x, cardY, cardW, cardH, 18, 1, kBorder);
        }
        AddHit(x, cardY, cardW, cardH, HIT_CARD, i);
    }

    // Linha final: nome, Blueprint/C++ e Create.
    float rowY = 588, rowH = 68;
    Text(48, rowY - 30, 19, kDim, "Nome do projeto");
    float nameW = 360;
    RoundedRect(48, rowY, nameW, rowH, 14, kPanel);
    RoundedOutline(48, rowY, nameW, rowH, 14, 1, kBorder);
    Text(72, rowY + 20, 25, kText, kProjectName);

    float segX = 48 + nameW + 24, segW = 320;
    Text(segX, rowY - 30, 19, kDim, "Tipo");
    RoundedRect(segX, rowY, segW, rowH, 14, kPanel);
    RoundedOutline(segX, rowY, segW, rowH, 14, 1, kBorder);
    float half = segW / 2;
    RoundedRect(segX + (gBlueprint ? 5 : half + 0), rowY + 5, half - 5, rowH - 10,
                11, kBlue);
    TextCenter(segX + half / 2, rowY + 21, 23, gBlueprint ? kWhite : kDim, "Blueprint");
    TextCenter(segX + half + half / 2, rowY + 21, 23, !gBlueprint ? kWhite : kDim, "C++");
    AddHit(segX, rowY, half, rowH, HIT_BLUEPRINT);
    AddHit(segX + half, rowY, half, rowH, HIT_CPP);

    float btnX = segX + segW + 24;
    Button(btnX, rowY, gW - btnX - 48, rowH, "Create", kBlue, HIT_CREATE, 27);
}

// ----------------------------------------------------------------- Loading
static void DrawLoading() {
    Rect(0, 0, gW, kH, Hex(0x101010));
    DrawLogo(gW / 2, 262, 88, kWhite);
    TextCenter(gW / 2, 384, 42, kWhite, "UNREAL ENGINE");
    double t = (NowSeconds() - gLoadingStart) / 1.8;
    if (t > 1.0) t = 1.0;
    float bw = 460, bx = (gW - bw) / 2, by = 482;
    RoundedRect(bx, by, bw, 8, 4, Hex(0x2C2C2C));
    if (t > 0.01) RoundedRect(bx, by, bw * (float)t, 8, 4, kBlue);
    TextCenter(gW / 2, by + 26, 20, kDim,
               t < 0.55 ? "Loading..." : "Compiling shaders...");
    if (t >= 1.0) {
        gScreen = Screen::Editor;
        gStatus = "Projeto criado";
    }
}

// ------------------------------------------------------------------ Editor
struct ActorInfo { const char* name; const char* cls; const char* loc; };
static const ActorInfo kActors[] = {
    {"World", "World", "0, 0, 0"},
    {"Floor", "StaticMeshActor", "0, 0, 0"},
    {"PlayerStart", "PlayerStart", "0, 0, 100"},
    {"DirectionalLight", "DirectionalLight", "0, 0, 500"},
    {"SkyAtmosphere", "SkyAtmosphere", "0, 0, 0"},
    {"Cube", "StaticMeshActor", "0, 0, 50"},
};
static const int kActorCount = 6;

// Camera orbital simples: projecao da grade e do cubo do viewport.
struct Proj { float x, y, vx, vy, vw, vh, scale; };
static void Rotate(float wx, float wy, float wz,
                   float& x1, float& y2, float& z2) {
    float cy = std::cos(gYaw), sy = std::sin(gYaw);
    x1 = wx * cy - wz * sy;
    float z1 = wx * sy + wz * cy;
    float cp = std::cos(gPitch), sp = std::sin(gPitch);
    y2 = wy * cp - z1 * sp;
    z2 = wy * sp + z1 * cp;
}
static bool Project(const Proj& p, float wx, float wy, float wz,
                    float& sx, float& sy, float* depth = nullptr) {
    float x1, y2, z2;
    Rotate(wx, wy, wz, x1, y2, z2);
    float dist = 26.0f + z2;
    if (depth) *depth = dist;
    if (dist < 1.0f) return false;
    float f = p.scale / dist;
    sx = p.x + x1 * f;
    sy = p.y - y2 * f;
    return sx > p.vx - 100 && sx < p.vx + p.vw + 100 &&
           sy > p.vy - 100 && sy < p.vy + p.vh + 100;
}
static bool ClipToViewport(const Proj& p, float& x1, float& y1,
                           float& x2, float& y2) {
    float dx = x2 - x1, dy = y2 - y1, t0 = 0.0f, t1 = 1.0f;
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
    // Ceu em dois degradês e chao.
    RectGrad(vx, vy, vw, vh * 0.46f, Hex(0x2C4A66), Hex(0x7E9DB5));
    RectGrad(vx, vy + vh * 0.46f, vw, vh * 0.54f, Hex(0x5A5A5A), Hex(0x3A3A3A));
    Proj p{vx + vw / 2, vy + vh * 0.66f, vx, vy, vw, vh, vh * 1.75f};
    // Grade com fade pela distancia do centro.
    for (int i = -8; i <= 8; i++) {
        float fade = 1.0f - std::fabs((float)i) / 10.0f;
        Color c = Hex(0x8A8A8A, 0.25f + 0.55f * fade);
        Line3D(p, (float)i, 0, -8, (float)i, 0, 8, 1, c);
        Line3D(p, -8, 0, (float)i, 8, 0, (float)i, 1, c);
    }
    Line3D(p, 0, 0.02f, 0, 6, 0.02f, 0, 2.5f, Hex(0xD43A2F));  // eixo X
    Line3D(p, 0, 0.02f, 0, 0, 0.02f, 6, 2.5f, Hex(0x3FA33F));  // eixo Z

    // Cubo solido com faces sombreadas (ordenadas da mais longe p/ perto).
    float s = 1.3f;
    const float v[8][3] = {{-s,0,-s},{s,0,-s},{s,0,s},{-s,0,s},
                           {-s,2*s,-s},{s,2*s,-s},{s,2*s,s},{-s,2*s,s}};
    struct Face { int idx[4]; Color color; };
    bool sel = (gSelectedActor == 5);
    Face faces[5] = {
        {{4,5,6,7}, sel ? Hex(0xF2B25C) : Hex(0xE4E4E4)},  // topo
        {{0,1,5,4}, sel ? Hex(0xC97E1E) : Hex(0xA8A8A8)},
        {{1,2,6,5}, sel ? Hex(0xE09A33) : Hex(0xC4C4C4)},
        {{2,3,7,6}, sel ? Hex(0xC97E1E) : Hex(0xA8A8A8)},
        {{3,0,4,7}, sel ? Hex(0xE09A33) : Hex(0xC4C4C4)},
    };
    float depth[5];
    int order[5] = {0, 1, 2, 3, 4};
    for (int i = 0; i < 5; i++) {
        float cx = 0, cy = 0, cz = 0;
        for (int k = 0; k < 4; k++) {
            cx += v[faces[i].idx[k]][0] / 4;
            cy += v[faces[i].idx[k]][1] / 4;
            cz += v[faces[i].idx[k]][2] / 4;
        }
        float sx, sy;
        Project(p, cx, cy, cz, sx, sy, &depth[i]);
    }
    std::sort(order, order + 5,
              [&](int a, int b) { return depth[a] > depth[b]; });
    for (int o = 0; o < 5; o++) {
        Face& f = faces[order[o]];
        float px[4], py[4];
        bool ok = true;
        for (int k = 0; k < 4; k++)
            ok = Project(p, v[f.idx[k]][0], v[f.idx[k]][1], v[f.idx[k]][2],
                         px[k], py[k]) && ok;
        if (ok) Quad(px[0], py[0], px[1], py[1], px[2], py[2], px[3], py[3], f.color);
    }
    if (sel) {  // contorno laranja nas arestas
        const int e[8][2] = {{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
        for (auto& ed : e)
            Line3D(p, v[ed[0]][0], v[ed[0]][1], v[ed[0]][2],
                   v[ed[1]][0], v[ed[1]][1], v[ed[1]][2], 2.0f, kOrange);
    }

    // Gizmo de eixos pequeno no canto.
    float gx = vx + vw - 54, gy = vy + 54;
    Circle(gx, gy, 36, Hex(0x000000, 0.30f));
    auto axis = [&](float ax, float ay, float az, Color c, const char* label) {
        float x1, y2, z2;
        Rotate(ax, ay, az, x1, y2, z2);
        Line(gx, gy, gx + x1 * 26, gy - y2 * 26, 2.5f, c);
        Text(gx + x1 * 26 - 6, gy - y2 * 26 - 9, 16, c, label);
    };
    axis(1, 0, 0, Hex(0xE05A4F), "X");
    axis(0, 1, 0, Hex(0x5B9BD5), "Y");
    axis(0, 0, 1, Hex(0x5CB85C), "Z");

    // Dica discreta.
    const char* hint = "Arraste para orbitar";
    float hw = TextWidth(hint, 17) + 32;
    RoundedRect(vx + vw - hw - 18, vy + vh - 64, hw, 44, 22, Hex(0x000000, 0.35f));
    Text(vx + vw - hw - 2, vy + vh - 51, 17, Hex(0xFFFFFF, 0.85f), hint);
    AddHit(vx, vy, vw, vh, HIT_VIEWPORT);
}

static void DrawEditor() {
    Rect(0, 0, gW, kH, kBg);
    float barH = 76;
    // Barra superior unica: Voltar, projeto, Save, Play.
    Button(20, 12, 132, 52, "Voltar", kPanel, HIT_BACK, 21);
    Text(176, 14, 26, kText, kProjectName);
    Text(176, 46, 18, kDim, kTemplates[gTemplate].name);
    Button(gW - 340, 12, 140, 52, "Save", kPanel, HIT_SAVE, 21);
    float playX = gW - 184;
    Shadow(playX, 12, 164, 52, 14);
    RoundedRect(playX, 12, 164, 52, 14, kGreen);
    PushTri(gColorVerts, playX + 38, 26, playX + 38, 50, playX + 58, 38, kWhite);
    Text(playX + 70, 25, 23, kWhite, "Play");
    AddHit(playX, 12, 164, 52, HIT_PLAY);

    float rightW = 320, rightX = gW - rightW;
    DrawViewport(0, barH, rightX, kH - barH);

    // Botao Content sobre o viewport + status honesto.
    Button(20, kH - 76, 168, 56, "Content", Hex(0x222222, 0.92f), HIT_CONTENT, 21);
    if (!gStatus.empty()) {
        float sw = TextWidth(gStatus.c_str(), 18) + 40;
        float sx = 204;
        if (sx + sw > rightX - 16) sw = rightX - 16 - sx;
        RoundedRect(sx, kH - 72, sw, 48, 24, Hex(0x000000, 0.45f));
        Text(sx + 20, kH - 57, 18, Hex(0xE8C86A), gStatus.c_str());
    }

    // Painel direito unico: Outliner + Details compacto.
    Rect(rightX, barH, rightW, kH - barH, kPanel);
    Line(rightX, barH, rightX, kH, 1, kBorder);
    Text(rightX + 22, barH + 20, 23, kText, "Outliner");
    for (int i = 0; i < kActorCount; i++) {
        float y = barH + 62 + i * 52;
        bool on = (i == gSelectedActor);
        if (on) RoundedRect(rightX + 12, y, rightW - 24, 48, 12, kBlue);
        Text(rightX + 22 + (i == 0 ? 0 : 22), y + 13, 21,
             on ? kWhite : kText, kActors[i].name);
        AddHit(rightX, y, rightW, 52, HIT_OUTLINER, i);
    }
    float detY = barH + 62 + kActorCount * 52 + 26;
    Line(rightX + 22, detY, gW - 22, detY, 1, kBorder);
    Text(rightX + 22, detY + 18, 23, kText, "Details");
    const ActorInfo& a = kActors[gSelectedActor];
    Text(rightX + 22, detY + 56, 22, kWhite, a.name);
    Text(rightX + 22, detY + 88, 18, kDim, a.cls);
    Text(rightX + 22, detY + 126, 18, kDim, "Location");
    Text(rightX + 140, detY + 126, 18, kText, a.loc);
    Text(rightX + 22, detY + 156, 18, kDim, "Rotation");
    Text(rightX + 140, detY + 156, 18, kText, "0, 0, 0");
    Text(rightX + 22, detY + 186, 18, kDim, "Scale");
    Text(rightX + 140, detY + 186, 18, kText, "1, 1, 1");
}

// ------------------------------------------------------------------- toque
static bool gTouchDown = false, gOrbiting = false;
static float gLastTouchX = 0, gLastTouchY = 0;

static void OnHit(int id, int param) {
    switch (id) {
        case HIT_CARD: gTemplate = param; break;
        case HIT_BLUEPRINT: gBlueprint = true; break;
        case HIT_CPP: gBlueprint = false; break;
        case HIT_CREATE:
            gScreen = Screen::Loading;
            gLoadingStart = NowSeconds();
            break;
        case HIT_SAVE: gStatus = "Save ainda nao grava (runtime nao ligado)"; break;
        case HIT_PLAY: gStatus = "Play ainda nao roda (runtime nao ligado)"; break;
        case HIT_CONTENT: gStatus = "Content ainda nao le o disco"; break;
        case HIT_BACK: gScreen = Screen::ProjectBrowser; break;
        case HIT_OUTLINER: gSelectedActor = param; break;
        default: break;
    }
}

static void HandleTouch(int action, float px, float py) {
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
            gPitch = std::max(0.12f, std::min(1.35f, gPitch));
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
    return env->NewStringUTF("0.3.0 (UI C++ simples adaptada do editor desktop)");
}

}  // extern "C"
