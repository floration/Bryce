#version 450
layout(set = 0, binding = 1) uniform sampler2D font;
layout(location = 0) in vec2 vuv;
layout(location = 1) in vec4 vc;
layout(location = 0) out vec4 o;
void main() {
    float a = texture(font, vuv).a;
    o = vec4(pow(vc.rgb, vec3(2.2)), vc.a * a);
}
