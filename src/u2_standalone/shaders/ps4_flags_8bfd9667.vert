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
    vec4 towardLight; // xyz = PS4 Lraw, w = time
} vsUbo;

layout(location=0) out vec4 out_attr0;
layout(location=1) out vec4 out_attr1;
layout(location=2) out vec4 out_attr2;
layout(location=3) out vec4 out_attr3;
layout(location=4) out vec4 out_attr4;
layout(location=5) out vec4 out_attr5;
layout(location=6) out vec4 out_attr6;

void main() {
    vec3 pos=position;
    if(vsUbo.towardLight.w>0.0) {
        // C121a: PS4 VS 61c3eb5b (Submesh26 prayer flags) wind displacement matching zprepass.
        vec3 windAttr=vec3(sh[6].w,sh[7].w,sh[8].w);
        float w2=dot(windAttr,windAttr);
        if(w2>0.0 && w2<3.0) {
            float w=sqrt(w2);
            float t=vsUbo.towardLight.w;
            const float windAmp=0.20;
            const float normalBias=3.0;
            const float windSpeed=8.0;
            const vec3 windDir=vec3(-0.571547568,0.0816496536,0.816496551);
            const float invWavelength=0.5;
            const float gustFreq=0.02;
            const float gustPow=6.0;
            const float gustFloor=0.20;
            const float windPush=3.0;
            vec3 phasePos=pos+(normalBias/w)*windAttr-(t+0.1*w)*windSpeed*windDir;
            float gust=gustFloor+pow(0.5+0.5*sin(gustFreq*dot(windDir,phasePos)),gustPow);
            vec3 p=phasePos*invWavelength;
            float s0=sin(0.16*p.x-0.40*p.y-0.72*p.z);
            float s1=sin(0.24*p.y+0.40*p.z);
            float s2=sin(0.56*p.x);
            vec3 turb=0.5*vec3(s0+s1*s2,s2+s0*s1,s1+s0*s2);
            pos+=(windAmp*w*gust)*(windPush*windDir+turb);
        }
    }
    gl_Position=vsUbo.viewProj*vec4(pos,1.0);
    gl_Position.y=-gl_Position.y;

    vec3 n=normalize(normal);
    vec3 toEye=vsUbo.cameraPos.xyz-pos;
    float eyeLen2=dot(toEye,toEye);
    vec3 V=eyeLen2>1e-12 ? toEye*inversesqrt(eyeLen2) : vec3(0.0,0.0,1.0);

    out_attr0=vec4(uv,uv);
    out_attr1=vec4(pos,gl_Position.w);
    out_attr2=vec4(n,0.0);
    out_attr3=vec4(0.1,0.1,0.1,0.1);
    vec3 bakedRgb=vec3(sh[1].w,sh[2].w,sh[3].w);
    float bakedW=sh[4].w;
    out_attr4=vec4(6.99961996*bakedRgb,bakedW);
    out_attr5=vec4(0.5*(V+n),0.0);
    out_attr6=vec4(0.5*(V+vsUbo.towardLight.xyz),0.0);
}
