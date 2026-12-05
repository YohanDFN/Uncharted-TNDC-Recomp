#version 450
invariant gl_Position;
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 tangent;
layout(location=3) in vec2 uv;
layout(location=4) in vec4 sh[9];
layout(location=0) out vec3 worldNormal;
layout(location=1) out vec4 worldTangent;
layout(location=2) out vec2 texcoord;
layout(location=3) out vec4 coefficients[9];
layout(location=12) out vec4 worldPosition;
layout(location=13) out vec4 shadowCoord;
layout(location=14) out vec4 camShadowCoord;
layout(location=15) out vec4 nearShadowCoord;
layout(set=0,binding=4) uniform ShadowUniform {
    mat4 lightViewProj;
    mat4 nearLightViewProj;
} shadowUbo;
layout(push_constant) uniform Parameters {
    mat4 viewProj;
    vec4 tint;
    vec4 towardLight;
    vec4 flags; // normal map present, lighting present, double-sided, translucency
    vec4 cameraPos; // xyz = eye world position, w = directional sun scale
} pc;
void main() {
    vec3 pos=position;
    if(pc.flags.w>0.0 && pc.towardLight.w>0.0) {
        // C121a: PS4 VS 61c3eb5b (Submesh26 prayer flags) wind displacement.
        // attr4.xyz is packed into sh[6..8].w (zero on rope anchors and skinned foliage).
        vec3 windAttr=vec3(sh[6].w,sh[7].w,sh[8].w);
        float w2=dot(windAttr,windAttr);
        if(w2>0.0 && w2<3.0) {
            float w=sqrt(w2);
            float t=pc.towardLight.w;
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
    gl_Position=pc.viewProj*vec4(pos,1);
    gl_Position.y=-gl_Position.y; // CPU screen.y = (1 - ndc.y) * height/2
    worldNormal=normal;
    worldTangent=tangent;
    texcoord=uv;
    worldPosition=vec4(pos,sh[0].w);
    shadowCoord=shadowUbo.lightViewProj*vec4(pos,1.0);
    camShadowCoord=shadowUbo.lightViewProj*vec4(pc.cameraPos.xyz,1.0);
    nearShadowCoord=shadowUbo.nearLightViewProj*vec4(pos,1.0);
    for(int j=0;j<9;++j) coefficients[j]=sh[j];
}
