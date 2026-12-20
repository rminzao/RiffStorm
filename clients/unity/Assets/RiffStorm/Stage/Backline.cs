using UnityEngine;
using static RiffStorm.Stage.Geometry;

namespace RiffStorm.Stage
{
    internal static class Backline
    {
        const uint Charcoal = 0x26252au, BrickRed = 0x6c3b31u, Rust = 0x613025u, Teal = 0x38daffu;
        const uint Brown = 0x3a211eu;

        static void Sign(Geometry g)
        {
            // Five columns of hand-lettered stencil for each character.
            int[][] letters =
            {
                new[]{30,17,17,30,20,18,17}, new[]{31,4,4,4,4,4,31},
                new[]{31,16,16,30,16,16,16},new[]{31,16,16,30,16,16,16},
                new[]{15,16,16,14,1,1,30},new[]{31,4,4,4,4,4,4},
                new[]{14,17,17,17,17,17,14},new[]{30,17,17,30,20,18,17},
                new[]{17,27,21,21,17,17,17}
            };
            g.Box(0,2.97f,4.16f,6.17f,1.61f,.04f,Ink,Fabric);
            for (int l=0;l<letters.Length;l++)
                for (int y=0;y<7;++y)
                    for (int x=0;x<5;++x)
                        if ((letters[l][y] & 16>>x) != 0)
                            g.Box(V((l*6+x-26)*.098f+.017f*(3-y),3.02f+.136f*(3-y),4.1f),
                                  V(.1f,.14f,.04f), l>3 ? Gold : Bone, Paint,.018f);
            for (int side=-1;side<=1;side+=2)
                for (int i=0;i<3;i++)
                    g.Box(V(1.46f*side,2.37f+i*.045f,4.09f),V(2.50f-i*.41f,.022f,.02f),Gold);
            Bolt(g,0,2.41f,4.05f,.33f,Gold);
            g.Box(0,3.71f,4.06f,5.9f,.022f,.02f,Gold);
        }

        public static void Bolt(Geometry g,float x,float y,float z,float scale,uint rgb)
        {
            Vector3 Point(float a,float b)=>V(x+a*scale,y+b*scale,z);
            g.Tri(Point(-.49f,-.11f),Point(.09f,.69f),Point(.49f,.69f),rgb);
            g.Tri(Point(-.49f,-.11f),Point(.49f,.69f),Point(.07f,.13f),rgb);
            g.Quad(Point(-.49f,-.11f),Point(-.09f,.13f),Point(.47f,.13f),Point(.18f,-.11f),rgb);
            g.Tri(Point(-.09f,.06f),Point(.47f,.13f),Point(-.39f,-.72f),rgb);
        }

        static void Banner(Geometry g,int side)
        {
            float x=side*4.51f;
            if (side<0)
            {
                g.Box(x,2.86f,4.15f,2.25f,1.58f,.05f,0x12583du,Fabric);
                g.Quad(V(x-1,2.86f,4.11f),V(x,3.50f,4.11f),V(x+1,2.86f,4.11f),V(x,2.22f,4.11f),0xe7ad28u,Fabric);
                g.Tube(V(x,2.86f,4.12f),V(x,2.86f,4.06f),.391f,0x172d56u,Fabric,28);
                g.Quad(V(x-.39f,2.92f,4.04f),V(x-.36f,3.01f,4.04f),V(x+.39f,2.8f,4.04f),V(x+.36f,2.71f,4.04f),Bone);
                for (int i=0; i<10; ++i)
                    g.Box(x+.024f*(i*23%17-8),2.62f+.015f*(i*5%11),4.02f,.026f,.026f,.013f,Bone);
            }
            else
            {
                for (int i=0;i<7;++i)
                    for (int j=0;j<5;++j)
                        g.Box(x+(i-3)*.30f,2.86f+(j-2)*.30f,4.15f,.30f,.30f,.05f,(i+j)%2==1 ? Bone : Charcoal,Fabric);
                g.Tube(V(x,2.86f,4.09f),V(x,2.86f,4.03f),.59f,Ink,Paint,24);
                Bolt(g,x,2.86f,4,.68f,Teal);
            }
        }

        static void Amp(Geometry g,float x,float z)
        {
            for(int n=0;n<2;++n)
            {
                float y=.432f+.86f*n;
                g.Box(x,y,z,1.20f,.83f,.63f,Ink);
                g.Box(x,y,z-.32f,1.09f,.74f,.015f,0x534737u,Fabric);
                for(int dir=-1;dir<=1;dir+=2)
                {
                    float px=x+dir*.266f;
                    g.Tube(V(px,y-.06f,z-.32f),V(px,y-.06f,z-.345f),.249f,0x17191fu,Paint,20);
                    g.Tube(V(px,y-.06f,z-.346f),V(px,y-.06f,z-.36f),.174f,0x31303au,Paint,18,.06f);
                    for (int s=-1;s<=1;s+=2)
                        g.Box(x+dir*.564f,y+.384f*s,z-.32f,.075f,.064f,.044f,Steel,Chrome);
                }
                g.Box(x,y+.275f,z-.34f,1.02f,.108f,.043f,0xaa7540u,Chrome);
                for(int i=0;i<11;i++)
                    g.Box(x-.457f+.071f*i,y+.275f,z-.371f,.043f,.067f,.034f,Ink);
                g.Box(x+.39f,y+.279f,z-.37f,.06f,.034f,.027f,n==0?Teal:0xff4939u,Emissive);
            }
            g.Box(x,1.86f,z,.94f,.245f,.44f,Ink);
            g.Box(x,1.861f,z-.23f,.86f,.127f,.019f,Steel,Chrome);
            for (int i=0;i<8;i++)
                g.Box(x-.355f+.095f*i,1.86f,z-.249f,.044f,.063f,.041f,Ink);
        }

        public static void Build(Geometry g,Geometry fx)
        {
            g.Box(0,2.83f,4.43f,15,6.2f,.31f,BrickRed,Brick);
            g.Box(0,5.6f,-1,15,.24f,15,Ink);
            for(int j=0;j<36;++j)
                g.Box(0,-.123f,4.31f-j*.32f,15,.24f,.313f,j%3==0?0x49302bu:0x382726u);
            // Drum riser, steel edging and hazard stripes.
            g.Box(0,.249f,2.5f,4.16f,.495f,2.8f,Ink);
            g.Box(0,.467f,1.104f,4.23f,.058f,.093f,Steel,Chrome);
            g.Box(0,.10f,1.07f,4.16f,.033f,.029f,Rust);
            for(int i=0;i<20;i++)
                g.Box(V(-1.92f+.202f*i,.262f,1.07f),V(.1f,.165f,.01f),0xc88323u,Paint,.088f);
            Sign(g);
            for (int j=0;j<3;++j)
                g.Tube(V(-6,4.1f+j*.115f,3.14f),V(6,4.1f+j*.115f,3.14f),.035f,Steel,Chrome);
            for(int side=-1;side<=1;side+=2)
            {
                uint glow=side<0?0xff8728u:Teal;
                Banner(g,side);
                Amp(g,side*3.37f,2.07f);
                Amp(g,side*4.64f,2.46f);
                g.Box(side*6.3f,2,-1,.22f,7,15,0x382429u);
                for(int i=0;i<5;i++)
                {
                    float x=side*(i+1.3f);
                    g.Tube(V(x,4.11f,3.14f),V(x+.32f*side,4.32f,3.14f),.017f,Steel,Chrome);
                    g.Tube(V(x+.32f*side,4.32f,3.14f),V(x+.65f*side,4.11f,3.14f),.017f,Steel,Chrome);
                }
                for(int i=0;i<3;i++)
                {
                    float x=side*(1.4f+1.43f*i), y=3.89f;
                    g.Tube(V(x,y+.24f,3.13f),V(x,y,2.84f),.168f,Ink);
                    g.Tube(V(x,y,2.84f),V(x,y-.034f,2.81f),.135f,glow,Emissive,16);
                    float dx=i==0?.83f:-.52f;
                    fx.Quad(V(x+dx-1.3f,.26f,1.4f),V(x-.11f,y,2.78f),V(x+.11f,y,2.78f),V(x+dx+1.3f,.26f,1.4f),glow);
                    fx.Quad(V(x-.75f,y-.75f,2.75f),V(x-.75f,y+.75f,2.75f),V(x+.75f,y+.75f,2.75f),V(x+.75f,y-.75f,2.75f),glow,255);
                }
                foreach(float x in new[]{2.54f,5.39f})
                {
                    var p=V(x*side,0,2.15f);
                    g.Box(p+V(0,1.59f,0),V(.14f,3.55f,.14f),Ink);
                    for(int j=0;j<4;j++)
                        g.Box(p+V(0,.55f+.73f*j,-.11f),V(.058f,.62f,.046f),glow,Emissive);
                }
                Mic(g,side);
            }
        }

        static void Mic(Geometry g,int side)
        {
            var p=V(side*1.70f,0,-.44f);
            for(int i=0;i<3;i++)
            {
                float a=2.094f*i;
                g.Tube(p+V(0,.156f,0),p+V(.30f*Mathf.Cos(a),.025f,.30f*Mathf.Sin(a)),.015f,Ink);
            }
            var head=p+V(.41f*side,1.625f,.20f);
            g.Tube(p,p+V(0,1.48f,0),.018f,Steel,Chrome);
            g.Tube(p+V(-.23f*side,1.37f,-.08f),head,.015f,Ink);
            g.Tube(head-V(.21f*side,.07f,.04f),head,.042f,Ink);
            g.Orb(head,V(.046f,.046f,.054f),Steel,Chrome);
            g.Chain(.012f,Ink,head,p+V(.20f*side,1.01f,0),p+V(0,.01f,0),p+V(.41f*side,.01f,-.30f),
                p+V(1.17f*side,.02f,-.44f),p+V(1.58f*side,.02f,-.35f),p+V(1.98f*side,.02f,-.01f),p+V(2.01f*side,.02f,2.14f));
        }
    }
}
