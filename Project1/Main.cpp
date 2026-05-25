#include <iostream>
#include <vector>
#include <cmath>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/constants.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

struct Vertex {
    float pos[3];
    float tex[2];
};

// ─────────────────────────────────────────────
//  Shaders
// ─────────────────────────────────────────────
const char* vertexShaderSource =
"#version 330 core\n"
"layout (location = 0) in vec3 aPos;\n"
"layout (location = 1) in vec2 aTex;\n"
"out vec2 TexCoord;\n"
"uniform mat4 uMVP;\n"
"void main()\n"
"{\n"
"   gl_Position = uMVP * vec4(aPos, 1.0);\n"
"   TexCoord = aTex;\n"
"}\0";

const char* fragmentShaderSource =
"#version 330 core\n"
"in vec2 TexCoord;\n"
"out vec4 FragColor;\n"
"uniform sampler2D texture1;\n"
"uniform bool  uSolidColor;\n"
"uniform vec4  uColor;\n"
"void main()\n"
"{\n"
"   if (uSolidColor) {\n"
"       FragColor = uColor;\n"
"   } else {\n"
"       vec4 texColor = texture(texture1, TexCoord);\n"
"       vec4 red = vec4(1.0, 0.05, 0.05, 1.0);\n"
"       FragColor = mix(texColor, red, 0.85);\n"
"   }\n"
"}\0";

// ─────────────────────────────────────────────
//  Bezier cubica
// ─────────────────────────────────────────────
glm::vec3 bezier(glm::vec3 P0, glm::vec3 P1,
    glm::vec3 P2, glm::vec3 P3, float t) {
    float u = 1.0f - t;
    return u * u * u * P0 + 3 * u * u * t * P1 + 3 * u * t * t * P2 + t * t * t * P3;
}

// Derivada de la curva de Bezier (tangente)
glm::vec3 bezierTangent(glm::vec3 P0, glm::vec3 P1,
    glm::vec3 P2, glm::vec3 P3, float t) {
    float u = 1.0f - t;
    return 3 * u * u * (P1 - P0) + 6 * u * t * (P2 - P1) + 3 * t * t * (P3 - P2);
}

// ─────────────────────────────────────────────
//  Esfera UV
// ─────────────────────────────────────────────
void buildSphere(std::vector<Vertex>& verts, std::vector<GLuint>& idx,
    float r = 0.6f, int stacks = 24, int slices = 24) {
    for (int i = 0; i <= stacks; i++) {
        float phi = glm::pi<float>() * i / stacks;
        for (int j = 0; j <= slices; j++) {
            float theta = 2.0f * glm::pi<float>() * j / slices;
            Vertex v;
            v.pos[0] = r * sin(phi) * cos(theta);
            v.pos[1] = r * cos(phi);
            v.pos[2] = r * sin(phi) * sin(theta);
            v.tex[0] = (float)j / slices;
            v.tex[1] = (float)i / stacks;
            verts.push_back(v);
        }
    }
    for (int i = 0; i < stacks; i++)
        for (int j = 0; j < slices; j++) {
            idx.push_back(i * (slices + 1) + j);
            idx.push_back((i + 1) * (slices + 1) + j);
            idx.push_back((i + 1) * (slices + 1) + j + 1);
            idx.push_back(i * (slices + 1) + j);
            idx.push_back((i + 1) * (slices + 1) + j + 1);
            idx.push_back(i * (slices + 1) + j + 1);
        }
}

// ─────────────────────────────────────────────
//  Subir puntos de curva a GPU
// ─────────────────────────────────────────────
void uploadCurve(GLuint vao, GLuint vbo,
    glm::vec3* C, int N = 300) {
    std::vector<float> pts;
    pts.reserve(N * 3);
    for (int i = 0; i < N; i++) {
        float t = (float)i / (N - 1);
        glm::vec3 p = bezier(C[0], C[1], C[2], C[3], t);
        pts.push_back(p.x); pts.push_back(p.y); pts.push_back(p.z);
    }
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, pts.size() * sizeof(float), pts.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
}

// ─────────────────────────────────────────────
//  Compilar shader
// ─────────────────────────────────────────────
GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    int ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[512]; glGetShaderInfoLog(s, 512, NULL, log); std::cout << log << "\n"; }
    return s;
}

// Callback resize
void framebuffer_size_callback(GLFWwindow* w, int width, int height) {
    glViewport(0, 0, width, height);
}

// ═════════════════════════════════════════════
//  MAIN
// ═════════════════════════════════════════════
int main() {

    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);
    GLFWwindow* window = glfwCreateWindow(mode->width, mode->height,
        "Camara sobre Bezier", monitor, NULL);
    if (!window) { glfwTerminate(); return -1; }

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    // Sin captura de cursor — la camara sigue la tangente automaticamente
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

    gladLoadGL();
    glEnable(GL_DEPTH_TEST);

    // ── Shaders ──────────────────────────────
    GLuint vs = compileShader(GL_VERTEX_SHADER, vertexShaderSource);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs); glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs); glDeleteShader(fs);

    GLint mvpLoc = glGetUniformLocation(prog, "uMVP");
    GLint solidColorLoc = glGetUniformLocation(prog, "uSolidColor");
    GLint colorLoc = glGetUniformLocation(prog, "uColor");

    // ── Esfera ───────────────────────────────
    std::vector<Vertex> sVerts; std::vector<GLuint> sIdx;
    buildSphere(sVerts, sIdx);

    GLuint sVAO, sVBO, sEBO;
    glGenVertexArrays(1, &sVAO);
    glGenBuffers(1, &sVBO);
    glGenBuffers(1, &sEBO);
    glBindVertexArray(sVAO);
    glBindBuffer(GL_ARRAY_BUFFER, sVBO);
    glBufferData(GL_ARRAY_BUFFER, sVerts.size() * sizeof(Vertex), sVerts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sIdx.size() * sizeof(GLuint), sIdx.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, tex));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    // ── Curva 0: S en XY ─────────────────────
    glm::vec3 C0[4] = {
        {-6.0f,  0.0f,  2.0f},
        {-2.0f,  5.0f, -4.0f},
        { 2.0f, -5.0f,  4.0f},
        { 6.0f,  0.0f, -2.0f}
    };

    // ── Curva 1: S en XZ ─────────────────────
    glm::vec3 C1[4] = {
        { 0.0f, -2.0f, -6.0f},
        { 4.0f,  5.0f, -2.0f},
        {-4.0f, -5.0f,  2.0f},
        { 0.0f,  2.0f,  6.0f}
    };

    glm::vec3* curves[2] = { C0, C1 };

    const int CURVE_N = 300;
    GLuint cVAO[2], cVBO[2];
    glGenVertexArrays(2, cVAO);
    glGenBuffers(2, cVBO);
    uploadCurve(cVAO[0], cVBO[0], C0, CURVE_N);
    uploadCurve(cVAO[1], cVBO[1], C1, CURVE_N);

    float curveColors[2][3] = {
        {1.0f, 0.85f, 0.1f},   // amarillo
        {0.1f, 0.9f,  0.95f}   // cian
    };

    // ── Textura ───────────────────────────────
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    int tw, th, nc;
    unsigned char* imgData = stbi_load(
        "C:\\Users\\PERSONAL\\Documents\\stb-master\\data\\textura.jpg",
        &tw, &th, &nc, 0);
    if (imgData) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, tw, th, 0, GL_RGB, GL_UNSIGNED_BYTE, imgData);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    else {
        unsigned char white[3] = { 255,255,255 };
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, white);
        std::cout << "Textura no encontrada - usando rojo puro\n";
    }
    stbi_image_free(imgData);

    // ── Estado ───────────────────────────────
    float tBez = 0.0f;
    bool  animando = false;
    bool  spacePressed = false;
    bool  pPressed = false;
    int   curvaActiva = 0;

    // Modo de camara: false = vista global, true = camara sobre la curva
    bool  camaraSobreCurva = false;
    bool  cPressed = false;

    // Camara libre (vista global)
    glm::vec3 freeCamPos(0.0f, 4.0f, 18.0f);
    glm::vec3 freeCamFront(0.0f, -0.2f, -1.0f);
    glm::vec3 worldUp(0.0f, 1.0f, 0.0f);

    // Para mouse look en modo libre
    float lastX = (float)mode->width * 0.5f;
    float lastY = (float)mode->height * 0.5f;
    bool  firstMouse = true;
    float yaw = -90.0f;
    float pitch = -8.0f;

    // Offset de la camara respecto al objeto en modo "sobre curva"
    // Ligeramente por encima y atras para que la esfera se vea adelante
    const glm::vec3 CAM_OFFSET_LOCAL(0.0f, 0.5f, 2.0f); // 2u detras, 0.5u arriba

    const float PAN_SPEED = 0.05f;
    const float ZOOM_SPEED = 0.10f;

    // ── Loop principal ────────────────────────
    while (!glfwWindowShouldClose(window)) {

        // ── Tecla C: toggle modo camara ───────
        if (glfwGetKey(window, GLFW_KEY_C) == GLFW_PRESS) {
            if (!cPressed) {
                camaraSobreCurva = !camaraSobreCurva;
                // Al entrar en modo libre, capturamos el cursor
                if (!camaraSobreCurva) {
                    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
                    firstMouse = true;
                }
                else {
                    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
                }
                cPressed = true;
            }
        }
        else { cPressed = false; }

        // ── Controles modo camara libre ───────
        if (!camaraSobreCurva) {
            // Mouse look
            double mx, my;
            glfwGetCursorPos(window, &mx, &my);
            if (firstMouse) { lastX = (float)mx; lastY = (float)my; firstMouse = false; }
            float xoff = ((float)mx - lastX) * 0.1f;
            float yoff = (lastY - (float)my) * 0.1f;
            lastX = (float)mx; lastY = (float)my;
            yaw += xoff;
            pitch += yoff;
            if (pitch > 89.0f) pitch = 89.0f;
            if (pitch < -89.0f) pitch = -89.0f;
            glm::vec3 dir;
            dir.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
            dir.y = sin(glm::radians(pitch));
            dir.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
            freeCamFront = glm::normalize(dir);

            // WASD
            if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
                freeCamPos += freeCamFront * ZOOM_SPEED;
            if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
                freeCamPos -= freeCamFront * ZOOM_SPEED;
            if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
                freeCamPos -= glm::normalize(glm::cross(freeCamFront, worldUp)) * PAN_SPEED;
            if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
                freeCamPos += glm::normalize(glm::cross(freeCamFront, worldUp)) * PAN_SPEED;
        }

        // ── ESPACIO: toggle animacion ─────────
        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) {
            if (!spacePressed) { animando = !animando; spacePressed = true; }
        }
        else { spacePressed = false; }

        // ── P: cambiar curva ──────────────────
        if (glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS) {
            if (!pPressed) {
                curvaActiva = 1 - curvaActiva;
                tBez = 0.0f;
                pPressed = true;
            }
        }
        else { pPressed = false; }

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);

        // ── Avanzar t ────────────────────────
        if (animando) {
            tBez += 0.0006f;
            if (tBez > 1.0f) tBez = 0.0f;
        }

        // ── Calcular posicion y orientacion del objeto ──
        glm::vec3* ac = curves[curvaActiva];
        glm::vec3 objPos = bezier(ac[0], ac[1], ac[2], ac[3], tBez);

        // Tangente normalizada (direccion de avance)
        float tSafe = glm::clamp(tBez, 0.001f, 0.999f);
        glm::vec3 tangent = glm::normalize(bezierTangent(ac[0], ac[1], ac[2], ac[3], tSafe));

        // ── Construir camara segun modo ───────
        glm::vec3 camPos, camTarget;

        if (camaraSobreCurva) {
            // La camara va DETRAS del objeto mirando hacia adelante
            // Construimos un frame de referencia local:
            //   forward = tangente
            //   right   = forward x worldUp
            //   up      = right x forward
            glm::vec3 forward = tangent;
            glm::vec3 right = glm::normalize(glm::cross(forward, worldUp));
            // Si forward es casi paralelo a worldUp, usamos otro eje
            if (glm::length(right) < 0.01f)
                right = glm::normalize(glm::cross(forward, glm::vec3(1, 0, 0)));
            glm::vec3 up = glm::normalize(glm::cross(right, forward));

            // Offset: retrocede por la tangente y sube un poco
            camPos = objPos
                - forward * CAM_OFFSET_LOCAL.z   // detras
                + up * CAM_OFFSET_LOCAL.y;  // arriba
            camTarget = objPos + forward * 1.5f;         // mira adelante del objeto
        }
        else {
            camPos = freeCamPos;
            camTarget = freeCamPos + freeCamFront;
        }

        // ── Render ───────────────────────────
        glClearColor(0.08f, 0.08f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(prog);

        int fw, fh;
        glfwGetFramebufferSize(window, &fw, &fh);
        glm::mat4 proj = glm::perspective(glm::radians(70.0f),
            (float)fw / (float)fh, 0.05f, 200.0f);
        glm::mat4 view = glm::lookAt(camPos, camTarget, worldUp);
        glm::mat4 identity = glm::mat4(1.0f);

        // ── Dibujar las dos curvas ────────────
        for (int c = 0; c < 2; c++) {
            bool activa = (c == curvaActiva);
            float alpha = activa ? 1.0f : 0.3f;

            glUniform1i(solidColorLoc, GL_TRUE);
            glUniform4f(colorLoc,
                curveColors[c][0], curveColors[c][1],
                curveColors[c][2], alpha);

            glm::mat4 mvp = proj * view * identity;
            glUniformMatrix4fv(mvpLoc, 1, GL_FALSE, glm::value_ptr(mvp));

            glLineWidth(activa ? 2.5f : 1.2f);
            glBindVertexArray(cVAO[c]);
            glDrawArrays(GL_LINE_STRIP, 0, CURVE_N);
            glBindVertexArray(0);

            // Puntos de control
            float pb = activa ? 0.95f : 0.45f;
            glUniform4f(colorLoc, pb, pb, pb, alpha);
            for (int k = 0; k < 4; k++) {
                glm::mat4 model = glm::translate(identity, curves[c][k]);
                model = glm::scale(model, glm::vec3(0.12f));
                glUniformMatrix4fv(mvpLoc, 1, GL_FALSE, glm::value_ptr(proj * view * model));
                glBindVertexArray(sVAO);
                glDrawElements(GL_TRIANGLES, (GLsizei)sIdx.size(), GL_UNSIGNED_INT, 0);
                glBindVertexArray(0);
            }

            // Lineas de control
            float ctrlLine[] = {
                curves[c][0].x, curves[c][0].y, curves[c][0].z,
                curves[c][1].x, curves[c][1].y, curves[c][1].z,
                curves[c][2].x, curves[c][2].y, curves[c][2].z,
                curves[c][3].x, curves[c][3].y, curves[c][3].z
            };
            GLuint tVAO, tVBO;
            glGenVertexArrays(1, &tVAO); glGenBuffers(1, &tVBO);
            glBindVertexArray(tVAO);
            glBindBuffer(GL_ARRAY_BUFFER, tVBO);
            glBufferData(GL_ARRAY_BUFFER, sizeof(ctrlLine), ctrlLine, GL_STREAM_DRAW);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);
            glUniform4f(colorLoc, 0.55f, 0.55f, 0.55f, alpha * 0.5f);
            glUniformMatrix4fv(mvpLoc, 1, GL_FALSE, glm::value_ptr(proj * view * identity));
            glDrawArrays(GL_LINES, 0, 2);
            glDrawArrays(GL_LINES, 2, 2);
            glBindVertexArray(0);
            glDeleteVertexArrays(1, &tVAO); glDeleteBuffers(1, &tVBO);
        }

        // ── Esfera roja ───────────────────────
        // En modo camara-sobre-curva la dibujamos solo si hay suficiente
        // distancia para verla (siempre la mostramos, queda delante)
        {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, texture);
            glUniform1i(glGetUniformLocation(prog, "texture1"), 0);
            glUniform1i(solidColorLoc, GL_FALSE);

            glm::mat4 model = glm::translate(identity, objPos);
            model = glm::rotate(model, (float)glfwGetTime(), glm::vec3(0.5f, 1.0f, 0.3f));
            glUniformMatrix4fv(mvpLoc, 1, GL_FALSE, glm::value_ptr(proj * view * model));
            glBindVertexArray(sVAO);
            glDrawElements(GL_TRIANGLES, (GLsizei)sIdx.size(), GL_UNSIGNED_INT, 0);
            glBindVertexArray(0);
        }

        // ── HUD: indicador de modo (titulo ventana) ──
        if (camaraSobreCurva)
            glfwSetWindowTitle(window, "Camara sobre Bezier  |  [C] vista global  [SPACE] animar  [P] cambiar curva");
        else
            glfwSetWindowTitle(window, "Vista global  |  [C] camara sobre objeto  [SPACE] animar  [WASD+mouse] mover  [P] cambiar curva");

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // ── Liberar recursos ─────────────────────
    glDeleteVertexArrays(1, &sVAO);
    glDeleteBuffers(1, &sVBO);
    glDeleteBuffers(1, &sEBO);
    glDeleteVertexArrays(2, cVAO);
    glDeleteBuffers(2, cVBO);
    glDeleteTextures(1, &texture);
    glDeleteProgram(prog);
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}