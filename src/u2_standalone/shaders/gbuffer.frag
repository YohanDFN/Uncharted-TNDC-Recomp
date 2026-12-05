#version 450
layout(set=0,binding=0) uniform sampler2D g_tColorMap;
layout(set=0,binding=1) uniform sampler2D g_tNormalMap;
layout(set=0,binding=3) uniform sampler2D g_tShadowMap;
layout(set=0,binding=12) uniform sampler2D g_tShadowMapNear;
layout(location=0) in vec3 worldNormal;
layout(location=1) in vec4 worldTangent;
layout(location=2) in vec2 texcoord;
layout(location=3) in vec4 coefficients[9];
layout(location=12) in vec4 worldPosition;
layout(location=13) in vec4 shadowCoord;
layout(location=14) in vec4 camShadowCoord;
layout(location=15) in vec4 nearShadowCoord;
layout(push_constant) uniform Parameters {
    mat4 viewProj;
    vec4 tint;
    vec4 towardLight;
    vec4 flags; // normal map present, lighting present, double-sided, translucency
    vec4 cameraPos; // xyz = eye world position, w = directional sun scale
} pc;
layout(location=0) out vec4 outNormal;
layout(location=1) out vec4 outDiffShadow;

void main() {
    if(texture(g_tColorMap,texcoord).a<0.5) discard;
    vec3 n=normalize(worldNormal);
    if(pc.flags.x>0.5 && dot(worldTangent.xyz,worldTangent.xyz)>1e-6) {
        vec3 t=worldTangent.xyz-n*dot(n,worldTangent.xyz);
        if(dot(t,t)>1e-6) {
            t=normalize(t);
            vec3 b=normalize(cross(n,t))*worldTangent.w;
            vec2 nm=texture(g_tNormalMap,texcoord).rg*2.0-1.0;
            float nz=sqrt(max(1.0-dot(nm,nm),0.0));
            n=normalize(t*nm.x+b*nm.y+n*nz);
        }
    }
    float frontSunDot=max(dot(n,normalize(pc.towardLight.xyz)),0.0);
    if(pc.flags.z>0.5 && !gl_FrontFacing) {
        n=-n;
    }
    float shadow=1.0;
    if(pc.cameraPos.w>0.0) {
        float nearShadow=1.0;
        float farShadow=1.0;
        if(abs(nearShadowCoord.w)>1e-6) {
            vec3 nsc=nearShadowCoord.xyz/nearShadowCoord.w;
            vec2 nuv=nsc.xy*0.5+0.5;
            if(nuv.x>=0.02 && nuv.x<=0.98 && nuv.y>=0.02 && nuv.y<=0.98 && nsc.z>=0.0 && nsc.z<=1.0) {
                float texel=1.0/2048.0;
                float bias=max(0.0012*(1.0-frontSunDot),0.00025);
                float sum=0.0;
                for(int ox=-1;ox<=1;++ox) for(int oy=-1;oy<=1;++oy) {
                    float depth=texture(g_tShadowMapNear,nuv+vec2(float(ox),float(oy))*texel).r;
                    sum+=(nsc.z-bias<=depth) ? 1.0 : 0.0;
                }
                nearShadow=sum/9.0;
            }
        }
        if(abs(shadowCoord.w)>1e-6) {
            vec3 sc=shadowCoord.xyz/shadowCoord.w;
            vec2 suv=sc.xy*0.5+0.5;
            if(suv.x>=0.0 && suv.x<=1.0 && suv.y>=0.0 && suv.y<=1.0 && sc.z>=0.0 && sc.z<=1.0) {
                float texel=1.0/2048.0;
                float bias=max(0.0025*(1.0-frontSunDot),0.0005);
                float sum=0.0;
                for(int ox=-1;ox<=1;++ox) for(int oy=-1;oy<=1;++oy) {
                    float depth=texture(g_tShadowMap,suv+vec2(float(ox),float(oy))*texel).r;
                    sum+=(sc.z-bias<=depth) ? 1.0 : 0.0;
                }
                farShadow=sum/9.0;
            }
        }
        shadow=min(nearShadow,farShadow);
    }
    outNormal=vec4(0.5*n+0.5,1.0);
    outDiffShadow=vec4(0.0,0.0,0.0,shadow);
}
