#version 450
#include "common.glsl"
layout(location = 0) in vec2 ndc;
layout(location = 0) out vec4 o;
void main() {
    vec4 a = u.ivp * vec4(ndc, 1.0, 1.0);
    vec4 b = u.ivp * vec4(ndc, 0.0, 1.0);
    vec3 d = normalize(a.xyz / a.w - b.xyz / b.w);
    vec3 col = skyColor(d, true);
    float night = clamp(1.0 - u.skyTop.b * 7.0, 0.0, 1.0);
    if (night > 0.0 && d.y > 0.0) {
        vec3 q = floor(d * 320.0);
        float h = hash12(q.xy + q.z * 17.31);
        float tw = 0.6 + 0.4 * sin(u.params.x * 3.0 + h * 50.0);
        col += vec3(step(0.9975, h) * night * tw * smoothstep(0.0, 0.2, d.y));
    }
    o = vec4(tonemap(col), 1.0);
}
