#version 450
// Port of the original Zero Hour ps.1.1 river and standing-water combiners.
// No refraction, depth absorption, procedural waves or new art.
layout(set=0,binding=1) uniform sampler2D waterMap;
layout(set=0,binding=2) uniform sampler2D sparkleMap;
layout(set=0,binding=3) uniform sampler2D noiseMap;
layout(set=0,binding=4) uniform sampler2D maskMap;
layout(location=0) in vec4 vDiffuse;
layout(location=1) in vec4 vUv[8];
layout(location=0) out vec4 outColor;
void main()
{
    vec4 t0=texture(waterMap,vUv[0].xy);
    vec4 t1=texture(sparkleMap,vUv[1].xy);
    vec4 t2=texture(noiseMap,vUv[2].xy);
    vec4 t3=texture(maskMap,vUv[3].xy);
#ifdef RIVER
    vec4 c=vec4(vDiffuse.rgb*t0.rgb,t0.a*t3.a);
    c.rgb+=(t1.rgb*t2.rgb+t3.rgb)*vDiffuse.a;
#else
    vec4 c=vDiffuse*t0;
    c.rgb=(c.rgb+t1.rgb*t2.rgb)*t3.rgb;
#endif
    outColor=clamp(c,vec4(0.0),vec4(1.0));
}
