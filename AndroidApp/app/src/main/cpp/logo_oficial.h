// Logo oficial da Unreal Engine: geometria exata, sem redesenho.
// Fonte: SVG oficial de branding da Epic Games
// (https://www.unrealengine.com/en-US/branding), obtido via
// Wikimedia Commons (Unreal_Engine_Logo_(new_typeface).svg).
// viewBox original 0 0 531.63 645.62; os 14 elementos (path,
// polygon e rect) foram convertidos para path data preservando
// todos os numeros originais. Unreal Engine e sua logo sao
// marcas da Epic Games.
#pragma once

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <vector>

static const float kLogoViewBoxW = 531.63f;
static const float kLogoViewBoxH = 645.62f;

static const char* const kLogoPaths[] = {
    "M162.83,172.88c1.54-0.41,3.14-0.6,4.73-0.54c8.87,0.31,15.81,7.75,15.5,16.62v97.6c0,9.94-6.38,12."
        "1-12.27,11.99 c-4-0.28-7.95-1.02-11.78-2.21c24.68,33.4,63.55,53.34,105.08,53.9l35.98-36.19l21.32"
        ",23.98c53.12-25.1,69.79-71.45,73.54-89.51 c-19.43,19.99-40.92,40.11-55.43,26.17c0,0-0.79-74.5-0."
        "79-105.05c0-41.04,39-71.69,39-71.69c-21.43,3.81-47.16,11.41-74.42,38.19 c-2.47,2.45-4.81,5.02-7."
        "01,7.72c-11.73-8.94-26.89-6.28-26.89-6.28c8.19,4.48,16.38,17.6,16.38,28.46v106.73 c0,0-17.87,15."
        "72-31.65,15.72c-6.31,0.06-12.25-2.94-15.95-8.05c-1.08-1.43-1.98-2.99-2.66-4.65V144 c-4.08,3.36-1"
        "7.83,6.05-17.83-16.72c0-14.2,10.23-31.13,28.42-41.49c-18.41,2.85-42.65,10.13-67.46,31.15 c-29.41"
        ",25.41-46.16,62.48-45.78,101.35C132.85,218.28,146.18,176.69,162.83,172.88z",
    "M265.83,434.56c120-0.01,217.28-97.29,217.27-217.29C483.1,97.27,385.82,0,265.83,0c-0.01,0-0.02,0-"
        "0.03,0 C145.8,0.01,48.53,97.29,48.54,217.29C48.54,337.3,145.83,434.57,265.83,434.56z M265.78,8.6"
        "7 c115.2-0.01,208.6,93.38,208.61,208.58c0,0,0,0.01,0,0.01c0,115.2-93.38,208.59-208.58,208.59 C15"
        "0.6,425.87,57.2,332.48,57.2,217.28C57.19,102.08,150.57,8.68,265.78,8.67z",
    "M60.9,540c0,12.2-6.7,20.1-20.2,20.1s-20.3-7.9-20.3-20.1v-35.4H0v37c0,21.3,14.6,35.3,40.7,35.3s40"
        ".6-14,40.6-35.3v-37 H60.9V540z",
    "M177.66,504.6 L157.96,504.6 L157.96,547.4 L116.46,504.6 L94.86,504.6 L94.86,574.6 L114.56,574.6 "
        "L114.56,528.6 L159.76,574.6 L177.66,574.6 Z",
    "M273.1,528.5c0-16-13.9-23.9-31.8-23.9h-49.1v70h20.3v-22.1h20.6l18.5,22.1h23.7l-20.6-23.8 C265.7,"
        "547.6,273.1,540.2,273.1,528.5z M239.8,537.7h-27.4v-17.6h27.4c7.3,0,12.6,2,12.6,8.8C252.4,535.7,2"
        "47.1,537.7,239.8,537.7z",
    "M358.62,559 L304.01,559 L304.01,546.6 L348.12,546.6 L348.12,531.7 L304.01,531.7 L304.01,520.2 L3"
        "57.52,520.2 L357.52,504.6 L283.91,504.6 L283.91,574.6 L358.62,574.6 Z",
    "M399.32,504.6l-36.2,70h21.4l6.6-13.4h38.4l6.6,13.4h21.7l-36.2-70H399.32z M398.12,546.7l12.2-24.8"
        "l12.1,24.8H398.12z",
    "M484.53,558.2 L484.53,504.6 L464.13,504.6 L464.13,574.6 L531.63,574.6 L531.63,558.2 Z",
    "M118.93,625.63 L148.04,625.63 L148.04,615.79 L118.93,615.79 L118.93,608.2 L154.24,608.2 L154.24,"
        "597.91 L105.67,597.91 L105.67,644.1 L154.96,644.1 L154.96,633.81 L118.93,633.81 Z",
    "M204.12,626.15 L176.73,597.91 L162.48,597.91 L162.48,644.1 L175.48,644.1 L175.48,613.75 L205.31,"
        "644.1 L217.12,644.1 L217.12,597.91 L204.12,597.91 Z",
    "M253.48,626.81h15.31v4.16c-3.23,2.97-7.72,4.09-13.4,4.09c-11.22,0-17.55-4.95-17.55-14.06c0-9.04,"
        "6.14-13.99,17.36-13.99 c6.2,0,10.36,1.58,14.32,5.15l9.83-7.26c-4.82-4.49-13.07-8.51-24.48-8.51c-"
        "18.94,0-30.69,8.98-30.69,24.62 s11.75,24.62,30.69,24.62c12.34,0,21.45-4.09,26.4-10.23v-18.02h-27"
        ".78V626.81z",
    "M289.3,597.91 L302.76,597.91 L302.76,644.11 L289.3,644.11 Z",
    "M353.97,626.15 L326.58,597.91 L312.33,597.91 L312.33,644.1 L325.33,644.1 L325.33,613.75 L355.16,"
        "644.1 L366.97,644.1 L366.97,597.91 L353.97,597.91 Z",
    "M389.94,625.63 L419.04,625.63 L419.04,615.79 L389.94,615.79 L389.94,608.2 L425.24,608.2 L425.24,"
        "597.91 L376.67,597.91 L376.67,644.1 L425.97,644.1 L425.97,633.81 L389.94,633.81 Z",
};
static const int kLogoPathCount =
    (int)(sizeof(kLogoPaths) / sizeof(kLogoPaths[0]));

struct LogoPoint {
    float x, y;
};
using LogoSubpath = std::vector<LogoPoint>;

// Parser dos paths oficiais (M/L/H/V/C/S/Z, absolutos e relativos, com
// repeticao implicita) com achatamento adaptativo das curvas cubicas.
// Retorna os subpaths fechados em coordenadas do viewBox original.
// Subdivisao adaptativa de Bezier cubica ate ficar plana o bastante
// (tolerancia em unidades do viewBox; a logo e desenhada pequena).
struct LogoFlattener {
    static float DistToLine(LogoPoint p, LogoPoint a, LogoPoint b) {
        float dx = b.x - a.x, dy = b.y - a.y;
        float len = std::sqrt(dx * dx + dy * dy);
        if (len < 0.001f)
            return std::sqrt((p.x - a.x) * (p.x - a.x) +
                             (p.y - a.y) * (p.y - a.y));
        return std::fabs(dy * p.x - dx * p.y + b.x * a.y - b.y * a.x) / len;
    }
    static LogoPoint Mid(LogoPoint a, LogoPoint b) {
        return {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
    }
    template <typename Add>
    static void Cubic(LogoPoint p0, LogoPoint p1, LogoPoint p2, LogoPoint p3,
                      int depth, Add& add) {
        if (depth >= 12 ||
            (DistToLine(p1, p0, p3) < 0.30f && DistToLine(p2, p0, p3) < 0.30f)) {
            add(p3);
            return;
        }
        LogoPoint a = Mid(p0, p1), b = Mid(p1, p2), c = Mid(p2, p3);
        LogoPoint d = Mid(a, b), e = Mid(b, c), f = Mid(d, e);
        Cubic(p0, a, d, f, depth + 1, add);
        Cubic(f, e, c, p3, depth + 1, add);
    }
};


inline std::vector<LogoSubpath> ParseLogoOficial() {
    std::vector<LogoSubpath> subpaths;
    LogoSubpath current;
    LogoPoint pos{0, 0}, start{0, 0}, prevControl{0, 0};
    bool hasPrevControl = false;

    auto flush = [&]() {
        if (current.size() >= 3) subpaths.push_back(current);
        current.clear();
    };
    auto addPoint = [&](LogoPoint p) {
        if (current.empty() || std::fabs(current.back().x - p.x) > 0.001f ||
            std::fabs(current.back().y - p.y) > 0.001f)
            current.push_back(p);
        pos = p;
    };
    for (int pi = 0; pi < kLogoPathCount; pi++) {
        const char* s = kLogoPaths[pi];
        char cmd = 0;
        auto skipSep = [&]() {
            while (*s == ' ' || *s == ',' || *s == '\n' || *s == '\t') s++;
        };
        auto hasNumber = [&]() {
            skipSep();
            return *s == '-' || *s == '+' || *s == '.' ||
                   std::isdigit((unsigned char)*s);
        };
        auto number = [&]() {
            skipSep();
            char* end = nullptr;
            float v = std::strtof(s, &end);
            if (end) s = end;
            return v;
        };
        while (true) {
            skipSep();
            if (*s == '\0') break;
            if (std::isalpha((unsigned char)*s)) {
                cmd = *s++;
                if (cmd == 'Z' || cmd == 'z') {
                    flush();
                    pos = start;
                    hasPrevControl = false;
                    continue;
                }
            }
            if (!cmd) break;
            bool rel = std::islower((unsigned char)cmd);
            char up = (char)std::toupper((unsigned char)cmd);
            if (up == 'M') {
                float x = number(), y = number();
                if (rel) { x += pos.x; y += pos.y; }
                flush();
                pos = {x, y};
                start = pos;
                current.push_back(pos);
                hasPrevControl = false;
                cmd = rel ? 'l' : 'L';  // pares seguintes sao lineto implicito
            } else if (up == 'L') {
                float x = number(), y = number();
                if (rel) { x += pos.x; y += pos.y; }
                addPoint({x, y});
                hasPrevControl = false;
            } else if (up == 'H') {
                float x = number();
                if (rel) x += pos.x;
                addPoint({x, pos.y});
                hasPrevControl = false;
            } else if (up == 'V') {
                float y = number();
                if (rel) y += pos.y;
                addPoint({pos.x, y});
                hasPrevControl = false;
            } else if (up == 'C' || up == 'S') {
                LogoPoint p0 = pos, p1, p2, p3;
                if (up == 'C') {
                    p1 = {number(), number()};
                    if (rel) { p1.x += pos.x; p1.y += pos.y; }
                } else {
                    // S: primeiro controle e o reflexo do anterior
                    p1 = hasPrevControl
                             ? LogoPoint{2 * pos.x - prevControl.x,
                                         2 * pos.y - prevControl.y}
                             : pos;
                }
                p2 = {number(), number()};
                p3 = {number(), number()};
                if (rel) {
                    p2.x += pos.x; p2.y += pos.y;
                    p3.x += pos.x; p3.y += pos.y;
                }
                auto add = [&](LogoPoint p) { addPoint(p); };
                LogoFlattener::Cubic(p0, p1, p2, p3, 0, add);
                prevControl = p2;
                hasPrevControl = true;
            } else {
                break;  // comando fora do subconjunto oficial
            }
            if (!hasNumber()) cmd = 0;
        }
        flush();
    }
    return subpaths;
}

// Bounding box de todos os pontos achatados (deve bater com o viewBox).
inline void LogoBoundingBox(const std::vector<LogoSubpath>& subpaths,
                            float& minX, float& minY, float& maxX, float& maxY) {
    minX = minY = 1e9f;
    maxX = maxY = -1e9f;
    for (const auto& sp : subpaths)
        for (const auto& p : sp) {
            if (p.x < minX) minX = p.x;
            if (p.y < minY) minY = p.y;
            if (p.x > maxX) maxX = p.x;
            if (p.y > maxY) maxY = p.y;
        }
}

