#version 450
#include "common.glsl"
// where this chunk or tile sits relative to the render origin (its vertices are local to it)
layout(push_constant) uniform Place { vec4 off; } place;
layout(location = 0) in vec3 pos;
void main() { gl_Position = u.lightVP * vec4(pos + place.off.xyz, 1.0); }
