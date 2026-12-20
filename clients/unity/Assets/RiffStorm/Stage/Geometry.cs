using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

namespace RiffStorm.Stage
{
    // Vertex colors are sRGB art swatches. The custom shader interprets their
    // alpha channel as a finish index. A static assembly produces one draw.
    internal sealed class Geometry
    {
        public const uint Ink = 0x141319u, Steel = 0xa2abaeu, Gold = 0xffb43au, Bone = 0xfff0cbu;
        public const byte Paint = 0, Chrome = 60, Emissive = 120, Brick = 180, Fabric = 230;

        readonly List<Vector3> vertices = new();
        readonly List<Vector3> normals = new();
        readonly List<Color32> colors = new();
        readonly List<Vector2> coords = new();
        readonly List<int> triangles = new();

        public static Vector3 V(float x, float y, float z) => new Vector3(x, y, z);

        static Color32 Color(uint rgb, byte finish) =>
            new Color32((byte)(rgb >> 16), (byte)(rgb >> 8), (byte)rgb, finish);

        public void Clear()
        {
            vertices.Clear();
            normals.Clear();
            colors.Clear();
            coords.Clear();
            triangles.Clear();
        }

        void Add(Vector3 v, Vector3 n, Color32 c, float u, float w)
        {
            vertices.Add(v);
            normals.Add(n);
            colors.Add(c);
            coords.Add(new Vector2(u,w));
        }

        public void Quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, uint rgb, byte finish = Paint)
        {
            int i = vertices.Count;
            var n = Vector3.Cross(b-a,c-a).normalized;
            Color32 color = Color(rgb, finish);
            Add(a,n,color,0,0); Add(b,n,color,0,1); Add(c,n,color,1,1); Add(d,n,color,1,0);
            triangles.Add(i); triangles.Add(i+1); triangles.Add(i+2);
            triangles.Add(i); triangles.Add(i+2); triangles.Add(i+3);
        }

        public void Box(Vector3 p, Vector3 size, uint rgb, byte finish = Paint, float slant = 0)
        {
            var x = V(size.x,0,0)*.5f;
            var y = V(slant,size.y,0)*.5f;
            var z = V(0,0,size.z)*.5f;
            Quad(p-x-y-z,p-x+y-z,p+x+y-z,p+x-y-z,rgb,finish);
            Quad(p+x-y+z,p+x+y+z,p-x+y+z,p-x-y+z,rgb,finish);
            Quad(p-x-y+z,p-x+y+z,p-x+y-z,p-x-y-z,rgb,finish);
            Quad(p+x-y-z,p+x+y-z,p+x+y+z,p+x-y+z,rgb,finish);
            Quad(p-x+y-z,p-x+y+z,p+x+y+z,p+x+y-z,rgb,finish);
            Quad(p-x-y+z,p-x-y-z,p+x-y-z,p+x-y+z,rgb,finish);
        }

        public void Box(float x,float y,float z,float w,float h,float d,uint rgb,byte finish = Paint) =>
            Box(V(x,y,z), V(w,h,d), rgb, finish);

        public void Tube(Vector3 a, Vector3 b, float radius, uint rgb, byte finish = Paint,
                         int sides = 10, float endRadius = -1)
        {
            var up = (b-a).normalized;
            if (up == Vector3.zero)
                return;
            if (endRadius < 0)
                endRadius = radius;
            var x = Vector3.Cross(up, Mathf.Abs(up.y) > .8f ? Vector3.forward : Vector3.up).normalized;
            var z = Vector3.Cross(x,up);
            var prev = x;
            for (int i=1; i<=sides; ++i)
            {
                float theta = i*(2*Mathf.PI/sides);
                var cur = x*Mathf.Cos(theta) + z*Mathf.Sin(theta);
                var p = a + prev*radius;
                var q = b + prev*endRadius;
                var r = b + cur*endRadius;
                var s = a + cur*radius;
                Quad(p,q,r,s,rgb,finish);
                Tri(a,p,s,rgb,finish);
                Tri(b,r,q,rgb,finish);
                prev = cur;
            }
        }

        public void Tri(Vector3 a, Vector3 b, Vector3 c, uint rgb, byte finish = Paint)
        {
            int i = vertices.Count;
            var n = Vector3.Cross(b-a,c-a).normalized;
            var color = Color(rgb, finish);
            Add(a,n,color,0,0); Add(b,n,color,0,1); Add(c,n,color,1,0);
            triangles.Add(i); triangles.Add(i+1); triangles.Add(i+2);
        }

        // Low-poly ellipsoid with separate radii for hair, shoulders and bulbs.
        public void Orb(Vector3 center, Vector3 size, uint rgb, byte finish = Paint, int sides = 12)
        {
            Vector3 Point(int i, float phi)
            {
                float a = i*(Mathf.PI*2/sides);
                float r = Mathf.Cos(phi);
                return center + V(r*Mathf.Cos(a)*size.x,Mathf.Sin(phi)*size.y,r*Mathf.Sin(a)*size.z);
            }
            const int bands = 8;
            for (int i=0; i<sides; ++i)
                for (int j=0; j<bands; ++j)
                {
                    float phi = Mathf.PI*(j/(float)bands - .5f);
                    float t = phi + Mathf.PI/bands;
                    if (j==0)
                        Tri(Point(i,phi),Point(i,t),Point(i+1,t),rgb,finish);
                    else if (j==bands-1)
                        Tri(Point(i,phi),Point(i+1,t),Point(i+1,phi),rgb,finish);
                    else
                        Quad(Point(i,phi),Point(i,t),Point(i+1,t),Point(i+1,phi),rgb,finish);
                }
        }

        public void Chain(float radius, uint rgb, params Vector3[] points)
        {
            for (int i=1; i<points.Length; i++)
                Tube(points[i-1],points[i],radius,rgb,Paint,7);
        }

        public void Apply(Mesh mesh)
        {
            mesh.Clear();
            if (vertices.Count >= 65535 && mesh.indexFormat != IndexFormat.UInt32)
                mesh.indexFormat = IndexFormat.UInt32;
            mesh.SetVertices(vertices);
            mesh.SetNormals(normals);
            mesh.SetColors(colors);
            mesh.SetUVs(0,coords);
            mesh.SetTriangles(triangles, 0);
        }

        public Transform Bake(Transform parent, Material material, string label, bool dynamic = false)
        {
            var obj = new GameObject(label);
            obj.transform.SetParent(parent,false);
            var mesh = new Mesh {name=label};
            if (dynamic)
                mesh.MarkDynamic();
            Apply(mesh);
            obj.AddComponent<MeshFilter>().sharedMesh = mesh;
            var renderer = obj.AddComponent<MeshRenderer>();
            renderer.sharedMaterial = material;
            renderer.shadowCastingMode = ShadowCastingMode.Off;
            renderer.receiveShadows = false;
            return obj.transform;
        }
    }
}
