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
    vec4 towardLight;
} vsUbo;

layout(location=0) out vec4 out_attr0;
layout(location=1) out vec4 out_attr1;
layout(location=2) out vec4 out_attr2;
layout(location=3) out vec4 out_attr3;
layout(location=4) out vec4 out_attr4;
layout(location=5) out vec4 out_attr5;

void main() {
    gl_Position=vsUbo.viewProj*vec4(position,1.0);
    gl_Position.y=-gl_Position.y;

    vec3 n=normalize(normal);
    vec3 toEye=vsUbo.cameraPos.xyz-position;
    float eyeLen2=dot(toEye,toEye);
    vec3 V=eyeLen2>1e-12 ? toEye*inversesqrt(eyeLen2) : vec3(0.0,0.0,1.0);

    // Match PS4 VS 3797ed97 outputs for PS 617ebf88 (temple-cloth-banner-single).
    vec3 vc=vec3(sh[6].w,sh[7].w,sh[8].w);
    vec3 w=(dot(vc,vc)>1e-6) ? pow(clamp(vc,vec3(0.0),vec3(1.0)),vec3(2.2)) : vec3(1.0);
    out_attr0=vec4(uv,uv);
    out_attr1=vec4(position,gl_Position.w);
    out_attr2=vec4(n,0.0);
    out_attr3=vec4(w,1.0);
    out_attr4=vec4(0.5*(V+n),0.0);
    out_attr5=vec4(0.5*(V+vsUbo.towardLight.xyz),0.0);
}
