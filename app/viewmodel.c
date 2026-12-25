#include "surfaces.h"
#include "rlgl.h"
#include "raymath.h"
#include <string.h>

#define V(x,y,z) (Vector3){x,y,z}
static sl_style finish;
static int gloves;
static bool showroom;
void sl_style_view(sl_style style,int glove_id,bool preview)
{
    finish=style;
    gloves=glove_id;
    showroom=preview;
}
static const Color black={24,30,39,255},steel={75,87,102,255},silver={176,191,198,255};
static void block(float x,float y,float z,float w,float h,float len,Color c)
{
    DrawCube(V(x,y,z),w,h,len,c);
}
static void rod(Vector3 a,Vector3 b,float ra,float rb,Color c)
{
    DrawCylinderEx(a,b,ra,rb,16,c);
}
static void tube(float y,float z,float end,float radius,Color c)
{
    rod(V(0,y,z),V(0,y,end),radius,radius,c);
}
static void oval(Vector3 pos,float x,float y,float z,Color c)
{
    rlPushMatrix();
    rlTranslatef(pos.x,pos.y,pos.z);
    rlScalef(x,y,z);
    DrawSphereEx(V(0,0,0),1,7,12,c);
    rlPopMatrix();
}

/* Bevelled shells with continuous skin coordinates along the bore. */
static void shell(float y,float z,float end,float w,float h,Color c)
{
    static const float X[]={1,.72f,-.72f,-1,-1,-.72f,.72f,1};
    static const float Y[]={.68f,1,1,.68f,-.68f,-1,-1,-.68f};
    rlBegin(RL_TRIANGLES);
    rlColor4ub(c.r,c.g,c.b,c.a);
    for(int i=0;i<8;i++){
        int j=(i+1)%8;
        int idx[]={i,i,j,i,j,j,-1,i,j,-1,j,i};
        for(int k=0;k<12;k++){
            int n=idx[k];
            float u=n<0?0:X[n]*w,v=n<0?0:Y[n]*h;
            float d=(k==1||k==2||k==4||k>=9)?end:z;
            rlTexCoord2f(d,u+v+y);
            rlVertex3f(u,v+y,d);
        }
    }
    rlEnd();
}

static void glove(Vector3 pos,bool left,bool ct,Color trim)
{
    Color cloth=ct?(Color){45,61,75,255}:(Color){114,76,53,255};
    if(gloves==1)cloth=(Color){155,131,84,255};
    if(gloves==2)cloth=(Color){45,46,53,255};
    if(gloves==3)cloth=(Color){63,88,69,255};
    Color leather=ct?(Color){33,39,47,255}:(Color){55,41,38,255};
    float s=left?-1:1;
    Vector3 wrist=V(pos.x+3*s,pos.y-3,pos.z+3);
    /* Elbows stay below the camera while the weapon rotates in the hands. */
    Vector3 elbow=Vector3Transform(V(left?-16:34,-39,-9),
                                   MatrixInvert(rlGetMatrixTransform()));
    Vector3 cuff=Vector3Lerp(wrist,elbow,.14f);
    Vector3 seam=Vector3Lerp(cuff,elbow,.51f);
    rod(elbow,seam,7,5.84f,cloth);
    rod(seam,cuff,5.84f,4.7f,ct?cloth:(Color){174,119,84,255});
    rod(seam,Vector3Lerp(seam,cuff,.14f),6,5.98f,leather);
    if(left && ct){
        Vector3 watch=Vector3Lerp(cuff,wrist,.3f);
        Vector3 dial=V(watch.x-3.1f,watch.y+4,watch.z);
        rod(watch,dial,2.38f,2.53f,steel);
        rod(dial,V(dial.x-.36f,dial.y+.48f,dial.z),2.16f,2.14f,black);
        block(dial.x-.5f,dial.y+.69f,dial.z,.6f,.37f,2.4f,trim);
    }else if(left){
        for(int i=1;i<=3;i++){
            float u=(float)i*.115f;
            rod(Vector3Lerp(cuff,seam,u),Vector3Lerp(cuff,seam,u+.06f),5.25f,5.28f,i==1?trim:leather);
        }
        Vector3 a=Vector3Lerp(cuff,seam,.6f);
        rod(a,Vector3Lerp(cuff,seam,.76f),5.5f,5.61f,(Color){63,65,58,255});
    }
    rod(cuff,wrist,5.3f,4.2f,leather);
    rod(cuff,Vector3Lerp(cuff,wrist,.18f),5.4f,5.35f,trim);
    oval(wrist,4.3f,4,4.4f,leather);
    oval(pos,3.8f,3.95f,4.35f,leather);
    oval(V(pos.x-2.7f,pos.y-.3f,pos.z),1.35f,2.55f,3.45f,cloth);
    for(int i=0;i<4;i++){
        float f=(float)i;
        Vector3 knuckle=left?V(pos.x-2.25f,pos.y+1,pos.z+2.7f-1.82f*f):
                             V(pos.x-1,pos.y+2.6f-1.8f*f,pos.z-2.9f);
        oval(knuckle,left?1.32f:2.9f,left?2.45f:1,left?1:1.55f,cloth);
        if(left){
            Vector3 joint=V(knuckle.x+.9f,knuckle.y+2.35f,knuckle.z);
            rod(knuckle,joint,1.03f,.89f,cloth);
            rod(joint,V(joint.x+1.85f,joint.y+.18f,joint.z),.9f,.71f,leather);
            oval(V(knuckle.x-.94f,knuckle.y+.42f,knuckle.z),.74f,1.25f,.76f,leather);
        }else{
            Vector3 end=V(knuckle.x-1.6f,knuckle.y,knuckle.z);
            rod(end,V(end.x+.72f,end.y,end.z-1.72f),.92f,.77f,leather);
        }
    }
    oval(V(pos.x-2.25f,pos.y+2.6f,pos.z+1.5f),1.6f,1.7f,3.8f,cloth);
}
static void blade(const char *id,float spin,Color skin,Color trim)
{
    rlPushMatrix();
    rlRotatef(spin,1,0,0);
    rlRotatef(46,1,0,0);
    rlRotatef(35,0,1,0);
    tube(0,6,-6,1.75f,black);
    for(int i=0;i<6;i++)tube(0,5-2*(float)i,4-2*(float)i,1.84f,trim);
    if(strcmp(id,"knife")!=0){
        bool butterfly=!strcmp(id,"butterfly"),wide=!strcmp(id,"hunter");
        if(butterfly){
            for(int j=-1;j<=1;j+=2){
                rlPushMatrix();
                rlTranslatef(0,(float)j,-6);
                rlRotatef((float)j*(12+145*fabsf(sinf(spin*DEG2RAD*.5f))),1,0,0);
                block(0,0,6,2,1.48f,13,skin);
                for(int n=0;n<5;n++)block(0,0,2+2*(float)n,2.1f,.68f,.78f,black);
                rlPopMatrix();
            }
        }else block(0,0,-6,2.7f,7,1,steel);
        float len=wide?16:butterfly?13:22,h=wide?3:1.88f;
        Vector3 a=V(0,h,-6),b=V(0,-h,-6),tip=V(0,h*.45f,-6-len);
        for(int j=-1;j<=1;j+=2){
            Vector3 ridge=V(.65f*(float)j,-.4f,-6-len*.66f);
            Vector3 root=V(.65f*(float)j,-.4f,-6);
            rlDisableBackfaceCulling();
            DrawTriangle3D(a,root,ridge,skin); DrawTriangle3D(a,ridge,tip,skin);
            DrawTriangle3D(b,ridge,root,silver);DrawTriangle3D(b,tip,ridge,silver);
            rlDrawRenderBatchActive();
            rlEnableBackfaceCulling();
        }
        rlPopMatrix();
        return;
    }
    for(int i=0;i<16;i++){
        float a=(float)i*PI/8,b=a+PI/8;
        rod(V(0,2*sinf(a),8+2*cosf(a)),V(0,2*sinf(b),8+2*cosf(b)),.56f,.56f,steel);
    }
    /* A continuous curved bevel, spine and polished cutting edge. */
    for(int i=0;i<22;i++){
        Vector3 ring[2][4];
        for(int j=0;j<2;j++){
            float t=(float)(i+j)/22, a=t*1.52f;
            float radius=14, h=(1-t*t)*2.1f;
            for(int k=0;k<4;k++){
                float r=radius+(k==0?h:k==2?-h:-.42f*h);
                ring[j][k]=V((k==1?1:k==3?-1:0)*.39f*h,r*cosf(a)-radius,-6-r*sinf(a));
            }
        }
        for(int k=0;k<4;k++){
            int next=(k+1)%4;
            Color c=(k==1||k==2)?silver:skin;
            DrawTriangle3D(ring[0][k],ring[1][k],ring[1][next],c);
            DrawTriangle3D(ring[0][k],ring[1][next],ring[0][next],c);
        }
    }
    rlPopMatrix();
}
static float barrel_end(const strike_weapon *w)
{
    const char *id=w->def.id;
    if(w->def.slot==1)return !strcmp(id,"deagle")?-23.f:-18.f;
    if(w->def.sound==2)return !strcmp(id,"ssg")?-69.f:-78.f;
    return !strcmp(w->def.visual,"ak47")?-62.f:-55.f;
}
static float muzzle_end(const strike_weapon *w)
{
    bool suppressed=!strcmp(w->def.id,"usp") || !strcmp(w->def.id,"m4s");
    return barrel_end(w)-(suppressed?16.f:0.f);
}
static const float hand_fov=61.f;
static void apply_pose(strike_pose p)
{
    rlTranslatef(p.x,p.y,p.z);
    rlRotatef(p.yaw,0,1,0);
    rlRotatef(p.pitch,1,0,0);
    rlRotatef(p.roll,0,0,1);
}

/* Both passes use the same aspect ratio, but different vertical FOVs.
   Place the start just in front of the camera along the projected muzzle ray.
   World depth still clips the far part of the tracer, and the gun draws over it. */
bool sl_muzzle_world(const strike_weapon *w,strike_pose pose,Camera3D camera,Vector3 *start)
{
    if(!w || w->def.melee || !start)return false;
    rlPushMatrix();
    apply_pose(pose);
    Vector3 m=Vector3Transform(V(0,.6f,muzzle_end(w)),rlGetMatrixTransform());
    rlPopMatrix();
    if(m.z>=-1)return false;
    Vector3 forward=Vector3Normalize(Vector3Subtract(camera.target,camera.position));
    Vector3 right=Vector3Normalize(Vector3CrossProduct(forward,camera.up));
    Vector3 up=Vector3CrossProduct(right,forward);
    float depth=.08f;
    float scale=-depth*tanf(camera.fovy*DEG2RAD*.5f)/(m.z*tanf(hand_fov*DEG2RAD*.5f));
    *start=Vector3Add(camera.position,Vector3Scale(forward,depth));
    *start=Vector3Add(*start,Vector3Scale(right,m.x*scale));
    *start=Vector3Add(*start,Vector3Scale(up,m.y*scale));
    return true;
}

static void gun(const strike_weapon *w,strike_pose p,bool ct,Color skin,Color trim)
{
    bool pistol=w->def.slot==1,ak=!strcmp(w->def.visual,"ak47"),scope=w->def.sound==2;
    const char *id=w->def.id;

    bool heavy=!strcmp(id,"deagle");
    float muzzle=muzzle_end(w);
    float barrel=barrel_end(w);
    if(muzzle<barrel){
        tube(.6f,barrel+2,muzzle,1.98f,black);
        tube(.6f,muzzle+2,muzzle+1,2,steel);
    }
    if(!strcmp(id,"galil"))shell(1,-23,-39,2.9f,2.6f,steel);
    if(!strcmp(id,"famas"))shell(-2,17,5,3.06f,4.05f,black);
    if(!strcmp(id,"awp"))shell(-2,-24,-48,2.8f,2.9f,skin);
    if(!strcmp(id,"p250"))block(0,-2,-12,4,2,7,steel);
    if(!strcmp(id,"glock"))block(0,2,-6,4.08f,1,16,black);
    if(heavy)shell(1.7f,-3,-22,2.1f,2.1f,skin);
    if(finish.emblem){
        Color mark=finish.emblem==1?GOLD:finish.emblem==2?SKYBLUE:RED;
        float z=pistol?-9:-5,y=pistol?1.6f:-1.55f,x=pistol?-2.13f:-2.76f;
        rod(V(x,y,z),V(x-.16f,y,z),1.09f,1.09f,mark);
        block(x-.2f,y,z,.16f,.48f,1.36f,black);
    }
    rlPushMatrix();
    rlRotatef(-13,1,0,0);
    block(0,-6,0,3.8f,12,5,black);
    for(int i=0;i<6;i++)block(0,-4-(float)i,0,4,.39f,5.1f,steel);
    rlPopMatrix();
    block(0,-5,-5,.9f,.65f,6,steel);
    block(0,-3,-8,.9f,4,.7f,steel);
    tube(.6f,-6,muzzle,1.12f,steel);
    tube(.6f,muzzle+5,muzzle,1.52f,black);
    tube(.6f,muzzle+2,muzzle+1.5f,1.56f,trim);
    if(pistol){
        float slide=3*p.bolt;
        shell(-1,4,-15,2,1.6f,black);
        shell(1.45f,4+slide,-17+slide,1.95f,1.65f,skin);
        for(int i=0;i<6;i++)block(0,1.45f,3+slide-.65f*(float)i,4,.95f,.3f,black);
        block(0,3.3f,-15+slide,.6f,.68f,.6f,trim);
        for(int j=-1;j<=1;j+=2)block(1.1f*(float)j,3.37f,3+slide,.8f,.8f,1,black);
    }else{
        shell(0,7,-21,2.65f,3.45f,skin);
        shell(.4f,7.2f,-20,2.3f,2.1f,steel);
        shell(2.9f,6,-20,2.35f,.86f,black);
        tube(0,22,6,2.05f,black);
        shell(-1,20,10,2.8f,3.55f,skin);
        shell(-.45f,-20,scope?-54:-41,2.45f,2.64f,skin);
        for(int j=0;j<10;j++){
            float z=-21-2*(float)j;
            block(0,.3f,z,5.05f,1.1f,1.18f,black);
            if(!ak)block(0,2.4f,z,3.1f,.53f,1,steel);
        }
        if(!ak)for(int j=0;j<16;j++)block(0,3.98f,5-1.5f*(float)j,3.25f,.53f,.78f,steel);
        for(int j=0;j<4;j++){
            float z=3-5.8f*(float)j;
            rod(V(-2.6f,-1,z),V(-2.8f,-1,z),.38f,.38f,silver);
        }
        block(-2.66f,1,-9, .18f,1.45f,12,black);
        block(-2.88f,1,-12+p.bolt*7,.7f,1.1f,5,silver);
        block(-3.55f,1,-10+p.bolt*7,1.6f,.98f,1,black);
        if(scope){
            for(int j=0;j<2;j++)block(0,5,-2-13*(float)j,2.4f,3,2,black);
            tube(7,4,-28,2.18f,steel);
            tube(7,-20,-30,3.3f,black);
            tube(7,6,-1,2.94f,black);
            tube(7,6.1f,6,2.37f,(Color){26,78,101,255});
            tube(7,2,1,3,trim);
            rod(V(0,8,-9),V(0,11,-9),1.64f,1.64f,black);
        }else{
            if(ak){
            tube(2.25f,-18,-46,.89f,black);
            tube(2.42f,6,-17,1.93f,steel);
            block(0,4.6f,-15,2.8f,1.15f,4,black);
        }
            else{
                for(int j=0;j<2;j++)block(0,5,-3-10*(float)j,2,2.5f,1.7f,black);
                shell(6.4f,-1,-15,1.3f,.6f,steel);
            }
            block(0,2.7f,muzzle+9,1.6f,4,1.6f,black);
            block(0,5.3f,muzzle+9,.44f,1.4f,.55f,trim);
        }
    }
    float mag=pistol?2:-14;
    rlPushMatrix();
    float time=strike_weapon_reload_progress(w);
    float fall=w->empty_reload && time<.5f?fmaxf(0,(time-.22f)*4):0;
    rlTranslatef(-4*p.drop,-22*p.drop-45*fall*fall,mag+4*p.drop+6*fall);
    rlRotatef(68*fall,0,0,1);
    rlRotatef((ak?13:0)+p.drop*21,1,0,0);
    float h=scope?7:14;
    block(0,-h*.5f-1,0,3.7f,h,pistol?4:7,black);
    if(!pistol)for(int j=0;j<3;j++)block(0,-h*.5f-1,2-2*(float)j,3.86f,h-2,.66f,steel);
    block(0,-h,0,4,1,pistol?4.6f:7.4f,trim);
    rlPopMatrix();
    if(showroom)return;
    if(w->since_shot<.34f){
        float t=w->since_shot;
        rlPushMatrix();
        rlTranslatef(-3-78*t,3+73*t-430*t*t,-7+32*t);
        rlRotatef(t*1530,1,1,0);
        tube(0,1.2f,-1.2f,.45f,(Color){214,161,68,255});
        rlPopMatrix();
    }
    if(!pistol || ct || p.reach>0){
        float low=pistol?(ct?4:33):0;
        glove(V(-1-4*p.drop-(pistol?2:0),-4-low*(1-p.reach)-6*p.reach-22*p.drop,
                (pistol?-3:-30)*(1-p.reach)+mag*p.reach+4*p.drop),true,ct,trim);
    }
    if(p.flash>0){
        rod(V(0,.6f,muzzle),V(0,.6f,muzzle-14*p.flash),4*p.flash,0,GOLD);
        DrawSphere(V(0,.6f,muzzle),2.6f*p.flash,RAYWHITE);
    }
}

static void render_hand(Shader shader,const strike_weapon *w,strike_pose p,bool ct,float aspect,bool simple)
{
    Color skin=ct?(Color){25,104,144,10}:(Color){187,44,31,11};
    Color trim=ct?(Color){64,205,225,255}:(Color){248,142,38,255};
    Color palette[]={{0},{96,112,75,255},{55,61,72,255},{40,84,165,255},
        {165,35,53,255},{218,158,55,255},{173,186,202,255}};
    if(finish.finish){
        skin=palette[finish.finish];
        trim=finish.finish==3?SKYBLUE:finish.finish==4?ORANGE:skin;
    }
    skin.a=(unsigned char)(255-(finish.finish?finish.finish:ct?10:11)-20*finish.wear);
    Matrix proj=rlGetMatrixProjection(),view=rlGetMatrixModelview();
    rlDrawRenderBatchActive();
    rlSetMatrixProjection(MatrixPerspective(hand_fov*DEG2RAD,aspect,1,200));
    rlSetMatrixModelview(MatrixIdentity());
    rlEnableDepthTest();
    rlDisableColorBlend();
    BeginShaderMode(shader);
    rlPushMatrix();
    apply_pose(p);
    if(simple){
        float end=w->def.melee ? -20 : muzzle_end(w);
        float len=w->def.slot==0 ? 28 : 10;
        block(0,0,-len*.5f,5,6,len,black);
        block(0,-5,-4,4,8,5,steel);
        block(0,.6f,(end-len)*.5f,2,2,-end-len,silver);
        if(w->def.slot==0)block(0,-6,-16,4,10,7,steel);
        if(p.flash>0 && !w->def.melee)block(0,.6f,end,3,3,4,WHITE);
    }else if(w->def.melee) {
        skin.a=255;
        blade(w->def.id,p.spin,skin,trim);
    }
    else gun(w,p,ct,skin,trim);
    if(!showroom && !simple)glove(V(1,w->def.melee?0:-7,1),false,ct,trim);
    rlPopMatrix();
    EndShaderMode();
    rlDrawRenderBatchActive();
    rlEnableColorBlend();
    rlDisableDepthTest();
    rlSetMatrixProjection(proj);
    rlSetMatrixModelview(view);
}

/* Та же геометрия, что в руках, в сантиметрах. Не меняем проекцию
   и буфер глубины мира. Вдали предметы не требуют мелких деталей. */
void sl_ground_gun(const strike_weapon_def *def,Vector3 pos,float yaw,bool selected)
{
    strike_weapon w={.def=*def,.since_shot=10,.since_equip=10};
    sl_style saved=finish;
    bool preview=showroom;
    finish=(sl_style){0};
    showroom=true;
    rlPushMatrix();
    rlTranslatef(pos.x,pos.y,pos.z);
    rlRotatef(90-yaw*RAD2DEG,0,1,0);
    rlRotatef(90,0,0,1);
    rlScalef(.01f,.01f,.01f);
    rlTranslatef(0,0,def->slot==1?7:21);
    Color body=def->team==1?(Color){153,82,45,255}:(Color){72,100,122,255};
    gun(&w,(strike_pose){0},false,body,selected?GOLD:silver);
    rlPopMatrix();
    finish=saved;
    showroom=preview;
}


void strike_viewmodel(Shader shader,const strike_weapon *w,strike_pose p,bool ct,float aspect)
{
    render_hand(shader,w,p,ct,aspect,false);
}

void sl_box_weapon(Shader shader,const strike_weapon *w,strike_pose p,float aspect)
{
    render_hand(shader,w,p,false,aspect,true);
}
