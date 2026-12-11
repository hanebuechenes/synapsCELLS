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

uniform int   uDraftActive;
uniform vec4  uDraftLine; // xy = start [-1..1], zw = end [-1..1]

const int MAX_CELLS       = 32;
const int MAX_CONNECTIONS = 64;

uniform int   uCellCount;
uniform vec4  uCellGeom[MAX_CELLS];
uniform vec4  uCellState[MAX_CELLS];
uniform int   uCellPalette[MAX_CELLS];

uniform int   uConnCount;
uniform ivec4 uConnMeta[MAX_CONNECTIONS]; // x=src, y=dst, z=mode, w=kind (0=off, 1=explicit, 2=proximity)
uniform float uConnActivity[MAX_CONNECTIONS];

float distToWavySegment(vec2 p, vec2 a, vec2 b, float waveAmp, float waveFreq, float phase) {
    vec2 seg = b - a;
    float lenSeg = max(length(seg), 1e-4);
    vec2 dir = seg / lenSeg;
    vec2 perp = vec2(-dir.y, dir.x);

    float proj = clamp(dot(p - a, dir), 0.0, lenSeg);
    float normT = proj / lenSeg;
    vec2 centerPt = a + dir * proj + perp * (sin(normT * waveFreq + phase) * waveAmp);
    return length(p - centerPt);
}

vec3 paletteColor(int idx) {
    int m = idx % 5;
    if (m == 0) return vec3(0.15, 0.85, 1.00); // Cyan
    if (m == 1) return vec3(1.00, 0.35, 0.75); // Magenta
    if (m == 2) return vec3(0.35, 1.00, 0.65); // Gruen
    if (m == 3) return vec3(1.00, 0.72, 0.20); // Amber
    return vec3(0.62, 0.45, 1.00);             // Violett
}

void main() {
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = (vUv * 2.0 - 1.0) * vec2(aspect, 1.0);

    vec3 col = vec3(0.02, 0.025, 0.04) + vec3(0.02, 0.03, 0.05) * clamp(uMasterGlow, 0.0, 1.5);

    // 1. Explizite Verbindungen & Naehe-Kopplungen nach Modus darstellen
    for (int c = 0; c < MAX_CONNECTIONS; ++c) {
        if (c >= uConnCount) break;
        int linkKind = uConnMeta[c].w;
        if (linkKind == 0) continue;

        int iSrc = uConnMeta[c].x;
        int iDst = uConnMeta[c].y;
        int mode = uConnMeta[c].z;
        if (iSrc < 0 || iSrc >= uCellCount || iDst < 0 || iDst >= uCellCount) continue;

        vec2 a = uCellGeom[iSrc].xy * vec2(aspect, 1.0);
        vec2 b = uCellGeom[iDst].xy * vec2(aspect, 1.0);
        vec2 seg = b - a;
        float lenSeg = max(length(seg), 1e-4);
        vec2 dir = seg / lenSeg;
        float proj01 = clamp(dot(p - a, dir) / lenSeg, 0.0, 1.0);

        float act = clamp(uConnActivity[c], 0.0, 1.0);
        bool isProx = (linkKind == 2);
        float proxScale = isProx ? 0.72 : 1.0;

        vec3 colA = paletteColor(uCellPalette[iSrc]);
        vec3 colB = paletteColor(uCellPalette[iDst]);
        vec3 linkCol = mix(colA, colB, 0.5);

        vec3 addLight = vec3(0.0);

        if (mode == 1) {
            float dStraight = length((p - a) - dir * clamp(dot(p - a, dir), 0.0, lenSeg));
            float beam = exp(-dStraight * 320.0) * (0.20 + 0.65 * act);
            float glow = exp(-dStraight * 65.0)  * (0.08 + 0.28 * act);
            float shot = 0.5 + 0.5 * cos((proj01 - uTime * 3.2) * 25.13274);
            float pulseDart = exp(-dStraight * 180.0) * pow(shot, 10.0) * (0.4 + 0.8 * act);
            vec3 trigCol = mix(linkCol, vec3(1.0, 0.95, 0.75), 0.35);
            addLight = trigCol * (beam + glow + pulseDart);
        } else if (mode == 2) {
            float waveAmp = (0.008 + 0.018 * act) * proxScale;
            float waveFreq = 18.0 + 24.0 * act;
            float dWave = distToWavySegment(p, a, b, waveAmp, waveFreq, uTime * 7.5);
            float core = exp(-dWave * 240.0) * (0.25 + 0.75 * act);
            float halo = exp(-dWave * 60.0)  * (0.08 + 0.32 * act);
            addLight = mix(colA, colB, 0.5 + 0.5 * sin(proj01 * 12.566 - uTime * 5.0)) * (core + halo);
        } else if (mode == 3) {
            float dStraight = length((p - a) - dir * clamp(dot(p - a, dir), 0.0, lenSeg));
            float flicker = 0.55 + 0.45 * sin(proj01 * 48.0 + uTime * 28.0) * cos(uTime * 19.0);
            float core = exp(-dStraight * 220.0) * (0.25 + 0.75 * act) * flicker;
            float halo = exp(-dStraight * 50.0)  * (0.10 + 0.35 * act);
            vec3 ringCol = mix(colA, colB, 0.5 + 0.5 * sin(uTime * 11.0 + proj01 * 16.0));
            addLight = ringCol * (core + halo);
        } else {
            float waveAmp = 0.006 * act * proxScale;
            float dLine = distToWavySegment(p, a, b, waveAmp, 8.0, uTime * 2.5);
            float core = exp(-dLine * 210.0) * (0.22 + 0.65 * act);
            float halo = exp(-dLine * 48.0)  * (0.08 + 0.30 * act);
            addLight = linkCol * (core + halo);
        }

        col += addLight * proxScale;
    }

    // 1b. Vorschau-Linie beim aktiven Verbindungs-Ziehen
    if (uDraftActive != 0) {
        vec2 a = uDraftLine.xy * vec2(aspect, 1.0);
        vec2 b = uDraftLine.zw * vec2(aspect, 1.0);
        vec2 seg = b - a;
        float lenSeg = max(length(seg), 1e-4);
        vec2 dir = seg / lenSeg;
        float proj = clamp(dot(p - a, dir), 0.0, lenSeg);
        float dLine = length((p - a) - dir * proj);

        float dash = 0.5 + 0.5 * cos((proj / lenSeg - uTime * 1.8) * 37.69911);
        float draftCore = exp(-dLine * 260.0) * (0.45 + 0.45 * dash);
        float draftHalo = exp(-dLine * 70.0)  * 0.25;
        float endGlow   = exp(-length(p - b) * 45.0) * 0.55;
        col += vec3(0.85, 0.96, 1.00) * (draftCore + draftHalo + endGlow);
    }

    // 2. Zellen, Glow und Puls-Ringe zeichnen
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
