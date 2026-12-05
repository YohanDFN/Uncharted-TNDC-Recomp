#version 450
layout(set=0,binding=0) uniform sampler2D g_tSsao;
layout(set=0,binding=1) uniform sampler2D g_tDepth;
layout(location=0) in vec2 texcoord;
layout(location=0) out float outputAo;
layout(push_constant) uniform BlurParams {
    vec4 texelAndParams; // xy = 1 / ssaoSize
} pc;

void main() {
    float centerD=texture(g_tDepth,texcoord).r;
    float centerAo=texture(g_tSsao,texcoord).r;
    if(centerD>=0.99999) {
        outputAo=1.0;
        return;
    }
    float sum=centerAo;
    float weightSum=1.0;
    for(int oy=-1;oy<=1;++oy) {
        for(int ox=-1;ox<=1;++ox) {
            if(ox==0 && oy==0) continue;
            vec2 uv=texcoord+vec2(float(ox),float(oy))*pc.texelAndParams.xy;
            float d=texture(g_tDepth,uv).r;
            float ao=texture(g_tSsao,uv).r;
            float w=exp(-abs(d-centerD)*2500.0);
            sum+=ao*w;
            weightSum+=w;
        }
    }
    outputAo=sum/weightSum;
}
