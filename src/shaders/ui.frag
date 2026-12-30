#version 450
layout(location=0) in vec2 tex;
layout(location=1) in vec4 tint;
layout(set=2,binding=0) uniform sampler2D atlas;
layout(set=2,binding=1) uniform sampler2D landscapes;
layout(set=2,binding=2) uniform sampler2D overview;
layout(location=0) out vec4 result;
void main(){
    if(tex.x>1.5){
        result=textureLod(overview,vec2(tex.x-2.,tex.y),0.);
    }else if(tex.x<0.) {
        result=tint*textureLod(landscapes,vec2(-tex.x,tex.y),0.);
    } else if(tex.y<0.) {
        vec2 p=floor(gl_FragCoord.xy);
        float noise=fract(52.982*fract(dot(p,vec2(.06711056,.00583715))))-.5;
        float fibre=fract(sin(floor(p.y*.67)) * 4375.5)-.5;
        result=vec4(tint.rgb+noise*.025+fibre*.009,tint.a);
    } else {
        result=vec4(tint.rgb,tint.a*textureLod(atlas,tex,0.).r);
    }
}
