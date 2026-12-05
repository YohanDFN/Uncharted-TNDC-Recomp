#version 450
layout(set=0,binding=0) uniform sampler2D atlas;
layout(set=0,binding=1) uniform sampler2D g_tShadowMap;
layout(set=0,binding=2) uniform ShadowUniform { mat4 lightViewProj; } shadowUbo;
layout(location=0) in vec4 particleColor;
layout(location=1) in vec2 texcoord;
layout(location=2) in vec3 worldPos;
layout(location=0) out vec4 frag_color0;
void main() {
    // Same light projection, comparison bias and 3x3 PCF convention as the temple.
    vec4 coord=shadowUbo.lightViewProj*vec4(worldPos,1.0);
    float shadow=1.0;
    if(abs(coord.w)>1e-6) {
        vec3 sc=coord.xyz/coord.w;
        vec2 suv=sc.xy*0.5+0.5;
        if(all(greaterThanEqual(sc,vec3(-1.0,-1.0,0.0))) && all(lessThanEqual(sc,vec3(1.0)))) {
            shadow=0.0;
            vec2 texel=1.0/vec2(textureSize(g_tShadowMap,0));
            for(int x=-1;x<=1;++x) for(int y=-1;y<=1;++y)
                shadow+=(sc.z-0.0025<=texture(g_tShadowMap,suv+vec2(x,y)*texel).r) ? 1.0/9.0 : 0.0;
        }
    }
    frag_color0=vec4(max(vec3(0.0),shadow*texture(atlas,texcoord).rgb*particleColor.rgb*particleColor.a),0.0);
}
