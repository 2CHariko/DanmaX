#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float cornerRadius;
    float luminosityOpacity;
    float tintOpacity;
    vec4 viewport;
    vec4 tint;
    vec4 baseColor;
    float chromaLimit;
};
layout(binding = 1) uniform sampler2D source;

void main()
{
    // Reveal the same blurred texels throughout the opening animation.
    vec2 p = qt_TexCoord0 * viewport.xy;
    vec2 uv = vec2(qt_TexCoord0.x, (p.y + viewport.z) / viewport.w);
    vec4 backdrop = texture(source, uv);
    vec3 rgb = backdrop.rgb + (1.0 - backdrop.a) * baseColor.rgb;

    // Change luminosity independently of tint. Scale chroma into gamut
    // instead of clipping individual channels and shifting the hue.
    const vec3 weights = vec3(0.30, 0.59, 0.11);
    float luma = dot(rgb, weights);
    vec3 chroma = rgb - luma;
    float target = mix(luma, dot(tint.rgb, weights), luminosityOpacity);
    float low = min(chroma.r, min(chroma.g, chroma.b));
    float high = max(chroma.r, max(chroma.g, chroma.b));
    float scale = min(target / max(-low, 0.0001), (1.0 - target) / max(high, 0.0001));
    // Compress vivid cover colors while keeping low-chroma backgrounds responsive.
    if (chromaLimit > 0.0)
        scale = min(scale, chromaLimit / (chromaLimit + high - low));
    vec3 color = mix(vec3(target) + chroma * min(1.0, scale), tint.rgb, tintOpacity);

    // A stable hash per physical pixel avoids a repeating tile or animated noise.
    vec3 seed = fract(floor(gl_FragCoord.xyx) * vec3(0.1031, 0.1030, 0.0973));
    seed += dot(seed, seed.yzx + 33.33);
    float grain = fract((seed.x + seed.y) * seed.z);
    color += (grain - 0.5) * (4.0 / 255.0);

    vec2 halfSize = viewport.xy * 0.5;
    float radius = min(cornerRadius, min(halfSize.x, halfSize.y));
    vec2 d = abs(p - halfSize) - halfSize + radius;
    float edge = length(max(d, vec2(0.0))) + min(max(d.x, d.y), 0.0) - radius;
    float coverage = clamp(0.5 - edge / max(fwidth(edge), 0.0001), 0.0, 1.0);
    fragColor = vec4(color, 1.0) * (coverage * qt_Opacity);
}
