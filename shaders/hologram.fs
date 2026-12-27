#version 330
in vec3 fragPosition;
in vec3 fragNormal;

uniform vec3 viewPos;
uniform vec3 holoColor;
uniform float time;
uniform float interactBoost;
uniform float clipY;
uniform int layerType;

out vec4 finalColor;

void main() {
    if (fragPosition.y > clipY) discard;

    vec3 geomN = normalize(cross(dFdx(fragPosition), dFdy(fragPosition)));
    vec3 N = (length(fragNormal) > 0.1) ? normalize(fragNormal) : geomN;
    if (!gl_FrontFacing) N = -N;

    vec3 V = normalize(viewPos - fragPosition);
    vec3 L1 = normalize(vec3(0.45, 0.80, 1.0));
    vec3 L2 = normalize(vec3(-0.65, -0.30, 0.45));

    float wrapDiff = max(0.0, (dot(N, L1) + 0.45) / 1.45);
    float fillDiff = max(dot(N, L2), 0.0) * 0.28;
    vec3 H = normalize(L1 + V);
    float wetSpec = pow(max(dot(N, H), 0.0), 72.0) * 0.45;
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.2);

    if (holoColor.r > 0.65 && holoColor.b < 0.55) {
        if (layerType == 1) {
            vec3 muscleBase = vec3(0.74, 0.18, 0.18);
            vec3 aortaTone  = vec3(0.84, 0.30, 0.26);
            float upperZone = smoothstep(0.14, 0.40, fragPosition.y);
            vec3 tissue = mix(muscleBase, aortaTone, upperZone * 0.75);

            float cavity = clamp(dot(N, V) * 0.55 + 0.45, 0.0, 1.0);
            tissue = gl_FrontFacing ? mix(vec3(0.32, 0.04, 0.06), tissue, pow(cavity, 0.90))
                                    : mix(vec3(0.24, 0.04, 0.06), vec3(0.62, 0.14, 0.15), cavity);

            vec3 color = tissue * (0.18 + wrapDiff * 0.78 + fillDiff) + vec3(1.0, 0.94, 0.90) * wetSpec + vec3(0.90, 0.40, 0.38) * fresnel * 0.20;
            float cutEdge = smoothstep(0.015, 0.0, abs(fragPosition.y - clipY));
            finalColor = vec4(color + vec3(1.0, 0.88, 0.35) * cutEdge * 1.4, 1.0);
        } else {
            vec3 gyriTone  = vec3(0.84, 0.56, 0.55);
            vec3 sulciTone = vec3(0.18, 0.04, 0.06);
            float fold = clamp(dot(N, normalize(vec3(0.0, 0.25, 1.0))) * 0.5 + 0.5, 0.0, 1.0);
            vec3 tissue = mix(sulciTone, gyriTone, pow(fold, 1.45));

            vec3 color = tissue * (0.18 + wrapDiff * 0.78 + fillDiff) + vec3(1.0, 0.95, 0.92) * wetSpec * 0.65 + vec3(0.88, 0.60, 0.58) * fresnel * 0.18;
            float cutEdge = smoothstep(0.015, 0.0, abs(fragPosition.y - clipY));
            finalColor = vec4(color + vec3(1.0, 0.88, 0.35) * cutEdge * 1.4, 1.0);
        }
    } else {
        float scanline = 0.5 + 0.5 * sin(fragPosition.y * 130.0 - time * 6.0);
        float pulse = 0.85 + 0.15 * sin(time * 4.0);
        vec3 baseGlow = holoColor * (0.25 + fresnel * 1.4 + interactBoost * 0.5);
        float alpha = clamp((0.18 + fresnel * 0.82) * (0.65 + 0.35 * scanline) * pulse, 0.15, 0.95);
        finalColor = vec4(baseGlow, alpha);
    }
}
