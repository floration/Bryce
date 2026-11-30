#version 450
#include "common.glsl"
layout(location = 0) in vec3 pos;
void main() { gl_Position = u.lightVP * vec4(pos, 1.0); }
