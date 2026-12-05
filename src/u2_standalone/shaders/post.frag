#version 450
layout(set=0,binding=0) uniform sampler2D g_tHdr;
layout(set=0,binding=1) uniform sampler2D g_tBloom;
layout(set=0,binding=2) uniform sampler2D g_tDofBlur;
layout(set=0,binding=3) uniform sampler2D g_tDepth;
layout(location=0) in vec2 texcoord;
layout(location=0) out vec4 outputColor;
layout(push_constant) uniform PostParams {
    vec4 params; // x = sun_scale, y = C23 bloom scale, z = captured exposure, w = camera Y
} pc;

vec3 srgbEncode(vec3 c) {
    return mix(12.92*c,1.055*pow(max(c,0.0),vec3(1.0/2.4))-0.055,greaterThan(c,vec3(0.0031308)));
}

vec3 c36Tonemap(vec3 x) {
    // PS 0x3371ae8d, C36 captured rational filmic curve.
    const float C0=0.909429967,C1=4.13531399,C4=1.01335371;
    const float C5=-0.858017385,C6=-4.19053602;
    return clamp((C5*x+C6)/(x*(x+C0)+C1)+C4,0.0,1.0);
}

// PS4 0x4c610459 exact CoC from captured ssbo_1[94..105].
float computeCoc(float d) {
    float denom=d-1.00004804;
    float z=(abs(denom)>1e-7) ? (-0.240011528/denom) : 5000.0;
    float nearCoc=min(1.0,-0.47668764*z+1.95337522);
    float farCoc=min(0.550000012,0.0500000007*z-0.5);
    return max(0.0,max(nearCoc,farCoc));
}

// PS4 0x3371ae8d 4-tap cubic B-spline bloom upsample (C36_FOG_TONEMAP_TRACE.md).
vec3 sampleBloomCubic(vec2 uv) {
    // The single-level input stores the PS4 LOD 2 grid (120x67).
    vec2 dim=vec2(textureSize(g_tBloom,0));
    vec2 p=uv*dim-0.5;
    vec2 f=fract(p);
    vec2 n=p-f;
    vec2 omf=1.0-f;
    vec2 f2=f*f;
    vec2 f3=f2*f;
    vec2 w0=(omf*omf*omf)*(1.0/6.0);
    vec2 w1=(3.0*f3-6.0*f2+4.0)*(1.0/6.0);
    vec2 w2=(-3.0*f3+3.0*f2+3.0*f+1.0)*(1.0/6.0);
    vec2 w3=f3*(1.0/6.0);
    vec2 g0=w0+w1;
    vec2 g1=w2+w3;
    vec2 h0=(n-0.5+w1/g0)/dim;
    vec2 h1=(n+1.5+w3/g1)/dim;
    vec2 a=g0/(g0+g1);
    vec3 i00=textureLod(g_tBloom,vec2(h0.x,h0.y),0.0).rgb;
    vec3 i10=textureLod(g_tBloom,vec2(h1.x,h0.y),0.0).rgb;
    vec3 i01=textureLod(g_tBloom,vec2(h0.x,h1.y),0.0).rgb;
    vec3 i11=textureLod(g_tBloom,vec2(h1.x,h1.y),0.0).rgb;
    return mix(mix(i11,i01,a.x),mix(i10,i00,a.x),a.y);
}

void main() {
    vec4 base=texture(g_tHdr,texcoord);
    vec3 col=base.rgb;
    if(pc.params.x>0.0) {
        if(base.a<=0.0) {
            // C80 PS 0x84adaaea sky/background branch (d >= 1.0).
            float b=0.903568566*(0.431621432*(1.0-2.0*texcoord.y));
            float h1000=pc.params.w+(0.428443521+b)*1000.0;
            float R=0.00800748263*1000.0;
            float S=clamp(-0.000546448107*h1000+1.0,0.0,1.0);
            float P=1.618000030517578125-1.0/(0.617999970912933349609375+S);
            float T=1.0-(0.899999976*exp2(-R*R)+0.100000024);
            vec3 sky_rgb=max(vec3(0.0),vec3(0.329409987,0.309799999,0.247060001)*P*T);
            float alpha=clamp(P*T,0.0,1.0);
            col=sky_rgb+col*(1.0-alpha);
        }
        // C115b PS4 0x3371ae8d DoF composite (bit 2 active: B = 480x270 premultiplied blur, t = CoC).
        float coc=computeCoc(textureLod(g_tDepth,texcoord,0.0).r);
        if(coc>0.0) {
            vec4 dof=texture(g_tDofBlur,texcoord);
            float r=1.0/max(0.00999999977648258209228515625,dof.a);
            col=col*(1.0-coc*dof.a*r)+dof.rgb*(coc*r);
        }
        vec3 bloom=sampleBloomCubic(texcoord);
        // C36 PS 0x3371ae8d: C23=2.5, C25=1, C26=0, C27=1.20000005.
        vec3 hdr=max(col+pc.params.y*pow(max(bloom,vec3(0.0)),vec3(1.20000005)),vec3(0.0));
        vec3 x=max(vec3(0.0),hdr*pc.params.z); // C38 GPU ssbo_2[0], one captured frame.
        col=c36Tonemap(x);
        // #48 stores gamma 1/2.2 in UNORM8; #51 decodes it and writes sRGB.
        vec3 g48=floor(clamp(pow(col,vec3(1.0/2.2)),0.0,1.0)*255.0+0.5)/255.0;
        vec3 lin=pow(g48,vec3(2.2));
        vec3 ldr=srgbEncode(lin);
        // FXAA 3.11 Quality thresholds (0.0833/0.166) operate on perceptual sRGB luma in UNORM target.
        outputColor=vec4(ldr,dot(ldr,vec3(0.299,0.587,0.114)));
    } else {
        col=clamp(col,0.0,1.0);
        outputColor=vec4(srgbEncode(col),base.a); // Preserve C4.
    }
}
