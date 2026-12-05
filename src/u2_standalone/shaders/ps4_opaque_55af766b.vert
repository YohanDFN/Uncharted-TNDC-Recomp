#version 450
invariant gl_Position;
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 tangent;
layout(location=3) in vec2 uv;
layout(location=4) in vec4 sh[9];

layout(set=1,binding=0) uniform Ps4OpaqueVsUbo {
    mat4 viewProj;
    vec4 cameraPos;
    vec4 towardLight; // PS4 Lraw = (-0.06432, 1.0, -0.17663)
} vsUbo;

layout(location=0) out vec4 out_attr0;
layout(location=1) out vec4 out_attr1;
layout(location=2) out vec4 out_attr2;
layout(location=3) out vec4 out_attr3;
layout(location=4) out vec4 out_attr4;
layout(location=5) out vec4 out_attr5;
layout(location=6) out vec4 out_attr6;
layout(location=7) out vec4 out_attr7;

void main() {
    vec3 pos=position;
    gl_Position=vsUbo.viewProj*vec4(pos,1.0);
    gl_Position.y=-gl_Position.y;

    vec3 n=normalize(normal);
    vec3 toEye=vsUbo.cameraPos.xyz-pos;
    float eyeLen2=dot(toEye,toEye);
    vec3 V=eyeLen2>1e-12 ? toEye*inversesqrt(eyeLen2) : vec3(0.0,0.0,1.0);

    // Match PS4 VS 50411a0b / faf6726b / 61c3eb5b / 38a25ba5 outputs for baked #21 shaders.
    out_attr0=vec4(uv,uv);
    out_attr1=vec4(pos,gl_Position.w);
    out_attr2=vec4(n,0.0);
    out_attr3=vec4(0.1,0.1,0.1,0.1);
    vec3 bakedRgb=vec3(sh[1].w,sh[2].w,sh[3].w);
    float bakedW=sh[4].w;
    out_attr4=vec4(6.99961996*bakedRgb,bakedW);
    out_attr5=vec4(0.5*(V+n),0.0);
    out_attr6=vec4(0.5*(V+vsUbo.towardLight.xyz),0.0);
    float vtxBlend=sh[0].w>=1.0 ? clamp(sh[0].w-1.0,0.0,1.0) : 1.0;
    out_attr7=vec4(vtxBlend,0.0,0.0,0.0);
}
