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
    vec3 L_key  = normalize(vec3(0.45, 0.80, 1.0));
    vec3 L_fill = normalize(vec3(-0.65, -0.30, 0.45));

    float wrapDiff = max(0.0, (dot(N, L_key) + 0.38) / 1.38);
    float fillDiff = max(dot(N, L_fill), 0.0) * 0.24;
    float cavity   = clamp(dot(N, V) * 0.65 + 0.35, 0.20, 1.0);
    vec3 H = normalize(L_key + V);
    float wetSpec  = pow(max(dot(N, H), 0.0), 80.0) * 0.42;
    float fresnel  = pow(1.0 - max(dot(N, V), 0.0), 2.8);

    if (holoColor.r > 0.65 && holoColor.b < 0.55) {
        if (layerType == 1) {
            // CLEANED SURGICAL CARDIAC TISSUE
            vec3 deepMyocardium = vec3(0.50, 0.11, 0.13);
            vec3 vesselCoral    = vec3(0.80, 0.28, 0.24);
            float upperBranches = smoothstep(0.08, 0.42, fragPosition.y) * 0.55 + smoothstep(0.18, 0.45, length(fragPosition.xy)) * 0.45;
            vec3 tissue = mix(deepMyocardium, vesselCoral, clamp(upperBranches, 0.0, 1.0));

            vec3 color = tissue * cavity * (0.20 + wrapDiff * 0.82 + fillDiff)
                       + vec3(1.0, 0.92, 0.88) * wetSpec
                       + vec3(0.88, 0.40, 0.36) * fresnel * 0.18;

            float cutEdge = smoothstep(0.015, 0.0, abs(fragPosition.y - clipY));
            finalColor = vec4(color + vec3(1.0, 0.88, 0.35) * cutEdge * 1.4, 1.0);
        } else if (layerType == 5) {
            // INTERNATIONAL DTI STANDARD: Directionally Encoded Color (DEC)
            // Left-Right (X) = Red | Anterior-Posterior (Z) = Green | Superior-Inferior (Y) = Blue
            vec3 fiberTangent = normalize(abs(dFdx(fragPosition)) + abs(dFdy(fragPosition)) + vec3(0.0001));
            vec3 decColor = abs(fiberTangent);
            decColor = mix(decColor, vec3(0.95, 0.88, 0.72), 0.22);

            vec3 color = decColor * (0.38 + wrapDiff * 0.75 + fillDiff) + vec3(1.0, 0.96, 0.90) * wetSpec * 0.30;
            float cutEdge = smoothstep(0.015, 0.0, abs(fragPosition.y - clipY));
            finalColor = vec4(color + vec3(1.0, 0.88, 0.35) * cutEdge * 1.4, 1.0);
        } else {
            // CRISP RIM-LIT GLASS CORTEX SHELL
            vec3 glassCortex = vec3(0.84, 0.72, 0.76);
            vec3 color = glassCortex * (0.28 + wrapDiff * 0.62)
                       + vec3(0.55, 0.88, 1.0) * fresnel * 1.15
                       + vec3(1.0, 0.96, 0.94) * wetSpec * 0.60;

            float cutEdge = smoothstep(0.015, 0.0, abs(fragPosition.y - clipY));
            float alpha = clamp(0.09 + fresnel * 0.44, 0.08, 0.54);
            finalColor = vec4(color + vec3(1.0, 0.88, 0.35) * cutEdge * 1.4, alpha);
        }
    } else {
        float scanline = 0.5 + 0.5 * sin(fragPosition.y * 130.0 - time * 6.0);
        float pulse = 0.85 + 0.15 * sin(time * 4.0);
        vec3 baseGlow = holoColor * (0.25 + fresnel * 1.4 + interactBoost * 0.5);
        float alpha = clamp((0.18 + fresnel * 0.82) * (0.65 + 0.35 * scanline) * pulse, 0.15, 0.95);
        finalColor = vec4(baseGlow, alpha);
    }
}
