#version 450
layout(set=0,binding=0) uniform sampler2D g_tHdr;
layout(set=0,binding=1) uniform sampler2D g_tDepth;
layout(location=0) in vec2 texcoord;
layout(location=0) out vec4 outputColor;
layout(push_constant) uniform DofParams {
    vec4 params; // xy = texel step, z = mode (0: CoC premultiply downsample, 1: 9-tap RGBA tent blur)
} pc;

// PS4 0x4c610459 (pass #45) exact CoC from captured ssbo_1[94..105] (C36_FOG_TONEMAP_TRACE.md).
float computeCoc(float d) {
    float denom=d-1.00004804;
    float z=(abs(denom)>1e-7) ? (-0.240011528/denom) : 5000.0;
    float nearCoc=min(1.0,-0.47668764*z+1.95337522);
    float farCoc=min(0.550000012,0.0500000007*z-0.5);
    return max(0.0,max(nearCoc,farCoc));
}

void main() {
    vec2 o=pc.params.xy;
    if(pc.params.z<0.5) {
        // PS4 0x435d0016 (pass #46) 4-tap premultiplied 480x270 downsample.
        vec2 u0=texcoord+vec2(-o.x,-o.y);
        vec2 u1=texcoord+vec2( o.x,-o.y);
        vec2 u2=texcoord+vec2(-o.x, o.y);
        vec2 u3=texcoord+vec2( o.x, o.y);
        float c0=computeCoc(textureLod(g_tDepth,u0,0.0).r);
        float c1=computeCoc(textureLod(g_tDepth,u1,0.0).r);
        float c2=computeCoc(textureLod(g_tDepth,u2,0.0).r);
        float c3=computeCoc(textureLod(g_tDepth,u3,0.0).r);
        vec3 rgb=(texture(g_tHdr,u0).rgb*c0+texture(g_tHdr,u1).rgb*c1+
                  texture(g_tHdr,u2).rgb*c2+texture(g_tHdr,u3).rgb*c3)*0.25;
        float a=(c0+c1+c2+c3)*0.25;
        outputColor=vec4(rgb,a);
    } else {
        // PS4 0xb1032a3f (pass #47) 480x270 premultiplied RGBA blur preserving alpha weight.
        vec4 s=texture(g_tHdr,texcoord)*4.0;
        s+=(texture(g_tHdr,texcoord+vec2(-o.x, 0.0))+
            texture(g_tHdr,texcoord+vec2( o.x, 0.0))+
            texture(g_tHdr,texcoord+vec2( 0.0,-o.y))+
            texture(g_tHdr,texcoord+vec2( 0.0, o.y)))*2.0;
        s+= texture(g_tHdr,texcoord+vec2(-o.x,-o.y))+
            texture(g_tHdr,texcoord+vec2( o.x,-o.y))+
            texture(g_tHdr,texcoord+vec2(-o.x, o.y))+
            texture(g_tHdr,texcoord+vec2( o.x, o.y));
        outputColor=s*(1.0/16.0);
    }
}
