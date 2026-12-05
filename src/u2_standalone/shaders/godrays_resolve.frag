#version 450
layout(set=0,binding=0) uniform sampler2D g_tFullDepth;
layout(set=0,binding=1) uniform sampler2D g_tGodraysHalf;
layout(location=0) in vec2 texcoord;
layout(location=0) out vec4 outputColor;

void main() {
    ivec2 fullCoord=ivec2(gl_FragCoord.xy);
    ivec2 halfMax=textureSize(g_tGodraysHalf,0)-1;
    ivec2 center=fullCoord/2;
    float depth=texelFetch(g_tFullDepth,fullCoord,0).r;

    // #28 0xb4fa3a82 checks left, right, up and down, retaining the first on ties.
    const ivec2 offsets[4]=ivec2[4](ivec2(-1,0),ivec2(1,0),ivec2(0,-1),ivec2(0,1));
    ivec2 closest=ivec2(0);
    float minDelta=2.0;
    float maxDelta=0.0;
    for(int i=0;i<4;++i) {
        ivec2 neighbor=clamp(center+offsets[i],ivec2(0),halfMax);
        // Recompute the #26 minimum on the same 2x2 block used by #27.
        ivec2 base=neighbor*2;
        float halfDepth=min(min(texelFetch(g_tFullDepth,base,0).r,
                                texelFetch(g_tFullDepth,base+ivec2(1,0),0).r),
                            min(texelFetch(g_tFullDepth,base+ivec2(0,1),0).r,
                                texelFetch(g_tFullDepth,base+ivec2(1,1),0).r));
        float delta=abs(halfDepth-depth);
        if(delta<minDelta) {
            minDelta=delta;
            closest=neighbor;
        }
        maxDelta=max(maxDelta,delta);
    }
    precise float threshold=0.01-0.01*depth;
    outputColor=maxDelta>=threshold ? texelFetch(g_tGodraysHalf,closest,0)
                                    : textureLod(g_tGodraysHalf,texcoord,0.0);
}
