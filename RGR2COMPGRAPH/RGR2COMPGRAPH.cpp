#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <GL/glut.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_PI_2
#define M_PI_2 1.57079632679489661923
#endif

#define IMAGE_FILE "image.jpg"

// Параметры супергиперболоида
const float M = 10.0f;
const float N = 2.0f;

// Размеры окна
int winWidth = 800, winHeight = 600;

// Текущий этап (0..5)
int stage = 0;

// Углы поворота объекта
float objAngleX = 0.0f, objAngleY = 0.0f;
// Положение камеры (приближение)
float cameraDist = 5.0f;
// Смещение объекта (перемещение по сцене)
float objPosX = 0.0f, objPosY = 0.0f;

// Параметры источника света
float lightPos[4] = { 2.0f, 2.0f, 2.0f, 1.0f }; // позиция
float lightAmbient[4] = { 0.2f, 0.2f, 0.2f, 1.0f };
float lightDiffuse[4] = { 0.8f, 0.8f, 0.8f, 1.0f };
float lightSpecular[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

// Параметры материала
float matAmbient[4] = { 0.2f, 0.2f, 0.2f, 1.0f };
float matDiffuse[4] = { 0.5f, 0.3f, 0.8f, 1.0f }; // фиолетовый
float matSpecular[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
float matShininess = 64.0f;

// Тип проекции: 0 – перспективная, 1 – аксонометрическая
int projectionMode = 1; // по умолчанию аксонометрия

// Текстура
GLuint textureID = 0;
int imgWidth, imgHeight, imgChannels;

// Параметры сетки
const int uSteps = 40; // количество разбиений по долготе u
const int vSteps = 20; // количество разбиений по широте v

// ------------------------------------------------------------------
void computeVertex(float u, float v, float& x, float& y, float& z) {
    float cosU = cosf(u);
    float sinU = sinf(u);
    float cosV = cosf(v);
    float sinV = sinf(v);
    float tanV = sinV / cosV;
    float secV = 1.0f / cosV;
    float expM = 2.0f / M;
    float expN = 2.0f / N;
    float rv = powf(secV, expM);
    float pu = powf(fabsf(cosU), expN) * (cosU > 0 ? 1.0f : -1.0f);
    float qu = powf(fabsf(sinU), expN) * (sinU > 0 ? 1.0f : -1.0f);
    float tz = powf(fabsf(tanV), expM) * (tanV > 0 ? 1.0f : -1.0f);
    x = rv * pu;
    y = rv * qu;
    z = tz;
}

void computeNormal(float u, float v, float& nx, float& ny, float& nz) {
    const float eps = 0.001f;

    float x, y, z;
    float xu, yu, zu;
    float xv, yv, zv;

    // Текущая точка
    computeVertex(u, v, x, y, z);

    // Соседняя точка по u
    computeVertex(u + eps, v, xu, yu, zu);

    // Соседняя точка по v
    computeVertex(u, v + eps, xv, yv, zv);

    // Касательные векторы
    float tx1 = xu - x;
    float ty1 = yu - y;
    float tz1 = zu - z;

    float tx2 = xv - x;
    float ty2 = yv - y;
    float tz2 = zv - z;

    // Векторное произведение
    nx = ty1 * tz2 - tz1 * ty2;
    ny = tz1 * tx2 - tx1 * tz2;
    nz = tx1 * ty2 - ty1 * tx2;

    // Нормализация
    float len = sqrtf(nx * nx + ny * ny + nz * nz);

    if (len > 0.00001f) {
        nx /= len;
        ny /= len;
        nz /= len;
    }
}

// ------------------------------------------------------------------
void loadTexture() {
    unsigned char* data = stbi_load(IMAGE_FILE, &imgWidth, &imgHeight, &imgChannels, 0);
    if (!data) {
        printf("Error loading texture: %s\n", IMAGE_FILE);
        exit(1);
    }
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);
    GLenum format = (imgChannels == 4) ? GL_RGBA : GL_RGB;
    glTexImage2D(GL_TEXTURE_2D, 0, format, imgWidth, imgHeight, 0, format, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    stbi_image_free(data);
}

// ------------------------------------------------------------------
void drawAxes() {
    // Отрисовка осей убрана
}

// ------------------------------------------------------------------
void setupLightAndMaterial() {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
    glLightfv(GL_LIGHT0, GL_AMBIENT, lightAmbient);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, lightDiffuse);
    glLightfv(GL_LIGHT0, GL_SPECULAR, lightSpecular);
    glMaterialfv(GL_FRONT, GL_AMBIENT, matAmbient);
    glMaterialfv(GL_FRONT, GL_DIFFUSE, matDiffuse);
    glMaterialfv(GL_FRONT, GL_SPECULAR, matSpecular);
    glMaterialf(GL_FRONT, GL_SHININESS, matShininess);
}

// ------------------------------------------------------------------
void drawSurfaceFaces(bool withEdges) {
    // Рисуем грани
    for (int i = 0; i < vSteps; ++i) {
        float v0 = -M_PI_2 + (M_PI * i) / vSteps;
        float v1 = -M_PI_2 + (M_PI * (i + 1)) / vSteps;
        glBegin(GL_TRIANGLE_STRIP);
        for (int j = 0; j <= uSteps; ++j) {
            float u = -M_PI + (2.0f * M_PI * j) / uSteps;
            float x0, y0, z0, x1, y1, z1;
            computeVertex(u, v0, x0, y0, z0);
            computeVertex(u, v1, x1, y1, z1);

            float nx0, ny0, nz0;
            float nx1, ny1, nz1;

            computeNormal(u, v0, nx0, ny0, nz0);
            computeNormal(u, v1, nx1, ny1, nz1);

            glNormal3f(nx0, ny0, nz0);
            glVertex3f(x0, y0, z0);

            glNormal3f(nx1, ny1, nz1);
            glVertex3f(x1, y1, z1);
        }
        glEnd();
    }

    // При необходимости рисуем чёрные линии каркаса поверх граней
    if (withEdges) {
        glDisable(GL_LIGHTING);
        glColor3f(0.0f, 0.0f, 0.0f);
        glDepthFunc(GL_LEQUAL);
        for (int i = 0; i <= vSteps; ++i) {
            float v = -M_PI_2 + (M_PI * i) / vSteps;
            glBegin(GL_LINE_STRIP);
            for (int j = 0; j <= uSteps; ++j) {
                float u = -M_PI + (2.0f * M_PI * j) / uSteps;
                float x, y, z;
                computeVertex(u, v, x, y, z);
                glVertex3f(x, y, z);
            }
            glEnd();
        }
        for (int j = 0; j <= uSteps; ++j) {
            float u = -M_PI + (2.0f * M_PI * j) / uSteps;
            glBegin(GL_LINE_STRIP);
            for (int i = 0; i <= vSteps; ++i) {
                float v = -M_PI_2 + (M_PI * i) / vSteps;
                float x, y, z;
                computeVertex(u, v, x, y, z);
                glVertex3f(x, y, z);
            }
            glEnd();
        }
        glDepthFunc(GL_LESS);
    }
}

// ------------------------------------------------------------------
// Этап 0: каркасное изображение
void task0() {
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);

    for (int i = 0; i <= vSteps; ++i) {
        float v = -M_PI_2 + (M_PI * i) / vSteps;
        glBegin(GL_LINE_STRIP);
        for (int j = 0; j <= uSteps; ++j) {
            float u = -M_PI + (2.0f * M_PI * j) / uSteps;
            float x, y, z;
            computeVertex(u, v, x, y, z);
            glVertex3f(x, y, z);
        }
        glEnd();
    }
    for (int j = 0; j <= uSteps; ++j) {
        float u = -M_PI + (2.0f * M_PI * j) / uSteps;
        glBegin(GL_LINE_STRIP);
        for (int i = 0; i <= vSteps; ++i) {
            float v = -M_PI_2 + (M_PI * i) / vSteps;
            float x, y, z;
            computeVertex(u, v, x, y, z);
            glVertex3f(x, y, z);
        }
        glEnd();
    }
}

// Этап 1: многогранник + удаление невидимых линий (аксонометрия)
void task1() {
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawSurfaceFaces(true); // Рисуем каркас + грани для удаления невидимых
}

// Этап 2: многогранник + удаление невидимых линий (перспектива)
void task2() {
    glDisable(GL_TEXTURE_2D);
    drawSurfaceFaces(false); // Закрашиваем грани
}

// Этап 3: интерактивное перемещение (перспектива, многогранник с линиями)
void task3() {
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, textureID);
    
    // Белый цвет, чтобы текстура не смешивалась с цветом материала из task2
    GLfloat white[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, white);
    glColor3f(1.0f, 1.0f, 1.0f);

    for (int i = 0; i < vSteps; ++i) {
        float v0 = -M_PI_2 + (M_PI * i) / vSteps;
        float v1 = -M_PI_2 + (M_PI * (i + 1)) / vSteps;
        glBegin(GL_TRIANGLE_STRIP);
        for (int j = 0; j <= uSteps; ++j) {
            float u = -M_PI + (2.0f * M_PI * j) / uSteps;
            float x0, y0, z0, x1, y1, z1;

            computeVertex(u, v0, x0, y0, z0);
            computeVertex(u, v1, x1, y1, z1);

            float texU = (float)j / uSteps;
            float texV0 = (float)i / vSteps;
            float texV1 = (float)(i + 1) / vSteps;

            float nx0, ny0, nz0;
            float nx1, ny1, nz1;

            computeNormal(u, v0, nx0, ny0, nz0);
            computeNormal(u, v1, nx1, ny1, nz1);

            glNormal3f(nx0, ny0, nz0);
            glTexCoord2f(texU, texV0);
            glVertex3f(x0, y0, z0);

            glNormal3f(nx1, ny1, nz1);
            glTexCoord2f(texU, texV1);
            glVertex3f(x1, y1, z1);
        }
        glEnd();
    }
    glDisable(GL_TEXTURE_2D);
}

// Этап 4: освещение и материал (только грани, без каркасных линий)
void task4() {
    // Stage unused
}

// Этап 5: текстура
void task5() {
    // Stage unused
}

// ------------------------------------------------------------------
void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    // Трансформируем камеру
    glTranslatef(0.0f, 0.0f, -cameraDist);

    // Установка позиции света до трансформаций объекта
    if (stage >= 2) {
        setupLightAndMaterial();
    } else {
        glDisable(GL_LIGHTING);
    }

    glPushMatrix(); // Сохраняем матрицу камеры
    
    // Перемещение и вращение объекта
    glTranslatef(objPosX, objPosY, 0.0f);
    glRotatef(objAngleX, 1.0f, 0.0f, 0.0f);
    glRotatef(objAngleY, 0.0f, 1.0f, 0.0f);

    switch (stage) {
        case 0: task0(); break;
        case 1: task1(); break;
        case 2: task2(); break;
        case 3: task3(); break;
    }

    glPopMatrix(); // Восстанавливаем матрицу, отбрасывая повороты/перемещения объекта

    glutSwapBuffers();
}

// ------------------------------------------------------------------
void reshape(int w, int h) {
    winWidth = w;
    winHeight = h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float aspect = (float)w / h;
    if (projectionMode == 0) {
        gluPerspective(45.0, aspect, 0.5, 20.0);
    } else {
        float size = 3.0f;
        if (aspect >= 1.0f)
            glOrtho(-size * aspect, size * aspect, -size, size, 0.5, 20.0);
        else
            glOrtho(-size, size, -size / aspect, size / aspect, 0.5, 20.0);
    }
    glMatrixMode(GL_MODELVIEW);
}

// ------------------------------------------------------------------
void keyboard(unsigned char key, int x, int y) {
    switch (key) {
    case 13: // Enter – переключение этапов
        if (stage < 3) {
            stage++;
            if (stage == 0)
                projectionMode = 1; // аксонометрия
            printf("Этап %d\n", stage + 1);
        } else {
            stage = 0;
            projectionMode = 1;
            printf("Этап 1 (сброс)\n");
        }
        reshape(winWidth, winHeight);
        break;
    case 'p':
    case 'P':
        projectionMode = 1 - projectionMode;
        reshape(winWidth, winHeight);
        printf("Проекция: %s\n", projectionMode ? "аксонометрическая" : "перспективная");
        break;
    case 'w': lightPos[1] += 0.2f; break; // Перемещение света (Y-вверх)
    case 's': lightPos[1] -= 0.2f; break; // Перемещение света (Y-вниз)
    case 'a': lightPos[0] -= 0.2f; break; // Перемещение света (X-влево)
    case 'd': lightPos[0] += 0.2f; break; // Перемещение света (X-вправо)
    case 'q': lightPos[2] -= 0.2f; break; // Перемещение света (Z-вглубь)
    case 'e': lightPos[2] += 0.2f; break; // Перемещение света (Z-назад)

    case 'i': objPosY += 0.2f; break; // Перемещение объекта (Y-вверх)
    case 'k': objPosY -= 0.2f; break; // Перемещение объекта (Y-вниз)
    case 'j': objPosX -= 0.2f; break; // Перемещение объекта (X-влево)
    case 'l': objPosX += 0.2f; break; // Перемещение объекта (X-вправо)

    case 'r': cameraDist -= 0.2f; break;
    case 'f': cameraDist += 0.2f; break;
    case '1': { matDiffuse[0] = 1.0; matDiffuse[1] = 0.0; matDiffuse[2] = 0.0; } break;
    case '2': { matDiffuse[0] = 0.0; matDiffuse[1] = 1.0; matDiffuse[2] = 0.0; } break;
    case '3': { matDiffuse[0] = 0.0; matDiffuse[1] = 0.0; matDiffuse[2] = 1.0; } break;
    case '4': { matDiffuse[0] = 1.0; matDiffuse[1] = 1.0; matDiffuse[2] = 1.0; } break;
    case '5': { lightDiffuse[0] = 1.0; lightDiffuse[1] = 0.5; lightDiffuse[2] = 0.5; } break;
    case '6': { lightDiffuse[0] = 0.5; lightDiffuse[1] = 1.0; lightDiffuse[2] = 0.5; } break;
    case '7': { lightDiffuse[0] = 0.5; lightDiffuse[1] = 0.5; lightDiffuse[2] = 1.0; } break;
    case '8': { lightDiffuse[0] = 1.0; lightDiffuse[1] = 1.0; lightDiffuse[2] = 1.0; } break;
    case '9': { matShininess += 16.0f; if (matShininess > 128) matShininess = 128; } break;
    case '0': { matShininess -= 16.0f; if (matShininess < 1) matShininess = 1; } break;
    case 27: exit(0);
    }
    glutPostRedisplay();
}

// ------------------------------------------------------------------
void specialKeys(int key, int x, int y) {
    switch (key) {
        case GLUT_KEY_UP:    objAngleX -= 5.0f; break;
        case GLUT_KEY_DOWN:  objAngleX += 5.0f; break;
        case GLUT_KEY_LEFT:  objAngleY -= 5.0f; break;
        case GLUT_KEY_RIGHT: objAngleY += 5.0f; break;
    }
    glutPostRedisplay();
}

// ------------------------------------------------------------------
void init() {
    glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_NORMALIZE);
    glShadeModel(GL_SMOOTH);
    loadTexture();
}

// ------------------------------------------------------------------
int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(winWidth, winHeight);
    glutCreateWindow("Lab5 - Superhyperboloid (variant 26)");
    init();
    glutReshapeFunc(reshape);
    glutDisplayFunc(display);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutMainLoop();
    return 0;
}