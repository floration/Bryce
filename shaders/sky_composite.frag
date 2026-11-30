#version 450
layout(set = 0, binding = 3) uniform sampler2D skyTex;
layout(location = 0) in vec2 ndc;
layout(location = 0) out vec4 o;
void main() { o = vec4(texture(skyTex, ndc * 0.5 + 0.5).rgb, 1.0); }
