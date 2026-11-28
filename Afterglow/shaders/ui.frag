#version 330 core

// uTextureMode: 0 = 단색, 1 = 글자 마스크, 2 = RGBA 이미지, 3 = 화면 블러

in vec2 vUV;

uniform vec4      uColor;
uniform sampler2D uTexture;
uniform int       uTextureMode;
uniform float     uFillRightPx;
uniform float     uBlurRadius;

out vec4 fragColor;

vec3 blurredScene()
{
    // 창의 색상 버퍼는 아래쪽 행부터 복사된다.
    vec2 uv = vec2(vUV.x, 1.0 - vUV.y);
    vec2 stepSize = uBlurRadius / vec2(textureSize(uTexture, 0));
    vec2 dx = vec2(stepSize.x, 0.0);
    vec2 dy = vec2(0.0, stepSize.y);
    vec3 color = texture(uTexture, uv).rgb * 4.0;
    color += (texture(uTexture, uv + dx * 0.45).rgb + texture(uTexture, uv - dx * 0.45).rgb
            + texture(uTexture, uv + dy * 0.45).rgb + texture(uTexture, uv - dy * 0.45).rgb) * 2.0;
    color += texture(uTexture, uv + (dx + dy) * 0.65).rgb
           + texture(uTexture, uv - (dx + dy) * 0.65).rgb
           + texture(uTexture, uv + (dx - dy) * 0.65).rgb
           + texture(uTexture, uv - (dx - dy) * 0.65).rgb;
    color += (texture(uTexture, uv + dx).rgb + texture(uTexture, uv - dx).rgb
            + texture(uTexture, uv + dy).rgb + texture(uTexture, uv - dy).rgb) * 0.5;
    return color / 18.0;
}

void main()
{
    if (uTextureMode == 3)
    {
        fragColor = vec4(blurredScene() * uColor.rgb, 1.0);
        return;
    }

    vec4 base = uColor;
    if (uTextureMode == 1)
        base.a *= texture(uTexture, vUV).r;
    else if (uTextureMode == 2)
        base *= texture(uTexture, vUV);
    if (uFillRightPx > 0.0)
        base.a *= clamp(uFillRightPx - (gl_FragCoord.x - 0.5), 0.0, 1.0);

    fragColor = base;
}
