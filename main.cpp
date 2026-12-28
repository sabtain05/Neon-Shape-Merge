#include "raylib.h"
#include "raymath.h"
#include <vector>
#include <string>
#include <unordered_map>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <cstdio>
#include <cstdint>
#include <ctime>
#include <sstream>

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

constexpr float BOX_W = 600.0f;
constexpr float BOX_H = 750.0f;
constexpr float GRAVITY = 2000.0f;
constexpr float FIXED_DT = 1.0f / 120.0f;
constexpr int SUBSTEPS = 8;
constexpr float RESTITUTION = 0.2f;
constexpr float FRICTION = 0.99f;
constexpr float DROP_CD = 0.45f;

const Color BG_COLOR = { 10, 15, 30, 255 };
const Color PANEL_BG = { 15, 20, 40, 255 };
const Color BOX_COLOR = { 40, 60, 100, 255 };
const Color NEON_CYAN = { 0, 255, 255, 255 };
const Color NEON_GOLD = { 255, 215, 0, 255 };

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

    vec2 gUv = (uv + disp) * vec2(12.0, 15.0);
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

    vec2 gUv = (uv + disp) * vec2(12.0, 15.0);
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

EM_JS(int, IsModalOpenJS, (), {
    return window.neonModalOpen ? 1 : 0;
});

EM_JS(void, OpenNameModalJS, (), {
    if (window.openNameModal) window.openNameModal(true);
});

EM_JS(int, GetUtcDateSeedJS, (), {
    var d = new Date();
    return d.getUTCFullYear() * 10000 + (d.getUTCMonth() + 1) * 100 + d.getUTCDate();
});

EM_JS(int, GetBoardCountJS, (int isDaily), {
    var arr = isDaily ? window.globalDailyBoard : window.globalClassicBoard;
    return arr ? arr.length : 0;
});

EM_JS(int, GetBoardEntryJS, (int isDaily, int index, char* nameBuf, int maxLen, int* outIsSelf), {
    var arr = isDaily ? window.globalDailyBoard : window.globalClassicBoard;
    var name = "";
    var score = 0;
    var isSelf = 0;
    if (arr && arr.length > index) {
        name = arr[index].name || "";
        score = arr[index].score || 0;
        if (window.neonPlayerId && arr[index].id === window.neonPlayerId) isSelf = 1;
    }
    for (var i = 0; i < name.length && i < maxLen - 1; i++) {
        HEAP8[nameBuf + i] = name.charCodeAt(i);
    }
    HEAP8[nameBuf + Math.min(name.length, maxLen - 1)] = 0;
    HEAP32[outIsSelf >> 2] = isSelf;
    return score;
});

EM_JS(void, GetTickerEntryJS, (int index, char* buf, int maxLen), {
    var txt = "";
    if (window.globalTicker && window.globalTicker.length > index) {
        txt = window.globalTicker[index] || "";
    }
    for (var i = 0; i < txt.length && i < maxLen - 1; i++) {
        HEAP8[buf + i] = txt.charCodeAt(i);
    }
    HEAP8[buf + Math.min(txt.length, maxLen - 1)] = 0;
});

EM_JS(void, SubmitScoreJS, (int isDaily, int score), {
    if (window.submitLeaderboardScore) window.submitLeaderboardScore(isDaily !== 0, score);
});

EM_JS(void, PushMergeTickerJS, (int tier), {
    if (window.pushMergeTicker) window.pushMergeTicker(tier);
});

EM_JS(void, SaveStorageJS, (const char* keyPtr, const char* valPtr), {
    try {
        localStorage.setItem(UTF8ToString(keyPtr), UTF8ToString(valPtr));
    } catch (e) {}
});

EM_JS(int, LoadStorageJS, (const char* keyPtr, char* outBuf, int maxLen), {
    try {
        var v = localStorage.getItem(UTF8ToString(keyPtr));
        if (!v) return 0;
        var len = Math.min(v.length, maxLen - 1);
        for (var i = 0; i < len; i++) {
            HEAP8[outBuf + i] = v.charCodeAt(i);
        }
        HEAP8[outBuf + len] = 0;
        return len;
    } catch (e) {
        return 0;
    }
});

EM_JS(void, RemoveStorageJS, (const char* keyPtr), {
    try {
        localStorage.removeItem(UTF8ToString(keyPtr));
    } catch (e) {}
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

EM_JS(void, PlaySwapSfxJS, (), {
    if (window.NeonAudio) window.NeonAudio.playSwap();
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
int IsModalOpenJS() { return 0; }
void OpenNameModalJS() {}
int GetUtcDateSeedJS() {
    std::time_t now = std::time(nullptr);
    std::tm* g = std::gmtime(&now);
    return (g->tm_year + 1900) * 10000 + (g->tm_mon + 1) * 100 + g->tm_mday;
}
int GetBoardCountJS(int) { return 5; }
int GetBoardEntryJS(int, int index, char* nameBuf, int maxLen, int* outIsSelf) {
    static const char* names[5] = { "Sabtain05", "NeonKing", "ShapeMaster", "OrbForge", "Player_992" };
    static const int scores[5] = { 18420, 14100, 11250, 8940, 6210 };
    if (index < 0 || index >= 5) { nameBuf[0] = 0; *outIsSelf = 0; return 0; }
    snprintf(nameBuf, maxLen, "%s", names[index]);
    *outIsSelf = (index == 0) ? 1 : 0;
    return scores[index];
}
void GetTickerEntryJS(int index, char* buf, int maxLen) {
    static const char* items[3] = { "Sabtain05 forged Tier 9!", "NeonKing forged Tier 8!", "Maya hit SUPERNOVA!" };
    if (index >= 0 && index < 3) snprintf(buf, maxLen, "%s", items[index]);
    else buf[0] = 0;
}
void SubmitScoreJS(int, int) {}
void PushMergeTickerJS(int) {}
void SaveStorageJS(const char* key, const char* val) {
    std::ofstream f(std::string(key) + ".dat");
    if (f.is_open()) f << val;
}
int LoadStorageJS(const char* key, char* outBuf, int maxLen) {
    std::ifstream f(std::string(key) + ".dat");
    if (!f.is_open()) return 0;
    std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    int len = std::min((int)s.size(), maxLen - 1);
    for (int i = 0; i < len; i++) outBuf[i] = s[i];
    outBuf[len] = 0;
    return len;
}
void RemoveStorageJS(const char* key) {
    std::remove((std::string(key) + ".dat").c_str());
}
float GetSafeInsetTopJS() { return 0.0f; }
float GetSafeInsetBottomJS() { return 0.0f; }
void PlayDropSfxJS(int) {}
void PlaySwapSfxJS() {}
void PlayCollisionSfxJS(float, int) {}
void PlayMergeSfxJS(int, int) {}
void PlaySupernovaSfxJS() {}
void PlayGameOverSfxJS() {}
static int desktopMuted = 0;
int IsAudioMutedJS() { return desktopMuted; }
int ToggleAudioMuteJS() { desktopMuted = desktopMuted ? 0 : 1; return desktopMuted; }
#endif

struct Xoshiro128 {
    uint32_t s[4] = { 0x12345678u, 0x9ABCDEF0u, 0xFEDCBA98u, 0x76543210u };

    static uint32_t SplitMix32(uint32_t& x) {
        uint32_t z = (x += 0x9E3779B9u);
        z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
        z = (z ^ (z >> 13)) * 0xC2B2AE35u;
        return z ^ (z >> 16);
    }

    static uint32_t RotL(uint32_t x, int k) {
        return (x << k) | (x >> (32 - k));
    }

    void Seed(uint32_t seed) {
        uint32_t x = seed;
        for (int i = 0; i < 4; i++) s[i] = SplitMix32(x);
    }

    uint32_t Next() {
        uint32_t res = RotL(s[0] + s[3], 7) + s[0];
        uint32_t t = s[1] << 9;
        s[2] ^= s[0];
        s[3] ^= s[1];
        s[1] ^= s[2];
        s[0] ^= s[3];
        s[2] ^= t;
        s[3] = RotL(s[3], 11);
        return res;
    }

    int NextInt(int lo, int hi) {
        uint32_t span = (uint32_t)(hi - lo + 1);
        return lo + (int)(Next() % span);
    }
};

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
        (void)ch; (void)size; (void)bold;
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

    void DrawDynamic(const std::string& text, float x, float y, int size, Color color, bool center = false, bool bold = false, bool rightAlign = false) {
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
        float curX = rightAlign ? (x - totalW) : (center ? (x - totalW * 0.5f) : x);
        for (size_t i = 0; i < glyphs.size(); i++) {
            Texture2D g = glyphs[i];
            float drawY = y - (g.height - size) * 0.5f;
            DrawTexture(g, (int)(curX - 4.0f), (int)drawY, color);
            curX += fmax(2.0f, (float)g.width - 7.0f);
        }
#else
        (void)bold;
        int w = MeasureText(text.c_str(), size);
        float drawX = rightAlign ? (x - w) : (center ? (x - w * 0.5f) : x);
        DrawText(text.c_str(), (int)drawX, (int)y, size, color);
#endif
    }

    void Draw(const std::string& text, float x, float y, int size, Color color, bool center = false, bool bold = false) {
        if (text.empty()) return;
#if defined(PLATFORM_WEB)
        std::string key = std::to_string(size) + (bold ? "B:" : "R:") + text;
        auto it = cache.find(key);
        if (it == cache.end()) {
            if (cache.size() > 360) Clear();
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
        (void)bold;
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
    bool armed;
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
    bool isDailyMode = false;
    int activeDaySeed = 0;
    Xoshiro128 rng;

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
    // Widescreen (16:9-ish) layout: playfield centred with HUD panels on both sides, so the
    // whole game fits a short landscape iframe (e.g. CrazyGames 800x450) with legible text.
    bool isWide = false;
    int lastWinW = 0;
    int lastWinH = 0;
    float topPad = 0.0f;
    float bottomPad = 0.0f;
    Vector2 vMouse = { 360.0f, 300.0f };
    bool wasTouching = false;
    bool ignoreTouchRelease = false;

    bool bloomEnabled = true;
    float frameTimes[30] = { 0 };
    int frameIdx = 0;
    int frameCount = 0;

    int currentLvl = 0;
    int nextLvl = 0;
    int queuedAfterNext = -1;
    int holdLvl = -1;
    int maxTierReached = 0;

    float dropTimer = 0.0f;
    float hitstopTimer = 0.0f;
    int score = 0;
    int highScoreClassic = 0;
    int highScoreDaily = 0;
    int combo = 0;
    float comboTimer = 0.0f;
    float dangerGlow = 0.0f;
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

        activeDaySeed = GetUtcDateSeedJS();
        UpdateViewportMetrics(true);
        LoadScores();
        SeedForMode();
        currentLvl = rng.NextInt(0, 4);
        nextLvl = rng.NextInt(0, 4);

        if (LoadBoardState()) {
            state = PLAYING;
        }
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

    int& ActiveHighScore() {
        return isDailyMode ? highScoreDaily : highScoreClassic;
    }

    std::string BoardStorageKey() const {
        return isDailyMode ? "neon_board_daily" : "neon_board_classic";
    }

    void SeedForMode() {
        activeDaySeed = GetUtcDateSeedJS();
        if (isDailyMode) {
            rng.Seed((uint32_t)activeDaySeed ^ 0x51A7F3C1u);
        } else {
            rng.Seed((uint32_t)std::time(nullptr) ^ (uint32_t)(GetTime() * 100000.0) ^ 0x9E3779B9u);
        }
    }

    static constexpr int WIDE_W = 1600;
    static constexpr int WIDE_H = 860;
    static constexpr float WIDE_PANEL_W = 470.0f;

    void UpdateViewportMetrics(bool forceInit = false) {
        int winW = GetScreenWidth();
        int winH = GetScreenHeight();
        if (winW <= 0 || winH <= 0) return;

#if defined(PLATFORM_WEB)
        // Raylib's EmscriptenResizeCallback updates CORE.Window.screen without calling
        // glfwSetWindowSize, leaving GLFW.active.width/height stale and skewing mouse coordinates.
        if (winW != lastWinW || winH != lastWinH) {
            lastWinW = winW;
            lastWinH = winH;
            SetWindowSize(winW, winH);
        }
#endif

        float oldBoxX = GetBoxX();
        float oldBoxY = GetBoxY();

        bool nowPortrait = winH > winW;
        bool nowWide = !nowPortrait && (float)winW >= (float)winH * 1.25f;
        int newW = nowPortrait ? 720 : (nowWide ? WIDE_W : 1020);
        int newH = nowWide ? WIDE_H : 960;

        if (nowPortrait) {
            float aspect = (float)winH / (float)winW;
            newH = (int)Clamp(720.0f * aspect, 1180.0f, 1640.0f);
        }

        float scale = fmin((float)winW / newW, (float)winH / newH);
        topPad = Clamp(GetSafeInsetTopJS() / fmax(scale, 0.1f), 0.0f, 90.0f);
        bottomPad = Clamp(GetSafeInsetBottomJS() / fmax(scale, 0.1f), 0.0f, 70.0f);

        if (forceInit || nowPortrait != isPortrait || nowWide != isWide || newW != scrW || abs(newH - scrH) > 8) {
            isPortrait = nowPortrait;
            isWide = nowWide;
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

        // Keep the simulation attached to the playfield if its origin moved (layout switch / safe-area change).
        Vector2 shift = { GetBoxX() - oldBoxX, GetBoxY() - oldBoxY };
        if (!forceInit && (shift.x != 0.0f || shift.y != 0.0f)) {
            for (auto& c : circles) c.p = Vector2Add(c.p, shift);
            for (auto& p : particles) p.p = Vector2Add(p.p, shift);
            for (auto& sw : shockwaves) sw.p = Vector2Add(sw.p, shift);
            for (auto& t : texts) t.p = Vector2Add(t.p, shift);
            vMouse = Vector2Add(vMouse, shift);
        }
    }

    float GetBoxX() const { return isWide ? ((float)WIDE_W - BOX_W) * 0.5f : (720.0f - BOX_W) * 0.5f; }
    float GetBoxY() const { return topPad + (isWide ? 40.0f : 122.0f); }
    float GetDangerY() const { return GetBoxY() + 88.0f; }
    float GetPlayCenterX() const { return GetBoxX() + BOX_W * 0.5f; }

    // Wide layout: left HUD panel spans x = [0, 470], right network panel spans [1130, 1600].
    float WideL() const { return 40.0f; }
    float WideR() const { return (float)WIDE_W - WIDE_PANEL_W + 40.0f; }

    Rectangle GetModeBtnRect() const {
        if (isWide) return { WideL(), topPad + 496.0f, 185.0f, 60.0f };
        return { 296.0f, topPad + 14.0f, 106.0f, 32.0f };
    }
    Rectangle GetMuteBtnRect() const {
        if (isWide) return { WideL() + 205.0f, topPad + 496.0f, 185.0f, 60.0f };
        return { 410.0f, topPad + 14.0f, 88.0f, 32.0f };
    }
    Rectangle GetRestartBtnRect() const {
        if (isWide) return { WideL(), topPad + 572.0f, 185.0f, 60.0f };
        return { 296.0f, topPad + 54.0f, 106.0f, 32.0f };
    }
    Rectangle GetNameBtnRect() const {
        if (isWide) return { WideL() + 205.0f, topPad + 572.0f, 185.0f, 60.0f };
        return { 410.0f, topPad + 54.0f, 88.0f, 32.0f };
    }
    Rectangle GetHoldBtnRect() const {
        if (isWide) return { WideL(), topPad + 312.0f, 185.0f, 164.0f };
        return { 516.0f, topPad + 12.0f, 84.0f, 82.0f };
    }
    Rectangle GetNextBoxRect() const {
        if (isWide) return { WideL() + 205.0f, topPad + 312.0f, 185.0f, 164.0f };
        return { 610.0f, topPad + 12.0f, 84.0f, 82.0f };
    }

    void LoadScores() {
        char buf[64] = { 0 };
        if (LoadStorageJS("neon_high_classic", buf, 64) > 0) {
            highScoreClassic = std::max(0, atoi(buf));
        }
        std::string dailyKey = "neon_high_daily_" + std::to_string(activeDaySeed);
        if (LoadStorageJS(dailyKey.c_str(), buf, 64) > 0) {
            highScoreDaily = std::max(0, atoi(buf));
        }
    }

    void SaveScores() {
        SaveStorageJS("neon_high_classic", std::to_string(highScoreClassic).c_str());
        std::string dailyKey = "neon_high_daily_" + std::to_string(activeDaySeed);
        SaveStorageJS(dailyKey.c_str(), std::to_string(highScoreDaily).c_str());
    }

    void SaveBoardState() {
        if (state != PLAYING) return;
        std::ostringstream oss;
        oss << activeDaySeed << "|" << score << "|" << currentLvl << "|" << nextLvl << "|"
            << holdLvl << "|" << queuedAfterNext << "|" << maxTierReached << "|"
            << rng.s[0] << "|" << rng.s[1] << "|" << rng.s[2] << "|" << rng.s[3] << "|"
            << circles.size() << "|";
        float boxX = GetBoxX();
        float boxY = GetBoxY();
        for (const auto& c : circles) {
            if (c.dead) continue;
            oss << (c.p.x - boxX) << "," << (c.p.y - boxY) << ","
                << c.v.x << "," << c.v.y << ","
                << c.lvl << "," << c.angle << "," << c.angVel << "," << (c.armed ? 1 : 0) << ";";
        }
        std::string key = BoardStorageKey();
        SaveStorageJS(key.c_str(), oss.str().c_str());
    }

    void ClearBoardState() {
        std::string key = BoardStorageKey();
        RemoveStorageJS(key.c_str());
    }

    bool LoadBoardState() {
        char buf[8192] = { 0 };
        std::string key = BoardStorageKey();
        if (LoadStorageJS(key.c_str(), buf, 8192) <= 0) return false;

        std::string data(buf);
        std::vector<std::string> parts;
        std::stringstream ss(data);
        std::string item;
        while (std::getline(ss, item, '|')) parts.push_back(item);
        if (parts.size() < 13) return false;

        int savedDay = atoi(parts[0].c_str());
        if (isDailyMode && savedDay != activeDaySeed) {
            ClearBoardState();
            return false;
        }

        int savedCount = atoi(parts[11].c_str());
        if (savedCount <= 0 || savedCount > 120) return false;

        circles.clear();
        float boxX = GetBoxX();
        float boxY = GetBoxY();
        std::stringstream cs(parts[12]);
        std::string entry;
        while (std::getline(cs, entry, ';')) {
            if (entry.empty()) continue;
            float rx = 0, ry = 0, vx = 0, vy = 0, ang = 0, angV = 0;
            int lvl = 0, armedInt = 1;
            if (sscanf(entry.c_str(), "%f,%f,%f,%f,%d,%f,%f,%d", &rx, &ry, &vx, &vy, &lvl, &ang, &angV, &armedInt) == 8) {
                if (lvl >= 0 && lvl < 10) {
                    circles.push_back({
                        { boxX + rx, boxY + ry },
                        { vx, vy },
                        lvl,
                        LVL_R[lvl],
                        LVL_R[lvl] * LVL_R[lvl],
                        false,
                        armedInt != 0,
                        1.0f,
                        ang,
                        angV,
                        0.0f,
                        0.0f
                    });
                }
            }
        }
        if (circles.empty()) return false;

        score = std::max(0, atoi(parts[1].c_str()));
        currentLvl = Clamp((float)atoi(parts[2].c_str()), 0.0f, 4.0f);
        nextLvl = Clamp((float)atoi(parts[3].c_str()), 0.0f, 4.0f);
        holdLvl = atoi(parts[4].c_str());
        if (holdLvl < -1 || holdLvl > 4) holdLvl = -1;
        queuedAfterNext = atoi(parts[5].c_str());
        if (queuedAfterNext < -1 || queuedAfterNext > 4) queuedAfterNext = -1;
        maxTierReached = Clamp((float)atoi(parts[6].c_str()), 0.0f, 9.0f);
        rng.s[0] = (uint32_t)strtoul(parts[7].c_str(), nullptr, 10);
        rng.s[1] = (uint32_t)strtoul(parts[8].c_str(), nullptr, 10);
        rng.s[2] = (uint32_t)strtoul(parts[9].c_str(), nullptr, 10);
        rng.s[3] = (uint32_t)strtoul(parts[10].c_str(), nullptr, 10);
        return true;
    }

    void AdvanceQueue() {
        currentLvl = nextLvl;
        if (queuedAfterNext >= 0) {
            nextLvl = queuedAfterNext;
            queuedAfterNext = -1;
        } else {
            nextLvl = rng.NextInt(0, 4);
        }
    }

    void DoHoldSwap() {
        if (state != PLAYING) return;
        PlaySwapSfxJS();
        if (holdLvl < 0) {
            holdLvl = currentLvl;
            AdvanceQueue();
        } else {
            int retrieved = holdLvl;
            holdLvl = -1;
            queuedAfterNext = nextLvl;
            nextLvl = currentLvl;
            currentLvl = retrieved;
        }
        SaveBoardState();
    }

    void SwitchMode(bool daily) {
        if (isDailyMode == daily) return;
        if (state == PLAYING) SaveBoardState();
        isDailyMode = daily;
        activeDaySeed = GetUtcDateSeedJS();
        LoadScores();
        particles.clear();
        shockwaves.clear();
        texts.clear();
        if (LoadBoardState()) {
            state = PLAYING;
        } else {
            Reset();
        }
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
        dangerGlow = 0.0f;
        dropTimer = 0.15f;
        hitstopTimer = 0.0f;
        screenShake = 0.0f;
        holdLvl = -1;
        queuedAfterNext = -1;
        maxTierReached = 0;
        state = PLAYING;
        SeedForMode();
        currentLvl = rng.NextInt(0, 4);
        nextLvl = rng.NextInt(0, 4);
        ClearBoardState();
    }

    void TriggerGameOver() {
        if (state == GAMEOVER) return;
        state = GAMEOVER;
        dangerGlow = 1.0f;
        screenShake = 14.0f;
        PlayGameOverSfxJS();
        ClearBoardState();
        if (score > ActiveHighScore()) {
            ActiveHighScore() = score;
            SaveScores();
        }
        if (score > 0) {
            SubmitScoreJS(isDailyMode ? 1 : 0, score);
        }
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
        return Clamp(bestY, boxY + 26.0f, boxY + BOX_H - r);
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

        if (IsModalOpenJS() != 0) return;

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

        if (IsKeyPressed(KEY_M)) ToggleAudioMuteJS();
        if (IsKeyPressed(KEY_D)) {
            SwitchMode(!isDailyMode);
            return;
        }

        Rectangle modeRect = GetModeBtnRect();
        Rectangle muteRect = GetMuteBtnRect();
        Rectangle restartRect = GetRestartBtnRect();
        Rectangle nameRect = GetNameBtnRect();
        Rectangle holdRect = GetHoldBtnRect();

        if (tapPressed && CheckCollisionPointRec(vMouse, muteRect)) {
            if (isTouching) ignoreTouchRelease = true;
            ToggleAudioMuteJS();
            return;
        }
        if (tapPressed && CheckCollisionPointRec(vMouse, modeRect)) {
            if (isTouching) ignoreTouchRelease = true;
            SwitchMode(!isDailyMode);
            return;
        }
        if (tapPressed && CheckCollisionPointRec(vMouse, nameRect)) {
            if (isTouching) ignoreTouchRelease = true;
            OpenNameModalJS();
            return;
        }
        if (tapPressed && CheckCollisionPointRec(vMouse, restartRect)) {
            if (isTouching) ignoreTouchRelease = true;
            Reset();
            return;
        }

        if (state == TITLE) {
            if (tapPressed || IsKeyPressed(KEY_SPACE)) {
                if (isTouching) ignoreTouchRelease = true;
                Reset();
            }
            return;
        }

        if (state == GAMEOVER) {
            if (tapPressed || IsKeyPressed(KEY_R)) {
                if (isTouching) ignoreTouchRelease = true;
                Reset();
            }
            return;
        }

        if (IsKeyPressed(KEY_R)) {
            Reset();
            return;
        }

        if (IsKeyPressed(KEY_H) || IsKeyPressed(KEY_C) || IsKeyPressed(KEY_LEFT_SHIFT) || IsMouseButtonPressed(MOUSE_RIGHT_BUTTON) || (tapPressed && CheckCollisionPointRec(vMouse, holdRect))) {
            if (isTouching) ignoreTouchRelease = true;
            DoHoldSwap();
            return;
        }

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

        bool onTopControls = CheckCollisionPointRec(vMouse, muteRect) || CheckCollisionPointRec(vMouse, modeRect) || CheckCollisionPointRec(vMouse, restartRect) || CheckCollisionPointRec(vMouse, nameRect) || CheckCollisionPointRec(vMouse, holdRect);
        float maxPlayY = boxY + BOX_H + 20.0f;
        bool inPlayZone = isWide
            ? (vMouse.x > WIDE_PANEL_W && vMouse.x < (float)WIDE_W - WIDE_PANEL_W)
            : (isPortrait ? (vMouse.y >= topPad + 95.0f && vMouse.y <= maxPlayY) : (vMouse.x < 720.0f && vMouse.y >= topPad + 95.0f));

        bool validTouchRelease = touchReleased && !ignoreTouchRelease;
        if (touchReleased) ignoreTouchRelease = false;

        bool triggerDrop = IsMouseButtonPressed(MOUSE_LEFT_BUTTON) || validTouchRelease;
        if (triggerDrop && dropTimer <= 0.0f && inPlayZone && !onTopControls) {
            circles.push_back({
                { hoverX, boxY + 26.0f },
                { 0, 0 },
                currentLvl,
                LVL_R[currentLvl],
                LVL_R[currentLvl] * LVL_R[currentLvl],
                false,
                false,
                0.0f,
                0.0f,
                GetRandomValue(-15, 15) * 0.05f,
                0.18f,
                0.25f
            });
            if (currentLvl > maxTierReached) maxTierReached = currentLvl;
            PlayDropSfxJS(currentLvl);
            dropTimer = DROP_CD;
            AdvanceQueue();
            SaveBoardState();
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

        float closestDist = 999.0f;
        bool hitRedLine = false;
        for (auto& c : circles) {
            if (c.scaleAnim < 1.0f) {
                c.scaleAnim += dt * 6.5f;
                if (c.scaleAnim > 1.0f) c.scaleAnim = 1.0f;
            }
            if (c.squash > 0.001f) c.squash *= expf(-12.0f * dt);
            else c.squash = 0.0f;

            if (c.flash > 0.001f) c.flash *= expf(-9.0f * dt);
            else c.flash = 0.0f;

            if (!c.dead) {
                if (!c.armed && (c.p.y - c.r > dangerY + 4.0f)) {
                    c.armed = true;
                }
                if (c.armed) {
                    float distToLine = (c.p.y - c.r) - dangerY;
                    if (distToLine < closestDist) closestDist = distToLine;
                    if (c.p.y - c.r <= dangerY) {
                        hitRedLine = true;
                    }
                }
            }
        }

        if (hitRedLine) {
            TriggerGameOver();
            return;
        }

        float targetGlow = Clamp(1.0f - closestDist / 120.0f, 0.0f, 1.0f);
        dangerGlow = Lerp(dangerGlow, targetGlow, dt * 8.0f);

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
                    c.armed = true;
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

                        circles[i].armed = true;
                        circles[j].armed = true;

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

        if (!merges.empty()) {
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
                    PushMergeTickerJS(m.nextLvl + 1);
                }

                if (m.nextLvl < 10) {
                    if (m.nextLvl > maxTierReached) maxTierReached = m.nextLvl;
                    PlayMergeSfxJS(m.nextLvl, combo);
                    Vector2 avgV = Vector2Scale(Vector2Add(m.v1, m.v2), 0.5f);
                    avgV.y -= 220.0f;
                    circles.push_back({
                        m.p, avgV, m.nextLvl, LVL_R[m.nextLvl], LVL_R[m.nextLvl] * LVL_R[m.nextLvl],
                        false, true, 0.25f, 0.0f, GetRandomValue(-20, 20) * 0.08f, 0.28f, 0.95f
                    });
                } else {
                    maxTierReached = 9;
                    PlaySupernovaSfxJS();
                    hitstopTimer = 0.065f;
                    screenShake += 22.0f;
                    score += 10000;
                    AddText(m.p, "SUPERNOVA! +10000", WHITE);
                    SpawnParticles(m.p, WHITE, 64, 1.6f);
                    SpawnShockwave(m.p, 380.0f, NEON_CYAN, 0.75f);
                }
            }

            if (score > ActiveHighScore()) {
                ActiveHighScore() = score;
                SaveScores();
                SubmitScoreJS(isDailyMode ? 1 : 0, score);
            }
            SaveBoardState();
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
            DrawOrbSDF({ hoverX + camOff.x, boxY + 26.0f + camOff.y }, LVL_R[currentLvl], currentLvl, 1.0f, (float)GetTime() * 0.8f, 0.0f, 0.1f, true, 1.0f);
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
        SetShaderValue(bgShader, locBgTime, &t, SHADER_UNIFORM_FLOAT);
        SetShaderValue(bgShader, locBgRes, res, SHADER_UNIFORM_VEC2);
        SetShaderValue(bgShader, locBgDanger, &dangerGlow, SHADER_UNIFORM_FLOAT);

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

    void DrawNextRival(float x, float y, int size = 14) {
        int count = GetBoardCountJS(isDailyMode ? 1 : 0);
        std::string rivalName;
        int rivalScore = 0;
        for (int i = count - 1; i >= 0; i--) {
            char nb[32] = { 0 };
            int isSelf = 0;
            int sc = GetBoardEntryJS(isDailyMode ? 1 : 0, i, nb, 32, &isSelf);
            if (!isSelf && sc > score) {
                rivalName = nb;
                rivalScore = sc;
                break;
            }
        }
        if (!rivalName.empty()) {
            if (isWide) {
                font.Draw("NEXT RIVAL: " + rivalName, x, y, size, NEON_GOLD, false, true);
                font.DrawDynamic("+" + std::to_string(rivalScore - score) + " to pass", x, y + size + 8.0f, size, Fade(NEON_GOLD, 0.85f), false, false);
            } else {
                std::string label = "RIVAL: +" + std::to_string(rivalScore - score) + " to pass " + rivalName;
                font.Draw(label, x, y, size, NEON_GOLD, false, true);
            }
        } else if (score > 0 && count > 0) {
            font.Draw("RANK #1 IN ARENA!", x, y, size, NEON_CYAN, false, true);
        }
    }

    void DrawEvolutionRing(float boxX, float boxY) {
        float ringY = boxY + BOX_H + 24.0f;
        float startX = boxX + 28.0f;
        float stepX = (BOX_W - 56.0f) / 9.0f;
        for (int i = 0; i < 10; i++) {
            float cx = startX + i * stepX;
            float r = 7.0f + i * 0.95f;
            float alpha = (i <= maxTierReached) ? 1.0f : 0.25f;
            DrawOrbSDF({ cx, ringY }, r, i, 1.0f, (float)GetTime() * (i <= maxTierReached ? 0.5f : 0.0f), 0.0f, 0.0f, false, alpha);
        }
    }

    // Widescreen HUD (logical 1600x860). Smallest text is 22 logical px so it stays >= 11 CSS px
    // even in an 800x450 iframe (scale 0.5). Left panel: score/queue/buttons. Right panel: network.
    void DrawWideHud(float boxX, float boxY) {
        const float L = WideL();
        const float R = WideR();
        const float panelW = WIDE_PANEL_W;
        const float rEdge = (float)WIDE_W - 40.0f;
        Color modeCol = isDailyMode ? NEON_GOLD : NEON_CYAN;

        DrawRectangle(0, 0, (int)panelW, scrH, Fade(PANEL_BG, 0.92f));
        DrawRectangle((int)(WIDE_W - panelW), 0, (int)panelW, scrH, Fade(PANEL_BG, 0.92f));
        DrawLine((int)panelW, 0, (int)panelW, scrH, Fade(NEON_CYAN, 0.45f));
        DrawLine((int)(WIDE_W - panelW), 0, (int)(WIDE_W - panelW), scrH, Fade(NEON_CYAN, 0.45f));

        // ---- Left panel ----
        font.Draw("NEON SHAPE-MERGE", L, topPad + 30.0f, 32, NEON_CYAN, false, true);
        font.Draw(isDailyMode ? "DAILY CHALLENGE" : "CLASSIC MODE", L, topPad + 72.0f, 22, Fade(modeCol, 0.85f), false, true);

        font.Draw("SCORE", L, topPad + 112.0f, 24, Fade(WHITE, 0.7f), false, true);
        font.DrawDynamic(std::to_string(score), L, topPad + 142.0f, 52, WHITE, false, true);
        font.Draw("HIGH:", L, topPad + 206.0f, 24, GRAY, false, false);
        font.DrawDynamic(std::to_string(ActiveHighScore()), L + 76.0f, topPad + 206.0f, 24, Fade(WHITE, 0.9f), false, true);
        DrawNextRival(L, topPad + 240.0f, 22);

        Rectangle holdRect = GetHoldBtnRect();
        DrawRectangleRounded(holdRect, 0.16f, 6, Fade(BG_COLOR, 0.9f));
        DrawRectangleRoundedLines(holdRect, 0.16f, 6, Fade(holdLvl >= 0 ? NEON_GOLD : NEON_CYAN, 0.7f));
        font.Draw(holdLvl >= 0 ? "USE HOLD" : "HOLD", holdRect.x + holdRect.width * 0.5f, holdRect.y + 12.0f, 24, holdLvl >= 0 ? NEON_GOLD : NEON_CYAN, true, true);
        if (holdLvl >= 0) {
            DrawOrbSDF({ holdRect.x + holdRect.width * 0.5f, holdRect.y + 102.0f }, LVL_R[holdLvl] * 0.8f, holdLvl, 1.0f, (float)GetTime() * 0.5f, 0.0f, 0.0f, false, 1.0f);
        } else {
            font.Draw("press H", holdRect.x + holdRect.width * 0.5f, holdRect.y + 90.0f, 22, Fade(GRAY, 0.8f), true, false);
        }

        Rectangle nextRect = GetNextBoxRect();
        DrawRectangleRounded(nextRect, 0.16f, 6, Fade(BG_COLOR, 0.9f));
        DrawRectangleRoundedLines(nextRect, 0.16f, 6, Fade(WHITE, 0.4f));
        font.Draw("NEXT", nextRect.x + nextRect.width * 0.5f, nextRect.y + 12.0f, 24, WHITE, true, true);
        DrawOrbSDF({ nextRect.x + nextRect.width * 0.5f, nextRect.y + 102.0f }, LVL_R[nextLvl] * 0.8f, nextLvl, 1.0f, (float)GetTime() * 0.6f, 0.0f, 0.0f, false, 1.0f);

        auto drawBtn = [&](Rectangle r, const char* label, Color c, float fillA) {
            DrawRectangleRounded(r, 0.3f, 6, Fade(c, fillA));
            DrawRectangleRoundedLines(r, 0.3f, 6, Fade(c, 0.7f));
            font.Draw(label, r.x + r.width * 0.5f, r.y + 17.0f, 24, c, true, true);
        };
        bool muted = IsAudioMutedJS() != 0;
        drawBtn(GetModeBtnRect(), isDailyMode ? "DAILY" : "CLASSIC", modeCol, 0.16f);
        drawBtn(GetMuteBtnRect(), muted ? "SFX OFF" : "SFX ON", muted ? RED : NEON_CYAN, muted ? 0.18f : 0.14f);
        drawBtn(GetRestartBtnRect(), "RESTART", { 255, 110, 110, 255 }, 0.15f);
        drawBtn(GetNameBtnRect(), "NAME", WHITE, 0.10f);

        font.Draw("Click: drop    H / Right-click: hold", L, topPad + 664.0f, 22, Fade(GRAY, 0.95f), false, false);
        font.Draw("D: daily    M: sound    R: restart", L, topPad + 698.0f, 22, Fade(GRAY, 0.95f), false, false);
        font.Draw("A Sabtain Ali production", L, scrH - bottomPad - 48.0f, 22, Fade(WHITE, 0.45f), false, false);

        DrawEvolutionRing(boxX, boxY);

        // ---- Right panel ----
        font.Draw("GLOBAL NETWORK", R, topPad + 30.0f, 30, NEON_CYAN, false, true);
        DrawLine((int)R, (int)(topPad + 74.0f), (int)rEdge, (int)(topPad + 74.0f), Fade(NEON_CYAN, 0.3f));
        font.Draw("Total Players", R, topPad + 92.0f, 22, GRAY, false, false);
        font.DrawDynamic(std::to_string(GetTotalPlayersJS()), R, topPad + 122.0f, 40, WHITE, false, true);

        int boardCount = GetBoardCountJS(isDailyMode ? 1 : 0);
        font.Draw(isDailyMode ? "DAILY TOP 5" : "CLASSIC TOP 5", R, topPad + 196.0f, 24, modeCol, false, true);
        DrawLine((int)R, (int)(topPad + 230.0f), (int)rEdge, (int)(topPad + 230.0f), Fade(WHITE, 0.15f));
        if (boardCount == 0) {
            font.Draw("Be the first to score!", R, topPad + 246.0f, 22, GRAY, false, false);
        } else {
            int rows = std::min(5, boardCount);
            for (int i = 0; i < rows; i++) {
                char nb[32] = { 0 };
                int isSelf = 0;
                int sc = GetBoardEntryJS(isDailyMode ? 1 : 0, i, nb, 32, &isSelf);
                float ry = topPad + 246.0f + i * 40.0f;
                Color rowCol = isSelf ? NEON_CYAN : (i == 0 ? NEON_GOLD : WHITE);
                font.Draw(std::to_string(i + 1) + ". " + std::string(nb), R, ry, 24, rowCol, false, isSelf || i == 0);
                font.DrawDynamic(std::to_string(sc), rEdge, ry, 24, rowCol, false, true, true);
            }
        }

        font.Draw("LIVE MERGE FEED", R, topPad + 470.0f, 24, NEON_CYAN, false, true);
        DrawLine((int)R, (int)(topPad + 504.0f), (int)rEdge, (int)(topPad + 504.0f), Fade(WHITE, 0.15f));
        for (int i = 0; i < 5; i++) {
            char tb[64] = { 0 };
            GetTickerEntryJS(i, tb, 64);
            if (tb[0] != 0) {
                std::string line(tb);
                if (line.size() > 31) line = line.substr(0, 29) + "...";
                font.Draw(line, R, topPad + 520.0f + i * 38.0f, 22, Fade(WHITE, 0.9f - i * 0.12f), false, false);
            }
        }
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
            Camera2D qCam = {};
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
        DrawRectangleLinesEx({ boxX + camOff.x - 2, boxY + camOff.y - 2, BOX_W + 4, BOX_H + 4 }, 2.0f, Fade(isDailyMode ? NEON_GOLD : NEON_CYAN, 0.5f));

        float dangerAlpha = 0.5f + 0.45f * sinf((float)GetTime() * (4.0f + dangerGlow * 10.0f));
        for (float dx = 0.0f; dx < BOX_W; dx += 22.0f) {
            float segEnd = fmin(dx + 12.0f, BOX_W);
            DrawLineEx({ boxX + dx + camOff.x, dangerY + camOff.y }, { boxX + segEnd + camOff.x, dangerY + camOff.y }, 2.5f + dangerGlow * 1.5f, Fade(RED, dangerAlpha));
        }

        if (state == PLAYING && dropTimer <= 0.0f) {
            float hoverX = Clamp(vMouse.x, boxX + LVL_R[currentLvl] + 5, boxX + BOX_W - LVL_R[currentLvl] - 5);
            float ghostY = ComputeGhostY(hoverX, LVL_R[currentLvl]);
            Color curCol = LVL_C[currentLvl];
            for (float ly = boxY + 26.0f + LVL_R[currentLvl]; ly < ghostY - LVL_R[currentLvl]; ly += 18.0f) {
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
            DrawOrbSDF({ hoverX + camOff.x, boxY + 26.0f + camOff.y }, LVL_R[currentLvl], currentLvl, 1.0f, (float)GetTime() * 0.8f, 0.0f, 0.08f, false, 1.0f);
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
            font.DrawDynamic(t.text, t.p.x + camOff.x, t.p.y + camOff.y, isWide ? 30 : 22, Fade(t.c, t.life / t.maxLife), true, true);
        }

        if (isWide) {
            DrawWideHud(boxX, boxY);
        } else {
        font.Draw("SCORE:", 24, topPad + 12.0f, 24, Fade(WHITE, 0.75f), false, true);
        font.DrawDynamic(std::to_string(score), 124, topPad + 12.0f, 26, WHITE, false, true);
        font.Draw("HIGH:", 24, topPad + 44.0f, 17, GRAY, false, false);
        font.DrawDynamic(std::to_string(ActiveHighScore()), 80, topPad + 44.0f, 17, Fade(WHITE, 0.85f), false, false);
        DrawNextRival(24.0f, topPad + 70.0f);

        Rectangle modeRect = GetModeBtnRect();
        Color modeCol = isDailyMode ? NEON_GOLD : NEON_CYAN;
        DrawRectangleRounded(modeRect, 0.35f, 6, Fade(modeCol, 0.16f));
        DrawRectangleRoundedLines(modeRect, 0.35f, 6, Fade(modeCol, 0.7f));
        font.Draw(isDailyMode ? "DAILY" : "CLASSIC", modeRect.x + modeRect.width * 0.5f, modeRect.y + 7.0f, 15, modeCol, true, true);

        Rectangle muteRect = GetMuteBtnRect();
        bool muted = IsAudioMutedJS() != 0;
        DrawRectangleRounded(muteRect, 0.35f, 6, muted ? Fade(RED, 0.18f) : Fade(NEON_CYAN, 0.14f));
        DrawRectangleRoundedLines(muteRect, 0.35f, 6, muted ? Fade(RED, 0.65f) : Fade(NEON_CYAN, 0.65f));
        font.Draw(muted ? "SFX OFF" : "SFX ON", muteRect.x + muteRect.width * 0.5f, muteRect.y + 7.0f, 15, muted ? RED : NEON_CYAN, true, true);

        Rectangle restartRect = GetRestartBtnRect();
        DrawRectangleRounded(restartRect, 0.35f, 6, Fade(RED, 0.15f));
        DrawRectangleRoundedLines(restartRect, 0.35f, 6, Fade(RED, 0.65f));
        font.Draw("RESTART", restartRect.x + restartRect.width * 0.5f, restartRect.y + 7.0f, 15, { 255, 110, 110, 255 }, true, true);

        Rectangle nameRect = GetNameBtnRect();
        DrawRectangleRounded(nameRect, 0.35f, 6, Fade(NEON_CYAN, 0.14f));
        DrawRectangleRoundedLines(nameRect, 0.35f, 6, Fade(NEON_CYAN, 0.55f));
        font.Draw("NAME", nameRect.x + nameRect.width * 0.5f, nameRect.y + 7.0f, 15, WHITE, true, true);

        Rectangle holdRect = GetHoldBtnRect();
        DrawRectangleRounded(holdRect, 0.2f, 6, Fade(PANEL_BG, 0.9f));
        DrawRectangleRoundedLines(holdRect, 0.2f, 6, Fade(holdLvl >= 0 ? NEON_GOLD : NEON_CYAN, 0.65f));
        font.Draw(holdLvl >= 0 ? "USE" : "HOLD", holdRect.x + holdRect.width * 0.5f, holdRect.y + 6.0f, 14, holdLvl >= 0 ? NEON_GOLD : NEON_CYAN, true, true);
        if (holdLvl >= 0) {
            DrawOrbSDF({ holdRect.x + holdRect.width * 0.5f, holdRect.y + 52.0f }, LVL_R[holdLvl] * 0.42f, holdLvl, 1.0f, (float)GetTime() * 0.5f, 0.0f, 0.0f, false, 1.0f);
        } else {
            font.Draw("H", holdRect.x + holdRect.width * 0.5f, holdRect.y + 42.0f, 18, Fade(GRAY, 0.5f), true, true);
        }

        Rectangle nextRect = GetNextBoxRect();
        DrawRectangleRounded(nextRect, 0.2f, 6, Fade(PANEL_BG, 0.9f));
        DrawRectangleRoundedLines(nextRect, 0.2f, 6, Fade(WHITE, 0.35f));
        font.Draw("NEXT", nextRect.x + nextRect.width * 0.5f, nextRect.y + 6.0f, 14, WHITE, true, true);
        DrawOrbSDF({ nextRect.x + nextRect.width * 0.5f, nextRect.y + 52.0f }, LVL_R[nextLvl] * 0.42f, nextLvl, 1.0f, (float)GetTime() * 0.6f, 0.0f, 0.0f, false, 1.0f);

        DrawEvolutionRing(boxX, boxY);

        int boardCount = GetBoardCountJS(isDailyMode ? 1 : 0);

        if (!isPortrait) {
            float panelX = 720.0f;
            float panelW = 300.0f;
            DrawRectangle((int)panelX, 0, (int)panelW, scrH, PANEL_BG);
            DrawLine((int)panelX, 0, (int)panelX, scrH, Fade(NEON_CYAN, 0.5f));

            font.Draw("GLOBAL NETWORK", panelX + 24, topPad + 24.0f, 19, NEON_CYAN, false, true);
            DrawLine((int)panelX + 24, (int)(topPad + 52.0f), (int)(panelX + panelW - 24), (int)(topPad + 52.0f), Fade(NEON_CYAN, 0.3f));

            font.Draw("Total Players", panelX + 24, topPad + 68.0f, 15, GRAY, false, false);
            font.DrawDynamic(std::to_string(GetTotalPlayersJS()), panelX + 24, topPad + 92.0f, 36, WHITE, false, true);

            font.Draw(isDailyMode ? "DAILY TOP 5" : "CLASSIC TOP 5", panelX + 24, topPad + 154.0f, 17, isDailyMode ? NEON_GOLD : NEON_CYAN, false, true);
            DrawLine((int)panelX + 24, (int)(topPad + 178.0f), (int)(panelX + panelW - 24), (int)(topPad + 178.0f), Fade(WHITE, 0.15f));

            if (boardCount == 0) {
                font.Draw("Be the first to score!", panelX + 24, topPad + 196.0f, 16, GRAY, false, false);
            } else {
                int rows = std::min(5, boardCount);
                for (int i = 0; i < rows; i++) {
                    char nb[32] = { 0 };
                    int isSelf = 0;
                    int sc = GetBoardEntryJS(isDailyMode ? 1 : 0, i, nb, 32, &isSelf);
                    float ry = topPad + 194.0f + i * 36.0f;
                    Color rowCol = isSelf ? NEON_CYAN : (i == 0 ? NEON_GOLD : WHITE);
                    font.Draw(std::to_string(i + 1) + ". " + std::string(nb), panelX + 24, ry, 17, rowCol, false, isSelf || i == 0);
                    font.DrawDynamic(std::to_string(sc), panelX + panelW - 20, ry, 17, rowCol, false, true, true);
                }
            }

            font.Draw("LIVE MERGE FEED", panelX + 24, topPad + 402.0f, 17, NEON_CYAN, false, true);
            DrawLine((int)panelX + 24, (int)(topPad + 426.0f), (int)(panelX + panelW - 24), (int)(topPad + 426.0f), Fade(WHITE, 0.15f));
            for (int i = 0; i < 5; i++) {
                char tb[64] = { 0 };
                GetTickerEntryJS(i, tb, 64);
                if (tb[0] != 0) {
                    font.Draw(tb, panelX + 24, topPad + 442.0f + i * 32.0f, 15, Fade(WHITE, 0.85f - i * 0.12f), false, false);
                }
            }

            font.Draw("H: Hold  |  D: Daily  |  M: SFX", panelX + 24, scrH - bottomPad - 36.0f, 14, Fade(GRAY, 0.85f), false, false);
            font.Draw("A Sabtain Ali production", 360.0f, scrH - bottomPad - 28.0f, 16, Fade(WHITE, 0.45f), true, false);
        } else {
            float panelY = boxY + BOX_H + 48.0f;
            float availH = scrH - panelY - bottomPad;
            DrawRectangle(0, (int)panelY, scrW, scrH - (int)panelY, PANEL_BG);
            DrawLine(0, (int)panelY, scrW, (int)panelY, Fade(NEON_CYAN, 0.5f));

            font.Draw("GLOBAL NETWORK", 28, panelY + 14.0f, 17, NEON_CYAN, false, true);
            font.Draw("Players:", 28, panelY + 44.0f, 15, GRAY, false, false);
            font.DrawDynamic(std::to_string(GetTotalPlayersJS()), 98, panelY + 42.0f, 20, WHITE, false, true);

            font.Draw("LIVE FEED", 28, panelY + 78.0f, 15, NEON_CYAN, false, true);
            int feedRows = (availH > 230.0f) ? 3 : 2;
            for (int i = 0; i < feedRows; i++) {
                char tb[64] = { 0 };
                GetTickerEntryJS(i, tb, 64);
                if (tb[0] != 0) {
                    font.Draw(tb, 28, panelY + 104.0f + i * 26.0f, 14, Fade(WHITE, 0.82f), false, false);
                }
            }

            font.Draw(isDailyMode ? "DAILY TOP 5" : "CLASSIC TOP 5", 360, panelY + 14.0f, 17, isDailyMode ? NEON_GOLD : NEON_CYAN, false, true);
            int maxRows = (availH > 250.0f) ? 5 : 4;
            int rows = std::min(maxRows, boardCount);
            if (rows == 0) {
                font.Draw("No scores yet", 360, panelY + 44.0f, 15, GRAY, false, false);
            } else {
                for (int i = 0; i < rows; i++) {
                    char nb[32] = { 0 };
                    int isSelf = 0;
                    int sc = GetBoardEntryJS(isDailyMode ? 1 : 0, i, nb, 32, &isSelf);
                    float ry = panelY + 42.0f + i * 28.0f;
                    Color rowCol = isSelf ? NEON_CYAN : (i == 0 ? NEON_GOLD : WHITE);
                    font.Draw(std::to_string(i + 1) + ". " + std::string(nb), 360, ry, 16, rowCol, false, isSelf || i == 0);
                    font.DrawDynamic(std::to_string(sc), 696, ry, 16, rowCol, false, true, true);
                }
            }

            font.Draw("A Sabtain Ali production", scrW * 0.5f, scrH - bottomPad - 28.0f, 16, Fade(WHITE, 0.45f), true, false);
        }
        }

        float overlayH = isPortrait ? (boxY + BOX_H + 48.0f) : (float)scrH;
        float overlayX = isWide ? WIDE_PANEL_W : 0.0f;
        float overlayW = isWide ? ((float)WIDE_W - 2.0f * WIDE_PANEL_W) : 720.0f;
        float cx = GetPlayCenterX();
        int subSize = isWide ? 30 : 22;
        Color overlayBg = Fade(BLACK, 0.78f);

        if (state == TITLE) {
            DrawRectangle((int)overlayX, 0, (int)overlayW, (int)overlayH, overlayBg);
            font.Draw("NEON SHAPE-MERGE", cx, boxY + 290.0f, isWide ? 52 : 42, NEON_CYAN, true, true);
            font.Draw("TAP TO START", cx, boxY + 370.0f, subSize, WHITE, true, true);
        } else if (state == GAMEOVER) {
            DrawRectangle((int)overlayX, 0, (int)overlayW, (int)overlayH, overlayBg);
            font.Draw("GAME OVER", cx, boxY + 260.0f, isWide ? 60 : 48, RED, true, true);
            font.Draw(isDailyMode ? "DAILY FINAL SCORE" : "FINAL SCORE", cx, boxY + 334.0f, subSize, GRAY, true, true);
            font.DrawDynamic(std::to_string(score), cx, boxY + 374.0f, isWide ? 48 : 38, NEON_CYAN, true, true);
            font.Draw("TAP TO RESTART", cx, boxY + 448.0f, subSize, WHITE, true, false);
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
#if defined(PLATFORM_WEB)
    int initW = EM_ASM_INT({ return Math.max(320, Math.floor(window.innerWidth || 1020)); });
    int initH = EM_ASM_INT({ return Math.max(240, Math.floor(window.innerHeight || 960)); });
    InitWindow(initW, initH, "Neon Shape-Merge");
#else
    InitWindow(1020, 960, "Neon Shape-Merge");
#endif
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
