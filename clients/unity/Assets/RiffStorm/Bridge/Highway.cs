using System;
using UnityEngine;
using RiffStorm.Stage;
using static RiffStorm.Stage.Geometry;

namespace RiffStorm.Bridge
{
    internal sealed class Highway : IDisposable
    {
        const float Target = 792, Horizon = 386, Approach = 1780;
        static readonly uint[] Colors = {0x5ff490,0xf44b59,0xffdb49,0x44afff,0xff8724};
        static readonly string[] Keys = {"A","S","D","F","G"};
        readonly NativeSession session;
        readonly Geometry g = new();
        readonly Mesh mesh;
        readonly Material material;

        float ratio;

        public Highway(Transform stage, Material overlay, NativeSession native)
        {
            session = native;
            material = overlay;
            mesh = g.Bake(stage,overlay,"Pista fixa",true).GetComponent<MeshFilter>().sharedMesh;
        }

        Vector3 Point(float x,float y) => V(x / 800 * ratio,1-y/450,0);
        // Keep both endpoint widths fixed when moving the horizon to frame the drummer.
        static float Width(float y) => Mathf.LerpUnclamped(42f,129.032f,(y-Horizon)/(Target-Horizon));
        static float Lane(float lane,float y) => (lane-2)*Width(y);
        static float Project(int delta)
        {
            // Perspective using distance to the hit line in audio milliseconds.
            float t = Mathf.Clamp(delta/Approach,-.05f,1);
            return Target - (Target-Horizon) * (2.83f*t)/(1+1.83f*t);
        }

        void Bar(float x,float y,float width,float h,uint rgb,byte opacity=255)
        {
            g.Quad(Point(x,y+h),Point(x,y),Point(x+width,y),Point(x+width,y+h),rgb,opacity);
        }

        void Strip(float left,float right,float top,float bottom,uint rgb,byte opacity=255)
        {
            g.Quad(Point(Lane(left,bottom),bottom),Point(Lane(left,top),top),
                   Point(Lane(right,top),top),Point(Lane(right,bottom),bottom),rgb,opacity);
        }

        void Oval(float x,float y,float w,float h,uint color,byte opacity=255)
        {
            var c = Point(x,y);
            var prev = Point(x+w,y);
            for(int j=1;j<=20;j++)
            {
                float angle = j*(2*Mathf.PI/20);
                var next = Point(x+w*Mathf.Cos(angle),y+h*Mathf.Sin(angle));
                g.Tri(c,prev,next,color,opacity);
                prev=next;
            }
        }

        void DrawNote(int lane,float y,uint color)
        {
            float x = Lane(lane,y);
            float r = Width(y)*.404f;
            Oval(x,y+r*.10f,r*1.05f,r*.56f,0x07090d);
            Oval(x,y,r,r*.53f,0xced4ce);
            Oval(x,y-r*.034f,r*.94f,r*.507f,Ink);
            Oval(x,y-r*.084f,r*.864f,r*.46f,color);
            Oval(x,y-r*.162f,r*.61f,r*.299f,0xffffff,162);
            Oval(x,y-r*.181f,r*.46f,r*.209f,color);
        }

        public void Draw(int ms)
        {
            ratio = Mathf.Min(1, (1600f/900)*Screen.height/Screen.width);
            g.Clear();
            Strip(-.57f,4.57f,Horizon,932,0x100e16,235);
            for(int i=0;i<6;i++)
                Strip(i-.51f,i-.49f,Horizon,916,0xcac0ad,80);
            for(int dir=-1;dir<=1;dir+=2)
            {
                float x = 2+dir*2.59f;
                Strip(x-.09f,x+.09f,Horizon,916,0x08090a);
                Strip(x-.046f,x+.046f,Horizon,916,Steel);
                Strip(x-.028f,x+.028f,Horizon,916,0x514856);
                Strip(x-.012f,x+.012f,Horizon,916,Gold);
            }
            for(int beat=Mathf.FloorToInt(ms*144/60000f)+1;;beat++)
            {
                int delta=Mathf.RoundToInt(beat*60000f/144)-ms;
                if (delta>Approach)
                    break;
                float y=Project(delta);
                Strip(-.49f,4.49f,y,y+(beat%4==0?2.3f:1),Bone,beat%4==0?(byte)150:(byte)90);
            }
            for(int lane=0; lane<5; lane++)
            {
                float x=Lane(lane,Target);
                uint color=Colors[lane];
                bool pressed=(session.Mask & (1<<lane))!=0;
                Oval(x,Target,58,34,Ink);
                Oval(x,Target,55,31,color);
                Oval(x,Target,50,25,pressed ? Bone : Ink);
                Oval(x,Target,45,22,color,pressed ? (byte)185 : (byte)38);
            }
            int[] notes=session.Triples;
            for(int i=session.Result.Length-1;i>=0;i--)
            {
                int delta=notes[3*i]-ms, duration=notes[3*i+2], lane=notes[3*i+1];
                if (delta>Approach || delta+duration < -90)
                    continue;
                uint color=session.Result[i]==2 ? 0x645967 : Colors[lane];
                float y=Project(delta);
                if (duration>0 && delta+duration>0)
                {
                    float end=Project(delta+duration),now=Mathf.Min(y,Target);
                    Strip(lane-.095f,lane+.095f,end,now,color,211);
                    Strip(lane-.025f,lane+.025f,end,now,Bone);
                }
                if (session.Result[i]!=1 && delta>=-90)
                    DrawNote(lane,y,color);
            }
            for(int lane=0;lane<5;lane++)
            {
                float power=1-(ms-session.Flash[lane])/160f;
                if (power<=0)
                    continue;
                float x=Lane(lane,Target);
                Oval(x,Target-20*power,61,70*power,Colors[lane],(byte)(130*power));
                Oval(x,Target,48,29*power,Bone,(byte)(250*power));
            }
            Bar(-759,43,284,89,Ink,229);
            Bar(-759,43,6,89,Gold);
            Bar(475,43,284,89,Ink,229);
            Bar(753,43,6,89,Gold);
            Labels(ms);
            g.Apply(mesh);
            mesh.bounds=new Bounds(Vector3.zero,Vector3.one*64);
        }


        // The lettering is part of the same mesh as the highway, including
        // in the off-screen render. No font asset or window surface is needed.
        static readonly string[] Glyphs =
        {
            "0E11131519110E","040C040404040E","0E11010204081F","1E01010E01011E",
            "02060A121F0202","1F101E0101011E","0E10101E11110E","1F010204080808",
            "0E11110E11110E","0E11110F01010E","0E11111F111111","1E11111E11111E",
            "0F10101010100F","1E11111111111E","1F10101E101010","0F10101711110F",
            "0E04040404040E","1010101010101F","111B1515111111","0E11111111110E",
            "0F10100E01011E","1F040404040404","00040000000400","01010204081010"
        };
        const string Alphabet="0123456789ABCDFGILMOST:/";

        void Text(float x,float y,float size,string label,uint color)
        {
            float u=size/7;
            x-=(label.Length*6-1)*u*.5f;
            for (int i=0;i<label.Length;i++)
            {
                int index=Alphabet.IndexOf(label[i]);
                if (index<0)
                    continue;
                string rows=Glyphs[index];
                for(int row=0;row<7;row++)
                {
                    int bits = (rows[row*2]-'0')*16+"0123456789ABCDEF".IndexOf(rows[row*2+1]);
                    for(int col=0;col<5;col++)
                    {
                        if ((bits & (16>>col)) == 0)
                            continue;
                        int start=col;
                        while(col<4 && (bits & (8>>col))!=0)
                            col++;
                        Bar(x+(i*6+start)*u, y+(row-3.5f)*u, u*(col-start+1)+.15f, u+.15f,color);
                    }
                }
            }
        }

        void Labels(int ms)
        {
            for(int lane=0; lane<5; lane++)
                Text(Lane(lane,Target),853,21,Keys[lane],Bone);
            Text(-615,70,22,"ASFALTO",Bone);
            Text(-615,106,16,"DIFICIL / "+ms/60000+":"+(ms/1000%60).ToString("D2"),Gold);
            Text(615,70,24,session.Score.ToString("D6"),Bone);
            Text(615,106,16,"COMBO "+session.Combo,Gold);
        }

        public void Dispose() => UnityEngine.Object.Destroy(material);
    }
}
