#version 330 core
// Piso con cuadricula que se desvanece hacia el color de fondo
in vec3 posMundo;
out vec4 FragColor;

uniform vec3  colorPiso;
uniform vec3  colorLinea;
uniform vec3  colorFondo;
uniform vec2  centro;      // centro del piso (x, z)
uniform float radio;       // hasta donde llega el piso
uniform float tamCuadro;   // tamano de cada cuadro de la cuadricula

void main()
{
    vec2 p = posMundo.xz;

    // lineas de la cuadricula (con antialiasing usando fwidth)
    vec2 c = p / tamCuadro;
    vec2 g = abs(fract(c - 0.5) - 0.5) / fwidth(c);
    float linea = 1.0 - min(min(g.x, g.y), 1.0);
    vec3 color = mix(colorPiso, colorLinea, linea * 0.7);

    // sombra suave en el centro (debajo de los modelos)
    float d = length(p - centro) / radio;
    color *= mix(0.85, 1.0, smoothstep(0.0, 0.45, d));

    // se desvanece hacia el fondo en la orilla, asi no se ve el borde
    color = mix(color, colorFondo, smoothstep(0.55, 1.0, d));

    FragColor = vec4(color, 1.0);
}
