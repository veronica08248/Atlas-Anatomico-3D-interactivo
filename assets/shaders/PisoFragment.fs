#version 330 core
in vec3 posMundo;
out vec4 FragColor;
uniform vec3  colorPiso;
uniform vec3  colorLinea;
uniform vec3  colorFondo;
uniform vec2  centro;      
uniform float radio;      
uniform float tamCuadro;   

void main()
{
    vec2 p = posMundo.xz;
    vec2 c = p / tamCuadro;
    vec2 g = abs(fract(c - 0.5) - 0.5) / fwidth(c);
    float linea = 1.0 - min(min(g.x, g.y), 1.0);
    vec3 color = mix(colorPiso, colorLinea, linea * 0.7);
    float d = length(p - centro) / radio;
    color *= mix(0.85, 1.0, smoothstep(0.0, 0.45, d));
    color = mix(color, colorFondo, smoothstep(0.55, 1.0, d));
    FragColor = vec4(color, 1.0);
}
