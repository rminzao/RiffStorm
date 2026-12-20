Shader "RiffStorm/Palco"
{
    SubShader
    {
        Tags { "RenderType"="Opaque" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Cull Off
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #pragma target 3.0
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            struct In
            {
                float3 p : POSITION;
                float3 n : NORMAL;
                float4 color : COLOR;
            };
            struct Varying
            {
                float4 clip : SV_POSITION;
                float3 p : TEXCOORD0;
                float3 n : TEXCOORD1;
                float4 color : COLOR;
            };

            float4 _Concert; // beat position, beat punch, overdrive, song intensity

            Varying Vert(In v)
            {
                Varying o;
                o.p = TransformObjectToWorld(v.p);
                o.clip = TransformWorldToHClip(o.p);
                o.n = TransformObjectToWorldNormal(v.n);
                o.color = v.color;
                return o;
            }

            float Hash(float2 p)
            {
                float3 p3 = frac(float3(p.xyx) * float3(.1031,.1030,.0973));
                p3 += dot(p3, p3.yzx + 33.33);
                return frac((p3.x+p3.y)*p3.z);
            }

            half4 Frag(Varying i) : SV_Target
            {
                float3 n = normalize(i.n);
                float3 view = normalize(GetCameraPositionWS()-i.p);
                float a = i.color.a;
                float3 surface = i.color.rgb;
                float3 left = lerp(float3(1,.39,.075),float3(.15,.7,1),_Concert.z);
                float3 right = float3(.08,.64,.98);
                float3 key = lerp(left,right,smoothstep(-1,1,i.p.x));
                float3 sun = normalize(float3(-.3,.7,-.7));
                float3 warm = normalize(float3(-3,4,1) - i.p);
                float3 cool = normalize(float3(3,4,1) - i.p);
                float3 back = normalize(float3(0,4,4) - i.p);
                float side = smoothstep(.2,5,abs(i.p.x));
                if (a > .35 && a < .59)
                    return half4(pow(surface,2.2),1);
                if (a > .6 && a < .8)
                {
                    float2 tile = i.p.xy * float2(2.12,4.72);
                    tile.x += floor(tile.y)*.5;
                    float h = Hash(floor(tile));
                    float2 uv = abs(frac(tile)-.5);
                    float mortar = smoothstep(.44,.5,max(uv.x,uv.y));
                    surface *= (lerp(.64,1.21,h) - mortar*.35 + Hash(floor(i.p.xy*180))*.17);
                }
                if (a > .82)
                    surface *= .72 + .23*Hash(floor(i.p.xy*190)) + .06*sin(i.p.x*310);

                float3 light = float3(.38,.36,.38) + .51*saturate(dot(n,sun));
                float pulse = (.65+.32*_Concert.y+.15*_Concert.w);
                light += pulse * (.66*left*saturate(dot(n,warm)) + .67*right*saturate(dot(n,cool)));
                float3 col = surface * light;
                float rim = pow(saturate(1-dot(view,n)),3);
                col += key * rim * (.14+.57*saturate(dot(n,back)))*pulse;
                float rough = (a>.15 && a<.34) ? .86 : .09;
                col += rough * (left*pow(saturate(dot(n,normalize(warm+view))),22)
                               + right*pow(saturate(dot(n,normalize(cool+view))),22));
                if (a>.15 && a<.34)
                    col = col*(.63+.35*cos(12*n.y+2*i.p.y)) + .39*pow(saturate(n.y),8);
                if (i.p.y < .016)
                {
                    float reflection = exp(-abs(abs(i.p.x)-3)*2) * (.62+.36*Hash(floor(i.p.xz*float2(2,41))));
                    col += key * (.21*reflection + .021)*pulse;
                }
                float dist = length(GetCameraPositionWS()-i.p);
                float mist = smoothstep(8,20,dist);
                col *= 1-.36*side*smoothstep(2,5,i.p.z);
                col = lerp(col,col*.59+.13*key,mist);
                float grain = Hash(floor(i.clip.xy));
                return half4(pow(saturate(col + (grain-.5)*.027),2.2),1);
            }
            ENDHLSL
        }
    }
}
