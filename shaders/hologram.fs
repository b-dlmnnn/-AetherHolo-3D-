#version 330

in vec3 fragPosition;
in vec3 fragNormal;

uniform vec3 viewPos;
uniform float time;
uniform vec3 holoColor;
uniform float interactBoost;

out vec4 finalColor;

void main() {
    vec3 normal = normalize(fragNormal);
    vec3 viewDir = normalize(viewPos - fragPosition);
    
    // Fresnel kenar parlamasi (Hologram derinlik efekti)
    float fresnel = pow(1.0 - max(dot(viewDir, normal), 0.0), 2.5);
    
    // Yukari-asagi akan bilim kurgu tarama cizgileri (Scanlines)
    float scanline = sin(fragPosition.y * 45.0 - time * 6.0) * 0.5 + 0.5;
    scanline = smoothstep(0.2, 0.8, scanline);
    
    // Mikro titreme / enerji nabzi
    float pulse = 0.85 + 0.15 * sin(time * 4.0);
    
    vec3 baseGlow = holoColor * (0.25 + fresnel * 1.4 + interactBoost * 0.5);
    float alpha = clamp((0.18 + fresnel * 0.82) * (0.65 + 0.35 * scanline) * pulse, 0.15, 0.95);
    
    finalColor = vec4(baseGlow, alpha);
}
