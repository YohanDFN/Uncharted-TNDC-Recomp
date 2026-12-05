#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec4 color;
layout(location=2) in vec2 uv;
layout(location=0) out vec4 particleColor;
layout(location=1) out vec2 texcoord;
layout(location=2) out vec3 worldPos;
layout(push_constant) uniform Parameters { mat4 view_projection; vec4 anim; } pc;
void main() {
    vec3 pos=position;
    if(pc.anim.x>0.0) {
        float t=pc.anim.x;
        pos.x+=sin(t*0.55+pos.y*1.7+pos.z*0.9)*0.12;
        pos.y+=sin(t*0.35+pos.x*1.3)*0.08;
        pos.z+=cos(t*0.45+pos.x*0.8)*0.10;
    }
    gl_Position=pc.view_projection*vec4(pos,1.0);
    gl_Position.y=-gl_Position.y; // Same CPU camera to Vulkan viewport convention as temple/godrays.
    particleColor=color;
    texcoord=uv;
    worldPos=pos;
}
