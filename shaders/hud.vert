#version 450
#include "common.glsl"
layout(location = 0) in vec2 p;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec4 c;
layout(location = 0) out vec2 vuv;
layout(location = 1) out vec4 vc;
void main() {
    vuv = uv;
    vc = c;
    gl_Position = vec4(p.x / u.params.z * 2.0 - 1.0, p.y / u.params.w * 2.0 - 1.0, 0.0, 1.0);
}
