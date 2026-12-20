using UnityEngine;
using static RiffStorm.Stage.Geometry;

namespace RiffStorm.Stage
{
    internal static class Guitar
    {
        public static void Build(Geometry g,int side)
        {
            uint paint = side<0 ? 0xe62923u : 0x3391b7u;
            Vector3 P(float t,float w,float inset=0) =>
                V(side*(.15f-.937f*t+.35f*w),.095f+.35f*t+.937f*w,-.245f-inset);
            void Strip(float x,float y,float w,float h,float d,uint rgb,byte finish=Paint)
            {
                g.Quad(P(x,y,d),P(x,y+h,d),P(x+w,y+h,d),P(x+w,y,d),rgb,finish);
            }
            // Offset body, sculpted waist and cutaway horns.
            Vector2[] contour =
            {
                new(-.20f,-.17f),new(-.25f,-.10f),new(-.25f,.108f),new(-.19f,.177f),
                new(-.08f,.191f),new(.045f,.121f),new(.232f,.193f),new(.339f,.167f),
                new(.166f,.077f),new(.158f,.012f),new(.214f,-.088f),new(.322f,-.117f),
                new(.24f,-.153f),new(.13f,-.164f),new(.035f,-.111f),new(-.067f,-.192f)
            };
            for (int i=0;i<contour.Length;i++)
            {
                var a=contour[i];
                var b=contour[(i+1)%contour.Length];
                Vector3 a1=P(a.x,a.y,.053f),b1=P(b.x,b.y,.053f);
                g.Quad(P(a.x,a.y,-.02f),a1,b1,P(b.x,b.y,-.02f),Ink);
                if (side<0)
                    g.Tri(P(0,0,.053f),a1,b1,paint);
                else
                    g.Tri(P(0,0,.053f),b1,a1,paint);
                g.Tube(a1,b1,.006f,Bone,Chrome,5);
            }
            g.Tube(P(.10f,0,.016f),P(.94f,0,.016f),.048f,0x8c603bu,Paint,8,.036f);
            Strip(.155f,-.047f,.761f,.094f,.059f,0x2c1d22u);
            Strip(.909f,-.049f,.18f,.102f,.061f,paint);
            for(int i=0;i<17;i++)
            {
                float x=.188f+i*.029f+i*i*.00085f;
                Strip(x,-.044f,.004f,.088f,.062f,Steel,Chrome);
                if (i%3==0)
                    Strip(x+.013f,-.008f,.014f,.016f,.062f,Bone);
            }
            for (int i=0;i<3;i++)
            {
                Strip(-.104f+i*.104f,-.067f,.039f,.134f,.059f,i==0 ? Steel : Ink);
                Strip(.948f+i*.054f,-.079f,.024f,.156f,.028f,Steel,Chrome);
            }
            for(int i=-1;i<=1;i++)
                Strip(-.121f,i*.018f,.99f,.003f,.066f,Steel,Chrome);
            for(int i=0;i<2;i++)
                g.Tube(P(-.15f+i*.06f,-.103f,.055f),P(-.15f+i*.06f,-.103f,.076f),.018f,Gold,Chrome);
        }
    }
}
