#pragma once

namespace apex::shaders {

inline constexpr const char* FULLSCREEN_VERTEX_SHADER = R"glsl(#version 300 es
precision highp float;

const vec2 QUAD_POS[4] = vec2[4](
    vec2(-1.0, -1.0),
    vec2( 1.0, -1.0),
    vec2(-1.0,  1.0),
    vec2( 1.0,  1.0)
);

out vec2 vUv;

void main() {
    vec2 pos = QUAD_POS[gl_VertexID];
    vUv = pos * 0.5 + 0.5;
    gl_Position = vec4(pos, 0.0, 1.0);
}
)glsl";

inline constexpr const char* INSTRUMENT_FRAGMENT_SHADER = R"glsl(#version 300 es
precision highp float;

in vec2 vUv;
out vec4 fragColor;

uniform vec2 uResolution;
uniform vec2 uBubblePos;
uniform vec2 uGravityXY;
uniform vec4 uReticleRadii;
uniform float uSquashAngle;
uniform float uSquashAmount;
uniform float uLockBlend;
uniform float uLockPulse;
uniform float uEdgeAngleRad;
uniform float uTotalTiltDeg;
uniform float uRollDeg;
uniform float uPitchDeg;
uniform float uTimeSec;
uniform int uMode;
uniform int uIsUpright;
uniform int uIsHold;
uniform int uIsFortyFiveLock;
uniform vec4 uWavePacked[64];

const float PI = 3.14159265359;
const float TAU = 6.28318530718;
const vec3 CHASSIS_BG = vec3(0.0314, 0.0431, 0.0627);

float aaMask(float signedDist, float feather) {
    return 1.0 - smoothstep(-feather, feather, signedDist);
}

float sdCapsule(vec2 p, vec2 a, vec2 b, float r) {
    vec2 pa = p - a;
    vec2 ba = b - a;
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    return length(pa - ba * h) - r;
}

float sdBox(vec2 p, vec2 b) {
    vec2 d = abs(p) - b;
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

vec2 rotate2d(vec2 p, float angle) {
    float c = cos(angle);
    float s = sin(angle);
    return vec2(c * p.x - s * p.y, s * p.x + c * p.y);
}

vec3 computeAccentColor() {
    vec3 cryoCyan = vec3(0.05, 0.84, 0.98);
    vec3 emerald = vec3(0.02, 0.98, 0.62);
    vec3 amber = vec3(0.98, 0.72, 0.18);
    if (uIsHold == 1) {
        return mix(cryoCyan, amber, 0.78);
    }
    if (uIsFortyFiveLock == 1) {
        return mix(amber, emerald, 0.55);
    }
    return mix(cryoCyan, emerald, uLockBlend);
}

vec3 renderBrushedBackdrop(vec2 p, float r) {
    if (r > 1.06) {
        return CHASSIS_BG;
    }
    float grain = sin(r * 170.0) * 0.5 + 0.5;
    vec2 lightDir = normalize(vec2(-0.45, 0.75) + uGravityXY * 0.35);
    float ndotl = max(dot(p / max(r, 0.001), lightDir), 0.0);
    float sheen = ndotl * ndotl * ndotl * 0.038;
    vec3 brushed = CHASSIS_BG + vec3(0.008, 0.011, 0.016) * grain + sheen;
    float edgeFade = smoothstep(1.06, 0.94, r);
    return mix(CHASSIS_BG, brushed, edgeFade);
}

vec3 renderRefractiveBubble(
    vec2 p,
    vec2 center,
    float radius,
    float squashAngle,
    float squashAmt,
    vec3 accent,
    float px
) {
    vec2 rel = p - center;
    float maxDist = radius * 1.65;
    if (dot(rel, rel) > maxDist * maxDist) {
        return vec3(0.0);
    }

    vec2 shadowRel = rel - vec2(0.022, -0.028);
    float shadowD = length(shadowRel) - radius * 1.04;
    float shadowAlpha = (1.0 - smoothstep(-0.02, 0.08, shadowD)) * 0.50;

    vec2 rRel = rotate2d(rel, -squashAngle);
    rRel.x *= 1.0 + squashAmt;
    rRel.y /= 1.0 + squashAmt * 0.72;
    float d = length(rRel) - radius;

    vec3 col = vec3(0.0);
    if (d < px * 4.5) {
        vec2 n2 = rRel / max(radius, 1e-4);
        float z = sqrt(max(0.0, 1.0 - dot(n2, n2)));
        float oneMinusZ = 1.0 - z;
        float fresnel = oneMinusZ * oneMinusZ;
        vec2 specPos = n2 - vec2(-0.34, 0.38);
        float specMain = exp(-dot(specPos, specPos) * 14.0);
        vec2 specSubPos = n2 - vec2(0.28, -0.32);
        float specSub = exp(-dot(specSubPos, specSubPos) * 24.0) * 0.32;

        vec3 coreDark = accent * vec3(0.22, 0.42, 0.48);
        vec3 coreBright = mix(accent, vec3(0.92, 0.99, 1.0), 0.35);
        vec3 bubbleCol = mix(coreDark, coreBright, 0.30 + fresnel * 0.70);
        bubbleCol += vec3(0.95, 0.99, 1.0) * (specMain * 0.88 + specSub);
        bubbleCol += accent * fresnel * 0.42;

        float bodyMask = aaMask(d, px * 1.4);
        float rimGlow = exp(-abs(d) * 40.0) * 0.42;
        col = bubbleCol * bodyMask + accent * rimGlow;
    }
    return col - vec3(shadowAlpha * 0.07);
}

vec3 renderBullseyeMode(vec2 p, float px, vec3 accent) {
    float r = length(p);
    vec3 col = renderBrushedBackdrop(p, r);

    // Outer anodized titanium bezel (0.855 .. 0.955)
    if (r > 0.85 && r < 0.96) {
        float angle = atan(p.y, p.x);
        float bezelMask = aaMask(abs(r - 0.905) - 0.045, px);
        float bezelShade = 0.5 + 0.5 * sin(angle * 2.0 - 0.6);
        vec3 bezelCol = mix(vec3(0.09, 0.11, 0.15), vec3(0.18, 0.22, 0.28), bezelShade);
        col = mix(col, bezelCol, bezelMask);

        col += vec3(0.32, 0.38, 0.48) * aaMask(abs(r - 0.95) - 0.003, px) * 0.7;
        col += accent * aaMask(abs(r - 0.86) - 0.0035, px) * (0.35 + 0.45 * uLockBlend);

        float tickStep = TAU / 72.0;
        float localAng = mod(angle + PI + tickStep * 0.5, tickStep) - tickStep * 0.5;
        float arcDist = abs(localAng) * r;
        float degIdx = floor(mod((angle + PI) / tickStep + 0.5, 72.0));
        bool isMajor = mod(degIdx, 9.0) < 0.5;
        bool isMedium = mod(degIdx, 3.0) < 0.5;
        float tickIn = isMajor ? 0.865 : (isMedium ? 0.880 : 0.892);
        float tickWidth = isMajor ? 0.0045 : 0.0022;
        float tickMask = aaMask(arcDist - tickWidth, px) * step(tickIn, r) * step(r, 0.938);
        vec3 tickCol = isMajor ? vec3(0.86, 0.92, 0.98) : vec3(0.45, 0.52, 0.62);
        col = mix(col, tickCol, tickMask * (isMajor ? 0.9 : 0.55));
    }

    // Recessed fluid chamber and reticles
    if (r < 0.862) {
        float chamberMask = aaMask(r - 0.858, px);
        vec3 chamberCol = mix(vec3(0.022, 0.030, 0.044), vec3(0.048, 0.068, 0.095), 1.0 - r * 0.85);
        col = mix(col, chamberCol, chamberMask);

        float reticle = aaMask(abs(r - uReticleRadii.x) - 0.0028, px) * 0.85;
        reticle = max(reticle, aaMask(abs(r - uReticleRadii.y) - 0.0022, px) * 0.60);
        reticle = max(reticle, aaMask(abs(r - uReticleRadii.z) - 0.0018, px) * 0.40);
        reticle = max(reticle, aaMask(abs(r - uReticleRadii.w) - 0.0018, px) * 0.30);

        float crossH = aaMask(abs(p.y) - 0.0018, px) * step(0.03, abs(p.x)) * step(abs(p.x), 0.84);
        float crossV = aaMask(abs(p.x) - 0.0018, px) * step(0.03, abs(p.y)) * step(abs(p.y), 0.84);
        col += mix(vec3(0.32, 0.42, 0.56), accent, 0.35 + 0.5 * uLockBlend)
            * max(reticle, max(crossH, crossV));

        float bubbleLen = length(uBubblePos);
        if (bubbleLen > 0.015) {
            float rayD = sdCapsule(p, vec2(0.0), uBubblePos, 0.003);
            col += accent * aaMask(rayD, px) * 0.48;
        }

        float bubbleDist = length(p - uBubblePos);
        if (bubbleDist < 0.36) {
            col += accent * exp(-bubbleDist * 5.2) * (0.14 + 0.16 * uLockBlend) * chamberMask;
        }
        col = max(col, vec3(0.0)) + renderRefractiveBubble(
            p, uBubblePos, 0.155, uSquashAngle, uSquashAmount, accent, px
        );

        float bullTarget = aaMask(abs(r - 0.175) - 0.0032, px);
        col = mix(col, mix(vec3(0.85, 0.92, 0.98), accent, uLockBlend), bullTarget * 0.85);
    }

    // Azimuth beacon on outer bezel
    float tiltMag = length(uBubblePos);
    if (tiltMag > 0.02 && r > 0.82 && r < 0.98) {
        vec2 dir = uBubblePos / tiltMag;
        float beaconD = length(p - dir * 0.905) - 0.018;
        col += accent * (aaMask(beaconD, px) * 0.95 + exp(-max(beaconD, 0.0) * 32.0) * 0.45);
    }

    // Level-lock emerald shockwave pulse
    if (uLockPulse > 0.001) {
        float pulseR = (1.0 - uLockPulse) * 0.88;
        float pulseMask = exp(-abs(r - pulseR) * 28.0) * uLockPulse;
        col += vec3(0.05, 1.0, 0.65) * pulseMask * 0.75;
    }
    return col;
}

vec3 renderEdgeVialMode(vec2 p, float px, vec3 accent) {
    float r = length(p);
    vec3 col = renderBrushedBackdrop(p, r);

    // Outer rotating protractor ring (0.76 .. 0.92)
    if (r > 0.76 && r < 0.92) {
        float ringAng = uIsUpright == 1 ? uEdgeAngleRad : -radians(uRollDeg);
        vec2 rp = rotate2d(p, ringAng);
        float rotAng = atan(rp.y, rp.x);

        float ringMask = aaMask(abs(r - 0.84) - 0.06, px);
        col = mix(col, vec3(0.08, 0.105, 0.145), ringMask);
        col += vec3(0.32, 0.40, 0.52) * aaMask(abs(r - 0.90) - 0.0028, px) * 0.75;
        col += accent * aaMask(abs(r - 0.78) - 0.0028, px) * 0.55;

        float stepAng = TAU / 72.0;
        float tickA = mod(rotAng + PI + stepAng * 0.5, stepAng) - stepAng * 0.5;
        float idx = floor(mod((rotAng + PI) / stepAng + 0.5, 72.0));
        bool isCardinal = mod(idx, 18.0) < 0.5;
        bool is45 = mod(idx, 9.0) < 0.5;
        float tIn = isCardinal ? 0.785 : (is45 ? 0.805 : 0.825);
        float tMask = aaMask(abs(tickA) * r - (isCardinal ? 0.005 : 0.0025), px)
            * step(tIn, r) * step(r, 0.892);
        vec3 tCol = isCardinal ? accent : (is45 ? vec3(0.95, 0.78, 0.30) : vec3(0.55, 0.62, 0.74));
        col = mix(col, tCol, tMask * 0.88);
    }

    // Stationary horizontal laser reference chord
    float laserMask = aaMask(abs(p.y) - 0.0022, px) * step(0.64, abs(p.x)) * step(abs(p.x), 0.96);
    col += accent * laserMask * 0.90;

    if (uIsFortyFiveLock == 1 && r > 0.63 && r < 0.93) {
        float diagA = aaMask(abs(p.x - p.y) - 0.0025, px);
        float diagB = aaMask(abs(p.x + p.y) - 0.0025, px);
        col += vec3(0.98, 0.78, 0.20) * max(diagA, diagB) * 0.85;
    }

    // Center CNC Tubular Glass Vial
    if (abs(p.y) < 0.16 && abs(p.x) < 0.72) {
        float vialD = sdCapsule(p, vec2(-0.56, 0.0), vec2(0.56, 0.0), 0.13);
        float vialRim = aaMask(abs(vialD) - 0.004, px);
        float vialBody = aaMask(vialD, px);
        float glassGrad = 0.5 + 0.5 * sin((p.y / 0.13) * 1.3);
        vec3 vialBg = mix(vec3(0.020, 0.030, 0.046), vec3(0.055, 0.082, 0.115), glassGrad);
        col = mix(col, vialBg, vialBody);

        float hairL = aaMask(abs(p.x + 0.13) - 0.003, px) * aaMask(abs(p.y) - 0.115, px);
        float hairR = aaMask(abs(p.x - 0.13) - 0.003, px) * aaMask(abs(p.y) - 0.115, px);
        col = mix(col, vec3(0.90, 0.95, 1.0), max(hairL, hairR) * 0.85);

        float clampedX = clamp(uBubblePos.x * 0.62, -0.44, 0.44);
        vec3 bubble = renderRefractiveBubble(
            p, vec2(clampedX, 0.0), 0.105, 0.0, 0.18 + uSquashAmount * 0.4, accent, px
        );
        col += bubble * vialBody;
        col = mix(col, mix(vec3(0.45, 0.55, 0.68), accent, 0.4 + 0.5 * uLockBlend), vialRim);
    }

    // Secondary pitch trim bar below vial
    vec2 subP = p - vec2(0.0, -0.34);
    if (abs(subP.y) < 0.05 && abs(subP.x) < 0.40) {
        float barD = sdCapsule(subP, vec2(-0.34, 0.0), vec2(0.34, 0.0), 0.028);
        col = mix(col, vec3(0.04, 0.06, 0.09), aaMask(barD, px));
        col = mix(col, vec3(0.26, 0.36, 0.48), aaMask(abs(barD) - 0.0022, px));
        float subVal = uIsUpright == 1 ? (90.0 - uTotalTiltDeg) : uPitchDeg;
        float subDotX = clamp((subVal / (8.5 + abs(subVal))) * 0.30, -0.30, 0.30);
        float dotD = length(subP - vec2(subDotX, 0.0)) - 0.020;
        col += accent * aaMask(dotD, px) * 0.95;
    }
    return col;
}

vec2 readWaveSample(int idx) {
    vec4 packed = uWavePacked[idx >> 1];
    return (idx & 1) == 0 ? packed.xy : packed.zw;
}

vec3 renderWaveformScopeMode(vec2 p, float px, vec3 accent) {
    vec3 col = CHASSIS_BG;

    // Top half: Oscilloscope window centered at (0.0, 0.36), half-size (0.86, 0.44)
    vec2 sp = p - vec2(0.0, 0.36);
    float boxD = sdBox(sp, vec2(0.86, 0.44));
    if (boxD < 0.02) {
        float boxMask = aaMask(boxD, px);
        col = mix(col, vec3(0.022, 0.032, 0.048), boxMask);

        float gridY = aaMask(abs(mod(sp.y + 0.11, 0.22) - 0.11) - 0.0015, px) * boxMask;
        float gridX = aaMask(abs(mod(sp.x + 0.215, 0.43) - 0.215) - 0.0015, px) * boxMask;
        col += vec3(0.14, 0.20, 0.28) * max(gridX, gridY);
        col += vec3(0.28, 0.38, 0.50) * aaMask(abs(sp.y) - 0.002, px) * boxMask;

        if (boxMask > 0.01) {
            float normX = clamp((sp.x + 0.84) / 1.68, 0.0, 1.0);
            float fIdx = normX * 127.0;
            int i0 = clamp(int(floor(fIdx)), 0, 126);
            float frac = fIdx - float(i0);
            vec2 s0 = readWaveSample(i0);
            vec2 s1 = readWaveSample(i0 + 1);
            vec2 val = mix(s0, s1, frac);

            float yRoll = clamp(val.x / 5.0, -1.0, 1.0) * 0.38;
            float yPitch = clamp(val.y / 5.0, -1.0, 1.0) * 0.38;
            float y0Roll = clamp(s0.x / 5.0, -1.0, 1.0) * 0.38;
            float y1Roll = clamp(s1.x / 5.0, -1.0, 1.0) * 0.38;
            float y0Pitch = clamp(s0.y / 5.0, -1.0, 1.0) * 0.38;
            float y1Pitch = clamp(s1.y / 5.0, -1.0, 1.0) * 0.38;

            float dx = 1.68 / 127.0;
            float slopeRoll = (y1Roll - y0Roll) / dx;
            float slopePitch = (y1Pitch - y0Pitch) / dx;
            float dRoll = abs(sp.y - yRoll) * inversesqrt(1.0 + slopeRoll * slopeRoll);
            float dPitch = abs(sp.y - yPitch) * inversesqrt(1.0 + slopePitch * slopePitch);

            float lineRoll = aaMask(dRoll - 0.0065, px) + exp(-dRoll * 38.0) * 0.35;
            float linePitch = aaMask(dPitch - 0.0065, px) + exp(-dPitch * 38.0) * 0.35;
            col += vec3(0.05, 0.88, 1.0) * lineRoll * boxMask;
            col += vec3(0.98, 0.65, 0.22) * linePitch * boxMask;
        }
        col = mix(col, accent * 0.55, aaMask(abs(boxD) - 0.003, px));
    }

    // Bottom half: 10x Ultra-Precision Micro-Bullseye centered at (0.0, -0.46)
    vec2 mp = p - vec2(0.0, -0.46);
    float mr = length(mp);
    if (mr < 0.42) {
        float microChamber = aaMask(mr - 0.36, px);
        col = mix(col, vec3(0.020, 0.028, 0.042), microChamber);
        col += accent * aaMask(abs(mr - 0.36) - 0.003, px) * 0.7;
        col += vec3(0.30, 0.40, 0.52) * aaMask(abs(mr - 0.18) - 0.002, px);
        col += vec3(0.30, 0.40, 0.52)
            * (aaMask(abs(mp.x) - 0.002, px) + aaMask(abs(mp.y) - 0.002, px)) * microChamber;

        vec2 microOffset = clamp(vec2(uRollDeg, uPitchDeg) / 1.5, -1.0, 1.0) * 0.30;
        float dotR = length(mp - microOffset);
        col += accent * (aaMask(dotR - 0.042, px) + exp(-dotR * 18.0) * 0.45);
    }
    return col;
}

void main() {
    float minDim = min(uResolution.x, uResolution.y);
    vec2 p = (gl_FragCoord.xy - 0.5 * uResolution) / (minDim * 0.5);
    float px = 2.0 / max(minDim, 1.0);
    vec3 accent = computeAccentColor();

    vec3 color;
    if (uMode == 1) {
        color = renderEdgeVialMode(p, px, accent);
    } else if (uMode == 2) {
        color = renderWaveformScopeMode(p, px, accent);
    } else {
        color = renderBullseyeMode(p, px, accent);
    }

    fragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
)glsl";

} // namespace apex::shaders
