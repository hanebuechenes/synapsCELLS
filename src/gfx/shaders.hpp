#pragma once

namespace synaps::cells::gfx {

inline constexpr const char* kVertexShaderSrc = R"(#version 330 core
out vec2 vUv;
void main() {
    vec2 pos = vec2((gl_VertexID == 1) ? 3.0 : -1.0,
                    (gl_VertexID == 2) ? 3.0 : -1.0);
    vUv = pos * 0.5 + 0.5;
    gl_Position = vec4(pos, 0.0, 1.0);
}
)";

inline constexpr const char* kFragmentShaderSrc = R"(#version 330 core
in vec2 vUv;
out vec4 fragColor;

uniform vec2  uResolution;
uniform float uTime;
uniform float uMasterGlow;

const int MAX_CELLS       = 32;
const int MAX_CONNECTIONS = 64;

uniform int   uCellCount;
uniform vec4  uCellGeom[MAX_CELLS];
uniform vec4  uCellState[MAX_CELLS];
uniform int   uCellPalette[MAX_CELLS];

uniform int   uConnCount;
uniform ivec4 uConnMeta[MAX_CONNECTIONS];
uniform float uConnActivity[MAX_CONNECTIONS];

float distToSegment(vec2 p, vec2 a, vec2 b) {
    vec2 pa = p - a;
    vec2 ba = b - a;
    float denom = dot(ba, ba);
    float h = (denom > 1e-6) ? clamp(dot(pa, ba) / denom, 0.0, 1.0) : 0.0;
    return length(pa - ba * h);
}

vec3 paletteColor(int idx) {
    int m = idx % 5;
    if (m == 0) return vec3(0.15, 0.85, 1.00);
    if (m == 1) return vec3(1.00, 0.35, 0.75);
    if (m == 2) return vec3(0.35, 1.00, 0.65);
    if (m == 3) return vec3(1.00, 0.72, 0.20);
    return vec3(0.62, 0.45, 1.00);
}

void main() {
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = (vUv * 2.0 - 1.0) * vec2(aspect, 1.0);

    vec3 col = vec3(0.02, 0.025, 0.04) + vec3(0.02, 0.03, 0.05) * clamp(uMasterGlow, 0.0, 1.5);

    for (int c = 0; c < MAX_CONNECTIONS; ++c) {
        if (c >= uConnCount) break;
        if (uConnMeta[c].w == 0) continue;

        int iSrc = uConnMeta[c].x;
        int iDst = uConnMeta[c].y;
        if (iSrc < 0 || iSrc >= uCellCount || iDst < 0 || iDst >= uCellCount) continue;

        vec2 a = uCellGeom[iSrc].xy * vec2(aspect, 1.0);
        vec2 b = uCellGeom[iDst].xy * vec2(aspect, 1.0);
        float dLine = distToSegment(p, a, b);

        float act = clamp(uConnActivity[c], 0.0, 1.0);
        float coreLine = exp(-dLine * 260.0) * (0.25 + 0.75 * act);
        float glowLine = exp(-dLine * 55.0)  * (0.08 + 0.35 * act);

        vec2 seg = b - a;
        float lenSeg = max(length(seg), 1e-4);
        float proj = clamp(dot(p - a, seg) / (lenSeg * lenSeg), 0.0, 1.0);
        float wave = 0.5 + 0.5 * cos((proj - uTime * 1.4) * 18.84955);
        float pulseBeam = exp(-dLine * 140.0) * pow(wave, 6.0) * act;

        vec3 lineCol = mix(paletteColor(uCellPalette[iSrc]),
                           paletteColor(uCellPalette[iDst]), 0.5);
        col += lineCol * (coreLine + glowLine + pulseBeam * 0.9);
    }

    for (int i = 0; i < MAX_CELLS; ++i) {
        if (i >= uCellCount) break;

        vec2 center = uCellGeom[i].xy * vec2(aspect, 1.0);
        float rad   = max(uCellGeom[i].z, 0.015);
        float kind  = uCellGeom[i].w;

        float env   = clamp(uCellState[i].x, 0.0, 1.5);
        float rms   = clamp(uCellState[i].y, 0.0, 1.5);
        float phase = fract(uCellState[i].z);
        float flash = clamp(uCellState[i].w, 0.0, 1.5);

        vec3 baseCol = paletteColor(uCellPalette[i]);
        float d = length(p - center);

        float angle = atan(p.y - center.y, p.x - center.x);
        float ripple = sin(angle * 6.0 + uTime * 3.0) * 0.004 * (0.3 + rms);
        float effRad = rad * (1.0 + 0.14 * env + 0.10 * flash) + ripple;

        float outerGlow = exp(-max(d - effRad, 0.0) * (18.0 - 6.0 * clamp(rms, 0.0, 1.0)))
                        * (0.22 + 0.55 * rms + 0.45 * flash);

        float bodyMask = 1.0 - smoothstep(effRad - 0.012, effRad + 0.004, d);
        float ringMask = smoothstep(effRad - 0.016, effRad - 0.004, d)
                       * (1.0 - smoothstep(effRad - 0.004, effRad + 0.006, d));

        float fillAmount = (kind < 0.5) ? (0.35 + 0.45 * env) : (0.15 + 0.55 * flash);
        float bodyLight  = mix(ringMask, bodyMask, fillAmount) * (0.65 + 0.55 * flash);

        float ringRadius = effRad + phase * (0.22 + 0.18 * flash);
        float ringDist   = abs(d - ringRadius);
        float ringFade   = (1.0 - phase);
        float expandRing = exp(-ringDist * 140.0) * ringFade * ((kind > 0.5) ? 0.85 : (flash * 0.65));

        vec3 hotCore = mix(baseCol, vec3(1.0), clamp(0.25 * flash + 0.2 * rms, 0.0, 0.7));
        col += hotCore * (bodyLight + outerGlow) + baseCol * expandRing;
    }

    col = col / (1.0 + col * 0.65);
    col = pow(max(col, vec3(0.0)), vec3(1.0 / 2.2));
    fragColor = vec4(col, 1.0);
}
)";

} // namespace synaps::cells::gfx
