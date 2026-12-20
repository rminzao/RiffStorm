Shader "RiffStorm/Pista"
{
    SubShader
    {
        Tags { "Queue"="Overlay" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            ZTest Always
            ZWrite Off
            Cull Off
            Blend SrcAlpha OneMinusSrcAlpha
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            struct Varying { float4 clip : SV_POSITION; float4 color : COLOR; };
            Varying Vert(float3 position : POSITION, float4 color : COLOR)
            {
                Varying o;
                o.clip = float4(position.x, position.y * _ProjectionParams.x, .2, 1);
                o.color = float4(pow(saturate(color.rgb),2.2),color.a);
                return o;
            }
            half4 Frag(Varying i) : SV_Target { return i.color; }
            ENDHLSL
        }
    }
}
