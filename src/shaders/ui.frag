#version 450
layout(location=0) in vec2 tex;
layout(location=1) in vec4 tint;
layout(set=2,binding=0) uniform sampler2D atlas;
layout(location=0) out vec4 result;
void main(){
    result=vec4(tint.rgb,tint.a*texture(atlas,tex).r);
}
