#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "core/Model.h"
#include "core/Shaders.h"
#include "core/Camera.h"
#include "core/Organos.h"            // NUEVO: lee assets/models/organos_info.txt

// NUEVO: Dear ImGui para dibujar la mira y las tarjetas
#include "imgui/imgui.h"
#include "imgui/imgui_impl_glfw.h"
#include "imgui/imgui_impl_opengl3.h"

#include <iostream>
#include <cstdio>
#include <cmath>
#include <cfloat>
#include <algorithm>

__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;

//screen settings
const unsigned int scrWidth = 800;
const unsigned int scrHeight = 600;

void framebuffer_size_callback(GLFWwindow* window, int with, int height);
void processInput(GLFWwindow* window);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);   // NUEVO
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);     // NUEVO

//Camera
Camera camera(glm::vec3(0.0f, 0.0f, 3.0f));

//Mouse movement settings
bool firstMouse = true;
float lastX = scrWidth / 2.0f;
float lastY = scrHeight / 2.0f;

//delta time
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// =====================================================================
// NUEVO: tarjetas informativas
// =====================================================================
struct InfoMalla {
    const OrganInfo* info = nullptr;   // nullptr = sin información
    glm::vec3 centro{0.0f};
    float radio = 0.1f;
};
std::vector<InfoMalla> mallas;         // mismo índice que ourModel.meshes
std::vector<OrganInfo> infoGlb;        // info leída del .glb

// NUEVO: fondo y piso
const glm::vec3 COLOR_FONDO(0.77f, 0.77f, 0.96f);   // #C4C5F5
const glm::vec3 COLOR_PISO (0.66f, 0.67f, 0.90f);
const glm::vec3 COLOR_LINEA(0.52f, 0.53f, 0.80f);
unsigned int pisoVAO = 0, pisoVBO = 0;
glm::vec3 escenaMin(FLT_MAX), escenaMax(-FLT_MAX);  // caja que envuelve todo el modelo

// Un cuadrado plano en XZ de -1 a 1; se escala y se coloca con la matriz model
void crearPiso() {
    float v[] = {
        -1.0f, 0.0f, -1.0f,   1.0f, 0.0f, -1.0f,   1.0f, 0.0f,  1.0f,
        -1.0f, 0.0f, -1.0f,   1.0f, 0.0f,  1.0f,  -1.0f, 0.0f,  1.0f
    };
    glGenVertexArrays(1, &pisoVAO);
    glGenBuffers(1, &pisoVBO);
    glBindVertexArray(pisoVAO);
    glBindBuffer(GL_ARRAY_BUFFER, pisoVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glBindVertexArray(0);
}

void dibujarPiso(Shader& pisoShader, const glm::mat4& projection, const glm::mat4& view) {
    glm::vec3 centro = (escenaMin + escenaMax) * 0.5f;
    glm::vec3 tam    = escenaMax - escenaMin;
    float radio  = std::max(tam.x, tam.z) * 1.2f + tam.y * 0.5f;   // qué tan lejos llega el piso
    float altura = tam.y;

    glm::mat4 m(1.0f);
    m = glm::translate(m, glm::vec3(centro.x, escenaMin.y - altura * 0.002f, centro.z)); // justo bajo los pies
    m = glm::scale(m, glm::vec3(radio, 1.0f, radio));

    pisoShader.use();
    pisoShader.setMat4("projection", projection);
    pisoShader.setMat4("view", view);
    pisoShader.setMat4("model", m);
    pisoShader.setVec3("colorPiso",  COLOR_PISO);
    pisoShader.setVec3("colorLinea", COLOR_LINEA);
    pisoShader.setVec3("colorFondo", COLOR_FONDO);
    pisoShader.setVec2("centro", centro.x, centro.z);
    pisoShader.setFloat("radio", radio);
    pisoShader.setFloat("tamCuadro", altura * 0.12f);              // tamaño de cada cuadro

    glBindVertexArray(pisoVAO);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}
Organos organos;                       // respaldo: organos_info.txt

bool modoCursor     = false;  // false: cámara libre + mira | true (TAB): cursor libre
bool pedirSeleccion = false;  // se hizo clic / E: abrir tarjeta de lo que está en la mira
bool pedirEnfoque   = false;  // F: acercar la cámara al órgano seleccionado
int  seleccionado   = -1;     // malla con tarjeta abierta
int  bajoMira       = -1;     // malla que está en la mira (o bajo el cursor)
float ultimoHover   = 0.0f;

bool esSeleccionable(int i) {
    return mallas[i].info != nullptr && mallas[i].info->seleccionable;
}

// Píxel que se revisa: el centro de la pantalla (mira) o donde está el cursor.
void pixelObjetivo(GLFWwindow* window, int& px, int& py) {
    int fbW, fbH, winW, winH;
    glfwGetFramebufferSize(window, &fbW, &fbH);
    glfwGetWindowSize(window, &winW, &winH);
    if (!modoCursor || winW == 0 || winH == 0) { px = fbW / 2; py = fbH / 2; return; }
    double mx, my;
    glfwGetCursorPos(window, &mx, &my);
    px = (int)(mx * fbW / winW);
    py = fbH - 1 - (int)(my * fbH / winH);    // en OpenGL la Y empieza abajo
}

// Selección por color: se dibuja cada órgano con un color único (su número)
// en el back buffer, se lee el píxel y luego se borra, así que nunca se ve.
int organoEnPixel(Shader& pickShader, Model& m, const glm::mat4& projection,
                  const glm::mat4& view, const glm::mat4& model, int px, int py)
{
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    pickShader.use();
    pickShader.setMat4("projection", projection);
    pickShader.setMat4("view", view);
    pickShader.setMat4("model", model);

    for (size_t i = 0; i < m.meshes.size(); i++) {
        if (!esSeleccionable((int)i)) continue;      // la silueta y el cabello no estorban
        unsigned int id = (unsigned int)i + 1;       // 0 = fondo
        pickShader.setVec4("colorPlano", (id & 0xFF) / 255.0f, ((id >> 8) & 0xFF) / 255.0f,
                           ((id >> 16) & 0xFF) / 255.0f, 1.0f);
        m.meshes[i].Draw(pickShader);
    }

    unsigned char pixel[4] = {0, 0, 0, 0};
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(px, py, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    glEnable(GL_BLEND);

    int id = pixel[0] | (pixel[1] << 8) | (pixel[2] << 16);
    return id - 1;
}

// Capa de color encima de una malla (para resaltar)
void resaltar(Shader& pickShader, Model& m, int i, const glm::mat4& projection,
              const glm::mat4& view, const glm::mat4& model, glm::vec4 color)
{
    pickShader.use();
    pickShader.setMat4("projection", projection);
    pickShader.setMat4("view", view);
    pickShader.setMat4("model", model);
    pickShader.setVec4("colorPlano", color);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -1.0f);
    glDepthFunc(GL_LEQUAL);
    m.meshes[i].Draw(pickShader);
    glDepthFunc(GL_LESS);
    glDisable(GL_POLYGON_OFFSET_FILL);
}

// Color de la tarjeta según el sistema
ImVec4 colorSistema(const std::string& s) {
    if (s.find("seo")          != std::string::npos) return ImVec4(0.85f, 0.82f, 0.72f, 1.0f); // Óseo
    if (s.find("Circulatorio") != std::string::npos) return ImVec4(0.90f, 0.25f, 0.25f, 1.0f);
    if (s.find("Respiratorio") != std::string::npos) return ImVec4(0.40f, 0.70f, 0.95f, 1.0f);
    if (s.find("Digestivo")    != std::string::npos) return ImVec4(0.95f, 0.60f, 0.25f, 1.0f);
    if (s.find("Nervioso")     != std::string::npos) return ImVec4(0.75f, 0.50f, 0.95f, 1.0f);
    if (s.find("Urinario")     != std::string::npos) return ImVec4(0.95f, 0.85f, 0.30f, 1.0f);
    if (s.find("Endocrino")    != std::string::npos) return ImVec4(0.40f, 0.85f, 0.50f, 1.0f);
    if (s.find("Reproductor")  != std::string::npos) return ImVec4(0.95f, 0.50f, 0.70f, 1.0f);
    if (s.find("Sentidos")     != std::string::npos) return ImVec4(0.35f, 0.85f, 0.85f, 1.0f);
    return ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
}

// NUEVO: tamaño de las tarjetas
const float TARJETA_ANCHO = 460.0f;    // ancho de la tarjeta en píxeles
const float TAM_LETRA     = 22.0f;     // tamaño de letra (el de ImGui por defecto es 13)

void dibujarInterfaz() {
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    // --- Ayuda ---
    dl->AddText(ImVec2(10, 8), IM_COL32(40, 40, 40, 255),
        modoCursor ? "TAB: volver a camara libre  |  Clic: ver ficha"
                   : "Apunta con la mira  |  Clic / E: ver ficha  |  TAB: cursor libre");

    // --- Mira en el centro ---
    ImVec2 c(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    if (!modoCursor) {
        ImU32 col = bajoMira >= 0 ? IM_COL32(255, 200, 30, 255) : IM_COL32(40, 40, 40, 200);
        dl->AddCircle(c, 8.0f, col, 24, 2.0f);
        dl->AddCircleFilled(c, 2.0f, col);
    }

    // --- Etiqueta con el nombre de lo que está en la mira ---
    if (bajoMira >= 0 && bajoMira != seleccionado) {
        std::string t = mallas[bajoMira].info->nombre + "   [clic]";
        ImVec2 p = modoCursor ? ImVec2(io.MousePos.x + 16, io.MousePos.y + 12)
                              : ImVec2(c.x + 14, c.y + 10);
        ImVec2 ts = ImGui::CalcTextSize(t.c_str());
        dl->AddRectFilled(ImVec2(p.x - 6, p.y - 4), ImVec2(p.x + ts.x + 6, p.y + ts.y + 4),
                          IM_COL32(20, 20, 25, 220), 6.0f);
        dl->AddText(p, IM_COL32(255, 255, 255, 255), t.c_str());
    }

    // --- Tarjeta informativa ---
    if (seleccionado >= 0) {
        const OrganInfo* o = mallas[seleccionado].info;
        ImVec4 cs = colorSistema(o->sistema);

        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 15, 30), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(TARJETA_ANCHO, 0), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.93f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20, 16));
        ImGui::PushStyleColor(ImGuiCol_Border, cs);
        ImGui::Begin("##tarjeta", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoFocusOnAppearing);

        ImGui::SetWindowFontScale(1.4f);       // título más grande
        ImGui::TextColored(cs, "%s", o->nombre.c_str());
        ImGui::SetWindowFontScale(1.0f);
        ImGui::TextDisabled("%s", o->sistema.c_str());
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextWrapped("%s", o->info.c_str());
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextDisabled("F: acercarse   X: cerrar");

        ImGui::End();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
    }
}
// =====================================================================

int main(){
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(scrWidth, scrHeight, "LearnOpenGL", NULL, NULL);
    if(window == NULL){
        std::cout << "FAILED TO CREATE THE GLFW WINDOW" << std::endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);                    // NUEVO
    glfwSetMouseButtonCallback(window, mouse_button_callback);   // NUEVO

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if(!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)){
        std::cout << "FAILED TO INITIATE GLAD" << std::endl;
        return -1;
    }

    // NUEVO: ImGui (después de tus callbacks para que los siga llamando)
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui::GetIO().IniFilename = nullptr;

    // NUEVO: letra más grande y nítida (Segoe UI de Windows, con acentos y ñ).
    // Si no encuentra el archivo usa la letra pequeña de ImGui.
    {
        FILE* f = fopen("C:/Windows/Fonts/segoeui.ttf", "rb");
        if (f) {
            fclose(f);
            ImGui::GetIO().Fonts->AddFontFromFileTTF("C:/Windows/Fonts/segoeui.ttf", TAM_LETRA);
        } else {
            ImFontConfig cfg;
            cfg.SizePixels = TAM_LETRA;
            ImGui::GetIO().Fonts->AddFontDefault(&cfg);
        }
    }
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    stbi_set_flip_vertically_on_load(true);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    Shader newShader("assets/shaders/ModelShader.vs", "assets/shaders/ModelFragment.fs");
    Shader pickShader("assets/shaders/PickShader.vs", "assets/shaders/PickFragment.fs");   // NUEVO
    Shader pisoShader("assets/shaders/PisoShader.vs", "assets/shaders/PisoFragment.fs");   // NUEVO
    crearPiso();                                                                             // NUEVO

    // NUEVO: el .glb exportado desde Blender ya trae la información de cada órgano
    Model ourModel("assets/models/CGVerooo.glb");

    // NUEVO: el .glb a veces no trae la transparencia del cristal (depende de cómo esté
    // hecho el material en Blender), así que la silueta se hace transparente aquí.
    const float ALFA_SILUETA = 0.35f;   // 0 = invisible, 1 = opaca
    for (size_t i = 0; i < ourModel.meshes.size(); i++) {
        if (ourModel.meshNames[i].rfind("Silueta", 0) == 0)      // nombre empieza con "Silueta"
            ourModel.meshes[i].diffuseColor.a = ALFA_SILUETA;
    }

    // NUEVO: info de cada malla -> primero la del .glb; si no trae, se busca en el .txt
    infoGlb.resize(ourModel.meshes.size());
    bool faltaInfo = false;
    for (size_t i = 0; i < ourModel.meshes.size(); i++) {
        const MeshExtras& e = ourModel.meshExtras[i];
        if (e.tieneInfo) {
            infoGlb[i].nombre = e.organo;
            infoGlb[i].sistema = e.sistema;
            infoGlb[i].info = e.info;
            infoGlb[i].seleccionable = (e.seleccionable != 0);
        } else faltaInfo = true;
    }
    if (faltaInfo) organos.cargar("assets/models/organos_info.txt");   // respaldo (p. ej. con .obj)
    else std::cout << "Informacion de los organos leida del .glb" << std::endl;

    // relacionar cada malla con su información y calcular su centro (para F)
    for (size_t i = 0; i < ourModel.meshes.size(); i++) {
        InfoMalla im;
        im.info = ourModel.meshExtras[i].tieneInfo ? &infoGlb[i] : organos.buscar(ourModel.meshNames[i]);
        if (!im.info) std::cout << "Sin info: " << ourModel.meshNames[i] << std::endl;

        glm::vec3 mn(FLT_MAX), mx(-FLT_MAX);
        for (const Vertex& v : ourModel.meshes[i].vertices) {
            mn = glm::min(mn, v.Position);
            mx = glm::max(mx, v.Position);
        }
        if (!ourModel.meshes[i].vertices.empty()) {
            im.centro = (mn + mx) * 0.5f;
            im.radio  = glm::length(mx - mn) * 0.5f;
        }
        escenaMin = glm::min(escenaMin, mn);     // NUEVO: para colocar el piso
        escenaMax = glm::max(escenaMax, mx);
        mallas.push_back(im);
    }

    while(!glfwWindowShouldClose(window)){

        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processInput(window);

        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), (float)scrWidth/(float)scrHeight, 0.1f, 100.0f);
        glm::mat4 view = camera.GetViewMatrix();
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(0.0f, 0.0f, 0.0f));
        model = glm::scale(model, glm::vec3(1.0f, 1.0f, 1.0f));

        // NUEVO: ¿qué órgano está en la mira? (se revisa ~8 veces por segundo o al hacer clic)
        if (pedirSeleccion || currentFrame - ultimoHover > 0.12f) {
            int px, py;
            pixelObjetivo(window, px, py);
            bajoMira = organoEnPixel(pickShader, ourModel, projection, view, model, px, py);
            ultimoHover = currentFrame;
            if (pedirSeleccion) {
                seleccionado = bajoMira;             // clic al vacío cierra la tarjeta
                pedirSeleccion = false;
            }
        }

        // NUEVO: F = acercar la cámara al órgano seleccionado
        if (pedirEnfoque) {
            pedirEnfoque = false;
            if (seleccionado >= 0) {
                float d = std::max(mallas[seleccionado].radio * 3.0f, 0.25f);
                camera.Position = mallas[seleccionado].centro - camera.Front * d;
            }
        }

        glClearColor(COLOR_FONDO.r, COLOR_FONDO.g, COLOR_FONDO.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        newShader.use();
        glUniform3fv(glGetUniformLocation(newShader.ID, "lightPos"), 1, glm::value_ptr(camera.Position));
        glUniform3fv(glGetUniformLocation(newShader.ID, "viewPos"),  1, glm::value_ptr(camera.Position));
        newShader.setMat4("projection", projection);
        newShader.setMat4("view", view);
        newShader.setMat4("model", model);
        dibujarPiso(pisoShader, projection, view);   // NUEVO: el piso va antes que el modelo
        newShader.use();
        ourModel.Draw(newShader);

        // NUEVO: resaltar lo que está en la mira (suave) y lo seleccionado (amarillo que late)
        if (bajoMira >= 0 && bajoMira != seleccionado)
            resaltar(pickShader, ourModel, bajoMira, projection, view, model, glm::vec4(1.0f, 1.0f, 1.0f, 0.18f));
        if (seleccionado >= 0) {
            float a = 0.30f + 0.18f * std::sin(currentFrame * 5.0f);
            resaltar(pickShader, ourModel, seleccionado, projection, view, model, glm::vec4(1.0f, 0.8f, 0.1f, a));
        }

        // NUEVO: interfaz (mira, etiqueta y tarjeta)
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        dibujarInterfaz();
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}


void framebuffer_size_callback(GLFWwindow* window, int width, int height){
    glViewport(0,0,width, height);
}

void processInput(GLFWwindow* window){
    if(glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
    if(glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        camera.ProcessKeyboard(FORWARD, deltaTime);
    if(glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        camera.ProcessKeyboard(BACKWARD, deltaTime);
    if(glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camera.ProcessKeyboard(LEFT, deltaTime);
    if(glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camera.ProcessKeyboard(RIGHT, deltaTime);
}

void mouse_callback(GLFWwindow* window, double xpos, double ypos){
    if (modoCursor) return;        // NUEVO: con el cursor libre la cámara no gira

    float xposIn = static_cast<float>(xpos);
    float yposIn = static_cast<float>(ypos);

    if(firstMouse){
        lastX = xposIn;
        lastY = yposIn;
        firstMouse = false;
    }

    float xoffset = xposIn - lastX;
    float yoffset = lastY - yposIn;
    lastX = xposIn;
    lastY = yposIn;

    camera.ProcessMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset){
    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

// NUEVO: teclas de las tarjetas
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods){
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_TAB) {                       // alternar mira / cursor libre
        modoCursor = !modoCursor;
        glfwSetInputMode(window, GLFW_CURSOR, modoCursor ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_DISABLED);
        firstMouse = true;                           // evita un salto de cámara
    }
    if (key == GLFW_KEY_E) pedirSeleccion = true;    // abrir ficha de lo que está en la mira
    if (key == GLFW_KEY_X) seleccionado = -1;        // cerrar ficha
    if (key == GLFW_KEY_F) pedirEnfoque = true;      // acercarse al órgano
}

// NUEVO: clic izquierdo = abrir ficha
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods){
    if (modoCursor && ImGui::GetCurrentContext() && ImGui::GetIO().WantCaptureMouse)
        return;                                      // clic sobre la tarjeta, no sobre el modelo
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS)
        pedirSeleccion = true;
}