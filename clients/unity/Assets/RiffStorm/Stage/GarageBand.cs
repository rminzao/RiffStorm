using UnityEngine;
using static RiffStorm.Stage.Geometry;

namespace RiffStorm.Stage
{
    internal sealed class GarageBand
    {
        readonly Transform[] players = new Transform[2], strums = new Transform[2], heads = new Transform[2], sticks = new Transform[2];
        readonly Transform drummer;

        public GarageBand(Geometry set, Transform parent, Material material)
        {
            DrumKit.Build(set);
            for (int i=0;i<2;i++)
            {
                int side = i*2-1;
                float x = 2.36f*side;
                for (int dir=-1;dir<=1;dir+=2)
                {
                    var hip = V(x+.08f*dir,.94f,0);
                    var knee = V(x+.24f*dir,.55f,-.14f);
                    var ankle = V(x+.33f*dir,.13f,.15f*dir);
                    uint denim = i==0 ? 0x2d2633u : 0x29324fu;
                    set.Tube(hip,knee,.113f,denim,Fabric,10,.079f);
                    set.Tube(knee,ankle,.084f,denim,Fabric,10,.058f);
                    set.Tube(ankle,Vector3.Lerp(ankle,knee,.58f),.082f,Ink,Paint,10,.093f);
                    set.Box(ankle+V(.03f*dir,-.05f,-.055f),V(.19f,.15f,.33f),Ink);
                    set.Box(ankle+V(.03f*dir,-.108f,-.055f),V(.2f,.04f,.34f),0x51413bu);
                    for (int n=0;n<3;n++)
                        set.Box(Vector3.Lerp(ankle,knee,.27f+n*.11f)+V(0,0,-.081f),
                            V(.095f,.014f,.023f),Steel,Chrome);
                }
                set.Orb(V(x,.008f,0),V(.72f,.009f,.37f),Ink);
                var body = new Geometry();
                var arm = new Geometry();
                Player(body, arm, side);
                var player = body.Bake(parent,material,side<0 ? "Guitarra" : "Baixo");
                player.localPosition = V(x,.94f,0);
                var picking = arm.Bake(player,material,"Palhetada");
                picking.localPosition = V(.315f*side,.24f,-.16f);
                var portrait = new Geometry();
                Head(portrait,side,side<0?0xe4a277u:0xbf7953u);
                heads[i]=portrait.Bake(player,material,"Vocal");
                heads[i].localPosition=V(0,.812f,0);
                players[i]=player;
                strums[i]=picking;
            }
            var drums = new Geometry();
            drums.Tube(V(0,-.53f,0),V(0,-.11f,0),.166f,0x4b1720u,Fabric,10,.232f);
            Head(drums,0,0xaa6744u);
            for (int dir=-1;dir<=1;dir+=2)
                drums.Tube(V(.18f*dir,-.135f,0),V(dir*.26f,-.32f,0),.068f,0xaa6744u);
            drummer=drums.Bake(parent,material,"Bateria");
            drummer.localPosition=V(0,2.12f,2.375f);
            for (int i=0;i<2;i++)
            {
                var hand = new Geometry();
                int dir = 2*i-1;
                var grip = V(.135f*dir,.076f,-.252f);
                hand.Tube(Vector3.zero,grip,.058f,0xaa6744u);
                hand.Orb(grip,V(.067f,.078f,.065f),Ink);
                hand.Tube(grip,grip+V(.03f,.2f,-.41f),.016f,Bone,Paint,7,.009f);
                sticks[i] = hand.Bake(drummer,material,"Baqueta");
                sticks[i].localPosition = V(dir*.26f,-.32f,0);
            }
        }

        static void Head(Geometry g,int side,uint skin)
        {
            const uint Hair = 0x231623u;
            g.Tube(V(0,-.22f,0),V(0,-.04f,0),.075f,skin);
            g.Orb(V(0,0,-.036f),V(.137f,.178f,.143f),skin);
            g.Orb(V(0,.077f,-.005f),V(.154f,.13f,.154f), Hair, Fabric);
            g.Box(0,.012f,-.173f,.266f,.026f,.02f,Ink);
            for (int dir=-1;dir<=1;dir+=2)
            {
                g.Orb(V(.059f*dir,.002f,-.169f),V(.062f,.043f,.022f),Ink);
                g.Box(dir*.069f,.019f,-.187f,.049f,.008f,.006f,Steel,Chrome);
                g.Tube(V(.128f*dir,-.041f,-.047f),V(.127f*dir,-.099f,-.066f),.016f,Gold,Chrome);
            }
            g.Orb(V(0,-.045f,-.169f),V(.021f,.027f,.023f),skin);
            g.Box(0,-.089f,-.163f,.085f,.021f,.016f,0x491819u);
            g.Box(0,-.084f,-.174f,.061f,.009f,.013f,Bone);
            if (side==1)
            {
                for (int i=-4;i<=4;i++)
                    g.Tube(V(0,.129f,i*.033f),V(.015f,.342f-i*i*.006f,i*.066f),
                        .06f,i%2==0?0x3bbee1u:0x245993u,Paint,6,.009f);
            }
            else if (side==0)
            {
                g.Tube(V(0,.033f,-.03f),V(0,.109f,-.03f),.166f,0xdc3427u,Fabric,14);
                g.Orb(V(0,-.12f,-.103f),V(.104f,.093f,.067f), Hair,Fabric);
            }
            else
            {
                g.Orb(V(0,.048f,.052f),V(.187f,.189f,.159f),Hair,Fabric);
                for (int i=-5;i<=5;i++)
                {
                    var start=V(.032f*i,.132f,Mathf.Abs(i)==5?-.066f:.092f);
                    var end=V(.065f*i,-.41f+Mathf.Sin(i*6.2f)*.1f,Mathf.Abs(i)==5?-.146f:.20f);
                    g.Tube(start,end,.093f,i%3==0?0x8d1c2au:Hair,Fabric,6,.006f);
                }
                g.Tube(V(-.153f,.057f,-.087f),V(.128f,.167f,-.085f),.07f,0x64162cu,Fabric,7,.053f);
            }
        }

        static void Player(Geometry g,Geometry picking,int side)
        {
            uint skin = side<0?0xe4a277u:0xbf7953u;
            g.Tube(V(0,-.043f,0),V(0,.18f,0),.18f,Ink);
            g.Tube(V(0,.17f,0),V(0,.578f,0),.152f,side<0?0x481322u:0x1f2331u,Fabric,12,.222f);
            g.Tube(V(0,.127f,0),V(0,.181f,0),.179f,Ink);
            for (int i=-2;i<=2;i++)
                g.Box(.053f*i,.16f,-.177f,.025f,.027f,.012f,Steel,Chrome);
            g.Tube(V(0,.48f,0),V(0,.66f,0),.073f,skin);
            Backline.Bolt(g,0,.414f,-.224f,.155f,side<0?Bone:Gold);
            g.Tube(V(-.19f*side,.586f,-.10f),V(.168f*side,.035f,-.26f),.031f,Ink);
            for (int dir=-1;dir<=1;dir+=2)
            {
                g.Orb(V(.19f*dir,.535f,0),V(.114f,.096f,.137f),Ink);
                g.Tube(V(.21f*dir,.53f,0),V(.315f*dir,.24f,-.16f),.079f,skin,Paint,9,.056f);
                g.Tube(V(.21f*dir,.53f,0),V(.255f*dir,.414f,-.06f),.101f,Ink);
                for(int i=-1;i<=1;i++)
                    g.Tube(V(.206f*dir,.624f,i*.056f), V(.225f*dir,.682f,i*.07f), .019f, Steel, Chrome, 6,.002f);
            }
            var fret = V(-.482f*side,.308f,-.285f);
            g.Tube(V(-.315f*side,.24f,-.16f),fret,.057f,skin);
            g.Orb(fret,V(.071f,.075f,.052f),Ink);
            Guitar.Build(g,side);
            Vector3 hand = V(-.175f*side,-.123f,-.173f);
            picking.Tube(Vector3.zero,hand,.057f,skin);
            picking.Tube(hand*.6f,hand*.89f,.063f,Ink);
            picking.Orb(hand,V(.069f,.057f,.056f),Ink);
            for (int n=0;n<3;n++)
            {
                picking.Box(hand+V(-.033f*side,n*.018f-.022f,-.049f),V(.07f,.015f,.023f),skin);
                g.Box(fret+V((n-1)*.027f,0,-.048f),V(.019f,.075f,.022f),skin);
            }
        }

        public void Pose(StageFrame frame)
        {
            float beat=frame.Beat;
            for(int i=0;i<2;i++)
            {
                float groove = Mathf.Sin((beat+i*.33f)*Mathf.PI);
                players[i].localRotation=Quaternion.Euler(-4+groove*3,(2*i-1)*10,groove*3.5f);
                heads[i].localRotation=Quaternion.Euler(-9*groove,3*groove,3*groove);
                strums[i].localRotation=Quaternion.Euler(0,0,Mathf.Sin(beat*2*Mathf.PI+i)*21);
                sticks[i].localRotation=Quaternion.Euler(39*Mathf.Sin(beat*Mathf.PI+i*Mathf.PI)-16,0,0);
            }
            drummer.localRotation=Quaternion.Euler(-6+5*Mathf.Cos(beat*Mathf.PI*2),0,0);
        }
    }
}
