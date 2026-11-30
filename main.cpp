#include "raylib.h"
#include "raymath.h"
#include <vector>
#include <string>
#include <unordered_map>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <cstdio>

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

constexpr float BOX_W = 600.0f;
constexpr float BOX_H = 800.0f;
constexpr float GRAVITY = 2000.0f;
constexpr float FIXED_DT = 1.0f / 120.0f;
constexpr int SUBSTEPS = 8;
constexpr float RESTITUTION = 0.2f;
constexpr float FRICTION = 0.99f;
constexpr float DROP_CD = 0.5f;

const Color BG_COLOR = { 10, 15, 30, 255 };
const Color PANEL_BG = { 15, 20, 40, 255 };
const Color BOX_COLOR = { 40, 60, 100, 255 };
const Color NEON_CYAN = { 0, 255, 255, 255 };

const Color LVL_C[10] = {
    { 0, 255, 255, 255 },
    { 255, 0, 255, 255 },
    { 0, 255, 110, 255 },
    { 255, 240, 40, 255 },
    { 255, 145, 0, 255 },
    { 255, 85, 175, 255 },
    { 155, 70, 255, 255 },
    { 0, 250, 170, 255 },
    { 255, 215, 0, 255 },
    { 255, 255, 255, 255 }
};

const float LVL_R[10] = { 16.0f, 21.0f, 27.0f, 35.0f, 46.0f, 60.0f, 78.0f, 101.0f, 131.0f, 170.0f };

#if defined(PLATFORM_WEB)
static const char* ORB_FRAG_SRC = R"(
#version 100
precision mediump float;
varying vec2 fragTexCoord;
varying vec4 fragColor;
uniform float uTime;
uniform float uLevel;
uniform float uAngle;
uniform float uRadius;
uniform vec2 uSquash;
uniform float uFlash;
uniform float uEmissiveOnly;

float sdPoly(vec2 p, float r, float n) {
    float a = atan(p.y, p.x) + 3.14159265;
    float seg = 6.2831853 / n;
    return cos(floor(0.5 + a / seg) * seg - a) * length(p) - r;
}

float sdGlyph(vec2 gp, float lvl, float t) {
    if (lvl < 0.5) {
        return abs(length(gp) - 0.16) - 0.04;
    } else if (lvl < 1.5) {
        float d1 = length(gp - vec2(0.18, 0.0)) - 0.08;
        float d2 = length(gp + vec2(0.18, 0.0)) - 0.08;
        return min(d1, d2);
    } else if (lvl < 2.5) {
        return abs(sdPoly(gp, 0.25, 3.0)) - 0.04;
    } else if (lvl < 3.5) {
        return abs(sdPoly(gp, 0.27, 4.0)) - 0.04;
    } else if (lvl < 4.5) {
        return abs(sdPoly(gp, 0.29, 5.0)) - 0.04;
    } else if (lvl < 5.5) {
        return abs(sdPoly(gp, 0.30, 6.0)) - 0.04;
    } else if (lvl < 6.5) {
        float ang = atan(gp.y, gp.x);
        float st = length(gp) - (0.24 + 0.12 * cos(ang * 4.0));
        return abs(st) - 0.035;
    } else if (lvl < 7.5) {
        float ang = atan(gp.y, gp.x);
        float st = length(gp) - (0.26 + 0.11 * cos(ang * 6.0));
        float ring = abs(length(gp) - 0.42) - 0.025;
        return min(abs(st) - 0.032, ring);
    } else if (lvl < 8.5) {
        float oct = abs(sdPoly(gp, 0.34, 8.0)) - 0.035;
        float inner = abs(sdPoly(gp, 0.18, 4.0)) - 0.03;
        return min(oct, inner);
    } else {
        float ang = atan(gp.y, gp.x);
        float wave = 0.28 + 0.11 * cos(ang * 8.0 + t * 4.0);
        float st = abs(length(gp) - wave) - 0.04;
        float core = length(gp) - 0.13;
        return min(st, core);
    }
}

void main() {
    vec2 uv = (fragTexCoord - vec2(0.5)) * 2.0;
    vec2 p = vec2(uv.x / max(uSquash.x, 0.5), uv.y / max(uSquash.y, 0.5));
    float bodyR = 0.72;
    float d = length(p);
    float aa = 1.6 / max(uRadius, 10.0);

    float c = cos(uAngle);
    float s = sin(uAngle);
    vec2 gp = vec2(c * p.x - s * p.y, s * p.x + c * p.y);
    float gd = sdGlyph(gp, uLevel, uTime);
    float glyphMask = 1.0 - smoothstep(0.0, aa * 1.4, gd);
    float glyphGlow = exp(-max(gd, 0.0) * 14.0) * 0.55;

    float bodyMask = 1.0 - smoothstep(bodyR - aa, bodyR + aa, d);
    float rimDist = abs(d - (bodyR - 0.035));
    float rimLine = 1.0 - smoothstep(0.022, 0.022 + aa * 1.4, rimDist);
    float fresnel = pow(clamp(d / bodyR, 0.0, 1.0), 2.6);
    float outerHalo = exp(-max(d - bodyR, 0.0) * 7.5) * 0.42 * (1.0 - smoothstep(0.92, 1.0, d));

    vec3 baseCol = fragColor.rgb;
    float alpha = fragColor.a;

    if (uEmissiveOnly > 0.5) {
        float em = (rimLine * 0.95 + fresnel * bodyMask * 0.45 + glyphMask * 0.85 + outerHalo * 0.85 + uFlash * bodyMask * 0.9);
        vec3 col = mix(baseCol, vec3(1.0), rimLine * 0.45 + glyphMask * 0.5 + uFlash * 0.7);
        gl_FragColor = vec4(col * em, clamp(em * alpha, 0.0, 1.0));
        return;
    }

    vec3 darkCore = mix(vec3(0.04, 0.06, 0.13), baseCol * 0.34, 0.65);
    vec3 plasma = baseCol * (0.28 + 0.72 * fresnel);
    float spec = exp(-length(p - vec2(-0.23, -0.25)) * 7.5) * 0.52;
    vec3 bodyCol = darkCore + plasma * 0.85 + vec3(1.0) * spec;
    bodyCol = mix(bodyCol, mix(baseCol, vec3(1.0), 0.72), glyphMask * 0.92);
    bodyCol += baseCol * glyphGlow * bodyMask;
    bodyCol = mix(bodyCol, mix(baseCol, vec3(1.0), 0.65), rimLine);
    bodyCol = mix(bodyCol, vec3(1.0), clamp(uFlash, 0.0, 1.0));

    vec3 finalRgb = bodyCol * bodyMask + baseCol * outerHalo * (1.0 - bodyMask * 0.5);
    float finalA = clamp(max(bodyMask, outerHalo), 0.0, 1.0) * alpha;
    gl_FragColor = vec4(finalRgb, finalA);
}
)";

static const char* BG_FRAG_SRC = R"(
#version 100
precision mediump float;
varying vec2 fragTexCoord;
varying vec4 fragColor;
uniform float uTime;
uniform vec2 uRes;
uniform float uDanger;
uniform vec4 uWave0;
uniform vec4 uWave1;
uniform vec4 uWave2;
uniform vec4 uWave3;

void applyWave(vec4 w, vec2 uv, float aspect, inout vec2 disp, inout float glow) {
    if (w.w <= 0.001) return;
    vec2 diff = uv - w.xy;
    diff.x *= aspect;
    float dist = length(diff);
    float band = exp(-abs(dist - w.z) * 18.0) * w.w;
    if (dist > 0.0001) {
        disp += (diff / dist) * band * 0.022;
    }
    glow += band * 0.55;
}

void main() {
    vec2 uv = fragTexCoord;
    float aspect = uRes.x / max(uRes.y, 1.0);
    vec2 disp = vec2(0.0);
    float waveGlow = 0.0;

    applyWave(uWave0, uv, aspect, disp, waveGlow);
    applyWave(uWave1, uv, aspect, disp, waveGlow);
    applyWave(uWave2, uv, aspect, disp, waveGlow);
    applyWave(uWave3, uv, aspect, disp, waveGlow);

    vec2 gUv = (uv + disp) * vec2(12.0, 16.0);
    vec2 cell = abs(fract(gUv - 0.5) - 0.5);
    float lineX = 1.0 - smoothstep(0.0, 0.045, cell.x);
    float lineY = 1.0 - smoothstep(0.0, 0.045, cell.y);
    float grid = max(lineX, lineY);

    float vig = 1.0 - length((uv - 0.5) * vec2(1.15, 1.05)) * 0.55;
    vec3 baseBg = vec3(0.032, 0.048, 0.105) * clamp(vig, 0.45, 1.0);
    vec3 gridCol = vec3(0.0, 0.85, 1.0) * grid * (0.08 + waveGlow * 0.65);

    float topDanger = (1.0 - smoothstep(0.0, 0.22, uv.y)) * uDanger * (0.35 + 0.25 * sin(uTime * 10.0));
    vec3 dangerCol = vec3(1.0, 0.12, 0.22) * topDanger;

    vec3 col = baseBg + gridCol + vec3(0.0, 0.9, 1.0) * waveGlow * 0.14 + dangerCol;
    gl_FragColor = vec4(col, 1.0);
}
)";

static const char* BLUR_FRAG_SRC = R"(
#version 100
precision mediump float;
varying vec2 fragTexCoord;
varying vec4 fragColor;
uniform sampler2D texture0;
uniform vec2 uDir;

void main() {
    vec4 sum = texture2D(texture0, fragTexCoord) * 0.22702703;
    sum += texture2D(texture0, fragTexCoord + uDir * 1.38461538) * 0.31621622;
    sum += texture2D(texture0, fragTexCoord - uDir * 1.38461538) * 0.31621622;
    sum += texture2D(texture0, fragTexCoord + uDir * 3.23076923) * 0.07027027;
    sum += texture2D(texture0, fragTexCoord - uDir * 3.23076923) * 0.07027027;
    gl_FragColor = sum;
}
)";
#else
static const char* ORB_FRAG_SRC = R"(
#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
out vec4 finalColor;
uniform float uTime;
uniform float uLevel;
uniform float uAngle;
uniform float uRadius;
uniform vec2 uSquash;
uniform float uFlash;
uniform float uEmissiveOnly;

float sdPoly(vec2 p, float r, float n) {
    float a = atan(p.y, p.x) + 3.14159265;
    float seg = 6.2831853 / n;
    return cos(floor(0.5 + a / seg) * seg - a) * length(p) - r;
}

float sdGlyph(vec2 gp, float lvl, float t) {
    if (lvl < 0.5) {
        return abs(length(gp) - 0.16) - 0.04;
    } else if (lvl < 1.5) {
        float d1 = length(gp - vec2(0.18, 0.0)) - 0.08;
        float d2 = length(gp + vec2(0.18, 0.0)) - 0.08;
        return min(d1, d2);
    } else if (lvl < 2.5) {
        return abs(sdPoly(gp, 0.25, 3.0)) - 0.04;
    } else if (lvl < 3.5) {
        return abs(sdPoly(gp, 0.27, 4.0)) - 0.04;
    } else if (lvl < 4.5) {
        return abs(sdPoly(gp, 0.29, 5.0)) - 0.04;
    } else if (lvl < 5.5) {
        return abs(sdPoly(gp, 0.30, 6.0)) - 0.04;
    } else if (lvl < 6.5) {
        float ang = atan(gp.y, gp.x);
        float st = length(gp) - (0.24 + 0.12 * cos(ang * 4.0));
        return abs(st) - 0.035;
    } else if (lvl < 7.5) {
        float ang = atan(gp.y, gp.x);
        float st = length(gp) - (0.26 + 0.11 * cos(ang * 6.0));
        float ring = abs(length(gp) - 0.42) - 0.025;
        return min(abs(st) - 0.032, ring);
    } else if (lvl < 8.5) {
        float oct = abs(sdPoly(gp, 0.34, 8.0)) - 0.035;
        float inner = abs(sdPoly(gp, 0.18, 4.0)) - 0.03;
        return min(oct, inner);
    } else {
        float ang = atan(gp.y, gp.x);
        float wave = 0.28 + 0.11 * cos(ang * 8.0 + t * 4.0);
        float st = abs(length(gp) - wave) - 0.04;
        float core = length(gp) - 0.13;
        return min(st, core);
    }
}

void main() {
    vec2 uv = (fragTexCoord - vec2(0.5)) * 2.0;
    vec2 p = vec2(uv.x / max(uSquash.x, 0.5), uv.y / max(uSquash.y, 0.5));
    float bodyR = 0.72;
    float d = length(p);
    float aa = 1.6 / max(uRadius, 10.0);

    float c = cos(uAngle);
    float s = sin(uAngle);
    vec2 gp = vec2(c * p.x - s * p.y, s * p.x + c * p.y);
    float gd = sdGlyph(gp, uLevel, uTime);
    float glyphMask = 1.0 - smoothstep(0.0, aa * 1.4, gd);
    float glyphGlow = exp(-max(gd, 0.0) * 14.0) * 0.55;

    float bodyMask = 1.0 - smoothstep(bodyR - aa, bodyR + aa, d);
    float rimDist = abs(d - (bodyR - 0.035));
    float rimLine = 1.0 - smoothstep(0.022, 0.022 + aa * 1.4, rimDist);
    float fresnel = pow(clamp(d / bodyR, 0.0, 1.0), 2.6);
    float outerHalo = exp(-max(d - bodyR, 0.0) * 7.5) * 0.42 * (1.0 - smoothstep(0.92, 1.0, d));

    vec3 baseCol = fragColor.rgb;
    float alpha = fragColor.a;

    if (uEmissiveOnly > 0.5) {
        float em = (rimLine * 0.95 + fresnel * bodyMask * 0.45 + glyphMask * 0.85 + outerHalo * 0.85 + uFlash * bodyMask * 0.9);
        vec3 col = mix(baseCol, vec3(1.0), rimLine * 0.45 + glyphMask * 0.5 + uFlash * 0.7);
        finalColor = vec4(col * em, clamp(em * alpha, 0.0, 1.0));
        return;
    }

    vec3 darkCore = mix(vec3(0.04, 0.06, 0.13), baseCol * 0.34, 0.65);
    vec3 plasma = baseCol * (0.28 + 0.72 * fresnel);
    float spec = exp(-length(p - vec2(-0.23, -0.25)) * 7.5) * 0.52;
    vec3 bodyCol = darkCore + plasma * 0.85 + vec3(1.0) * spec;
    bodyCol = mix(bodyCol, mix(baseCol, vec3(1.0), 0.72), glyphMask * 0.92);
    bodyCol += baseCol * glyphGlow * bodyMask;
    bodyCol = mix(bodyCol, mix(baseCol, vec3(1.0), 0.65), rimLine);
    bodyCol = mix(bodyCol, vec3(1.0), clamp(uFlash, 0.0, 1.0));

    vec3 finalRgb = bodyCol * bodyMask + baseCol * outerHalo * (1.0 - bodyMask * 0.5);
    float finalA = clamp(max(bodyMask, outerHalo), 0.0, 1.0) * alpha;
    finalColor = vec4(finalRgb, finalA);
}
)";

static const char* BG_FRAG_SRC = R"(
#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
out vec4 finalColor;
uniform float uTime;
uniform vec2 uRes;
uniform float uDanger;
uniform vec4 uWave0;
uniform vec4 uWave1;
uniform vec4 uWave2;
uniform vec4 uWave3;

void applyWave(vec4 w, vec2 uv, float aspect, inout vec2 disp, inout float glow) {
    if (w.w <= 0.001) return;
    vec2 diff = uv - w.xy;
    diff.x *= aspect;
    float dist = length(diff);
    float band = exp(-abs(dist - w.z) * 18.0) * w.w;
    if (dist > 0.0001) {
        disp += (diff / dist) * band * 0.022;
    }
    glow += band * 0.55;
}

void main() {
    vec2 uv = fragTexCoord;
    float aspect = uRes.x / max(uRes.y, 1.0);
    vec2 disp = vec2(0.0);
    float waveGlow = 0.0;

    applyWave(uWave0, uv, aspect, disp, waveGlow);
    applyWave(uWave1, uv, aspect, disp, waveGlow);
    applyWave(uWave2, uv, aspect, disp, waveGlow);
    applyWave(uWave3, uv, aspect, disp, waveGlow);

    vec2 gUv = (uv + disp) * vec2(12.0, 16.0);
    vec2 cell = abs(fract(gUv - 0.5) - 0.5);
    float lineX = 1.0 - smoothstep(0.0, 0.045, cell.x);
    float lineY = 1.0 - smoothstep(0.0, 0.045, cell.y);
    float grid = max(lineX, lineY);

    float vig = 1.0 - length((uv - 0.5) * vec2(1.15, 1.05)) * 0.55;
    vec3 baseBg = vec3(0.032, 0.048, 0.105) * clamp(vig, 0.45, 1.0);
    vec3 gridCol = vec3(0.0, 0.85, 1.0) * grid * (0.08 + waveGlow * 0.65);

    float topDanger = (1.0 - smoothstep(0.0, 0.22, uv.y)) * uDanger * (0.35 + 0.25 * sin(uTime * 10.0));
    vec3 dangerCol = vec3(1.0, 0.12, 0.22) * topDanger;

    vec3 col = baseBg + gridCol + vec3(0.0, 0.9, 1.0) * waveGlow * 0.14 + dangerCol;
    finalColor = vec4(col, 1.0);
}
)";

static const char* BLUR_FRAG_SRC = R"(
#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec2 uDir;

void main() {
    vec4 sum = texture(texture0, fragTexCoord) * 0.22702703;
    sum += texture(texture0, fragTexCoord + uDir * 1.38461538) * 0.31621622;
    sum += texture(texture0, fragTexCoord - uDir * 1.38461538) * 0.31621622;
    sum += texture(texture0, fragTexCoord + uDir * 3.23076923) * 0.07027027;
    sum += texture(texture0, fragTexCoord - uDir * 3.23076923) * 0.07027027;
    finalColor = sum;
}
)";
#endif

#if defined(PLATFORM_WEB)
EM_JS(int, GetTotalPlayersJS, (), {
    return window.globalTotalPlayers || 0;
});

EM_JS(void, GetRecentPlayerJS, (int index, char* buffer, int maxLen), {
    var name = "";
    if (window.globalRecentPlayers && window.globalRecentPlayers.length > index) {
        name = window.globalRecentPlayers[index] || "";
    }
    for (var i = 0; i < name.length && i < maxLen - 1; i++) {
        HEAP8[buffer + i] = name.charCodeAt(i);
    }
    HEAP8[buffer + Math.min(name.length, maxLen - 1)] = 0;
});

EM_JS(float, GetSafeInsetTopJS, (), {
    return window.safeInsetTop || 0;
});

EM_JS(float, GetSafeInsetBottomJS, (), {
    return window.safeInsetBottom || 0;
});

EM_JS(void, PlayDropSfxJS, (int lvl), {
    if (window.NeonAudio) window.NeonAudio.playDrop(lvl);
});

EM_JS(void, PlayCollisionSfxJS, (float speed, int lvl), {
    if (window.NeonAudio) window.NeonAudio.playCollision(speed, lvl);
});

EM_JS(void, PlayMergeSfxJS, (int lvl, int combo), {
    if (window.NeonAudio) window.NeonAudio.playMerge(lvl, combo);
});

EM_JS(void, PlaySupernovaSfxJS, (), {
    if (window.NeonAudio) window.NeonAudio.playSupernova();
});

EM_JS(void, PlayDangerSfxJS, (float intensity), {
    if (window.NeonAudio) window.NeonAudio.playDanger(intensity);
});

EM_JS(void, PlayGameOverSfxJS, (), {
    if (window.NeonAudio) window.NeonAudio.playGameOver();
});

EM_JS(int, IsAudioMutedJS, (), {
    return window.NeonAudio ? window.NeonAudio.isMuted() : 0;
});

EM_JS(int, ToggleAudioMuteJS, (), {
    return window.NeonAudio ? window.NeonAudio.toggleMute() : 0;
});

EM_JS(void, RenderSystemFontJS, (const char* textPtr, int fontSize, int bold, int* outW, int* outH, unsigned char** outPixels), {
    var text = UTF8ToString(textPtr);
    if (!text) text = " ";
    var canvas = window._fontCanvas || (window._fontCanvas = document.createElement('canvas'));
    var ctx = canvas.getContext('2d', { willReadFrequently: true });
    var weight = bold ? "700 " : "500 ";
    var fontStr = weight + fontSize + 'px -apple-system, BlinkMacSystemFont, "SF Pro Display", "SF Pro Text", "Helvetica Neue", Arial, sans-serif';
    ctx.font = fontStr;
    var metrics = ctx.measureText(text);
    var w = Math.max(2, Math.ceil(metrics.width) + 8);
    var h = Math.max(2, Math.ceil(fontSize * 1.35));
    canvas.width = w;
    canvas.height = h;
    ctx.clearRect(0, 0, w, h);
    ctx.font = fontStr;
    ctx.fillStyle = "#ffffff";
    ctx.textBaseline = "middle";
    ctx.fillText(text, 4, h / 2);
    var imgData = ctx.getImageData(0, 0, w, h).data;
    var ptr = _malloc(w * h * 4);
    HEAPU8.set(imgData, ptr);
    HEAP32[outW >> 2] = w;
    HEAP32[outH >> 2] = h;
    HEAP32[outPixels >> 2] = ptr;
});
#else
int GetTotalPlayersJS() { return 1204; }
void GetRecentPlayerJS(int index, char* buffer, int maxLen) {
    std::vector<std::string> mock = {"Sabtain05", "NeonKing", "ShapeMaster", "VercelDev", "Player_992"};
    std::string name = (index < 5) ? mock[index] : "";
    snprintf(buffer, maxLen, "%s", name.c_str());
}
float GetSafeInsetTopJS() { return 0.0f; }
float GetSafeInsetBottomJS() { return 0.0f; }
void PlayDropSfxJS(int) {}
void PlayCollisionSfxJS(float, int) {}
void PlayMergeSfxJS(int, int) {}
void PlaySupernovaSfxJS() {}
void PlayDangerSfxJS(float) {}
void PlayGameOverSfxJS() {}
static int desktopMuted = 0;
int IsAudioMutedJS() { return desktopMuted; }
int ToggleAudioMuteJS() { desktopMuted = desktopMuted ? 0 : 1; return desktopMuted; }
#endif

class SystemFontRenderer {
    std::unordered_map<std::string, Texture2D> cache;
    std::unordered_map<std::string, Texture2D> glyphCache;

    Texture2D GetGlyph(char ch, int size, bool bold) {
#if defined(PLATFORM_WEB)
        std::string key = std::to_string(size) + (bold ? "B:" : "R:") + std::string(1, ch);
        auto it = glyphCache.find(key);
        if (it == glyphCache.end()) {
            char s[2] = { ch, '\0' };
            int w = 0, h = 0;
            unsigned char* pixels = nullptr;
            RenderSystemFontJS(s, size, bold ? 1 : 0, &w, &h, &pixels);
            Image img = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
            Texture2D tex = LoadTextureFromImage(img);
            SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
            UnloadImage(img);
            it = glyphCache.emplace(key, tex).first;
        }
        return it->second;
#else
        return Texture2D{};
#endif
    }

public:
    ~SystemFontRenderer() {
        ClearAll();
    }

    void Clear() {
        for (auto& kv : cache) {
            UnloadTexture(kv.second);
        }
        cache.clear();
    }

    void ClearAll() {
        Clear();
        for (auto& kv : glyphCache) {
            UnloadTexture(kv.second);
        }
        glyphCache.clear();
    }

    void DrawDynamic(const std::string& text, float x, float y, int size, Color color, bool center = false, bool bold = false) {
        if (text.empty()) return;
#if defined(PLATFORM_WEB)
        float totalW = 0.0f;
        std::vector<Texture2D> glyphs;
        glyphs.reserve(text.size());
        for (char ch : text) {
            Texture2D g = GetGlyph(ch, size, bold);
            glyphs.push_back(g);
            totalW += fmax(2.0f, (float)g.width - 7.0f);
        }
        float curX = center ? (x - totalW * 0.5f) : x;
        for (size_t i = 0; i < glyphs.size(); i++) {
            Texture2D g = glyphs[i];
            float drawY = y - (g.height - size) * 0.5f;
            DrawTexture(g, (int)(curX - 4.0f), (int)drawY, color);
            curX += fmax(2.0f, (float)g.width - 7.0f);
        }
#else
        int w = MeasureText(text.c_str(), size);
        float drawX = center ? (x - w * 0.5f) : x;
        DrawText(text.c_str(), (int)drawX, (int)y, size, color);
#endif
    }

    void Draw(const std::string& text, float x, float y, int size, Color color, bool center = false, bool bold = false) {
        if (text.empty()) return;
#if defined(PLATFORM_WEB)
        std::string key = std::to_string(size) + (bold ? "B:" : "R:") + text;
        auto it = cache.find(key);
        if (it == cache.end()) {
            if (cache.size() > 320) Clear();
            int w = 0, h = 0;
            unsigned char* pixels = nullptr;
            RenderSystemFontJS(text.c_str(), size, bold ? 1 : 0, &w, &h, &pixels);
            Image img = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
            Texture2D tex = LoadTextureFromImage(img);
            SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
            UnloadImage(img);
            it = cache.emplace(key, tex).first;
        }
        Texture2D tex = it->second;
        float drawX = center ? (x - tex.width * 0.5f) : (x - 4.0f);
        float drawY = y - (tex.height - size) * 0.5f;
        DrawTexture(tex, (int)drawX, (int)drawY, color);
#else
        int w = MeasureText(text.c_str(), size);
        float drawX = center ? (x - w * 0.5f) : x;
        DrawText(text.c_str(), (int)drawX, (int)y, size, color);
#endif
    }
};

enum State { TITLE, PLAYING, GAMEOVER };

struct Circle {
    Vector2 p, v;
    int lvl;
    float r, m;
    bool dead;
    float scaleAnim;
    float angle;
    float angVel;
    float squash;
    float flash;
};

struct Particle {
    Vector2 p, v;
    Color c;
    float life, maxLife, r;
};

struct Shockwave {
    Vector2 p;
    float r, maxR;
    Color c;
    float life, maxLife;
};

struct FloatingText {
    Vector2 p;
    std::string text;
    Color c;
    float life, maxLife;
};

struct MergeEvent {
    Vector2 p;
    int nextLvl;
    Vector2 v1, v2;
};

class Game {
public:
    State state = TITLE;
    std::vector<Circle> circles;
    std::vector<Particle> particles;
    std::vector<Shockwave> shockwaves;
    std::vector<FloatingText> texts;
    SystemFontRenderer font;

    Texture2D whiteTex;
    Shader orbShader;
    Shader bgShader;
    Shader blurShader;

    int locOrbTime = -1;
    int locOrbLevel = -1;
    int locOrbAngle = -1;
    int locOrbRadius = -1;
    int locOrbSquash = -1;
    int locOrbFlash = -1;
    int locOrbEmissive = -1;

    int locBgTime = -1;
    int locBgRes = -1;
    int locBgDanger = -1;
    int locBgWave[4] = { -1, -1, -1, -1 };

    int locBlurDir = -1;

    RenderTexture2D target;
    RenderTexture2D bloomA;
    RenderTexture2D bloomB;
    int scrW = 1020;
    int scrH = 960;
    int bloomW = 255;
    int bloomH = 240;
    bool isPortrait = false;
    float topPad = 0.0f;
    float bottomPad = 0.0f;
    Vector2 vMouse = { 360.0f, 300.0f };
    bool wasTouching = false;

    bool bloomEnabled = true;
    float frameTimes[30] = { 0 };
    int frameIdx = 0;
    int frameCount = 0;

    int currentLvl = 0;
    int nextLvl = 0;
    float dropTimer = 0.0f;
    float hitstopTimer = 0.0f;
    int score = 0;
    int highScore = 0;
    int combo = 0;
    float comboTimer = 0.0f;
    float dangerTimer = 0.0f;
    float screenShake = 0.0f;
    float acc = 0.0f;

    Game() {
        Image img = GenImageColor(1, 1, WHITE);
        whiteTex = LoadTextureFromImage(img);
        UnloadImage(img);

        orbShader = LoadShaderFromMemory(nullptr, ORB_FRAG_SRC);
        bgShader = LoadShaderFromMemory(nullptr, BG_FRAG_SRC);
        blurShader = LoadShaderFromMemory(nullptr, BLUR_FRAG_SRC);

        locOrbTime = GetShaderLocation(orbShader, "uTime");
        locOrbLevel = GetShaderLocation(orbShader, "uLevel");
        locOrbAngle = GetShaderLocation(orbShader, "uAngle");
        locOrbRadius = GetShaderLocation(orbShader, "uRadius");
        locOrbSquash = GetShaderLocation(orbShader, "uSquash");
        locOrbFlash = GetShaderLocation(orbShader, "uFlash");
        locOrbEmissive = GetShaderLocation(orbShader, "uEmissiveOnly");

        locBgTime = GetShaderLocation(bgShader, "uTime");
        locBgRes = GetShaderLocation(bgShader, "uRes");
        locBgDanger = GetShaderLocation(bgShader, "uDanger");
        locBgWave[0] = GetShaderLocation(bgShader, "uWave0");
        locBgWave[1] = GetShaderLocation(bgShader, "uWave1");
        locBgWave[2] = GetShaderLocation(bgShader, "uWave2");
        locBgWave[3] = GetShaderLocation(bgShader, "uWave3");

        locBlurDir = GetShaderLocation(blurShader, "uDir");

        UpdateViewportMetrics(true);
        LoadScore();
        currentLvl = GetRandomValue(0, 4);
        nextLvl = GetRandomValue(0, 4);
    }

    ~Game() {
        UnloadRenderTexture(target);
        UnloadRenderTexture(bloomA);
        UnloadRenderTexture(bloomB);
        UnloadShader(orbShader);
        UnloadShader(bgShader);
        UnloadShader(blurShader);
        UnloadTexture(whiteTex);
    }

    void UpdateViewportMetrics(bool forceInit = false) {
        int winW = GetScreenWidth();
        int winH = GetScreenHeight();
        if (winW <= 0 || winH <= 0) return;

        bool nowPortrait = winH > winW;
        int newW = nowPortrait ? 720 : 1020;
        int newH = 960;

        if (nowPortrait) {
            float aspect = (float)winH / (float)winW;
            newH = (int)Clamp(720.0f * aspect, 1140.0f, 1620.0f);
        }

        float scale = fmin((float)winW / newW, (float)winH / newH);
        topPad = Clamp(GetSafeInsetTopJS() / fmax(scale, 0.1f), 0.0f, 90.0f);
        bottomPad = Clamp(GetSafeInsetBottomJS() / fmax(scale, 0.1f), 0.0f, 70.0f);

        if (forceInit || nowPortrait != isPortrait || newW != scrW || abs(newH - scrH) > 8) {
            isPortrait = nowPortrait;
            scrW = newW;
            scrH = newH;
            bloomW = std::max(64, scrW / 4);
            bloomH = std::max(64, scrH / 4);
            if (!forceInit) {
                UnloadRenderTexture(target);
                UnloadRenderTexture(bloomA);
                UnloadRenderTexture(bloomB);
            }
            target = LoadRenderTexture(scrW, scrH);
            bloomA = LoadRenderTexture(bloomW, bloomH);
            bloomB = LoadRenderTexture(bloomW, bloomH);
            SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
            SetTextureFilter(bloomA.texture, TEXTURE_FILTER_BILINEAR);
            SetTextureFilter(bloomB.texture, TEXTURE_FILTER_BILINEAR);
        }
    }

    float GetBoxX() const { return (720.0f - BOX_W) * 0.5f; }
    float GetBoxY() const { return topPad + 105.0f; }
    float GetDangerY() const { return GetBoxY() + 80.0f; }

    Rectangle GetMuteBtnRect() const {
        return { 468.0f, topPad + 22.0f, 92.0f, 34.0f };
    }

    void LoadScore() {
#if !defined(PLATFORM_WEB)
        std::ifstream f("highscore.dat");
        if (f.is_open()) f >> highScore;
#endif
    }

    void SaveScore() {
#if !defined(PLATFORM_WEB)
        std::ofstream f("highscore.dat");
        if (f.is_open()) f << highScore;
#endif
    }

    void AdvanceQueue() {
        currentLvl = nextLvl;
        nextLvl = GetRandomValue(0, 4);
    }

    void SpawnParticles(Vector2 p, Color c, int count, float speedScale = 1.0f) {
        for (int i = 0; i < count; i++) {
            float ang = GetRandomValue(0, 360) * DEG2RAD;
            float spd = GetRandomValue(70, 260) * speedScale;
            float life = GetRandomValue(45, 95) * 0.01f;
            particles.push_back({
                p,
                { cosf(ang) * spd, sinf(ang) * spd },
                c,
                life, life,
                (float)GetRandomValue(3, 7)
            });
        }
    }

    void SpawnShockwave(Vector2 p, float maxR, Color c, float life = 0.45f) {
        shockwaves.push_back({ p, 12.0f, maxR, c, life, life });
    }

    void AddText(Vector2 p, std::string t, Color c) {
        texts.push_back({ p, t, c, 1.0f, 1.0f });
    }

    void Reset() {
        circles.clear();
        particles.clear();
        shockwaves.clear();
        texts.clear();
        score = 0;
        combo = 0;
        comboTimer = 0.0f;
        dangerTimer = 0.0f;
        dropTimer = 0.15f;
        hitstopTimer = 0.0f;
        screenShake = 0.0f;
        state = PLAYING;
        currentLvl = GetRandomValue(0, 4);
        nextLvl = GetRandomValue(0, 4);
    }

    float ComputeGhostY(float hoverX, float r) const {
        float boxY = GetBoxY();
        float bestY = boxY + BOX_H - r;
        for (const auto& c : circles) {
            if (c.dead) continue;
            float dx = hoverX - c.p.x;
            float rSum = r + c.r;
            if (fabsf(dx) < rSum) {
                float dy = sqrtf(fmax(0.0f, rSum * rSum - dx * dx));
                float candY = c.p.y - dy;
                if (candY < bestY) bestY = candY;
            }
        }
        return Clamp(bestY, boxY, boxY + BOX_H - r);
    }

    void TrackPerformance(float dt) {
        frameTimes[frameIdx] = dt;
        frameIdx = (frameIdx + 1) % 30;
        if (frameCount < 30) frameCount++;
        if (frameCount == 30) {
            float sum = 0.0f;
            for (int i = 0; i < 30; i++) sum += frameTimes[i];
            float avg = sum / 30.0f;
            if (bloomEnabled && avg > 0.022f) bloomEnabled = false;
            else if (!bloomEnabled && avg < 0.015f) bloomEnabled = true;
        }
    }

    void Update() {
        UpdateViewportMetrics(false);

        float dt = GetFrameTime();
        if (dt > 0.1f) dt = 0.1f;
        TrackPerformance(dt);

        float scale = fmin((float)GetScreenWidth() / scrW, (float)GetScreenHeight() / scrH);
        int touchCount = GetTouchPointCount();
        bool isTouching = (touchCount > 0);
        Vector2 rawInput = isTouching ? GetTouchPosition(0) : GetMousePosition();

        if (isTouching || GetMouseDelta().x != 0.0f || GetMouseDelta().y != 0.0f || IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            vMouse.x = (rawInput.x - (GetScreenWidth() - (scrW * scale)) * 0.5f) / scale;
            vMouse.y = (rawInput.y - (GetScreenHeight() - (scrH * scale)) * 0.5f) / scale;
        }

        bool tapPressed = IsMouseButtonPressed(MOUSE_LEFT_BUTTON) || (isTouching && !wasTouching);
        bool touchReleased = (!isTouching && wasTouching);
        wasTouching = isTouching;

        if (IsKeyPressed(KEY_M)) {
            ToggleAudioMuteJS();
        }

        Rectangle muteRect = GetMuteBtnRect();
        bool hitMute = tapPressed && CheckCollisionPointRec(vMouse, muteRect);
        if (hitMute) {
            ToggleAudioMuteJS();
            return;
        }

        if (state == TITLE) {
            if (tapPressed || IsKeyPressed(KEY_SPACE)) Reset();
            return;
        }

        if (state == GAMEOVER) {
            if (tapPressed || IsKeyPressed(KEY_R)) Reset();
            return;
        }

        if (IsKeyPressed(KEY_R)) Reset();

        if (screenShake > 0.0f) {
            screenShake -= dt * 55.0f;
            if (screenShake < 0.0f) screenShake = 0.0f;
        }

        if (comboTimer > 0.0f) {
            comboTimer -= dt;
            if (comboTimer <= 0.0f) combo = 0;
        }

        if (dropTimer > 0.0f) dropTimer -= dt;

        float boxX = GetBoxX();
        float boxY = GetBoxY();
        float dangerY = GetDangerY();
        float hoverX = Clamp(vMouse.x, boxX + LVL_R[currentLvl] + 5, boxX + BOX_W - LVL_R[currentLvl] - 5);

        float maxPlayY = boxY + BOX_H + 20.0f;
        bool inPlayZone = isPortrait ? (vMouse.y >= topPad + 60.0f && vMouse.y <= maxPlayY) : (vMouse.x < 720.0f && vMouse.y >= topPad + 60.0f);

        bool triggerDrop = IsMouseButtonPressed(MOUSE_LEFT_BUTTON) || touchReleased;
        if (triggerDrop && dropTimer <= 0.0f && inPlayZone && !CheckCollisionPointRec(vMouse, muteRect)) {
            circles.push_back({
                { hoverX, boxY - LVL_R[currentLvl] },
                { 0, 0 },
                currentLvl,
                LVL_R[currentLvl],
                LVL_R[currentLvl] * LVL_R[currentLvl],
                false,
                0.0f,
                0.0f,
                GetRandomValue(-15, 15) * 0.05f,
                0.18f,
                0.25f
            });
            PlayDropSfxJS(currentLvl);
            dropTimer = DROP_CD;
            AdvanceQueue();
        }

        if (hitstopTimer > 0.0f) {
            hitstopTimer -= dt;
        } else {
            acc += dt;
            while (acc >= FIXED_DT) {
                StepPhysics(FIXED_DT);
                acc -= FIXED_DT;
            }
        }

        bool danger = false;
        for (auto& c : circles) {
            if (c.scaleAnim < 1.0f) {
                c.scaleAnim += dt * 6.5f;
                if (c.scaleAnim > 1.0f) c.scaleAnim = 1.0f;
            }
            if (c.squash > 0.001f) {
                c.squash *= expf(-12.0f * dt);
            } else {
                c.squash = 0.0f;
            }
            if (c.flash > 0.001f) {
                c.flash *= expf(-9.0f * dt);
            } else {
                c.flash = 0.0f;
            }
            if (!c.dead && c.p.y - c.r < dangerY && c.v.y > -50.0f && c.v.y < 50.0f && c.p.y > boxY) {
                danger = true;
            }
        }

        if (danger) {
            dangerTimer += dt;
            PlayDangerSfxJS(dangerTimer / 2.0f);
            if (dangerTimer > 2.0f) {
                state = GAMEOVER;
                PlayGameOverSfxJS();
                if (score > highScore) {
                    highScore = score;
                    SaveScore();
                }
            }
        } else {
            dangerTimer = 0.0f;
        }

        float drag = expf(-2.6f * dt);
        for (auto& p : particles) {
            p.v.x *= drag;
            p.v.y *= drag;
            p.p.x += p.v.x * dt;
            p.p.y += p.v.y * dt;
            p.life -= dt;
        }
        particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.life <= 0.0f; }), particles.end());

        for (auto& sw : shockwaves) {
            sw.life -= dt;
            float prog = 1.0f - Clamp(sw.life / sw.maxLife, 0.0f, 1.0f);
            sw.r = 14.0f + (sw.maxR - 14.0f) * (1.0f - powf(1.0f - prog, 2.5f));
        }
        shockwaves.erase(std::remove_if(shockwaves.begin(), shockwaves.end(), [](const Shockwave& sw) { return sw.life <= 0.0f; }), shockwaves.end());

        for (auto& t : texts) {
            t.p.y -= 36.0f * dt;
            t.life -= dt;
        }
        texts.erase(std::remove_if(texts.begin(), texts.end(), [](const FloatingText& t) { return t.life <= 0.0f; }), texts.end());
    }

    void StepPhysics(float dt) {
        float sdt = dt / SUBSTEPS;
        float boxX = GetBoxX();
        float boxY = GetBoxY();
        std::vector<MergeEvent> merges;
        float maxImpact = 0.0f;
        int maxImpactLvl = 0;

        for (int step = 0; step < SUBSTEPS; step++) {
            for (auto& c : circles) {
                if (c.dead) continue;
                c.v.y += GRAVITY * sdt;
                c.p.x += c.v.x * sdt;
                c.p.y += c.v.y * sdt;
                c.angle += c.angVel * sdt;
                c.angVel *= 0.997f;

                if (c.p.x - c.r < boxX) {
                    float imp = fabsf(c.v.x);
                    c.p.x = boxX + c.r;
                    c.v.x *= -RESTITUTION;
                    c.v.y *= FRICTION;
                    c.angVel -= c.v.y / fmax(c.r * 2.5f, 12.0f) * 0.2f;
                    if (imp > 85.0f) {
                        c.squash = fmin(0.22f, imp / 1400.0f);
                        if (imp > maxImpact) { maxImpact = imp; maxImpactLvl = c.lvl; }
                    }
                } else if (c.p.x + c.r > boxX + BOX_W) {
                    float imp = fabsf(c.v.x);
                    c.p.x = boxX + BOX_W - c.r;
                    c.v.x *= -RESTITUTION;
                    c.v.y *= FRICTION;
                    c.angVel += c.v.y / fmax(c.r * 2.5f, 12.0f) * 0.2f;
                    if (imp > 85.0f) {
                        c.squash = fmin(0.22f, imp / 1400.0f);
                        if (imp > maxImpact) { maxImpact = imp; maxImpactLvl = c.lvl; }
                    }
                }

                if (c.p.y + c.r > boxY + BOX_H) {
                    float imp = fabsf(c.v.y);
                    c.p.y = boxY + BOX_H - c.r;
                    c.v.y *= -RESTITUTION;
                    c.v.x *= FRICTION;
                    c.angVel = Lerp(c.angVel, c.v.x / fmax(c.r, 12.0f), 0.15f);
                    if (imp > 95.0f) {
                        c.squash = fmin(0.26f, imp / 1300.0f);
                        if (imp > maxImpact) { maxImpact = imp; maxImpactLvl = c.lvl; }
                    }
                }
            }

            for (size_t i = 0; i < circles.size(); i++) {
                if (circles[i].dead) continue;
                for (size_t j = i + 1; j < circles.size(); j++) {
                    if (circles[j].dead) continue;

                    Vector2 d = Vector2Subtract(circles[j].p, circles[i].p);
                    float dist2 = Vector2LengthSqr(d);
                    float rSum = circles[i].r + circles[j].r;

                    if (dist2 < rSum * rSum) {
                        float dist = sqrtf(dist2);
                        if (dist == 0.0f) dist = 0.1f;

                        if (circles[i].lvl == circles[j].lvl) {
                            circles[i].dead = true;
                            circles[j].dead = true;
                            merges.push_back({
                                Vector2Scale(Vector2Add(circles[i].p, circles[j].p), 0.5f),
                                circles[i].lvl + 1,
                                circles[i].v, circles[j].v
                            });
                            continue;
                        }

                        Vector2 n = Vector2Scale(d, 1.0f / dist);
                        float overlap = rSum - dist;

                        float totalM = circles[i].m + circles[j].m;
                        float ratioI = circles[j].m / totalM;
                        float ratioJ = circles[i].m / totalM;

                        circles[i].p = Vector2Subtract(circles[i].p, Vector2Scale(n, overlap * ratioI));
                        circles[j].p = Vector2Add(circles[j].p, Vector2Scale(n, overlap * ratioJ));

                        Vector2 relV = Vector2Subtract(circles[j].v, circles[i].v);
                        float vn = Vector2DotProduct(relV, n);

                        if (vn < 0.0f) {
                            float jImpulse = -(1.0f + RESTITUTION) * vn / (1.0f / circles[i].m + 1.0f / circles[j].m);
                            Vector2 impulse = Vector2Scale(n, jImpulse);
                            circles[i].v = Vector2Subtract(circles[i].v, Vector2Scale(impulse, 1.0f / circles[i].m));
                            circles[j].v = Vector2Add(circles[j].v, Vector2Scale(impulse, 1.0f / circles[j].m));

                            Vector2 tangent = { -n.y, n.x };
                            float vt = Vector2DotProduct(relV, tangent);
                            circles[i].angVel += (vt / fmax(circles[i].r, 12.0f)) * 0.08f;
                            circles[j].angVel -= (vt / fmax(circles[j].r, 12.0f)) * 0.08f;

                            float imp = fabsf(vn);
                            if (imp > 85.0f) {
                                float sq = fmin(0.22f, imp / 1450.0f);
                                circles[i].squash = fmax(circles[i].squash, sq);
                                circles[j].squash = fmax(circles[j].squash, sq);
                                if (imp > maxImpact) {
                                    maxImpact = imp;
                                    maxImpactLvl = std::max(circles[i].lvl, circles[j].lvl);
                                }
                            }
                        }
                    }
                }
            }
        }

        if (maxImpact > 85.0f) {
            PlayCollisionSfxJS(maxImpact, maxImpactLvl);
        }

        circles.erase(std::remove_if(circles.begin(), circles.end(), [](const Circle& c) { return c.dead; }), circles.end());

        for (const auto& m : merges) {
            combo++;
            comboTimer = 1.15f;
            int pts = m.nextLvl * m.nextLvl * 10 * combo;
            score += pts;

            Color mCol = LVL_C[std::min(m.nextLvl - 1, 9)];
            SpawnParticles(m.p, mCol, 18 + m.nextLvl * 3, 1.0f + m.nextLvl * 0.06f);
            SpawnShockwave(m.p, LVL_R[std::min(m.nextLvl, 9)] * 2.5f + 40.0f, mCol, 0.42f + m.nextLvl * 0.03f);
            AddText(m.p, "+" + std::to_string(pts) + (combo > 1 ? " (x" + std::to_string(combo) + ")" : ""), mCol);

            if (m.nextLvl >= 6 || combo >= 3) {
                hitstopTimer = fmax(hitstopTimer, 0.038f);
            }
            if (m.nextLvl >= 7) {
                screenShake += (m.nextLvl - 6) * 4.5f;
            }

            if (m.nextLvl < 10) {
                PlayMergeSfxJS(m.nextLvl, combo);
                Vector2 avgV = Vector2Scale(Vector2Add(m.v1, m.v2), 0.5f);
                avgV.y -= 250.0f;
                circles.push_back({
                    m.p, avgV, m.nextLvl, LVL_R[m.nextLvl], LVL_R[m.nextLvl] * LVL_R[m.nextLvl],
                    false, 0.25f, 0.0f, GetRandomValue(-20, 20) * 0.08f, 0.28f, 0.95f
                });
            } else {
                PlaySupernovaSfxJS();
                hitstopTimer = 0.065f;
                screenShake += 22.0f;
                score += 10000;
                AddText(m.p, "SUPERNOVA! +10000", WHITE);
                SpawnParticles(m.p, WHITE, 64, 1.6f);
                SpawnShockwave(m.p, 380.0f, NEON_CYAN, 0.75f);
            }
        }
    }

    void DrawOrbSDF(Vector2 p, float r, int lvl, float scale, float angle, float squash, float flash, bool emissiveOnly, float alpha = 1.0f) {
        float sr = r * scale;
        if (sr < 1.0f) return;
        float quadR = sr / 0.72f;
        float t = (float)GetTime();
        float fLvl = (float)lvl;
        float sqX = 1.0f + squash;
        float sqY = 1.0f - squash * 0.75f;
        float sqArr[2] = { sqX, sqY };
        float em = emissiveOnly ? 1.0f : 0.0f;

        BeginShaderMode(orbShader);
        SetShaderValue(orbShader, locOrbTime, &t, SHADER_UNIFORM_FLOAT);
        SetShaderValue(orbShader, locOrbLevel, &fLvl, SHADER_UNIFORM_FLOAT);
        SetShaderValue(orbShader, locOrbAngle, &angle, SHADER_UNIFORM_FLOAT);
        SetShaderValue(orbShader, locOrbRadius, &sr, SHADER_UNIFORM_FLOAT);
        SetShaderValue(orbShader, locOrbSquash, sqArr, SHADER_UNIFORM_VEC2);
        SetShaderValue(orbShader, locOrbFlash, &flash, SHADER_UNIFORM_FLOAT);
        SetShaderValue(orbShader, locOrbEmissive, &em, SHADER_UNIFORM_FLOAT);

        Color col = Fade(LVL_C[lvl], alpha);
        DrawTexturePro(
            whiteTex,
            { 0.0f, 0.0f, 1.0f, 1.0f },
            { p.x - quadR, p.y - quadR, quadR * 2.0f, quadR * 2.0f },
            { 0.0f, 0.0f },
            0.0f,
            col
        );
        EndShaderMode();
    }

    void DrawEmissiveScene(Vector2 camOff, float boxX, float boxY) {
        for (const auto& c : circles) {
            DrawOrbSDF(Vector2Add(c.p, camOff), c.r, c.lvl, c.scaleAnim, c.angle, c.squash, c.flash, true, 1.0f);
        }
        if (state == PLAYING && dropTimer <= 0.0f) {
            float hoverX = Clamp(vMouse.x, boxX + LVL_R[currentLvl] + 5, boxX + BOX_W - LVL_R[currentLvl] - 5);
            DrawOrbSDF({ hoverX + camOff.x, boxY - LVL_R[currentLvl] + camOff.y - 12 }, LVL_R[currentLvl], currentLvl, 1.0f, (float)GetTime() * 0.8f, 0.0f, 0.1f, true, 1.0f);
        }

        BeginBlendMode(BLEND_ADDITIVE);
        for (const auto& sw : shockwaves) {
            float a = Clamp(sw.life / sw.maxLife, 0.0f, 1.0f);
            DrawRing(Vector2Add(sw.p, camOff), fmax(0.0f, sw.r - 5.0f * a), sw.r, 0.0f, 360.0f, 36, Fade(sw.c, a * 0.75f));
        }
        for (const auto& p : particles) {
            float a = Clamp(p.life / p.maxLife, 0.0f, 1.0f);
            Vector2 pos = Vector2Add(p.p, camOff);
            DrawCircleV(pos, p.r * a * 1.35f, Fade(p.c, a * 0.85f));
        }
        EndBlendMode();
    }

    void DrawReactiveBox(Vector2 camOff, float boxX, float boxY) {
        float t = (float)GetTime();
        float res[2] = { BOX_W, BOX_H };
        float dangerNorm = Clamp(dangerTimer / 2.0f, 0.0f, 1.0f);
        SetShaderValue(bgShader, locBgTime, &t, SHADER_UNIFORM_FLOAT);
        SetShaderValue(bgShader, locBgRes, res, SHADER_UNIFORM_VEC2);
        SetShaderValue(bgShader, locBgDanger, &dangerNorm, SHADER_UNIFORM_FLOAT);

        for (int i = 0; i < 4; i++) {
            float w[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            if (i < (int)shockwaves.size()) {
                const auto& sw = shockwaves[shockwaves.size() - 1 - i];
                w[0] = (sw.p.x - boxX) / BOX_W;
                w[1] = (sw.p.y - boxY) / BOX_H;
                w[2] = sw.r / BOX_H;
                w[3] = Clamp(sw.life / sw.maxLife, 0.0f, 1.0f);
            }
            SetShaderValue(bgShader, locBgWave[i], w, SHADER_UNIFORM_VEC4);
        }

        BeginShaderMode(bgShader);
        DrawTexturePro(
            whiteTex,
            { 0.0f, 0.0f, 1.0f, 1.0f },
            { boxX + camOff.x, boxY + camOff.y, BOX_W, BOX_H },
            { 0.0f, 0.0f },
            0.0f,
            WHITE
        );
        EndShaderMode();
    }

    void Draw() {
        float boxX = GetBoxX();
        float boxY = GetBoxY();
        float dangerY = GetDangerY();

        Vector2 camOff = { 0, 0 };
        if (screenShake > 0.0f) {
            camOff.x = GetRandomValue(-100, 100) * 0.01f * screenShake;
            camOff.y = GetRandomValue(-100, 100) * 0.01f * screenShake;
        }

        if (bloomEnabled) {
            BeginTextureMode(bloomA);
            ClearBackground({ 0, 0, 0, 0 });
            Camera2D qCam = { 0 };
            qCam.zoom = (float)bloomW / (float)scrW;
            BeginMode2D(qCam);
            DrawEmissiveScene(camOff, boxX, boxY);
            EndMode2D();
            EndTextureMode();

            float dirH[2] = { 1.0f / (float)bloomW, 0.0f };
            BeginTextureMode(bloomB);
            ClearBackground({ 0, 0, 0, 0 });
            BeginShaderMode(blurShader);
            SetShaderValue(blurShader, locBlurDir, dirH, SHADER_UNIFORM_VEC2);
            DrawTexturePro(
                bloomA.texture,
                { 0.0f, 0.0f, (float)bloomA.texture.width, (float)-bloomA.texture.height },
                { 0.0f, 0.0f, (float)bloomW, (float)bloomH },
                { 0.0f, 0.0f }, 0.0f, WHITE
            );
            EndShaderMode();
            EndTextureMode();

            float dirV[2] = { 0.0f, 1.0f / (float)bloomH };
            BeginTextureMode(bloomA);
            ClearBackground({ 0, 0, 0, 0 });
            BeginShaderMode(blurShader);
            SetShaderValue(blurShader, locBlurDir, dirV, SHADER_UNIFORM_VEC2);
            DrawTexturePro(
                bloomB.texture,
                { 0.0f, 0.0f, (float)bloomB.texture.width, (float)-bloomB.texture.height },
                { 0.0f, 0.0f, (float)bloomW, (float)bloomH },
                { 0.0f, 0.0f }, 0.0f, WHITE
            );
            EndShaderMode();
            EndTextureMode();
        }

        BeginTextureMode(target);
        ClearBackground(BG_COLOR);

        DrawRectangleRounded({ boxX + camOff.x - 5, boxY + camOff.y - 5, BOX_W + 10, BOX_H + 10 }, 0.04f, 8, BOX_COLOR);
        DrawReactiveBox(camOff, boxX, boxY);
        DrawRectangleLinesEx({ boxX + camOff.x - 2, boxY + camOff.y - 2, BOX_W + 4, BOX_H + 4 }, 2.0f, Fade(NEON_CYAN, 0.45f));

        float dangerAlpha = 0.4f + 0.45f * sinf((float)GetTime() * (dangerTimer > 0.0f ? 12.0f : 4.0f));
        for (float dx = 0.0f; dx < BOX_W; dx += 24.0f) {
            float segEnd = fmin(dx + 14.0f, BOX_W);
            DrawLineEx({ boxX + dx + camOff.x, dangerY + camOff.y }, { boxX + segEnd + camOff.x, dangerY + camOff.y }, dangerTimer > 0.0f ? 3.0f : 2.0f, Fade(RED, dangerAlpha));
        }

        if (dangerTimer > 0.0f) {
            float prog = Clamp(dangerTimer / 2.0f, 0.0f, 1.0f);
            DrawRectangle((int)(boxX + camOff.x), (int)(dangerY + camOff.y - 8), (int)(BOX_W * prog), 4, RED);
        }

        if (state == PLAYING && dropTimer <= 0.0f) {
            float hoverX = Clamp(vMouse.x, boxX + LVL_R[currentLvl] + 5, boxX + BOX_W - LVL_R[currentLvl] - 5);
            float ghostY = ComputeGhostY(hoverX, LVL_R[currentLvl]);
            Color curCol = LVL_C[currentLvl];
            for (float ly = boxY; ly < ghostY - LVL_R[currentLvl]; ly += 18.0f) {
                float segEnd = fmin(ly + 9.0f, ghostY - LVL_R[currentLvl]);
                DrawLineEx({ hoverX + camOff.x, ly + camOff.y }, { hoverX + camOff.x, segEnd + camOff.y }, 2.0f, Fade(curCol, 0.38f));
            }
            DrawRing({ hoverX + camOff.x, ghostY + camOff.y }, LVL_R[currentLvl] - 2.0f, LVL_R[currentLvl], 0.0f, 360.0f, 32, Fade(curCol, 0.32f));
        }

        for (const auto& c : circles) {
            DrawOrbSDF(Vector2Add(c.p, camOff), c.r, c.lvl, c.scaleAnim, c.angle, c.squash, c.flash, false, 1.0f);
        }
        if (state == PLAYING && dropTimer <= 0.0f) {
            float hoverX = Clamp(vMouse.x, boxX + LVL_R[currentLvl] + 5, boxX + BOX_W - LVL_R[currentLvl] - 5);
            DrawOrbSDF({ hoverX + camOff.x, boxY - LVL_R[currentLvl] + camOff.y - 12 }, LVL_R[currentLvl], currentLvl, 1.0f, (float)GetTime() * 0.8f, 0.0f, 0.08f, false, 1.0f);
        }

        BeginBlendMode(BLEND_ADDITIVE);
        for (const auto& sw : shockwaves) {
            float a = Clamp(sw.life / sw.maxLife, 0.0f, 1.0f);
            DrawRing(Vector2Add(sw.p, camOff), fmax(0.0f, sw.r - 4.0f * a), sw.r, 0.0f, 360.0f, 36, Fade(sw.c, a * 0.75f));
        }
        for (const auto& p : particles) {
            float a = Clamp(p.life / p.maxLife, 0.0f, 1.0f);
            Vector2 pos = Vector2Add(p.p, camOff);
            Vector2 tail = Vector2Subtract(pos, Vector2Scale(p.v, 0.025f));
            DrawLineEx(pos, tail, p.r * a * 0.9f, Fade(p.c, a * 0.6f));
            DrawCircleV(pos, p.r * a, Fade(WHITE, a * 0.7f));
            DrawCircleV(pos, p.r * a * 1.4f, Fade(p.c, a * 0.55f));
        }
        if (bloomEnabled) {
            DrawTexturePro(
                bloomA.texture,
                { 0.0f, 0.0f, (float)bloomA.texture.width, (float)-bloomA.texture.height },
                { 0.0f, 0.0f, (float)scrW, (float)scrH },
                { 0.0f, 0.0f }, 0.0f, Fade(WHITE, 0.85f)
            );
        }
        EndBlendMode();

        for (const auto& t : texts) {
            font.DrawDynamic(t.text, t.p.x + camOff.x, t.p.y + camOff.y, 22, Fade(t.c, t.life / t.maxLife), true, true);
        }

        font.Draw("SCORE:", 24, topPad + 14.0f, 26, Fade(WHITE, 0.75f), false, true);
        font.DrawDynamic(std::to_string(score), 132, topPad + 14.0f, 28, WHITE, false, true);
        font.Draw("HIGH:", 24, topPad + 50.0f, 19, GRAY, false, false);
        font.DrawDynamic(std::to_string(highScore), 86, topPad + 50.0f, 19, Fade(WHITE, 0.8f), false, false);

        Rectangle muteRect = GetMuteBtnRect();
        bool muted = IsAudioMutedJS() != 0;
        DrawRectangleRounded(muteRect, 0.35f, 6, muted ? Fade(RED, 0.18f) : Fade(NEON_CYAN, 0.14f));
        DrawRectangleRoundedLines(muteRect, 0.35f, 6, muted ? Fade(RED, 0.65f) : Fade(NEON_CYAN, 0.65f));
        font.Draw(muted ? "SFX OFF" : "SFX ON", muteRect.x + muteRect.width * 0.5f, muteRect.y + 8.0f, 15, muted ? RED : NEON_CYAN, true, true);

        font.Draw("NEXT", 720 - 125, topPad + 18.0f, 20, WHITE, false, true);
        DrawOrbSDF({ 720 - 65.0f, topPad + 62.0f }, LVL_R[nextLvl] * 0.45f, nextLvl, 1.0f, (float)GetTime() * 0.6f, 0.0f, 0.0f, false, 1.0f);

        if (!isPortrait) {
            float panelX = 720.0f;
            float panelW = 300.0f;
            DrawRectangle((int)panelX, 0, (int)panelW, scrH, PANEL_BG);
            DrawLine((int)panelX, 0, (int)panelX, scrH, Fade(NEON_CYAN, 0.5f));

            font.Draw("GLOBAL NETWORK", panelX + 25, topPad + 36.0f, 20, NEON_CYAN, false, true);
            DrawLine((int)panelX + 25, (int)(topPad + 65.0f), (int)(panelX + panelW - 25), (int)(topPad + 65.0f), Fade(NEON_CYAN, 0.3f));

            font.Draw("Total Players", panelX + 25, topPad + 88.0f, 18, GRAY, false, false);
            font.DrawDynamic(std::to_string(GetTotalPlayersJS()), panelX + 25, topPad + 115.0f, 42, WHITE, false, true);

            font.Draw("Recent Players", panelX + 25, topPad + 195.0f, 18, GRAY, false, false);
            for (int i = 0; i < 5; i++) {
                char nameBuf[32] = { 0 };
                GetRecentPlayerJS(i, nameBuf, 32);
                font.Draw(nameBuf, panelX + 25, topPad + 232.0f + (i * 36), 20, WHITE, false, false);
            }

            font.Draw("A Sabtain Ali production", 360.0f, scrH - bottomPad - 36.0f, 18, Fade(WHITE, 0.45f), true, false);
        } else {
            float panelY = boxY + BOX_H + 24.0f;
            float availH = scrH - panelY - bottomPad;
            DrawRectangle(0, (int)panelY, scrW, scrH - (int)panelY, PANEL_BG);
            DrawLine(0, (int)panelY, scrW, (int)panelY, Fade(NEON_CYAN, 0.5f));

            font.Draw("GLOBAL NETWORK", 40, panelY + 18.0f, 20, NEON_CYAN, false, true);
            font.Draw("Total Players", 40, panelY + 54.0f, 18, GRAY, false, false);
            font.DrawDynamic(std::to_string(GetTotalPlayersJS()), 40, panelY + 82.0f, 44, WHITE, false, true);

            font.Draw("Recent Players", 340, panelY + 18.0f, 18, GRAY, false, false);
            int maxRows = (availH > 260.0f) ? 5 : 4;
            for (int i = 0; i < maxRows; i++) {
                char nameBuf[32] = { 0 };
                GetRecentPlayerJS(i, nameBuf, 32);
                font.Draw(nameBuf, 340, panelY + 50.0f + (i * 32), 20, WHITE, false, false);
            }

            font.Draw("A Sabtain Ali production", scrW * 0.5f, scrH - bottomPad - 34.0f, 18, Fade(WHITE, 0.45f), true, false);
        }

        float overlayH = isPortrait ? (boxY + BOX_H + 24.0f) : (float)scrH;
        Color overlayBg = Fade(BLACK, 0.75f);

        if (state == TITLE) {
            DrawRectangle(0, 0, 720, (int)overlayH, overlayBg);
            font.Draw("NEON SHAPE-MERGE", 360.0f, boxY + 310.0f, 42, NEON_CYAN, true, true);
            font.Draw("TAP TO START", 360.0f, boxY + 390.0f, 22, WHITE, true, true);
        } else if (state == GAMEOVER) {
            DrawRectangle(0, 0, 720, (int)overlayH, overlayBg);
            font.Draw("GAME OVER", 360.0f, boxY + 280.0f, 48, RED, true, true);
            font.Draw("FINAL SCORE", 360.0f, boxY + 352.0f, 22, GRAY, true, true);
            font.DrawDynamic(std::to_string(score), 360.0f, boxY + 386.0f, 36, NEON_CYAN, true, true);
            font.Draw("TAP TO RESTART", 360.0f, boxY + 450.0f, 20, WHITE, true, false);
        }

        EndTextureMode();
    }
};

Game* game = nullptr;

void UpdateDrawFrame() {
    game->Update();
    game->Draw();

    BeginDrawing();
    ClearBackground(BG_COLOR);
    float scale = fmin((float)GetScreenWidth() / game->scrW, (float)GetScreenHeight() / game->scrH);

    DrawTexturePro(game->target.texture,
        { 0.0f, 0.0f, (float)game->target.texture.width, (float)-game->target.texture.height },
        { (GetScreenWidth() - ((float)game->scrW * scale)) * 0.5f, (GetScreenHeight() - ((float)game->scrH * scale)) * 0.5f, (float)game->scrW * scale, (float)game->scrH * scale },
        { 0, 0 }, 0.0f, WHITE);

    EndDrawing();
}

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(1020, 960, "Neon Shape-Merge");
    SetTargetFPS(60);

    game = new Game();

#if defined(PLATFORM_WEB)
    emscripten_set_main_loop(UpdateDrawFrame, 0, 1);
#else
    while (!WindowShouldClose()) {
        UpdateDrawFrame();
    }
#endif

    delete game;
    CloseWindow();
    return 0;
}
