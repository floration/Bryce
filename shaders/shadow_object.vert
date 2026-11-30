#version 450
#include "common.glsl"
layout(location = 0) in vec3 pos;
layout(location = 3) in vec4 m0;
layout(location = 4) in vec4 m1;
layout(location = 5) in vec4 m2;
layout(location = 6) in vec4 m3;
void main() { gl_Position = u.lightVP * (mat4(m0, m1, m2, m3) * vec4(pos, 1.0)); }
