#version 330 core

// uTextureMode: 0 = 단색, 1 = 글자 마스크, 2 = RGBA 이미지

in vec2 vUV;

uniform vec4      uColor;
uniform sampler2D uTexture;
uniform int       uTextureMode;
uniform float     uFillRightPx;

out vec4 fragColor;

void main()
{
    vec4 base = uColor;
    if (uTextureMode == 1)
        base.a *= texture(uTexture, vUV).r;
    else if (uTextureMode == 2)
        base *= texture(uTexture, vUV);
    if (uFillRightPx > 0.0)
        base.a *= clamp(uFillRightPx - (gl_FragCoord.x - 0.5), 0.0, 1.0);

    fragColor = base;
}
