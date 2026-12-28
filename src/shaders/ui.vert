#version 450
layout(location=0) in vec2 pos;
layout(location=1) in vec2 uv;
layout(location=2) in vec4 color;
layout(set=1,binding=0) uniform Canvas { vec4 screen; };
layout(location=0) out vec2 tex;
layout(location=1) out vec4 tint;
void main(){
    gl_Position=vec4((pos/screen.xy*2.-1.)*vec2(1,-1),0,1);
    tex=uv;
    tint=color.abgr;
}
