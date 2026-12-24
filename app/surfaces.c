#include <stdlib.h>
#include "surfaces.h"
#include "rlgl.h"
#include <math.h>

/* Raylib batches primitives in world space. Derivatives give a consistent
   face normal even on older rlgl versions without a normal buffer. */
static const char vertex[] =
"#version 330\n"
"in vec3 vertexPosition; in vec4 vertexColor; in vec2 vertexTexCoord; uniform mat4 mvp;"
"out vec4 col; out vec3 p; out vec2 uv;"
"void main(){p=vertexPosition;col=vertexColor;uv=vertexTexCoord;"
"gl_Position=mvp*vec4(p,1);\n"
"#ifdef HAND\n"
"gl_Position.z=gl_Position.z*.01-.99*gl_Position.w;\n"
"#endif\n"
"}";
#define HEADER "#version 330\n" \
"in vec4 col;in vec3 p;in vec2 uv;out vec4 frag;" \
"float hash(vec2 v){vec3 a=fract(v.xyx*.1031);a+=dot(a,a.yzx+33.33);return fract((a.x+a.y)*a.z);}" \
"void main(){vec3 n=normalize(cross(dFdx(p),dFdy(p)));vec3 c=col.rgb;" \
"float k=255-round(col.a*255);"
static const char world[]=HEADER
"vec2 q=abs(n.y)>.7?p.xz:vec2(abs(n.z)>.7?p.x:p.z,p.y);"
"float grain=hash(floor(q*64))-.5;"
"if(k==1||k==6){"
"vec2 t=q*(k==6?vec2(.4):vec2(1.05,2.25));"
"if(k==1)t.x+=mod(floor(t.y),2)*.5;"
"vec2 d=abs(fract(t)-.5);"
"float seam=smoothstep(.47,.5,max(d.x,d.y));"
"c*=.92+.17*hash(floor(t))-.32*seam;"
"if(k==6 && abs(p.x)<9 && abs(abs(p.x)-7.7)<.085)c=vec3(.89,.65,.25);"
"}else if(k==3){"
"float rib=fract(q.x*4);c*=.82+.18*smoothstep(.07,.2,rib)+.1*step(.91,rib);"
"if(abs(n.y)<.5 && (q.y<.14||fract(q.y*.5)>.96))c*=.6;"
"}else if(k==2){"
"c*=.83+.24*hash(vec2(floor(q.x*4)))+.045*sin(q.x*88+sin(q.y*5));"
"if(fract(q.x*4)<.035)c*=.52;"
"}"
"float sun=max(0.,dot(n,normalize(vec3(-.5,.85,.4))));"
"c=(c+grain*.052)*(.71+.53*sun);"
"if(k!=6)c*=.59+.41*smoothstep(0.,.85,p.y);"
"frag=vec4(mix(c,vec3(.79,.85,.89),smoothstep(8.,68.,gl_FragCoord.w>0?1/gl_FragCoord.w:0)*.81),1);}";
static const char hand[]=HEADER
"vec3 v=normalize(-p),l=normalize(vec3(-.6,.9,.35));"
"float shine=pow(max(0.,dot(n,normalize(l+v))),24);"
"float edge=pow(1.-clamp(dot(n,v),0.,1.),3);"
"float wear=floor(k/20.); k=mod(k,20.);"
"if(k>0 && hash(floor(uv*vec2(4,21)))<wear*.018)c=vec3(.39,.42,.45);"
"if(k==1){vec2 tile=floor(uv*1.6);float cam=hash(floor(tile*.23))+.3*hash(tile);"
"c=mix(vec3(.12,.16,.12),vec3(.59,.53,.35),floor(cam*4)*.23);}"
"if(k==2)c*=.85+.22*step(.5,fract((uv.x+uv.y)*2));"
"if(k==5||k==6){float band=.55+.35*sin(n.y*6+v.x*4+v.y*4);c*=.6+band;shine*=1.8;}"
"if(k==10 || k==11||k==3||k==4){"
"float x=uv.x+.58*uv.y;float a=fract(x*.065);"
"float f=sin(uv.y*1.1+sin(x*.5)+1.4*sin(uv.y*.75+x*.29));"
"vec3 accent=(k==10||k==3)?vec3(.16,.91,.94):vec3(1,.51,.1);"
"c=mix(c,accent,.19*smoothstep(.2,.8,f));"
"if(a<.14|| (a>.21&&a<.24))c=accent;"
"if(a>.68)c=mix(vec3(.045,.07,.11),c,.18);"
"if(abs(f)<.08)c+=.09;if(k==3||k==4)c=mix(c,accent,.45*smoothstep(-.2,.8,f));"
"}"
"float noise=hash(floor(gl_FragCoord.xy))-.5;"
"c=c*(.6+.62*max(dot(n,l),0.))+vec3(.72,.85,1)*(.13*edge+.37*shine)+noise*.028;"
"frag=vec4(c,1);}";
Shader strike_surface_shader(bool weapon)
{
    const char *vs=TextFormat("#version 330\n%s%s",weapon?"#define HAND\n":"",vertex+13);
    return LoadShaderFromMemory(vs,weapon?hand:world);
}

static void shadow(mv_vec3 a,mv_vec3 b)
{
    /* Ground projection from the upper left. */
    float x=b.y*.59f,z=-b.y*.47f;
    Vector3 pts[]={{a.x,0,b.z},{b.x,0,b.z},{b.x+x,0,b.z+z},
                   {b.x+x,0,a.z+z},{a.x+x,0,a.z+z},{a.x,0,a.z}};
    for(int i=1;i<5;i++)
        DrawTriangle3D(pts[0],pts[i],pts[i+1],(Color){92,103,112,249});
}

static void sign_panel(float x,float y,float z,bool east)
{
    static const char *letters[]={"01110100011000111111100011000110001",
                                  "11110100011000111110100011000111110"};
    Color ink={244,241,213,255};
    Color paint=east?(Color){28,93,124,255}:(Color){196,64,28,255};
    DrawCube((Vector3){x,y,z},3.6f,2.1f,.07f,paint);
    for(int row=0;row<7;row++)for(int col=0;col<5;col++)
        if(letters[east][row*5+col]=='1')
            DrawCube((Vector3){x+(east?-.68f:.68f)+.22f*(float)(col-2),
                               y+.22f*(float)(3-row),z+.04f},.223f,.223f,.025f,ink);
    for(int j=-2;j<=2;j++)
        DrawCube((Vector3){x+(east?1:-1)*(1.2f-.2f*(float)abs(j)),y+.2f*(float)j,z+.04f},
                 .31f,.22f,.025f,ink);
}
static void foundry_landmarks(void)
{
    sign_panel(-6.6f,2.6f,17.55f,false);
    sign_panel(6.6f,2.6f,17.55f,true);
    sign_panel(-8,2.6f,-8.45f,false);
    sign_panel(6,2.6f,-8.45f,true);
    Color steel={81,102,109,255},cream={212,209,187,255},rust={197,72,37,255};
    for(int i=0;i<2;i++){
        float x=17+(float)i*6;
        DrawCylinder((Vector3){x,0,-38},1.15f,1.8f,22,24,cream);
        for(int j=0;j<3;j++)
            DrawCylinder((Vector3){x,21-2*(float)j,-38},1.33f,1.37f,1,24,rust);
        DrawCylinder((Vector3){x,22,-38},1.28f,1.28f,.4f,24,steel);
        DrawCylinder((Vector3){-24+8*(float)i,0,-38},3.8f,4.2f,13,16,steel);
        DrawCylinder((Vector3){-24+8*(float)i,13,-38},.2f,4.4f,4,16,rust);
    }
    for(int i=0;i<3;i++){
        float y=4.2f+.46f*(float)i;
        DrawCylinderEx((Vector3){29,y,-29},(Vector3){29,y,12},.19f,.19f,12,i?steel:rust);
    }
}
static void ramp_face(const strike_level_box *b,Color tint)
{
    mv_vec3 l=b->box.min,h=b->box.max;
    Vector3 a={l.x,0,h.z},z={h.x,0,h.z},c={h.x,h.y,l.z},d={l.x,h.y,l.z};
    Vector3 e={l.x,0,l.z},f={h.x,0,l.z};
    DrawTriangle3D(a,z,c,tint);
    DrawTriangle3D(a,c,d,tint);
    DrawTriangle3D(a,d,e,tint);
    DrawTriangle3D(z,f,c,tint);
    DrawTriangle3D(e,d,c,tint);
    DrawTriangle3D(e,c,f,tint);
    Color stripe={247,176,49,255};
    for(int i=0;i<2;i++){
        float x=i?h.x-.14f:l.x+.06f;
        Vector3 u={x,.009f,h.z},v={x+.08f,.009f,h.z};
        Vector3 p={x,h.y+.009f,l.z},q={x+.08f,h.y+.009f,l.z};
        DrawTriangle3D(u,v,q,stripe);
        DrawTriangle3D(u,q,p,stripe);
    }
}

void strike_draw_level(const strike_level *level,Shader shader)
{
    rlDrawRenderBatchActive();
    rlDisableColorBlend();
    BeginShaderMode(shader);
    if(level->map_id==STRIKE_MAP_FOUNDRY)foundry_landmarks();
    DrawPlane((Vector3){0,-.015f,0},(Vector2){64,64},(Color){146,147,143,249});
    for(size_t i=0;i<level->box_count;i++){
        const strike_level_box *b=&level->boxes[i];
        mv_vec3 s=strike_aabb_size(b->box),p=strike_aabb_center(b->box);
        if(b->box.min.y<=0)shadow(b->box.min,b->box.max);
        Color tint={(unsigned char)b->color.x,(unsigned char)b->color.y,
                    (unsigned char)b->color.z,(unsigned char)(255-(b->material==0?6:b->material))};
        if(b->slope>0){ramp_face(b,tint);continue;}
        DrawCube((Vector3){p.x,p.y,p.z},s.x,s.y,s.z,tint);
        if(b->material==STRIKE_MAT_WOOD || (b->material==STRIKE_MAT_METAL && s.y>2 && s.x>1 && s.z>1)){
            for(int j=-1;j<=1;j+=2){
                DrawCube((Vector3){p.x,p.y+(s.y*.5f-.08f)*(float)j,p.z},
                         s.x+.035f,.15f,s.z+.035f,(Color){65,69,72,255});
                DrawCube((Vector3){p.x+(s.x*.5f-.1f)*(float)j,p.y,p.z},
                         .11f,s.y,s.z+.04f,(Color){78,82,84,255});
            }
        }
    }
    const strike_ladder a=level->ladder;
    if(a.top>0){
        for(int side=-1;side<=1;side+=2){
            float x=a.x+.52f*(float)side;
            DrawCube((Vector3){x,a.top*.5f,a.z+.07f},.09f,a.top,.14f,(Color){43,51,58,255});
            DrawCube((Vector3){x,a.top*.5f,a.z+.15f},.055f,a.top,.025f,(Color){236,119,35,255});
        }
        for(float y=a.top-.09f;y>.1f;y-=.28f)
            DrawCube((Vector3){a.x,y,a.z+.1f},1.04f,.055f,.095f,(Color){255,195,65,255});
    }
    EndShaderMode();
    rlDrawRenderBatchActive();
    rlEnableColorBlend();
}
