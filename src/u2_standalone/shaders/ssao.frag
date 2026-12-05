#version 450
layout(set=0,binding=0) uniform sampler2D g_tDepth;
layout(location=0) in vec2 texcoord;
layout(location=0) out float outputAo;
layout(push_constant) uniform SsaoParams {
    mat4 viewProj;
    mat4 invViewProj;
    vec4 eyeAndParams; // xyz = camera world pos, w = radius (meters)
} pc;

vec3 reconstructWorld(vec2 uv, float depth) {
    vec4 clip=vec4(uv*2.0-1.0, depth, 1.0);
    vec4 world=pc.invViewProj*clip;
    return world.xyz/world.w;
}

float ign(vec2 px) {
    return fract(52.9829189*fract(dot(px,vec2(0.06711056,0.00583715))));
}

void main() {
    float centerDepth=texture(g_tDepth,texcoord).r;
    if(centerDepth>=0.99999) {
        outputAo=1.0;
        return;
    }
    vec3 worldPos=reconstructWorld(texcoord,centerDepth);
    vec3 dx=dFdx(worldPos);
    vec3 dy=dFdy(worldPos);
    vec3 n=cross(dx,dy);
    float n2=dot(n,n);
    if(n2<1e-12) {
        outputAo=1.0;
        return;
    }
    n*=inversesqrt(n2);
    // Ensure normal faces the camera (for both perspective and orthographic views).
    vec3 toCam=pc.eyeAndParams.xyz-worldPos;
    if(dot(toCam,toCam)>1e-12 && dot(n,toCam)<0.0) n=-n;

    vec3 up=(abs(n.y)<0.9) ? vec3(0.0,1.0,0.0) : vec3(1.0,0.0,0.0);
    vec3 tangent=normalize(cross(up,n));
    vec3 bitangent=cross(n,tangent);

    float radius=pc.eyeAndParams.w;
    float baseAngle=ign(gl_FragCoord.xy)*6.2831853;
    float occ=0.0;
    const int SAMPLES=16;
    const float GOLDEN_ANGLE=2.39996323;
    for(int i=0;i<SAMPLES;++i) {
        float fi=float(i)+0.5;
        float rFrac=sqrt(fi/float(SAMPLES));
        float angle=baseAngle+fi*GOLDEN_ANGLE;
        // Cosine-weighted hemisphere offset along normal + tangent plane.
        float sinT=rFrac;
        float cosT=sqrt(max(0.0,1.0-sinT*sinT));
        vec3 dir=tangent*(cos(angle)*sinT)+bitangent*(sin(angle)*sinT)+n*cosT;
        vec3 sampleWorld=worldPos+dir*(radius*(0.15+0.85*rFrac));
        vec4 sClip=pc.viewProj*vec4(sampleWorld,1.0);
        if(abs(sClip.w)<1e-6) continue;
        vec2 sUv=(sClip.xy/sClip.w)*0.5+0.5;
        if(sUv.x<0.0 || sUv.x>1.0 || sUv.y<0.0 || sUv.y>1.0) continue;
        float sDepth=texture(g_tDepth,sUv).r;
        if(sDepth>=0.99999) continue;
        vec3 occWorld=reconstructWorld(sUv,sDepth);
        vec3 diff=occWorld-worldPos;
        float dist=length(diff);
        float proj=dot(diff,n);
        if(proj>0.015 && dist<radius*1.5) {
            float rangeCheck=smoothstep(radius*1.5,0.0,dist);
            occ+=rangeCheck*smoothstep(0.015,0.12,proj);
        }
    }
    // C115j: calibrated to PS4 buf_ssao_1149b0 readback range [0.65, 0.94] (mean ~0.76).
    outputAo=clamp(1.0-(occ/float(SAMPLES))*0.55,0.60,1.0);
}
