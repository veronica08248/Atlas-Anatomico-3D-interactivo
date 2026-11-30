#version 330 core
// Se usa para dos cosas:
//  1) Seleccion: cada organo se pinta con un color unico (su ID)
//  2) Resaltar el organo seleccionado (amarillo semitransparente)
out vec4 FragColor;

uniform vec4 colorPlano;

void main()
{
    FragColor = colorPlano;
}
