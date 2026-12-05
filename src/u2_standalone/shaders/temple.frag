#version 450
layout(set=0,binding=0) uniform sampler2D g_tColorMap;
layout(set=0,binding=1) uniform sampler2D g_tNormalMap;
layout(set=0,binding=2) uniform sampler2D g_tSpecMaskMap;
layout(set=0,binding=3) uniform sampler2D g_tShadowMap;
layout(set=0,binding=4) uniform ShadowUniform {
    mat4 lightViewProj;
    mat4 nearLightViewProj;
} shadowUbo;
layout(set=0,binding=5) uniform sampler2D g_tColorMap2;
layout(set=0,binding=6) uniform sampler2D g_tSpecMaskMap2;
layout(set=0,binding=7) uniform sampler2D g_tBlendMap;
layout(set=0,binding=8) uniform BlendUniform {
    vec4 blendParams; // x = softness, y = offset, z = uvScale, w = active
    vec4 translucencyRgb; // xyz = C*T RGB, w = active (>0.5)
    vec4 diffuse2Tint; // xyz = g_cDiffuse2 linear tint (f1ef5c58)
    vec4 blendColor; // xyz = g_cBlendColor linear seam tint (f1ef5c58/6d84e189/56f7ad4c), w = disable envSpec (>0.5, C121c)
} blendUbo;
layout(set=0,binding=9) uniform sampler2D g_tSsao;
layout(set=0,binding=10) uniform samplerCube g_tEnvCube;
layout(set=0,binding=11) uniform EnvCubeUniform {
    vec4 proxyMin;
    vec4 proxyMax;
    vec4 probePos;
    vec4 invRow0;
    vec4 invRow1;
    vec4 invRow2;
    vec4 proxyTrans;
    vec4 params; // x = intensity, y = maxLod, z = active (>0.5)
} envCube;
layout(set=0,binding=12) uniform sampler2D g_tShadowMapNear;
layout(set=0,binding=13) uniform sampler2D g_tFogNoise;
layout(location=0) in vec3 worldNormal;
layout(location=1) in vec4 worldTangent;
layout(location=2) in vec2 texcoord;
layout(location=3) in vec4 coefficients[9];
layout(location=12) in vec4 worldPosition;
layout(location=13) in vec4 shadowCoord;
layout(location=14) in vec4 camShadowCoord;
layout(location=15) in vec4 nearShadowCoord;
layout(location=0) out vec4 outputColor;
layout(push_constant) uniform Parameters {
    mat4 viewProj;
    vec4 tint;
    vec4 towardLight;
    vec4 flags; // normal map present, lighting present, double-sided lighting, translucency scale
    vec4 cameraPos; // xyz = eye world position, w = directional sun scale
} pc;
vec3 srgbEncode(vec3 v) {
    return mix(1.055*pow(v,vec3(1.0/2.4))-0.055,12.92*v,lessThanEqual(v,vec3(0.0031308)));
}
vec3 srgbDecode(vec3 v) {
    return mix(pow((v+0.055)/1.055,vec3(2.4)),v/12.92,lessThanEqual(v,vec3(0.04045)));
}
vec3 sampleEnvCubemap(vec3 worldPos, vec3 R, float smoothness) {
    vec3 rel=worldPos-envCube.proxyTrans.xyz;
    vec3 pLocal=vec3(dot(envCube.invRow0.xyz,rel),dot(envCube.invRow1.xyz,rel),dot(envCube.invRow2.xyz,rel));
    vec3 rLocal=vec3(dot(envCube.invRow0.xyz,R),dot(envCube.invRow1.xyz,R),dot(envCube.invRow2.xyz,R));
    vec3 safeR=mix(rLocal,sign(rLocal)*1e-5+vec3(1e-5),lessThan(abs(rLocal),vec3(1e-5)));
    vec3 invR=1.0/safeR;
    vec3 tMin=(envCube.proxyMin.xyz-pLocal)*invR;
    vec3 tMax=(envCube.proxyMax.xyz-pLocal)*invR;
    vec3 tFar=max(tMin,tMax);
    float tHit=max(min(min(tFar.x,tFar.y),tFar.z),0.0);
    vec3 hitWorld=worldPos+R*tHit;
    vec3 cubeDir=normalize(hitWorld-envCube.probePos.xyz);
    float lod=clamp(1.0-smoothness,0.0,1.0)*envCube.params.y;
    vec4 rawCube=textureLod(g_tEnvCube,cubeDir,lod);
    // #14 43b8ee5e decodes the RGB and multiplier together, then scales by four.
    return pow(max(rawCube.rgb,vec3(0.0)),vec3(2.2))*pow(max(rawCube.a,0.0),2.2)*4.0;
}
vec3 evalShIrradiance(vec3 d) {
    float x=d.x,y=d.y,z=d.z;
    // ELF D03C56..D03CFF: radiance SH -> diffuse irradiance convolution.
    float basis[9]=float[9](0.886227,1.023328*y,1.023328*z,1.023328*x,
        0.858086*x*y,0.858086*y*z,0.743125*z*z-0.247708,
        0.858086*x*z,0.429043*(x*x-y*y));
    vec3 irr=vec3(0);
    for(int j=0;j<9;++j) irr+=basis[j]*coefficients[j].rgb;
    return max(irr,vec3(0.0));
}
void main() {
    vec4 color=texture(g_tColorMap,texcoord);
    if(color.a<0.5) discard;
    float blendW=0.0;
    if(blendUbo.blendParams.w>0.5) {
        float blendMask=texture(g_tBlendMap,texcoord*blendUbo.blendParams.z).g;
        if(worldPosition.w>=1.0) {
            // C113: PS4 55af766b.glsl per-vertex blend law (id=4 stream -> out_attr7.x, fd[119]=softness).
            // 55af766b mixes from layer2 (fs_img5) to layer1 (fs_img1) with _553, so layer2 weight is 1 - _553.
            float vtxBlend=worldPosition.w-1.0;
            float s2=max(2.0*blendUbo.blendParams.x,1e-4);
            float edge=(s2+1.0)*vtxBlend-s2;
            blendW=1.0-clamp((blendMask-edge)/s2,0.0,1.0);
        } else {
            float softness=max(blendUbo.blendParams.x,1e-4);
            blendW=clamp((blendMask-(1.0-blendUbo.blendParams.y))/softness,0.0,1.0);
        }
        vec4 color2=texture(g_tColorMap2,texcoord);
        // C120c: PS4 f1ef5c58/6d84e189/56f7ad4c layer-2 diffuse tint + transition seam tint.
        color2.rgb*=blendUbo.diffuse2Tint.rgb;
        color.rgb=mix(color.rgb,color2.rgb,blendW);
        float seamFactor=abs(2.0*blendW-1.0);
        color.rgb*=mix(blendUbo.blendColor.rgb,vec3(1.0),seamFactor);
    }
    vec3 vertexNormal=normalize(worldNormal);
    vec3 n=vertexNormal;
    vec3 t=worldTangent.xyz-dot(worldTangent.xyz,n)*n;
    if(pc.flags.x>0.5 && abs(worldTangent.w)>0.5 && dot(t,t)>1e-24) {
        t=normalize(t);
        vec3 b=cross(n,t)*sign(worldTangent.w);
        vec3 mapped=texture(g_tNormalMap,texcoord).xyz*2-1;
        n=normalize(t*mapped.x+b*mapped.y+n*mapped.z);
    }
    float frontSunDot=max(dot(n,normalize(pc.towardLight.xyz)),0.0);
    // Reverse the complete mapped normal: tangent-space detail follows the back face.
    if (pc.flags.z>0.5 && !gl_FrontFacing) {
        n=-n;
        vertexNormal=-vertexNormal;
    }
    vec3 albedo=color.rgb*srgbDecode(pc.tint.rgb);
    vec3 linear;
    if(pc.flags.y>0.5) {
        bool hasBaked=coefficients[5].w>0.5;
        vec3 shIrradiance=vec3(0.0);
        vec3 totalLight;
        if(hasBaked) {
            // C113: 55af766b uses baked RGB scaled by fd[50] and the squared normal agreement.
            vec3 bakedRgb=vec3(coefficients[1].w,coefficients[2].w,coefficients[3].w);
            float agreement=clamp(dot(n,vertexNormal),0.0,1.0);
            totalLight=6.99962*bakedRgb*(agreement*agreement);
        } else {
            shIrradiance=evalShIrradiance(n);
            totalLight=shIrradiance;
        }
        // GCN property map (-property.tga): R = metallic, G = smoothness, B = AO.
        vec3 prop=texture(g_tSpecMaskMap,texcoord).rgb;
        if(blendUbo.blendParams.w>0.5) {
            vec3 prop2=texture(g_tSpecMaskMap2,texcoord).rgb;
            prop=mix(prop,prop2,blendW);
        }
        float metallic=prop.r;
        float smoothness=prop.g;
        float ao=prop.b;
        float ssao=1.0;
        if(pc.cameraPos.w>0.0) {
            ssao=texture(g_tSsao,gl_FragCoord.xy/vec2(1920.0,1080.0)).r;
            // 55af766b multiplies baked indirect diffuse by SSAO (fs_img7.w).
            totalLight*=ssao;
        } else if(!hasBaked) {
            totalLight*=mix(1.0,ao,0.5);
        }
        // Normalized warm sun ratio from captured g_leGameLightDatabase (89.14, 69.86, 46.22).
        const vec3 sunTint=vec3(1.0,0.7837,0.5185);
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
            // The global map can contain casters beyond the near cascade's depth range.
            shadow=min(nearShadow,farShadow);
        }
        // Preserve the existing C4 lighting path; RGB transmission is solar only.
        if(pc.cameraPos.w<=0.0 && pc.flags.w>0.0 && !gl_FrontFacing) {
            totalLight+=pc.flags.w*sunTint*frontSunDot*shadow;
        }
        vec3 specular=vec3(0.0);
        float diffFresnel=1.0;
        if(pc.cameraPos.w>0.0) {
            vec3 L=normalize(pc.towardLight.xyz);
            float ndotl=max(dot(n,L),0.0);
            // C40/C113: PS4 0x55af766b direct sun + zenith fill without leaking sun into occluded areas.
            float zenith=max(n.y,0.0);
            bool translucentBackFace=blendUbo.translucencyRgb.w>0.5 && !gl_FrontFacing;
            float diffuseSunDot=(translucentBackFace && frontSunDot>0.0) ? frontSunDot : ndotl;
            vec3 toEye=pc.cameraPos.xyz-worldPosition.xyz;
            // 55af766b c40_trace: distance fade [-0.2, 8] (35..40 m) blends dynamic shadow to baked far shadow id=8.w.
            float shadowFade=clamp(-0.2*length(toEye)+8.0,0.0,1.0);
            float farShadowBaked=hasBaked ? clamp(coefficients[4].w,0.0,1.0) : 1.0;
            float effectiveShadow=mix(farShadowBaked,shadow,shadowFade);
            const vec3 ps4SunRgb=vec3(89.139,69.8635,46.2246);
            vec3 solarRadiance=pc.cameraPos.w*ps4SunRgb*(effectiveShadow*ssao);
            vec3 directSun=solarRadiance*diffuseSunDot;
            // C115c: PS4 8bfd9667, D * (1 + backFace * C * T).
            if(translucentBackFace) directSun*=vec3(1.0)+blendUbo.translucencyRgb.xyz;
            totalLight+=directSun;
            if(dot(toEye,toEye)>1e-12) {
                vec3 V=normalize(toEye);
                vec3 R=reflect(-V,n);
                float ndotv=max(dot(n,V),0.0);
                float fresnel5=pow(1.0-ndotv,5.0);
                diffFresnel=1.0-0.5*fresnel5*smoothness;
                // Shader 0x6d84e189: fresnelSpec = 0.85 * sqrt(smoothness) * F5 + 0.15; specTint = mix(fresnelSpec, 5*albedo, metallic).
                float fresnelSpec=0.85*(sqrt(smoothness)*fresnel5)+0.15;
                vec3 specTint=mix(vec3(fresnelSpec),5.0*albedo,metallic);
                float specEnergy=0.5+smoothness;
                if(!hasBaked && envCube.params.z>0.5 && blendUbo.blendColor.w<0.5) {
                    // C117b: PS4 a3abc74e (fd[136]=1, fd[134]=0) zeroes SH specular and uses
                    // 5 * envCube * (1 - (1 - min(1, sh))^2) * ssao^3 * specTint * specEnergy * ao.
                    vec3 envSample=sampleEnvCubemap(worldPosition.xyz,R,smoothness)*envCube.params.x;
                    vec3 shInv=vec3(1.0)-min(vec3(1.0),shIrradiance);
                    vec3 envSpec=5.0*envSample*(vec3(1.0)-shInv*shInv);
                    float ssao3=ssao*ssao*ssao;
                    specular+=pc.cameraPos.w*envSpec*specTint*specEnergy*ssao3*ao;
                }
                if(ndotl>0.0) {
                    vec3 H=normalize(L+V);
                    float ndoth=max(dot(n,H),0.0);
                    float shininess=max(1e-4,1024.0*smoothness*smoothness);
                    float normFactor=0.0397887*shininess+0.3183096;
                    // The active PS4 branch scales the direct lobe by 0.5 independently of the environment tint.
                    const float specDirectGain=0.5;
                    specular+=solarRadiance*(ndotl*specDirectGain*normFactor*pow(ndoth,shininess)*specEnergy*ao);
                }
            }
        }
        vec3 diffuseAlbedo=albedo*(1.0-0.9*metallic*step(0.0001,pc.cameraPos.w))*diffFresnel;
        linear=diffuseAlbedo*totalLight+specular;
        // flags.y is 2 for a lit material when the full-screen PS4 fog is active.
        if(pc.cameraPos.w>0.0 && pc.flags.y<1.5) {
            vec3 toFrag=worldPosition.xyz-pc.cameraPos.xyz;
            // Perspective clip-w row is camera forward; temple.vert keeps positions in world space.
            vec3 forward=vec3(pc.viewProj[0][3],pc.viewProj[1][3],pc.viewProj[2][3]);
            // Orthographic diagnostic matrices have no perspective row; use radial distance there.
            float forwardLength=length(forward);
            float z=forwardLength>1e-6 ? dot(toFrag,forward/forwardLength) : length(toFrag);
            float h=worldPosition.y;
            // C36 PS 0x84adaaea: captured distance/height exponentials.
            float D=max(0.0,0.0467682704*z-0.467682242)*max(0.0,0.0829342827*h-0.661322117);
            float H=max(0.0,-0.772576571*h-83.5462952);
            float E_distance=1.0-(0.200000003*exp2(-D*D)+0.800000012);
            float E_height=1.0-(0.200000003*exp2(-1.44269502*H*H)+0.800000012);
            float q=max(E_height,max(0.0,E_distance));
            float fogMod=1.0;
            if(q>0.0) {
                // C114: PS4 0xe743d3d2 (draw 81) 10-step triplanar volume noise + surface noise -> m = 6.0*noise + 1.0.
                // Captured V0[16..36,43]: ray scale (1/84, 1/59, 1/63), surface scale (0.054945, 0.054054, 0.052910),
                // blend distance 40.0, amplitude V0[43] = 6.0.
                const vec3 rayScale=vec3(0.011904762,0.016949153,0.015873016);
                const vec3 rayBias=vec3(0.04475211,0.06371475,0.05966936);
                vec3 p=worldPosition.xyz*rayScale+rayBias;
                // #24 marches in camera-depth units, including on off-axis rays.
                vec3 rayStepDir=dot(toFrag,toFrag)>1e-12 ? normalize(toFrag) : vec3(0.0,0.0,1.0);
                if(forwardLength>1e-6 && z>1e-4) rayStepDir=toFrag/z;
                vec3 stepVec=-0.1*rayStepDir*rayScale;
                float raySum=0.0;
                for(int k=0;k<10;++k) {
                    float nxy=texture(g_tFogNoise,vec2(p.y,p.z)).r;
                    float nzx=texture(g_tFogNoise,vec2(p.x,p.y)).r;
                    float nyz=texture(g_tFogNoise,vec2(p.z,p.x)).r;
                    raySum+=nxy*nzx*nyz;
                    p+=stepVec;
                }
                vec3 sp=worldPosition.xyz*vec3(0.0549450517,0.0540540554,0.0529100522)+vec3(0.619643569,0.203198329,0.198897839);
                float surfN=texture(g_tFogNoise,vec2(sp.y,sp.z)).r
                           *texture(g_tFogNoise,vec2(sp.x,sp.y)).r
                           *texture(g_tFogNoise,vec2(sp.z,sp.x)).r;
                float w=0.3+0.5*clamp(z/40.0,0.0,1.0);
                float fogNoise=mix(surfN,0.1*raySum,w);
                // C115j: g_tFogNoise reuses godray R8 texture (lower cubic mean than PS4 0x1150fa4000);
                // pow(0.7) aligns fogMod (~2.0) with PS4 GPU readback (+0.85,+0.88,+0.51 on rear flags).
                fogMod=6.0*pow(max(fogNoise,0.0),0.7)+1.0;
            }
            float alpha_fog=clamp(max(0.0,q),0.0,1.0);
            vec3 fog_rgb=max(vec3(0.0),vec3(2.5999999,2.75,1.5)*fogMod*q);
            // Captured premultiplied blend: One / OneMinusSrcAlpha.
            linear=fog_rgb+linear*(1.0-alpha_fog);
        }
        if(pc.cameraPos.w<=0.0) {
            linear=linear/(1+linear); // C4 viewer Reinhard convention
        }
    } else linear=albedo*(0.22+0.78*max(dot(n,normalize(pc.towardLight.xyz)),0));
    outputColor=vec4(max(linear,vec3(0.0)),max(color.a,0.01));
}
