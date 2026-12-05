#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
layout(location=2) in vec4 attr1;
layout(location=0) out vec2 texcoord;
layout(location=1) out vec4 color;
layout(location=2) out vec4 worldClip;
layout(location=3) out vec3 noiseAttr3;
layout(location=4) out vec3 noiseAttr4;
layout(push_constant) uniform Parameters {
    mat4 viewProj;
    vec4 weights; // absolute normalized camera forward, sun scale
    vec4 phase; // x = VS[36]
} pc;
void main() {
    gl_Position=pc.viewProj*vec4(position,1);
    worldClip=vec4(position,gl_Position.w);
    gl_Position.y=-gl_Position.y;
    texcoord=uv;
    color=attr1;
    noiseAttr3=0.5*0.35*pc.weights.xyz;
    noiseAttr4=0.35*position+fract(pc.phase.x*vec3(0,0.075,0));
}
