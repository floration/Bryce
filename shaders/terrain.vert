#version 450
#include "common.glsl"
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 nrm;
layout(location = 2) in vec3 col;
layout(location = 9) in vec3 uvt;
layout(location = 0) out vec3 wp;
layout(location = 1) out vec3 wn;
layout(location = 2) out vec3 wc;
layout(location = 3) out vec4 mat;
layout(location = 4) out float alpha;
layout(location = 5) out vec3 tuv;
layout(location = 6) out vec3 lnrm;
void main() {
    wp = pos; wn = nrm; wc = col;
    tuv = uvt;
    lnrm = vec3(0.0);
    mat = vec4(0.12, 0.0, 0.0, 2.0);
    alpha = 1.0;
    gl_Position = u.vp * vec4(pos, 1.0);
}
