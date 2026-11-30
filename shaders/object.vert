#version 450
#include "common.glsl"
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 nrm;
layout(location = 2) in vec3 col;
layout(location = 3) in vec4 m0;
layout(location = 4) in vec4 m1;
layout(location = 5) in vec4 m2;
layout(location = 6) in vec4 m3;
layout(location = 7) in vec4 icol;
layout(location = 8) in vec4 imat;
layout(location = 0) out vec3 wp;
layout(location = 1) out vec3 wn;
layout(location = 2) out vec3 wc;
layout(location = 3) out vec4 mat;
layout(location = 4) out float alpha;
layout(location = 5) out vec3 tuv;
layout(location = 6) out vec3 lnrm;
void main() {
    mat4 M = mat4(m0, m1, m2, m3);
    vec4 w = M * vec4(pos, 1.0);
    wp = w.xyz;
    wn = transpose(inverse(mat3(M))) * nrm;
    wc = col * icol.rgb;
    alpha = icol.a;
    mat = imat;
    tuv = pos;   // object-space position, used to texture block cubes
    lnrm = nrm;
    gl_Position = u.vp * w;
}
