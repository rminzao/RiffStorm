Shader "RiffStorm/Fachos"
{
    SubShader
    {
        Tags { "Queue"="Transparent" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Blend One One
            ZWrite Off
            Cull Off
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            float4 _Concert;
            struct Varying { float4 clip : SV_POSITION; float2 uv : TEXCOORD0; float4 color : COLOR; };
            Varying Vert(float3 position : POSITION, float2 uv : TEXCOORD0, float4 color : COLOR)
            {
                Varying o;
                o.clip=TransformObjectToHClip(position);
                o.color=color;
                o.uv=uv;
                return o;
            }
            half4 Frag(Varying i) : SV_Target
            {
                float2 p = i.uv*2-1;
                float beam = pow(saturate(1-p.x*p.x),2)*pow(i.uv.y,1.6);
                float halo = exp(-dot(p,p)*6.0);
                float rays = exp(-abs(p.x)*18-abs(p.y)*5)+exp(-abs(p.x)*5-abs(p.y)*24);
                float v = i.color.a>.5 ? .56*halo+.45*rays : .29*beam;
                float3 c = lerp(i.color.rgb,float3(.18,.77,1),_Concert.z*.78);
                return half4(c*c*v*(.55+.3*_Concert.y+.36*_Concert.w),1);
            }
            ENDHLSL
        }
    }
}
