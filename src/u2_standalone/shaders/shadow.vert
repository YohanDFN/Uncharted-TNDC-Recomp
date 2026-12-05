#version 450
layout(location=0) in vec3 position;
layout(location=3) in vec2 uv;
layout(location=0) out vec2 texcoord;
layout(push_constant) uniform Parameters {
    mat4 viewProj;
    vec4 tint;
    vec4 towardLight;
    vec4 flags;
    vec4 cameraPos;
} pc;
void main() {
    vec3 pos=position;
    if(pc.flags.w>0.0 && pc.towardLight.w>0.0) {
        float t=pc.towardLight.w;
        float sway=sin(t*1.3+pos.x*0.7+pos.z*0.5)*0.035+sin(t*2.7+pos.y*1.1)*0.015;
        pos.x+=sway;
        pos.z+=sway*0.6;
    }
    gl_Position=pc.viewProj*vec4(pos,1.0);
    texcoord=uv;
}
