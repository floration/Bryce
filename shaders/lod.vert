#version 450
#include "common.glsl"
// Distant terrain (lod.cpp): position plus an sRGB colour and a face shade packed in one word.
layout(location = 0) in vec3 pos;
layout(location = 1) in uint pk;
layout(location = 0) out vec3 wp;
layout(location = 1) out vec3 wn;
layout(location = 2) out vec3 wc;
layout(location = 3) out vec4 mat;
layout(location = 4) out float alpha;
layout(location = 5) out vec3 tuv;
layout(location = 6) out vec3 lnrm;
void main() {
    vec3 c = vec3(float(pk & 255u), float((pk >> 8) & 255u), float((pk >> 16) & 255u)) / 255.0;
    float shade = float((pk >> 24) & 255u) / 255.0;
    float day = u.lightInfo.z;
    float bright = 0.02 + 0.98 * pow(pow(0.8, 15.0 - 15.0 * day), 1.6);
    vec3 tint = mix(vec3(0.62, 0.7, 0.95), vec3(1.0), clamp(day * 1.5 - 0.2, 0.0, 1.0));
    wc = pow(c, vec3(2.2)) * tint * (bright * pow(shade, 1.5) * 1.2);  // as terrain.vert lights block faces
    wp = pos;
    wn = vec3(0.0, 1.0, 0.0);
    tuv = vec3(0.0);
    lnrm = vec3(0.0);
    mat = vec4(0.0, 0.0, 0.0, 3.0);
    alpha = 1.0;
    gl_Position = u.vpFar * vec4(pos, 1.0);
}
