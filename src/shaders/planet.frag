#version 450
layout(set=2,binding=0) uniform sampler2D terrain;
layout(set=2,binding=1) uniform sampler2D zones;
layout(set=2,binding=2) uniform sampler2D survey;
layout(set=2,binding=3) uniform sampler2D hexes;
layout(set=3,binding=0,std140) uniform Camera {
    vec4 east,north,outward,screen,lens,display,detail;
    vec4 region[128],site[128];
};
layout(location=0) out vec4 result;
const float pi=3.14159265;
float hash(vec2 p) {
    vec3 q=fract(p.xyx*vec3(.1031,.1030,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float noise(vec2 p){
    vec2 i=floor(p),s=fract(p);
    s=s*s*(3.-2.*s);
    return mix(mix(hash(i),hash(i+vec2(1,0)),s.x),mix(hash(i+vec2(0,1)),hash(i+1.),s.x),s.y);
}
float stars(vec2 p,float cell,float density) {
    vec2 tile=floor(p/cell);
    float brightness=hash(tile+271.);
    if(brightness<=density)return 0.;
    vec2 offset=vec2(hash(tile),hash(tile+79.));
    vec2 d=(fract(p/cell)-.15-.7*offset)*cell;
    return smoothstep(density,1.,brightness)*exp(-dot(d,d)*1.8);
}
vec3 sky(vec2 pixel,float edge){
    vec2 coord=pixel/screen.xy;
    float band=exp(-pow(abs((coord.y-.6+coord.x*.5)*3.),2.));
    vec3 c=vec3(.014,.032,.058)+vec3(.024,.051,.081)*(band*noise(coord*6.)+.25);
    c+=vec3(.79,.88,1.)*(stars(pixel,9.,.88)*.62+stars(pixel*.58,17.,.95)*.83);
    return c+vec3(.15,.55,.88)*(.54*exp(-edge*.15)+.15*exp(-edge*.023));
}
float gridLine(vec2 uv,float width){
    vec2 fw=max(fwidth(uv),vec2(.0001));
    vec2 d=abs(fract(uv+.5)-.5)/fw;
    vec2 line=(1.-smoothstep(vec2(0),vec2(width),d))*(1.-smoothstep(vec2(.08),vec2(.36),fw));
    return max(line.x,line.y);
}
float landHeight(vec2 uv,vec2 su,float fade,float lod){
    // Inside the high-resolution window, avoid a second trilinear tap.
    if (fade==1.)return textureLod(survey,su,0.).r;
    float h=textureLod(terrain,uv,lod).r;
    if(fade>0.)h=mix(h,textureLod(survey,su,0.).r,fade);
    return h;
}
vec3 provinceGrid(vec2 uv,vec3 col){
    vec2 p=vec2(fract(uv.x)*65536.,min(32767.,uv.y*32768.));
    const float width=10.392304845;
    float r=p.y/9.,q=p.x/width-r*.5;
    vec3 axial=vec3(q,r,-q-r);
    ivec3 cell=ivec3(round(axial));
    vec3 d=abs(vec3(cell)-axial);
    if(d.x>d.y&&d.x>d.z)cell.x=-cell.y-cell.z;
    else if(d.y>d.z)cell.y=-cell.x-cell.z;
    ivec2 idx=clamp(ivec2(cell.x+(cell.y>>1),cell.y),ivec2(0),ivec2(6308,3642));
    int bits=int(round(texelFetch(hexes,ivec2(idx.x/8,idx.y),0).r*255.));
    bool land=(bits&(1<<(idx.x&7)))!=0;
    vec2 center=vec2((float(cell.x)+float(cell.y)*.5)*width,float(cell.y)*9.);
    vec2 local=abs(p-center);
    float edge=width*.5-max(local.x,dot(local,vec2(.5,.8660254)));
    vec2 gx=dFdx(p),gy=dFdy(p);
    gx.x-=round(gx.x/65536.)*65536.;gy.x-=round(gy.x/65536.)*65536.;
    float pixel=max(.01,length(abs(gx)+abs(gy))*.56);
    float visible=1.-smoothstep(.38,1.35,pixel);
    vec3 c=land?vec3(.99,.78,.4):vec3(.32,.8,1.);
    float tint=.045+.07*hash(vec2(idx));
    if(all(equal(idx,ivec2(east.w,north.w))))tint=.48;
    return mix(col,c,visible*(tint+.38*(1.-smoothstep(0.,pixel*1.35,edge))));
}
void main() {
    vec2 pos=gl_FragCoord.xy*screen.xy/screen.zw;
    vec2 delta=(pos-lens.xy)*vec2(1.,-1.);
    float alt=lens.w;
    float area=alt*(2.+alt);
    float radius=lens.z*inversesqrt(area);
    float edge=length(delta)-radius;
    if(edge>.7){result=vec4(sky(pos,edge),1);return;}
    // Quadratic ray intersection, rationalized for very low altitudes.
    vec2 q=delta/lens.z;
    float disc=max(0.,1.-area*dot(q,q));
    float t=area/(1.+alt+sqrt(disc));
    vec3 n=normalize(outward.xyz*(1.+alt-t)+(east.xyz*q.x+north.xyz*q.y)*t);
    vec2 uv=vec2(atan(n.x,n.z)/(2.*pi)+.5,.5-asin(clamp(n.y,-1.,1.))/pi);
    vec2 dx=dFdx(uv),dy=dFdy(uv);
    dx.x-=round(dx.x);dy.x-=round(dy.x);
    vec2 res=vec2(8192.,4096.);
    float patchWeight=0.;
    vec2 su=vec2(0.);
    if (detail.w>0.) {
        vec2 dist=uv*32768.-detail.xy;
        dist.x-=round(dist.x/32768.)*32768.;
        su=.5+dist/detail.z;
        patchWeight=(1.-smoothstep(.34,.485,max(abs(su.x-.5),abs(su.y-.5))))*(1.-smoothstep(.08,.22,alt));
    }
    if(display.x==3.){
        // The odd-row hex centers match the simulation's six-neighbor graph.
        vec2 dims=vec2(textureSize(zones,0)), st=uv*dims;
        // Only the two rows bracketing the sample can win. The closest
        // centre on either row is at most half a cell away in longitude.
        vec2 rows=clamp(floor(st.y-.5)+vec2(0.,1.),0.,dims.y-1.);
        vec2 shifts=mod(rows,2.)*.5;
        vec2 cols=floor(st.x-shifts);
        vec2 x=cols+.5+shifts;
        vec2 y=rows+.5;
        vec2 ex=st.x-x,ey=(st.y-y)*.8660254;
        vec2 dist2=ex*ex+ey*ey;
        bool lower=dist2.y<dist2.x;
        vec2 closest=lower?vec2(x.y,y.y):vec2(x.x,y.x);
        ivec2 id=ivec2(lower?vec2(cols.y,rows.y):vec2(cols.x,rows.x));
        if(id.x<0)id.x+=int(dims.x);
        if(id.x>=int(dims.x))id.x-=int(dims.x);
        vec2 local=abs((st-closest)*vec2(1.,.8660254));
        float border=.5-max(local.x,dot(local,vec2(.5,.8660254)));
        vec2 footprint=(abs(dx)+abs(dy))*dims;
        float px=max(.002,.65*length(footprint));
        float line=1.-smoothstep(.0,px,border);
        vec4 cell=texelFetch(zones,id,0);
        float closeup=1.-smoothstep(.52,1.8,alt);
        vec3 col=cell.rgb;
        if(closeup<1.)col=mix(textureLod(zones,uv,0).rgb,col,closeup);
        float grain=noise(uv*vec2(2671.,1340.))*.65+noise(uv*vec2(5132.,2566.))*.35;
        col+=(grain-.5)*.05;
        bool realms=display.w==1.||display.w==9.;
        if(display.w>=8.){
            // Preserve Earth detail under the simulated data. The coast switches
            // to the playable hex footprint on approach.
            float lod=clamp(.5*log2(max(.000001,max(dot(dx*res,dx*res),dot(dy*res,dy*res)))),0.,7.);
            vec4 earth=textureLod(terrain,uv,lod);
            float grad=0.;
            if(display.z>0.) {
                vec2 du=exp2(lod)/res;
                if(patchWeight==0.)grad=textureLod(terrain,uv+du,lod).r-textureLod(terrain,uv-du,lod).r;
                else{
                    du=mix(du,vec2(1./32768.),patchWeight);
                    vec2 ds=du*32768./detail.z;
                    grad=landHeight(uv+du,su+ds,patchWeight,lod)-landHeight(uv-du,su-ds,patchWeight,lod);
                }
            }
            if(display.w<=9.) {
                // In survey mode the fine shoreline is geographic. Orders stay on the
                // strategic hex grid even when the two coast resolutions disagree.
                float coast=mix(earth.b,step(.5,cell.a),closeup);
                float showSurvey=display.y==2.?1.-smoothstep(.17,.55,alt):0.;
                vec3 sea=mix(vec3(.026,.13,.224),vec3(.09,.45,.53),exp(-earth.g*5.));
                if(showSurvey>0.) {
                    float fine=earth.b;
                    float h=earth.r;
                    if(patchWeight>0.) {
                        float sampleHeight=textureLod(survey,su,0.).r;
                        fine=mix(fine,smoothstep(.001,.012,sampleHeight),patchWeight);
                        h=mix(h,sampleHeight,patchWeight);
                    }
                    // Overlay colours stay readable above the same 32K height
                    // field used for surveying in the free atlas.
                    float lat=abs(n.y);
                    float dry=smoothstep(.06,.32,lat)*(1.-smoothstep(.42,.68,lat));
                    vec3 low=mix(vec3(.13,.29,.21),vec3(.43,.57,.30),smoothstep(.1,.75,lat));
                    low=mix(low,vec3(.85,.70,.41),dry*dry*.68);
                    vec3 rock=mix(vec3(.41,.44,.33),vec3(.72,.60,.46),smoothstep(.20,.43,h));
                    vec3 hill=mix(low,rock,smoothstep(.06,.27,h));
                    hill=mix(hill,vec3(.94,.94,.87),smoothstep(.54,.82,h+lat*.14));
                    hill+=vec3(.05*(grain-.5));
                    col=mix(col,hill,showSurvey*(realms?.66:.95));
                    float bathymetry=earth.g*earth.g;
                    vec3 depth=mix(vec3(.15,.55,.57),vec3(.033,.22,.33),smoothstep(.0,.13,bathymetry));
                    depth=mix(depth,vec3(.018,.064,.17),smoothstep(.1,.58,bathymetry));
                    sea=mix(sea,depth,showSurvey);
                    coast=mix(coast,fine,showSurvey);
                }
                col=mix(sea,col,coast);
            }
            col*=1.+clamp(grad*display.z,-.37,.37);
        }
        if(realms) {
            // Draw the nearest hex edge only when the adjacent province differs.
            vec2 delta=(st-closest)*vec2(1.,.8660254);
            bool diagonal=local.x<1.7320508*local.y;
            int side=(diagonal?(delta.y>0.?4:2):0)+(delta.x>0.?1:0);
            int packedEdges=int(round(cell.a*255.));
            if((packedEdges&(1<<side))!=0) {
                bool picked=(packedEdges&64)!=0;
                float weight=picked?2.45:1.15;
                float stroke=1.-smoothstep(.0,px*weight,border);
                vec3 pen=picked?vec3(1.,.94,.62):vec3(.11,.12,.15);
                float inkWeight=packedEdges<128?.20:picked?1.:.60;
                col=mix(col,pen,stroke*inkWeight*(1.-smoothstep(.13,.5,px)));
            }
            col+=(grain-.5)*.043;
            if(packedEdges<128) col+=.036*gridLine(uv*vec2(24.,12.),1.);
        }
        if(display.y==2. && display.w>=8.)col=provinceGrid(uv,col);
        if(display.y>0.){
            float intensity=display.y==1.?.48:.29;
            col=mix(col,vec3(.05,.13,.17),line*intensity*(1.-smoothstep(.06,.22,px)));
        }
        float view=clamp(sqrt(disc/(1.+dot(q,q))),0.,1.);
        col*=clamp(.72+.33*dot(n,normalize(outward.xyz+.75*north.xyz-.66*east.xyz)),.53,1.);
        col=mix(col,vec3(.14,.46,.73),pow(1.-view,3.)*.63);
        col+=vec3(.36,.67,.91)*pow(1.-view,12.)*.68;
        if(edge>-.7)col=mix(col,sky(pos,max(edge,0.)),smoothstep(-.7,.7,edge));
        result=vec4(col,1.);
        return;
    }
    float lod=clamp(.5*log2(max(.000001,max(dot(dx*res,dx*res),dot(dy*res,dy*res)))),0.,7.);
    vec4 a=textureLod(terrain,uv,lod);
    float land=a.b;
    float h=mix(a.r,a.a,.24);
    if(patchWeight>0.){
        float fine=textureLod(survey,su,0.).r;
        h=mix(h,fine,patchWeight);
        land=mix(land,smoothstep(.001,.012,fine),patchWeight);
    }
    float lat=abs(n.y);
    float facing=clamp(sqrt(disc/(1.+dot(q,q))),0.,1.);
    float daylight=clamp(.65+.37*dot(n,normalize(outward.xyz+1.05*north.xyz-.92*east.xyz)),.35,1.);
    vec3 ocean=vec3(0.);
    if(land<1.){
        // The build stores sqrt(depth metres / 11000) for extra shelf precision.
        float m=a.g*a.g*11000.;
        vec2 shift=exp2(lod)/res;
        float slope=textureLod(terrain,uv-shift,lod).g-textureLod(terrain,uv+shift,lod).g;
        vec3 shelf=vec3(.068,.45,.53),oceanic=vec3(.029,.213,.32),trench=vec3(.012,.051,.121);
        ocean=mix(shelf,oceanic,smoothstep(0.,1750.,m));
        ocean=mix(ocean,trench,smoothstep(1500.,7400.,m));
        if(display.x==4.){
            ocean=mix(vec3(.48,.92,.82),vec3(.035,.48,.64),smoothstep(0.,1800.,m));
            ocean=mix(ocean,vec3(.03,.16,.39),smoothstep(900.,5400.,m));
            ocean=mix(ocean,vec3(.048,.025,.17),smoothstep(5100.,8900.,m));
        }
        ocean*=1.+clamp(slope*display.z*1.6,-.38,.47);
        ocean+=vec3(.012,.022,.023)*noise(uv*vec2(350,175));
    }
    vec3 col=ocean;
    if(display.x==4.){
        col=mix(ocean,mix(vec3(.22,.255,.24),vec3(.79,.76,.61),h),land);
    }else if (display.x==2.) {
        col=mix(ocean,mix(vec3(.135,.335,.30),vec3(1.,.86,.58),h),land);
    } else if(land>.001) {
        float grain=noise(uv*vec2(190.,95.))*.65+noise(uv*vec2(720.,360.))*.35;
        float dryness=smoothstep(.05,.24,lat)*(1.-smoothstep(.5,.71,lat));
        dryness*=.5+.55*smoothstep(-.4,.15,n.z);
        dryness*=1.-.75*smoothstep(.67,.92,n.x);
        dryness=clamp(dryness+(grain-.5)*.51,0.,1.);
        vec3 fertile=mix(vec3(.107,.294,.209),vec3(.41,.51,.302),smoothstep(.08,.75,lat));
        vec3 sand=mix(vec3(.65,.48,.30),vec3(.92,.762,.485),grain);
        vec3 ground=mix(fertile,sand,dryness);
        ground=mix(ground,vec3(.56,.465,.33),smoothstep(.25,.68,h)*.82);
        ground+=.065*(grain-.5);
        float ice=max(smoothstep(.86,.99,lat+h*.12+(grain-.5)*.032),smoothstep(.65,.93,h+.14*lat));
        if(n.y<-.855)ice=max(ice,smoothstep(.855,.92,-n.y));
        ground=mix(ground,vec3(.94,.951,.93),ice);
        float slope=0.;
        if(display.z>0.){
            float stepSize=exp2(lod);
            vec2 stepUV=vec2(stepSize)/res;
            stepUV=mix(stepUV,vec2(1./32768.),patchWeight);
            vec2 stepTile=stepUV*32768./max(detail.z,1.);
            float left=landHeight(uv-stepUV*vec2(1,0),su-stepTile*vec2(1,0),patchWeight,lod);
            float right=landHeight(uv+stepUV*vec2(1,0),su+stepTile*vec2(1,0),patchWeight,lod);
            float up=landHeight(uv-stepUV*vec2(0,1),su-stepTile*vec2(0,1),patchWeight,lod);
            float down=landHeight(uv+stepUV*vec2(0,1),su+stepTile*vec2(0,1),patchWeight,lod);
            slope=clamp((right-left+down-up)*display.z,-.46,.48);
        }
        ground=ground*(.94+slope)+vec3(.068,.056,.031)*h;
        col=mix(ocean,ground,land);
    }
    if(display.x==1.){
        // The two closest ports at each texel give a continuous great-circle
        // border at arbitrary zoom, with no full port list scan in the shader.
        vec3 ddx=dFdx(n),ddy=dFdy(n);
        if(land>0.){
            ivec2 pair=ivec2(round(textureLod(zones,uv,0).ra*255.));
            vec3 axis=normalize(site[pair.x].xyz-site[pair.y].xyz);
            float distToLine=dot(n,axis);
            float pixel=max(1e-7,length(vec2(dot(ddx,axis),dot(ddy,axis))));
            float line=1.-smoothstep(.2,1.3,abs(distToLine)/pixel);
            vec4 paint=region[distToLine>=0.?pair.x:pair.y];
            col=mix(col,paint.rgb,paint.a*land);
            col=mix(col,vec3(.94,.86,.62),line*land*(.3+paint.a*.76));
        }
        if(land<.98&&alt>.18){
            vec2 d=clamp((abs(dx)+abs(dy))*.78,vec2(.00014,.00026),vec2(.003,.006));
            float edge1=abs(textureLod(zones,uv+vec2(d.x,0),0).g-textureLod(zones,uv-vec2(d.x,0),0).g);
            float edge2=abs(textureLod(zones,uv+vec2(0,d.y),0).g-textureLod(zones,uv-vec2(0,d.y),0).g);
            col=mix(col,vec3(.48,.69,.8),step(.002,edge1+edge2)*(1.-land)*.17);
        }
    }
    if(display.y==2.)col=provinceGrid(uv,col);
    if(display.y==1.){
        float major=gridLine(uv*vec2(24,12),1.);
        float minor=gridLine(uv*32768.,1.);
        col=mix(col,vec3(.89,.95,.89),max(.17*major,.48*minor));
    }
    col*=daylight;
    float rim=pow(1.-facing,3.);
    col=mix(col,vec3(.16,.47,.72),rim*.70);
    col+=vec3(.35,.68,.94)*pow(1.-facing,12.)*.66;
    if(edge>-.7)col=mix(col,sky(pos,max(edge,0.)),smoothstep(-.7,.7,edge));
    result=vec4(col,1.);
}
