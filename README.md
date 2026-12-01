# Atlas Anatómico 3D Interactivo

Visor de escritorio en C++ y OpenGL 3.3 de un atlas anatómico con estilo de caricatura para niñas y niños de primaria. Muestra dos personajes con cuerpo translúcido (niño y niña) y 99 órganos seleccionables de ocho sistemas corporales. Cada órgano tiene una ficha educativa con su nombre, sistema y función.

Proyecto final de la asignatura Computación Gráfica, ESCOM-IPN.

## Tecnologías utilizadas

- C++17, OpenGL 3.3 (perfil núcleo) y GLSL 330
- GLFW (ventana y entrada), GLAD (carga de funciones de OpenGL), GLM (matemáticas)
- Assimp, stb_image, Dear ImGui (interfaz)
- Blender y Python para el modelado procedural; glTF 2.0 (.glb) con las fichas en `extras`

## Integrante

- Benitez De la Rosa Verónica: Ingeniería en Sistemas Computacionales

## Estructura

```
assets/models/CGVerooo.glb   modelo con fichas embebidas
assets/shaders/              ModelShader, PickShader y PisoShader (.vs / .fs)
src/CargaModel.cpp           ciclo de render, selección por color, piso, interfaz
src/core/                    Camera.h, Mesh.h, Model.h, Organos.h, Shaders.h
```

## Instalación

1. Clona el repositorio:
   `git clone https://github.com/veronica08248/Atlas-Anatomico-3D-interactivo.git`
2. Descarga las dependencias (no están en el repositorio): GLFW 3.3+, GLAD para OpenGL 3.3 Core, GLM, Assimp 5.x, `stb_image.h` y Dear ImGui (con `imgui_impl_glfw` e `imgui_impl_opengl3`). Ponlas en `external/` y copia ImGui en `src/imgui/`.
3. En Visual Studio Code, crea un proyecto de consola y agrega `src/CargaModel.cpp`, `glad.c` y los `.cpp` de ImGui y de sus dos backends.
4. En los directorios de inclusión, agrega `src/` y las carpetas `include` de las dependencias. En el enlazador, agrega `glfw3.lib`, `assimp-vc143-mt.lib` y `opengl32.lib`.
5. Compila y copia `assimp-vc143-mt.dll` junto al ejecutable.

## Ejecución

Ejecuta el programa con la raíz del repositorio como directorio de trabajo, para que encuentre la carpeta `assets/`.

| Tecla | Acción |
|---|---|
| W / A / S / D | Moverse |
| Ratón | Mirar alrededor |
| Rueda | Zoom |
| Clic izquierdo / E | Seleccionar el órgano bajo la mira |
| F | Acercarse al órgano seleccionado |
| X | Cerrar la ficha |
| TAB | Alternar cámara libre / cursor libre |
| ESC | Salir |

## Créditos

Las clases `Shader`, `Mesh`, `Model` y `Camera` parten del código de ejemplo de [LearnOpenGL](https://learnopengl.com) de Joey de Vries, con modificaciones propias.
