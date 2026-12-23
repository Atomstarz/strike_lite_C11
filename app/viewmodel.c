#include "surfaces.h"
#include "rlgl.h"
#include "raymath.h"
#include <string.h>

#define V(x,y,z) (Vector3){x,y,z}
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
    Color leather=ct?(Color){33,39,47,255}:(Color){55,41,38,255};
    float s=left?-1:1;
    Vector3 wrist=V(pos.x+3*s,pos.y-3,pos.z+3);
    /* Elbows stay below the camera while the weapon rotates in the hands. */
    Vector3 elbow=Vector3Transform(V(left?-16:34,-39,-9),
                                   MatrixInvert(rlGetMatrixTransform()));
    Vector3 cuff=Vector3Lerp(wrist,elbow,.14f);
    rod(elbow,cuff,7,5.1f,cloth);
    rod(cuff,wrist,5.3f,4.2f,leather);
    rod(cuff,Vector3Lerp(cuff,wrist,.18f),5.4f,5.35f,trim);
    oval(wrist,4.3f,4,4.4f,leather);
    oval(pos,4.1f,4.3f,4.5f,leather);
    for(int i=0;i<4;i++){
        float f=(float)i;
        Vector3 knuckle=left?V(pos.x-2.25f,pos.y+1,pos.z+2.7f-1.82f*f):
                             V(pos.x-1,pos.y+2.6f-1.8f*f,pos.z-2.9f);
        oval(knuckle,left?1.32f:2.9f,left?2.45f:1,left?1:1.55f,cloth);
        if(left)oval(V(knuckle.x-.74f,knuckle.y+.4f,knuckle.z),.74f,1.52f,.8f,leather);
    }
    oval(V(pos.x-2.25f,pos.y+2.6f,pos.z+1.5f),1.6f,1.7f,3.8f,cloth);
}
static void blade(float spin,Color skin,Color trim)
{
    rlPushMatrix();
    rlRotatef(spin,1,0,0);
    rlRotatef(46,1,0,0);
    rlRotatef(35,0,1,0);
    tube(0,6,-6,1.75f,black);
    for(int i=0;i<6;i++)tube(0,5-2*(float)i,4-2*(float)i,1.84f,trim);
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
static void gun(const strike_weapon *w,strike_pose p,bool ct,Color skin,Color trim)
{
    bool pistol=w->def.slot==1,ak=!strcmp(w->def.visual,"ak47"),scope=w->def.sound==2;
    float muzzle=pistol?-18:scope?-78:ak?-62:-55;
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
    rlTranslatef(-4*p.drop,-22*p.drop,mag+4*p.drop);
    rlRotatef((ak?13:0)+p.drop*21,1,0,0);
    float h=scope?7:14;
    block(0,-h*.5f-1,0,3.7f,h,pistol?4:7,black);
    if(!pistol)for(int j=0;j<3;j++)block(0,-h*.5f-1,2-2*(float)j,3.86f,h-2,.66f,steel);
    block(0,-h,0,4,1,pistol?4.6f:7.4f,trim);
    rlPopMatrix();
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

void strike_viewmodel(Shader shader,const strike_weapon *w,strike_pose p,bool ct,float aspect)
{
    Color skin=ct?(Color){25,104,144,10}:(Color){187,44,31,11};
    Color trim=ct?(Color){64,205,225,255}:(Color){248,142,38,255};
    Matrix proj=rlGetMatrixProjection(),view=rlGetMatrixModelview();
    rlDrawRenderBatchActive();
    rlSetMatrixProjection(MatrixPerspective(61*DEG2RAD,aspect,1,200));
    rlSetMatrixModelview(MatrixIdentity());
    rlEnableDepthTest();
    BeginShaderMode(shader);
    rlPushMatrix();
    rlTranslatef(p.x,p.y,p.z);
    rlRotatef(p.yaw,0,1,0);
    rlRotatef(p.pitch,1,0,0);
    rlRotatef(p.roll,0,0,1);
    if(w->def.melee) {
        skin.a=255;
        blade(p.spin,skin,trim);
    }
    else gun(w,p,ct,skin,trim);
    glove(V(1,w->def.melee?0:-7,1),false,ct,trim);
    rlPopMatrix();
    EndShaderMode();
    rlDisableDepthTest();
    rlSetMatrixProjection(proj);
    rlSetMatrixModelview(view);
}
