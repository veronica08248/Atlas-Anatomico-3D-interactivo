#version 330 core
out vec4 FragColor;

in vec2 TexCoords;
in vec3 Normal;
in vec3 FragPos;

uniform sampler2D texture_diffuse1;
uniform vec4 materialColor;   // Kd + d del .mtl
uniform bool hasTexture;      // true si la malla trae map_Kd

uniform vec3 lightPos;
uniform vec3 viewPos;

void main()
{
    // color base: textura (si hay) o solo el color del material
    vec4 base = hasTexture ? texture(texture_diffuse1, TexCoords) * materialColor
                           : materialColor;

    // iluminacion simple (ambiental + difusa + un poco de especular)
    vec3 norm = normalize(Normal);
    if(!gl_FrontFacing) norm = -norm;   // caras traseras del cuerpo transparente

    vec3 lightDir = normalize(lightPos - FragPos);
    vec3 viewDir  = normalize(viewPos - FragPos);
    vec3 halfway  = normalize(lightDir + viewDir);

    float diff = max(dot(norm, lightDir), 0.0);
    float spec = pow(max(dot(norm, halfway), 0.0), 32.0);

    vec3 color = base.rgb * (0.35 + 0.65 * diff) + vec3(0.25) * spec;
    FragColor = vec4(color, base.a);
}
