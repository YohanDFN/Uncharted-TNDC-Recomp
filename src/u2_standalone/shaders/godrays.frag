#version 450
layout(set=0,binding=0) uniform sampler2D rayMask;
layout(set=0,binding=1) uniform sampler2D sceneDepth;
layout(set=0,binding=2) uniform sampler2D fs_img0;
layout(location=3) in vec3 noiseAttr3;
layout(location=4) in vec3 noiseAttr4;
layout(location=0) in vec2 texcoord;
layout(location=1) in vec4 color;
layout(location=2) in vec4 worldClip;
layout(location=0) out vec4 outputColor;
layout(push_constant) uniform Parameters { mat4 viewProj; vec4 weights; vec4 phase; } pc;
// PS 1316fb95: six samples of fs_img0 on three paired planes.
// Captured T# (R,R,R,1): .r in the R8 view is the original shader's .y.
void main() {
    // #26 reduces each 2x2 block of the full-resolution depth buffer.
    ivec2 base=ivec2(gl_FragCoord.xy)*2;
    float halfDepth=min(min(texelFetch(sceneDepth,base,0).r,
                            texelFetch(sceneDepth,base+ivec2(1,0),0).r),
                        min(texelFetch(sceneDepth,base+ivec2(0,1),0).r,
                            texelFetch(sceneDepth,base+ivec2(1,1),0).r));
    // #27 uses forward Z in both the quad projection and the scene depth.
    float quadDepth=gl_FragCoord.z;
    if (quadDepth>halfDepth) discard;
    float sceneW=(-0.24*5000.0/(5000.0-0.24))/(halfDepth-5000.0/(5000.0-0.24));
    float soft=clamp((sceneW-worldClip.w)/(2.0*0.5),0.0,1.0);

    vec3 hi=noiseAttr4+noiseAttr3,lo=vec3(0.5)+noiseAttr4-noiseAttr3;
    precise float xz=texture(fs_img0,hi.xz).r+texture(fs_img0,lo.xz).r;
    precise float yz=texture(fs_img0,hi.yz).r+texture(fs_img0,lo.yz).r;
    precise float xy=texture(fs_img0,hi.xy).r+texture(fs_img0,lo.xy).r;
    precise float field=(pc.weights.z*xy+pc.weights.y*xz)*0.5+(pc.weights.x*yz)*0.5;
    float d=max(0.0,0.0467682704*worldClip.w-0.467682272);
    float h=max(0.0,0.0829342827*worldClip.y-0.661322117);
    float lower=max(0.0,-0.772576571*worldClip.y-83.5462952);
    float attenuation=0.2*min(exp2(-d*d*h*h),exp(-lower*lower))+0.8;
    float intensity=clamp(color.a*field*soft,0.0,1.0);
    vec3 rgb = max(vec3(0.0), texture(rayMask, texcoord).rgb * color.rgb * intensity * attenuation * pc.weights.w);
    outputColor = vec4(rgb, 0.0);
}
