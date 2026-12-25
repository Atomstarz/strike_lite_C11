#include "interface.h"
#include "rlgl.h"
#include <math.h>
#define V(x,y,z) (Vector3){x,y,z}
static void limb(Vector3 a,Vector3 b,float r,Color color){
    DrawCylinderEx(a,b,r,r*.79f,8,color);
}
void sl_operator(Vector3 pos,float facing,bool ct,float gait,float breath,bool detail,Color band)
{
    Color cloth=ct?(Color){44,84,119,255}:(Color){184,114,61,255};
    Color rubber={26,32,40,255},vest={47,55,58,255},skin={179,128,96,255};
    rlPushMatrix();
    rlTranslatef(pos.x,pos.y,pos.z);
    rlRotatef(-facing*57.29578f,0,1,0);
    for(int i=-1;i<=1;i+=2){
        float s=(float)i,z=s*gait*.21f;
        Vector3 knee=V(.145f*s,.48f,-.07f+z*.55f);
        limb(V(.112f*s,.92f,0),knee,.14f,cloth);
        limb(knee,V(.156f*s,.12f,z),.108f,cloth);
        DrawCube(V(.156f*s,.105f,z-.035f),.19f,.21f,.31f,rubber);
        if(detail)DrawCube(V(.145f*s,.47f,knee.z-.065f),.156f,.18f,.106f,vest);
    }
    rlTranslatef(0,breath*.009f,0);
    limb(V(0,.82f,0),V(0,1.42f,0),.264f,cloth);
    DrawCube(V(0,1.195f,0),.465f,.485f,.355f,vest);
    DrawCube(V(0,.905f,0),.47f,.09f,.38f,rubber);
    DrawCube(V(0,1.39f,0),.48f,.083f,.37f,band);
    limb(V(0,1.38f,0),V(0,1.56f,0),.114f,rubber);
    DrawSphereEx(V(0,1.603f,0),.165f,6,10,ct?rubber:cloth);
    DrawCube(V(0,1.62f,-.129f),.232f,.072f,.076f,ct?(Color){93,183,205,255}:skin);
    DrawCube(V(0,1.627f,-.172f),.19f,.028f,.018f,rubber);
    DrawCube(V(0,1.534f,-.123f),.228f,.102f,.112f,rubber);
    if(detail){
        for(int j=-1;j<=1;j+=2){
            float x=.076f*(float)j;
            DrawCube(V(x,1.622f,-.177f),.115f,.047f,.024f,(Color){38,66,79,255});
            DrawCube(V(x,1.638f,-.191f),.094f,.008f,.009f,(Color){126,170,182,255});
        }
        for(int j=0;j<4;j++)DrawCube(V(0,1.516f+.016f*(float)j,-.183f),.085f,.006f,.009f,vest);
        for(int j=0;j<3;j++)DrawCube(V(0,1.217f+.053f*(float)j,-.186f),.4f,.024f,.014f,rubber);
    }
    limb(V(0,1.69f,0),V(0,1.81f,0),.193f,ct?vest:rubber);
    if(detail){
        DrawCube(V(0,1.701f,-.136f),.326f,.028f,.184f,rubber);
        for(int i=-1;i<=1;i++){
            float s=(float)i;
            DrawCube(V(s*.14f,1.094f,-.205f),.12f,.224f,.096f,cloth);
            DrawCube(V(s*.14f,1.162f,-.26f),.125f,.05f,.024f,rubber);
            if(i)DrawCube(V(s*.16f,1.61f,0),.06f,.15f,.12f,rubber);
        }
    }
    for(int i=-1;i<=1;i+=2){
        float s=(float)i;
        Vector3 elbow=V(s*.31f,1.066f,-.17f),palm=V(i>0?.02f:-.106f,1.27f,i>0?-.575f:-.266f);
        limb(V(s*.218f,1.382f,0),elbow,.115f,cloth);
        limb(elbow,palm,.09f,ct?cloth:skin);
        DrawSphereEx(palm,.09f,5,8,rubber);
        if(detail)limb(V(s*.27f,1.245f,-.064f),V(s*.289f,1.18f,-.101f),.117f,band);
    }
    rlTranslatef(-.11f,1.345f,-.23f);
    rlRotatef(-18,0,1,0);
    DrawCube(V(0,0,-.17f),.102f,.126f,.57f,rubber);
    DrawCube(V(0,-.128f,-.21f),.072f,.18f,.113f,vest);
    limb(V(0,0,-.42f),V(0,0,-.71f),.028f,rubber);
    rlPopMatrix();
}

void sl_fallen(const sl_fall *body,bool ct,Color band)
{
    Vector3 p[SL_JOINTS];
    for(int i=0;i<SL_JOINTS;i++)p[i]=V(body->p[i].x,body->p[i].y,body->p[i].z);
    Color cloth=ct?(Color){44,84,119,255}:(Color){184,114,61,255};
    Color gear={47,55,58,255},boot={26,32,40,255};
    limb(p[SL_HIP],p[SL_CHEST],.245f,gear);
    limb(p[SL_LSH],p[SL_RSH],.118f,band);
    limb(p[SL_CHEST],p[SL_HEAD],.114f,boot);
    DrawSphereEx(p[SL_HEAD],.184f,6,9,ct?gear:boot);
    for(int i=0;i<2;i++){
        limb(p[SL_LHIP+i],p[SL_LKNEE+i],.14f,cloth);
        limb(p[SL_LKNEE+i],p[SL_LFOOT+i],.108f,cloth);
        limb(p[SL_LSH+i],p[SL_LEL+i],.115f,cloth);
        limb(p[SL_LEL+i],p[SL_LHAND+i],.09f,ct?cloth:(Color){179,128,96,255});
        DrawSphereEx(p[SL_LHAND+i],.085f,4,7,boot);
        DrawSphereEx(p[SL_LFOOT+i],.117f,5,7,boot);
    }
}
