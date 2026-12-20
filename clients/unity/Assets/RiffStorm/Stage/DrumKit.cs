using UnityEngine;
using static RiffStorm.Stage.Geometry;

namespace RiffStorm.Stage
{
    internal static class DrumKit
    {
        const uint Red = 0x952032u, Brass = 0xe2a54cu;
        public static void Build(Geometry g)
        {
            var center = V(0,1.022f,1.35f);
            var front = V(0,0,-1);
            g.Tube(center,center-front*.69f,.503f,Red,Paint,32);
            g.Tube(center,center+front*.046f,.531f,Steel,Chrome,32);
            g.Tube(center,center+front*.061f,.498f,Ink,Paint,32);
            g.Tube(center,center+front*.068f,.458f,Bone,Paint,32);
            Backline.Bolt(g,0,1.02f,1.268f,.49f,Ink);
            g.Tube(V(-.256f,.866f,1.28f),V(-.256f,.866f,1.27f),.067f,Ink);
            for(int i=0;i<12;i++)
            {
                float a=i*Mathf.PI/6;
                var screw=center+V(.49f*Mathf.Cos(a),.49f*Mathf.Sin(a),0);
                g.Tube(screw,screw+front*.085f,.021f,Steel,Chrome,6);
            }
            for(int side=-1;side<=1;side+=2)
            {
                Tom(g,side*.31f,1.51f,1.727f,.233f,.249f);
                Tom(g,side*.834f,1.17f,1.866f,.303f,.467f);
                float y=side==1 ? 2.08f:1.94f;
                var p=V(side*1.057f,y,1.934f);
                g.Tube(p+V(0,.092f,0),V(p.x,.517f,p.z),.018f,Steel,Chrome);
                g.Tube(p,p+V(0,.047f,0),.36f,Brass,Chrome,30,.065f);
                g.Tube(p,p-V(0,.014f,0),.36f,Brass,Paint,30);
                g.Tube(p+V(0,.034f,0),p+V(0,.081f,0),.069f,Brass,Chrome,12,.027f);
                for(int dir=-1;dir<=1;dir+=2)
                {
                    var foot=V(p.x+dir*.229f,.51f,p.z-.16f);
                    g.Tube(V(p.x,.788f,p.z),foot,.015f,Steel,Chrome);
                    g.Tube(V(side*.835f+dir*.23f,1.21f,1.74f),
                           V(side*.835f+dir*.263f,.51f,1.674f),.019f,Steel,Chrome);
                }
            }
        }

        static void Tom(Geometry g,float x,float y,float z,float r,float h)
        {
            var p=V(x,y-h*.5f,z);
            var q=p+V(0,h,0);
            g.Tube(p,q,r,Red,Paint,16);
            g.Tube(q,q+V(0,.026f,0),r+.018f,Steel,Chrome,16);
            g.Tube(p,p+V(0,.025f,0),r+.016f,Steel,Chrome,16);
            g.Tube(q,q+V(0,.029f,0),r-.01f,Bone,Paint,16);
            for(int i=-1;i<=1;i++)
            {
                var d=V(i*.71f*r,0,i==0?-r:-.71f*r);
                g.Tube(p+d,q+d,.015f,Steel,Chrome);
            }
        }
    }
}
