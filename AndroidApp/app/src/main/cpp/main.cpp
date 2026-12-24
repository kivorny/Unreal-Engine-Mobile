// Unreal Engine Mobile - main da interface, refeito do zero.
//
// UI toda em C++ (OpenGL ES 2.0), igual a Sharp Engine; o Java e so a
// casca (superficie OpenGL, toque e botao voltar). Fluxo simples
// adaptado do editor desktop da Epic:
//   Project Browser -> Loading -> Editor
//
// A logo e a OFICIAL exata: os paths do SVG de branding da Epic estao
// embutidos em logo_oficial.h e sao preenchidos aqui via stencil
// even-odd. Nenhuma aproximacao desenhada da marca existe neste arquivo.
//
// Os modulos do motor (Engine/Source) ainda serao ligados por baixo
// desta interface; Play/Save/Content mostram status honesto.

#include <jni.h>
#include <android/log.h>
#include <GLES2/gl2.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "font.h"
#include "logo_oficial.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "UnrealEngineMobile", __VA_ARGS__)

// ================================================================ estado
enum class Screen { ProjectBrowser, Loading, Editor };

static Screen g_screen = Screen::ProjectBrowser;
static int g_width = 1280, g_height = 720;
static float g_scale = 1.0f;     // altura real / 720
static float g_viewW = 1280.0f;  // largura em unidades de desenho

static int g_template = 0;       // 0 Blank 1 Third 2 First 3 Top Down
static bool g_blueprint = true;
static const char* kProjectName = "MeuProjeto";
static double g_loadingStart = 0.0;
static int g_selectedActor = 5;  // Cube
static float g_camYaw = 0.65f, g_camPitch = 0.48f;
static bool g_draggingViewport = false;
static float g_lastTouchX = 0, g_lastTouchY = 0;
static std::string g_status;

static const char* kTemplates[4] = {"Blank", "Third Person", "First Person", "Top Down"};
static const char* kTemplateDesc[4] = {"Projeto vazio", "Camera atras dele",
                                       "Primeira pessoa (FPS)", "Camera de cima"};
static const char* kActors[6] = {"World", "Floor", "PlayerStart",
                                 "DirectionalLight", "SkyAtmosphere", "Cube"};
static const char* kActorClass[6] = {"World", "StaticMeshActor", "PlayerStart",
                                     "DirectionalLight", "SkyAtmosphere",
                                     "StaticMeshActor"};

static double NowSeconds() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

// ================================================================ desenho
struct Vertex { float x, y, r, g, b, a, u, v, tex; };
static std::vector<Vertex> g_batch;
static GLuint g_program = 0, g_fontTex = 0;
static GLint g_locPos = -1, g_locColor = -1, g_locUv = -1;
static GLint g_locViewport = -1, g_locSampler = -1;
static std::vector<LogoSubpath> g_logo;  // logo oficial ja achatada

struct Color { float r, g, b, a; };
static Color Hex(int rgb, float a = 1.0f) {
    return {((rgb >> 16) & 255) / 255.0f, ((rgb >> 8) & 255) / 255.0f,
            (rgb & 255) / 255.0f, a};
}
static const Color kBg      = Hex(0x161616);
static const Color kPanel   = Hex(0x232323);
static const Color kPanel2  = Hex(0x2C2C2C);
static const Color kBorder  = Hex(0x383838);
static const Color kText    = Hex(0xF0F0F0);
static const Color kDim     = Hex(0xA8A8A8);
static const Color kBlue    = Hex(0x0070E0);  // azul Epic
static const Color kBlueSel = Hex(0x0B3D66);
static const Color kGreen   = Hex(0x2FA84F);
static const Color kOrange  = Hex(0xE8871E);

static void Tri(float x1, float y1, float x2, float y2, float x3, float y3, Color c) {
    g_batch.push_back({x1, y1, c.r, c.g, c.b, c.a, 0, 0, 0});
    g_batch.push_back({x2, y2, c.r, c.g, c.b, c.a, 0, 0, 0});
    g_batch.push_back({x3, y3, c.r, c.g, c.b, c.a, 0, 0, 0});
}
static void Quad(float x1, float y1, float x2, float y2,
                 float x3, float y3, float x4, float y4, Color c) {
    Tri(x1, y1, x2, y2, x3, y3, c);
    Tri(x1, y1, x3, y3, x4, y4, c);
}
static void Rect(float x, float y, float w, float h, Color c) {
    Quad(x, y, x + w, y, x + w, y + h, x, y + h, c);
}
static void RectGrad(float x, float y, float w, float h, Color top, Color bottom) {
    auto v = [&](float px, float py, Color c) {
        g_batch.push_back({px, py, c.r, c.g, c.b, c.a, 0, 0, 0});
    };
    v(x, y, top); v(x + w, y, top); v(x + w, y + h, bottom);
    v(x, y, top); v(x + w, y + h, bottom); v(x, y + h, bottom);
}
static void RoundedRect(float x, float y, float w, float h, float r, Color c) {
    r = std::min(r, std::min(w, h) * 0.5f);
    Rect(x + r, y, w - 2 * r, h, c);
    Rect(x, y + r, r, h - 2 * r, c);
    Rect(x + w - r, y + r, r, h - 2 * r, c);
    const float corners[4][3] = {{x + r, y + r, 3.14159f},
                                 {x + w - r, y + r, 4.71239f},
                                 {x + w - r, y + h - r, 0.0f},
                                 {x + r, y + h - r, 1.57080f}};
    for (auto& cn : corners) {
        for (int i = 0; i < 8; i++) {
            float a1 = cn[2] + i * 1.57080f / 8;
            float a2 = cn[2] + (i + 1) * 1.57080f / 8;
            Tri(cn[0], cn[1],
                cn[0] + std::cos(a1) * r, cn[1] + std::sin(a1) * r,
                cn[0] + std::cos(a2) * r, cn[1] + std::sin(a2) * r, c);
        }
    }
}
static void Shadow(float x, float y, float w, float h, float r) {
    RoundedRect(x, y + 5, w, h, r, Hex(0x000000, 0.35f));
}
static void Line(float x1, float y1, float x2, float y2, Color c, float t = 1.5f) {
    float dx = x2 - x1, dy = y2 - y1;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.01f) return;
    float nx = -dy / len * t * 0.5f, ny = dx / len * t * 0.5f;
    Quad(x1 + nx, y1 + ny, x2 + nx, y2 + ny, x2 - nx, y2 - ny, x1 - nx, y1 - ny, c);
}
static void Circle(float cx, float cy, float r, Color c, bool filled = true) {
    const int seg = 40;
    for (int i = 0; i < seg; i++) {
        float a1 = i * 6.28319f / seg, a2 = (i + 1) * 6.28319f / seg;
        float x1 = cx + std::cos(a1) * r, y1 = cy + std::sin(a1) * r;
        float x2 = cx + std::cos(a2) * r, y2 = cy + std::sin(a2) * r;
        if (filled) Tri(cx, cy, x1, y1, x2, y2, c);
        else Line(x1, y1, x2, y2, c, 2.5f);
    }
}

// ---------------------------------------------------------------- texto
static float TextWidth(const std::string& s, float size) {
    float w = 0;
    for (unsigned char ch : s) w += kFontAdv[FontGlyphIndex(ch)] * size / kFontCellH;
    return w;
}
static void Text(float x, float y, const std::string& s, float size, Color c) {
    const int cols = 16;
    const float atlasW = cols * kFontCellW, atlasH = 12 * kFontCellH;
    float scale = size / kFontCellH, cx = x;
    for (unsigned char ch : s) {
        int idx = FontGlyphIndex(ch);
        float gx = (idx % cols) * kFontCellW, gy = (idx / cols) * kFontCellH;
        float w = kFontCellW * scale, h = kFontCellH * scale;
        float u1 = gx / atlasW, v1 = gy / atlasH;
        float u2 = (gx + kFontCellW) / atlasW, v2 = (gy + kFontCellH) / atlasH;
        auto v = [&](float px, float py, float u, float vv) {
            g_batch.push_back({px, py, c.r, c.g, c.b, c.a, u, vv, 1});
        };
        v(cx, y, u1, v1); v(cx + w, y, u2, v1); v(cx + w, y + h, u2, v2);
        v(cx, y, u1, v1); v(cx + w, y + h, u2, v2); v(cx, y + h, u1, v2);
        cx += kFontAdv[idx] * scale;
    }
}
static void TextCenter(float cx, float y, const std::string& s, float size, Color c) {
    Text(cx - TextWidth(s, size) / 2, y, s, size, c);
}

// ---------------------------------------------------------------- GL base
static void DrawVertices(const std::vector<Vertex>& verts) {
    if (verts.empty()) return;
    glUseProgram(g_program);
    glUniform2f(g_locViewport, g_viewW, 720.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_fontTex);
    glUniform1i(g_locSampler, 0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnableVertexAttribArray((GLuint)g_locPos);
    glEnableVertexAttribArray((GLuint)g_locColor);
    glEnableVertexAttribArray((GLuint)g_locUv);
    const GLsizei stride = sizeof(Vertex);
    glVertexAttribPointer((GLuint)g_locPos, 2, GL_FLOAT, GL_FALSE, stride, &verts[0].x);
    glVertexAttribPointer((GLuint)g_locColor, 4, GL_FLOAT, GL_FALSE, stride, &verts[0].r);
    glVertexAttribPointer((GLuint)g_locUv, 3, GL_FLOAT, GL_FALSE, stride, &verts[0].u);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts.size());
    glDisableVertexAttribArray((GLuint)g_locPos);
    glDisableVertexAttribArray((GLuint)g_locColor);
    glDisableVertexAttribArray((GLuint)g_locUv);
}
static void FlushBatch() {
    DrawVertices(g_batch);
    g_batch.clear();
}

// ------------------------------------------------- logo oficial exata
// Preenche os paths oficiais (logo_oficial.h) com even-odd via stencil:
// 1) leque de triangulos de cada subpath invertendo o stencil, sem cor;
// 2) quad de cobertura pintando onde stencil != 0. Furos (anel do
// circulo, contadores das letras) ficam transparentes pela paridade.
// Proporcao sempre a do viewBox original: largura = altura * W/H.
static float LogoWidth(float height) { return height * kLogoViewBoxW / kLogoViewBoxH; }

static void DrawLogoOficial(float x, float y, float height, Color c) {
    if (g_logo.empty()) g_logo = ParseLogoOficial();
    FlushBatch();
    float scale = height / kLogoViewBoxH;
    float width = LogoWidth(height);

    std::vector<Vertex> fan;
    for (const auto& sp : g_logo) {
        if (sp.size() < 3) continue;
        float x0 = x + sp[0].x * scale, y0 = y + sp[0].y * scale;
        for (size_t i = 1; i + 1 < sp.size(); i++) {
            float x1 = x + sp[i].x * scale, y1 = y + sp[i].y * scale;
            float x2 = x + sp[i + 1].x * scale, y2 = y + sp[i + 1].y * scale;
            fan.push_back({x0, y0, 1, 1, 1, 1, 0, 0, 0});
            fan.push_back({x1, y1, 1, 1, 1, 1, 0, 0, 0});
            fan.push_back({x2, y2, 1, 1, 1, 1, 0, 0, 0});
        }
    }

    glClearStencil(0);
    glStencilMask(0xFF);
    glClear(GL_STENCIL_BUFFER_BIT);
    glEnable(GL_STENCIL_TEST);
    glStencilFunc(GL_ALWAYS, 0, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_INVERT);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    DrawVertices(fan);

    glStencilFunc(GL_NOTEQUAL, 0, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    std::vector<Vertex> cover;
    auto v = [&](float px, float py) {
        cover.push_back({px, py, c.r, c.g, c.b, c.a, 0, 0, 0});
    };
    v(x, y); v(x + width, y); v(x + width, y + height);
    v(x, y); v(x + width, y + height); v(x, y + height);
    DrawVertices(cover);

    glDisable(GL_STENCIL_TEST);
    glStencilMask(0xFF);
}

// ================================================================ toque
struct Hit { float x, y, w, h; int id; int arg; };
static std::vector<Hit> g_hits;
static void AddHit(float x, float y, float w, float h, int id, int arg = 0) {
    g_hits.push_back({x, y, w, h, id, arg});
}
enum {
    HIT_TEMPLATE = 1, HIT_BLUEPRINT, HIT_CPP, HIT_CREATE,
    HIT_ACTOR, HIT_PLAY, HIT_SAVE, HIT_BACK, HIT_VIEWPORT, HIT_CONTENT
};
static void OnTap(int id, int arg) {
    switch (id) {
        case HIT_TEMPLATE: g_template = arg; break;
        case HIT_BLUEPRINT: g_blueprint = true; break;
        case HIT_CPP: g_blueprint = false; break;
        case HIT_CREATE:
            g_screen = Screen::Loading;
            g_loadingStart = NowSeconds();
            g_status = "Projeto criado (interface adaptada; runtime ainda nao ligado)";
            break;
        case HIT_ACTOR: g_selectedActor = arg; break;
        case HIT_PLAY: g_status = "Play: runtime ainda nao ligado aos modulos"; break;
        case HIT_SAVE: g_status = "Save: disco ainda nao ligado"; break;
        case HIT_CONTENT: g_status = "Content: assets ainda nao ligados"; break;
        case HIT_BACK: g_screen = Screen::ProjectBrowser; break;
    }
}
static void Button(float x, float y, float w, float h, const std::string& label,
                   Color bg, int id, float fontSize = 21) {
    Shadow(x, y, w, h, 12);
    RoundedRect(x, y, w, h, 12, bg);
    TextCenter(x + w / 2, y + (h - fontSize) / 2 - 2, label, fontSize, kText);
    AddHit(x, y, w, h, id);
}

// ================================================================ telas
// Recorta segmento ao retangulo do viewport (Liang-Barsky).
static bool ClipSegment(float& x1, float& y1, float& x2, float& y2,
                        float vx, float vy, float vw, float vh) {
    float dx = x2 - x1, dy = y2 - y1, t0 = 0, t1 = 1;
    auto clip = [&](float p, float q) {
        if (std::fabs(p) < 0.0001f) return q >= 0;
        float r = q / p;
        if (p < 0) { if (r > t1) return false; if (r > t0) t0 = r; }
        else { if (r < t0) return false; if (r < t1) t1 = r; }
        return true;
    };
    if (!clip(-dx, x1 - vx) || !clip(dx, vx + vw - x1) ||
        !clip(-dy, y1 - vy) || !clip(dy, vy + vh - y1))
        return false;
    float nx1 = x1 + dx * t0, ny1 = y1 + dy * t0;
    x2 = x1 + dx * t1; y2 = y1 + dy * t1;
    x1 = nx1; y1 = ny1;
    return true;
}
static void DrawTemplateThumb(int index, float x, float y, float w, float h) {
    RectGrad(x, y, w, h * 0.62f, Hex(0x41617F), Hex(0x7FA3BC));
    Rect(x, y + h * 0.62f, w, h * 0.38f, Hex(0x3A3A3A));
    float horizon = y + h * 0.62f, cx = x + w / 2;
    for (int i = -4; i <= 4; i++) {
        float x1 = cx + i * w * 0.045f, y1 = horizon;
        float x2 = cx + i * w * 0.16f, y2 = y + h;
        if (ClipSegment(x1, y1, x2, y2, x, y, w, h))
            Line(x1, y1, x2, y2, Hex(0x5A5A5A), 1.2f);
    }
    for (int i = 1; i <= 3; i++) {
        float gy = horizon + (h * 0.38f) * i / 3.0f;
        Line(x, gy, x + w, gy, Hex(0x5A5A5A), 1.2f);
    }
    float cy = y + h * 0.46f;
    if (index == 0) {  // Blank: cubo solido
        float s = h * 0.30f;
        Quad(cx - s, cy - s * 0.4f, cx, cy - s * 0.85f, cx + s, cy - s * 0.4f,
             cx, cy + s * 0.05f, Hex(0xE8E8E8));
        Quad(cx - s, cy - s * 0.4f, cx, cy + s * 0.05f, cx, cy + s * 1.05f,
             cx - s, cy + s * 0.6f, Hex(0xB8B8B8));
        Quad(cx, cy + s * 0.05f, cx + s, cy - s * 0.4f, cx + s, cy + s * 0.6f,
             cx, cy + s * 1.05f, Hex(0x8F8F8F));
    } else if (index == 1) {  // Third Person: personagem
        Circle(cx, cy - h * 0.20f, h * 0.13f, Hex(0xE8E8E8));
        RoundedRect(cx - h * 0.13f, cy - h * 0.05f, h * 0.26f, h * 0.42f,
                    h * 0.12f, Hex(0xC8C8C8));
    } else if (index == 2) {  // First Person: mira
        Circle(cx, cy, h * 0.20f, kText, false);
        Line(cx - h * 0.30f, cy, cx + h * 0.30f, cy, kText, 2.5f);
        Line(cx, cy - h * 0.30f, cx, cy + h * 0.30f, kText, 2.5f);
        Circle(cx, cy, 3, kText);
    } else {  // Top Down: vista de cima
        Circle(cx, y + h * 0.62f, h * 0.26f, kText, false);
        Circle(cx, y + h * 0.62f, h * 0.11f, Hex(0xE8E8E8));
    }
}

static void DrawProjectBrowser() {
    float W = g_viewW;
    Rect(0, 0, W, 720, kBg);

    // barra superior com a logo oficial exata
    float logoH = 54;
    DrawLogoOficial(24, 8, logoH, kText);
    Text(24 + LogoWidth(logoH) + 16, 20, "Unreal Engine", 28, kText);
    float pillW = 104;
    RoundedRect(W - pillW - 24, 14, pillW, 42, 21, kPanel2);
    TextCenter(W - pillW / 2 - 24, 23, "Mobile", 20, kDim);

    Text(48, 92, "Novo Projeto", 42, kText);
    Text(48, 142, "Escolha um template para comecar", 21, kDim);

    float margin = 48, gap = 20;
    float cardW = (W - 2 * margin - 3 * gap) / 4;
    float cardY = 190, cardH = 300;
    for (int i = 0; i < 4; i++) {
        float x = margin + i * (cardW + gap);
        bool sel = (i == g_template);
        Shadow(x, cardY, cardW, cardH, 16);
        RoundedRect(x, cardY, cardW, cardH, 16, sel ? kBlue : kBorder);
        RoundedRect(x + 3, cardY + 3, cardW - 6, cardH - 6, 14,
                    sel ? kBlueSel : kPanel);
        DrawTemplateThumb(i, x + 14, cardY + 14, cardW - 28, 176);
        if (sel) {
            Circle(x + cardW - 34, cardY + 34, 15, kBlue);
            Line(x + cardW - 41, cardY + 34, x + cardW - 36, cardY + 40, kText, 3);
            Line(x + cardW - 36, cardY + 40, x + cardW - 27, cardY + 28, kText, 3);
        }
        Text(x + 18, cardY + 206, kTemplates[i], 25, kText);
        Text(x + 18, cardY + 242, kTemplateDesc[i], 18, kDim);
        AddHit(x, cardY, cardW, cardH, HIT_TEMPLATE, i);
    }

    // linha final: nome, tipo e Create
    float rowY = 548, rowH = 64;
    Text(margin, rowY - 30, "Nome do projeto", 18, kDim);
    RoundedRect(margin, rowY, 340, rowH, 12, kPanel2);
    Text(margin + 18, rowY + 18, kProjectName, 23, kText);

    float typeX = margin + 364;
    Text(typeX, rowY - 30, "Tipo", 18, kDim);
    RoundedRect(typeX, rowY, 320, rowH, 12, kPanel2);
    if (g_blueprint) RoundedRect(typeX + 4, rowY + 4, 152, rowH - 8, 10, kBlue);
    else RoundedRect(typeX + 164, rowY + 4, 152, rowH - 8, 10, kBlue);
    TextCenter(typeX + 80, rowY + 19, "Blueprint", 21, kText);
    TextCenter(typeX + 240, rowY + 19, "C++", 21, g_blueprint ? kDim : kText);
    AddHit(typeX, rowY, 160, rowH, HIT_BLUEPRINT);
    AddHit(typeX + 160, rowY, 160, rowH, HIT_CPP);

    float createX = typeX + 344;
    Button(createX, rowY, W - margin - createX, rowH, "Create", kBlue,
           HIT_CREATE, 26);
}

static void DrawLoading() {
    float W = g_viewW;
    Rect(0, 0, W, 720, Hex(0x0A0A0A));
    float logoH = 400;
    DrawLogoOficial((W - LogoWidth(logoH)) / 2, 70, logoH, kText);
    double t = NowSeconds() - g_loadingStart;
    float p = std::min(1.0f, (float)(t / 1.8));
    float barW = 520, barX = (W - barW) / 2, barY = 540;
    RoundedRect(barX, barY, barW, 10, 5, kPanel2);
    if (p > 0.02f) RoundedRect(barX, barY, barW * p, 10, 5, kBlue);
    TextCenter(W / 2, barY + 26, p < 0.55f ? "Loading..." : "Compiling shaders...",
               20, kDim);
    if (p >= 1.0f) g_screen = Screen::Editor;
}

// ------------------------------------------------------- viewport 3D
struct Vec3 { float x, y, z; };
static Vec3 CameraPos() {
    float r = 1050;
    return {std::sin(g_camYaw) * std::cos(g_camPitch) * r,
            std::sin(g_camPitch) * r,
            std::cos(g_camYaw) * std::cos(g_camPitch) * r};
}
// Retorna profundidade (z da camera); false se atras da camera.
static bool Project(Vec3 p, float vx, float vy, float vw, float vh,
                    float& sx, float& sy, float& depth) {
    Vec3 cam = CameraPos();
    Vec3 fwd = {-cam.x, -cam.y, -cam.z};
    float fl = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y + fwd.z * fwd.z);
    fwd = {fwd.x / fl, fwd.y / fl, fwd.z / fl};
    // direita = fwd x cimaDoMundo; cima = (-fwd) x direita
    Vec3 right = {-fwd.z, 0, fwd.x};
    float rl = std::sqrt(right.x * right.x + right.z * right.z);
    right = rl < 0.001f ? Vec3{1, 0, 0} : Vec3{right.x / rl, 0, right.z / rl};
    Vec3 up = {-(fwd.y * right.z - fwd.z * right.y),
               -(fwd.z * right.x - fwd.x * right.z),
               -(fwd.x * right.y - fwd.y * right.x)};
    Vec3 d = {p.x - cam.x, p.y - cam.y, p.z - cam.z};
    depth = d.x * fwd.x + d.y * fwd.y + d.z * fwd.z;
    if (depth < 10) return false;
    float x = d.x * right.x + d.y * right.y + d.z * right.z;
    float y = d.x * up.x + d.y * up.y + d.z * up.z;
    float f = vh * 0.95f;
    sx = vx + vw / 2 + x / depth * f;
    sy = vy + vh / 2 - y / depth * f;
    return true;
}
static void Line3D(Vec3 a, Vec3 b, float vx, float vy, float vw, float vh,
                   Color c, float t = 1.5f) {
    float x1, y1, x2, y2, d;
    if (!Project(a, vx, vy, vw, vh, x1, y1, d) ||
        !Project(b, vx, vy, vw, vh, x2, y2, d))
        return;
    if (ClipSegment(x1, y1, x2, y2, vx, vy, vw, vh)) Line(x1, y1, x2, y2, c, t);
}

static void DrawViewport(float vx, float vy, float vw, float vh) {
    RectGrad(vx, vy, vw, vh * 0.55f, Hex(0x2E4A63), Hex(0x7FA3BC));
    RectGrad(vx, vy + vh * 0.55f, vw, vh * 0.45f, Hex(0x5A6670), Hex(0x2E2E2E));
    AddHit(vx, vy, vw, vh, HIT_VIEWPORT);

    for (int i = -8; i <= 8; i++) {
        float fade = 1.0f - std::abs(i) / 11.0f;
        Color cx = i == 0 ? Hex(0xC0392B) : Hex(0x8A8A8A, 0.55f * fade);
        Color cz = i == 0 ? Hex(0x27AE60) : Hex(0x8A8A8A, 0.55f * fade);
        Line3D({i * 100.0f, 0, -800}, {i * 100.0f, 0, 800}, vx, vy, vw, vh, cx);
        Line3D({-800, 0, i * 100.0f}, {800, 0, i * 100.0f}, vx, vy, vw, vh, cz);
    }

    // cubo solido com faces sombreadas (pintor: longe -> perto)
    float s = 110;
    Vec3 c[8] = {{-s,0,-s},{s,0,-s},{s,0,s},{-s,0,s},
                 {-s,2*s,-s},{s,2*s,-s},{s,2*s,s},{-s,2*s,s}};
    struct Face { int idx[4]; Vec3 normal; };
    Face faces[6] = {{{4,5,6,7},{0,1,0}}, {{0,1,5,4},{0,0,-1}},
                     {{1,2,6,5},{1,0,0}}, {{2,3,7,6},{0,0,1}},
                     {{3,0,4,7},{-1,0,0}}, {{3,2,1,0},{0,-1,0}}};
    bool sel = (g_selectedActor == 5);
    struct DrawFace { float depth; float px[4], py[4]; Color color; };
    std::vector<DrawFace> drawFaces;
    Vec3 light = {-0.45f, 0.85f, 0.35f};
    float ll = std::sqrt(light.x*light.x + light.y*light.y + light.z*light.z);
    light = {light.x/ll, light.y/ll, light.z/ll};
    Vec3 cam = CameraPos();
    for (auto& face : faces) {
        // descarta face traseira: normal apontando para longe da camera
        Vec3 center{0, 0, 0};
        for (int i = 0; i < 4; i++) {
            center.x += c[face.idx[i]].x / 4;
            center.y += c[face.idx[i]].y / 4;
            center.z += c[face.idx[i]].z / 4;
        }
        float facing = face.normal.x * (cam.x - center.x) +
                       face.normal.y * (cam.y - center.y) +
                       face.normal.z * (cam.z - center.z);
        if (facing <= 0) continue;
        DrawFace df;
        df.depth = 0;
        bool ok = true;
        for (int i = 0; i < 4; i++) {
            float d;
            if (!Project(c[face.idx[i]], vx, vy, vw, vh, df.px[i], df.py[i], d))
                ok = false;
            df.depth += d;
        }
        if (!ok) continue;
        float diff = std::max(0.0f, face.normal.x * light.x +
                                     face.normal.y * light.y +
                                     face.normal.z * light.z);
        float shade = 0.38f + 0.62f * diff;
        Color base = sel ? kOrange : Hex(0xB9C4CE);
        df.color = {base.r * shade, base.g * shade, base.b * shade, 1};
        drawFaces.push_back(df);
    }
    std::sort(drawFaces.begin(), drawFaces.end(),
              [](const DrawFace& a, const DrawFace& b) { return a.depth > b.depth; });
    for (auto& df : drawFaces)
        Quad(df.px[0], df.py[0], df.px[1], df.py[1], df.px[2], df.py[2],
             df.px[3], df.py[3], df.color);
    if (sel) {
        for (auto& df : drawFaces)
            for (int i = 0; i < 4; i++)
                Line(df.px[i], df.py[i], df.px[(i + 1) % 4], df.py[(i + 1) % 4],
                     Hex(0xFFB84D), 2.5f);
    }

    // gizmo de eixos
    float gx = vx + vw - 58, gy = vy + 58;
    Circle(gx, gy, 42, Hex(0x101418, 0.82f));
    Line(gx, gy, gx + 28, gy + 8, Hex(0xE74C3C), 3);
    Text(gx + 30, gy + 2, "X", 16, Hex(0xE74C3C));
    Line(gx, gy, gx, gy - 30, Hex(0x27AE60), 3);
    Text(gx - 5, gy - 50, "Y", 16, Hex(0x27AE60));
    Line(gx, gy, gx - 24, gy + 16, Hex(0x3498DB), 3);
    Text(gx - 40, gy + 14, "Z", 16, Hex(0x3498DB));
    Text(vx + 18, vy + 14, "Perspective", 19, kText);
}

static void DrawEditor() {
    float W = g_viewW;
    Rect(0, 0, W, 720, kBg);

    // barra superior unica
    Rect(0, 0, W, 70, Hex(0x101010));
    Button(16, 11, 118, 48, "Voltar", kPanel2, HIT_BACK);
    Text(152, 12, kProjectName, 25, kText);
    Text(152, 42, kTemplates[g_template], 17, kDim);
    float logoH = 56;
    DrawLogoOficial(W - 356 - LogoWidth(logoH), 7, logoH, kText);
    Button(W - 332, 11, 118, 48, "Save", kPanel2, HIT_SAVE);
    float playX = W - 198;
    Shadow(playX, 11, 182, 48, 12);
    RoundedRect(playX, 11, 182, 48, 12, kGreen);
    Tri(playX + 52, 23, playX + 52, 47, playX + 74, 35, kText);
    Text(playX + 86, 22, "Play", 23, kText);
    AddHit(playX, 11, 182, 48, HIT_PLAY);

    float panelW = 320;
    float viewW = W - panelW, viewY = 70, viewH = 720 - viewY;
    DrawViewport(0, viewY, viewW, viewH);

    // Content + status + dica sobre o viewport
    Button(18, 720 - 70, 168, 52, "Content", Hex(0x1C1C1C, 0.92f), HIT_CONTENT);
    if (!g_status.empty()) {
        float sw = TextWidth(g_status, 17) + 36;
        RoundedRect(202, 720 - 64, sw, 40, 20, Hex(0x101010, 0.85f));
        Text(220, 720 - 53, g_status, 17, Hex(0xF1C40F));
    }
    const char* hint = "Arraste para orbitar";
    float hw = TextWidth(hint, 17) + 36;
    RoundedRect(viewW - hw - 18, 720 - 64, hw, 40, 20, Hex(0x101010, 0.75f));
    Text(viewW - hw, 720 - 53, hint, 17, kDim);

    // painel direito: Outliner + Details
    float px = W - panelW;
    Rect(px, viewY, panelW, viewH, kPanel);
    Text(px + 20, viewY + 18, "Outliner", 23, kText);
    for (int i = 0; i < 6; i++) {
        float y = viewY + 58 + i * 52;
        if (i == g_selectedActor) RoundedRect(px + 10, y, panelW - 20, 46, 10, kBlue);
        Text(px + 24 + (i > 0 ? 20 : 0), y + 11, kActors[i], 20, kText);
        AddHit(px, y, panelW, 46, HIT_ACTOR, i);
    }
    float dy = viewY + 58 + 6 * 52 + 18;
    Rect(px + 20, dy, panelW - 40, 1.5f, kBorder);
    Text(px + 20, dy + 16, "Details", 23, kText);
    Text(px + 20, dy + 52, kActors[g_selectedActor], 21, kText);
    Text(px + 150, dy + 56, kActorClass[g_selectedActor], 16, kDim);
    const char* rows[3][2] = {{"Location", "0, 0, 50"},
                              {"Rotation", "0, 0, 0"},
                              {"Scale", "1, 1, 1"}};
    for (int i = 0; i < 3; i++) {
        Text(px + 20, dy + 92 + i * 34, rows[i][0], 18, kDim);
        Text(px + 150, dy + 92 + i * 34, rows[i][1], 18, kText);
    }
}

// ================================================================ GL
static GLuint CompileShader(GLenum type, const char* src) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    return sh;
}
static void InitGL() {
    const char* vs =
        "attribute vec2 aPos; attribute vec4 aColor; attribute vec3 aUvTex;\n"
        "uniform vec2 uViewport;\n"
        "varying vec4 vColor; varying vec3 vUvTex;\n"
        "void main(){ vec2 ndc = vec2(aPos.x/uViewport.x*2.0-1.0,"
        " 1.0-aPos.y/uViewport.y*2.0);\n"
        "gl_Position = vec4(ndc,0.0,1.0); vColor=aColor; vUvTex=aUvTex; }\n";
    const char* fs =
        "precision mediump float;\n"
        "varying vec4 vColor; varying vec3 vUvTex;\n"
        "uniform sampler2D uSampler;\n"
        "void main(){ float a = vColor.a;\n"
        "if(vUvTex.z > 0.5) a *= texture2D(uSampler, vUvTex.xy).a;\n"
        "gl_FragColor = vec4(vColor.rgb, a); }\n";
    g_program = glCreateProgram();
    glAttachShader(g_program, CompileShader(GL_VERTEX_SHADER, vs));
    glAttachShader(g_program, CompileShader(GL_FRAGMENT_SHADER, fs));
    glLinkProgram(g_program);
    g_locPos = glGetAttribLocation(g_program, "aPos");
    g_locColor = glGetAttribLocation(g_program, "aColor");
    g_locUv = glGetAttribLocation(g_program, "aUvTex");
    g_locViewport = glGetUniformLocation(g_program, "uViewport");
    g_locSampler = glGetUniformLocation(g_program, "uSampler");

    // atlas da fonte bitmap embutida (16 colunas)
    const int cols = 16, rows = 12;
    std::vector<unsigned char> atlas(cols * kFontCellW * rows * kFontCellH, 0);
    const unsigned char* font = FontData();
    for (int i = 0; i < kFontGlyphCount; i++) {
        int gx = (i % cols) * kFontCellW, gy = (i / cols) * kFontCellH;
        for (int y = 0; y < kFontCellH; y++)
            memcpy(&atlas[(gy + y) * cols * kFontCellW + gx],
                   &font[(i * kFontCellH + y) * kFontCellW], kFontCellW);
    }
    glGenTextures(1, &g_fontTex);
    glBindTexture(GL_TEXTURE_2D, g_fontTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, cols * kFontCellW, rows * kFontCellH,
                 0, GL_ALPHA, GL_UNSIGNED_BYTE, atlas.data());

    g_logo = ParseLogoOficial();
    LOGI("UI C++ 0.4.0 pronta; logo oficial com %zu subpaths", g_logo.size());
}

static void DrawFrame() {
    glViewport(0, 0, g_width, g_height);
    glClearColor(0.05f, 0.05f, 0.05f, 1.0f);
    glClearStencil(0);
    glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    g_batch.clear();
    g_hits.clear();
    if (g_screen == Screen::ProjectBrowser) DrawProjectBrowser();
    else if (g_screen == Screen::Loading) DrawLoading();
    else DrawEditor();
    FlushBatch();
}

// ================================================================ JNI
extern "C" {
JNIEXPORT void JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeInit(JNIEnv*, jobject) {
    InitGL();
}
JNIEXPORT void JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeResize(JNIEnv*, jobject,
                                                              jint w, jint h) {
    g_width = w;
    g_height = h;
    g_scale = h / 720.0f;
    g_viewW = w / g_scale;
}
JNIEXPORT void JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeDraw(JNIEnv*, jobject) {
    DrawFrame();
}
JNIEXPORT void JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeTouch(JNIEnv*, jobject,
                                                             jint action,
                                                             jfloat px, jfloat py) {
    float x = px / g_scale, y = py / g_scale;
    if (action == 0) {  // down
        g_lastTouchX = x;
        g_lastTouchY = y;
        g_draggingViewport = false;
        for (int i = (int)g_hits.size() - 1; i >= 0; i--) {
            const Hit& hit = g_hits[i];
            if (x >= hit.x && x <= hit.x + hit.w && y >= hit.y &&
                y <= hit.y + hit.h) {
                if (hit.id == HIT_VIEWPORT) g_draggingViewport = true;
                else OnTap(hit.id, hit.arg);
                break;
            }
        }
    } else if (action == 2 && g_draggingViewport) {  // move: orbitar
        g_camYaw -= (x - g_lastTouchX) * 0.008f;
        g_camPitch += (y - g_lastTouchY) * 0.006f;
        g_camPitch = std::min(1.35f, std::max(0.08f, g_camPitch));
        g_lastTouchX = x;
        g_lastTouchY = y;
    } else if (action == 1 || action == 3) {  // up / cancel
        g_draggingViewport = false;
    }
}
JNIEXPORT jboolean JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeBack(JNIEnv*, jobject) {
    if (g_screen == Screen::Editor) {
        g_screen = Screen::ProjectBrowser;
        return JNI_TRUE;
    }
    return JNI_FALSE;
}
JNIEXPORT jstring JNICALL
Java_com_kivorny_unrealenginemobile_MainActivity_nativeVersion(JNIEnv* env, jobject) {
    return env->NewStringUTF("0.4.0 (main refeito, logo oficial exata)");
}
}  // extern "C"
