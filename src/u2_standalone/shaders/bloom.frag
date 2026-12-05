#version 450
layout(set=0,binding=0) uniform sampler2D g_tSource;
layout(location=0) in vec2 texcoord;
layout(location=0) out vec4 outputColor;
layout(push_constant) uniform BloomParams {
    vec4 params; // x = mode (0: #41 extraction, 1: mip reduction)
} pc;

vec3 extractBloom(vec2 uv) {
    // #41 1e8e11d0, stabilized menu B0[12..20].
    vec3 hdr=textureLod(g_tSource,uv,0.0).rgb;
    return pow(max(hdr*(0.25*0.272),vec3(0.0)),vec3(1.4));
}

void main() {
    vec2 t=1.0/vec2(textureSize(g_tSource,0));
    if(pc.params.x<0.5) {
        // A quarter-resolution output groups four bilinear taps on the 960x540 grid.
        vec3 sum=extractBloom(texcoord+vec2(-t.x,-t.y))+
                 extractBloom(texcoord+vec2( t.x,-t.y))+
                 extractBloom(texcoord+vec2(-t.x, t.y))+
                 extractBloom(texcoord+vec2( t.x, t.y));
        outputColor=vec4(sum*0.25,1.0);
    } else {
        vec3 s=texture(g_tSource,texcoord).rgb*4.0;
        s+=(texture(g_tSource,texcoord+vec2(-t.x, 0.0)).rgb+
            texture(g_tSource,texcoord+vec2( t.x, 0.0)).rgb+
            texture(g_tSource,texcoord+vec2( 0.0,-t.y)).rgb+
            texture(g_tSource,texcoord+vec2( 0.0, t.y)).rgb)*2.0;
        s+= texture(g_tSource,texcoord+vec2(-t.x,-t.y)).rgb+
            texture(g_tSource,texcoord+vec2( t.x,-t.y)).rgb+
            texture(g_tSource,texcoord+vec2(-t.x, t.y)).rgb+
            texture(g_tSource,texcoord+vec2( t.x, t.y)).rgb;
        outputColor=vec4(s*(1.0/16.0),1.0);
    }
}
