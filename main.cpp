#include <imGui/imgui.h>
#include <imGui/imgui_impl_glfw.h>
#include <imGui/imgui_impl_opengl3.h>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <iostream>
#include <vector>
#include <set>

#include "shader.h"

std::vector<glm::vec2> allPoints = {};
std::set<std::pair<int, int>> uniquePoints;

bool isDragging = false;
int draggedIndex = -1;
const int dragRadius = 10; // tolerance in pixels

static void glfw_error_callback(int error, const char* description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
{
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantCaptureMouse)
        return;

    double posX, posY;
    glfwGetCursorPos(window, &posX, &posY);

    int winWidth, winHeight;
    glfwGetWindowSize(window, &winWidth, &winHeight);

    int x = static_cast<int>(posX);
    int y = static_cast<int>(winHeight - posY);

    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS)
    {
        // --- Add new point ---
        std::pair<int, int> point(x, y);
        auto [it, inserted] = uniquePoints.insert(point);
        if (inserted) {
            allPoints.push_back(glm::vec2(x, y));
            std::cout << "Point added at: " << x << ", " << y << std::endl;
        }
    }
    else if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS)
    {
        // --- Delete near point ---
        const int deleteRadius = 10;
        auto vit = std::find_if(allPoints.begin(), allPoints.end(),
            [&](const glm::vec2& p) {
                int dx = (int)p.x - x;
                int dy = (int)p.y - y;
                return (dx * dx + dy * dy) <= deleteRadius * deleteRadius;
            });

        if (vit != allPoints.end()) {
            glm::vec2 pointToRemove = *vit;
            allPoints.erase(vit);
            uniquePoints.erase({ (int)pointToRemove.x, (int)pointToRemove.y });
            std::cout << "Point removed near: " << x << ", " << y << std::endl;
        }
    }
    else if (button == GLFW_MOUSE_BUTTON_MIDDLE && action == GLFW_PRESS)
    {
        // --- Start dragging ---
        for (int i = 0; i < allPoints.size(); i++) {
            int dx = (int)allPoints[i].x - x;
            int dy = (int)allPoints[i].y - y;
            if (dx * dx + dy * dy <= dragRadius * dragRadius) {
                isDragging = true;
                draggedIndex = i;
                break;
            }
        }
    }
    else if (button == GLFW_MOUSE_BUTTON_MIDDLE && action == GLFW_RELEASE)
    {
        // --- Stop dragging ---
        isDragging = false;
        draggedIndex = -1;
    }
}

void cursor_position_callback(GLFWwindow* window, double xpos, double ypos)
{
    if (isDragging && draggedIndex != -1)
    {
        int winWidth, winHeight;
        glfwGetWindowSize(window, &winWidth, &winHeight);

        int x = (int)xpos;
        int y = (int)(winHeight - ypos);

        // remove old from set first
        glm::vec2 oldPoint = allPoints[draggedIndex];
        uniquePoints.erase({ (int)oldPoint.x, (int)oldPoint.y });

        // update point
        allPoints[draggedIndex] = glm::vec2(x, y);

        // insert new coords
        uniquePoints.insert({ x, y });
    }
}



void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    // Update viewport
    glViewport(0, 0, width, height);

    // Recompute projection matrix
    glm::mat4 proj = glm::ortho(0.0f, (float)width, 0.0f, (float)height);

    // Fetch shader from user pointer
    Shader* shader = (Shader*)glfwGetWindowUserPointer(window);
    if (shader)
    {
        shader->use();
        shader->set4Matrix("uProjection", proj);
    }
}


float t = 0;

void incrementT(float val, bool loop)
{
    if ((1.0f - t) < 0.00001f)
        t = (loop) ? 0 : t;
    else
        t += val;
}


void renderPoints(std::vector<glm::vec2>& points, GLuint vbo, Shader& shader, glm::vec3 color)
{
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, points.size() * sizeof(glm::vec2), points.data(), GL_STATIC_DRAW);
    shader.setvec3("uCol", color.x, color.y, color.z);
    glPointSize(9.0f);
    glDrawArrays(GL_POINTS, 0, points.size());
}



class Curves {
protected:
    float t = 0.0f;
    float speed = 0.5f;
    std::vector<glm::vec2> controlPoints;
    std::vector<glm::vec2> curvePoints;
    
    GLuint vbo;
    Shader& shader;
    glm::vec3 color;

public:
    Curves(std::vector<glm::vec2> points, GLuint vbo, Shader& shader, glm::vec3 color) :
        controlPoints(points), vbo(vbo), shader(shader), color(color) {}

    virtual ~Curves() = default;

    void addPoint(glm::vec2& p) {
        controlPoints.push_back(p);
    }

    void setColor(glm::vec3& c) {
        color = c;
    }

    void setT(float val) {
        t = val;
    }

    void setSpeed(float val) {
        speed = val;
    }

    virtual void draw() = 0;
};

class BezeirCurves : public Curves {
public:    
    using Curves::Curves;

    void draw() override
    {
        if (controlPoints.size() < 4)
        {
            std::cout << "BEZEIR CURVE ERROR::CURVE NEEDS 4 POINTS" << std::endl;
            return;
        }

        curvePoints.clear();
        for (int i = 0; i + 3 < controlPoints.size(); i += 3)
            cubicBezeir(controlPoints[i], controlPoints[i + 1],
                controlPoints[i + 2], controlPoints[i + 3]);
        
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, curvePoints.size() * sizeof(glm::vec2),
            curvePoints.data(), GL_DYNAMIC_DRAW);

        shader.setvec3("uCol", color.x, color.y, color.z);
        glDrawArrays(GL_LINE_STRIP, 0, (GLsizei)curvePoints.size());
    }
private:
    void cubicBezeir(glm::vec2& p0, glm::vec2& p1,
                    glm::vec2& p2, glm::vec2& p3)
    {
        for (float u = 0.0f; u <= 1.0f; u += 0.01f) 
        {
            float u2 = u * u;
            float u3 = u2 * u;

            float b0 = (1 - u) * (1 - u) * (1 - u);
            float b1 = 3 * u * (1 - u) * (1 - u);
            float b2 = 3 * u2 * (1 - u);
            float b3 = u3;

            glm::vec2 p = p0 * b0 + p1 * b1 + p2 * b2 + p3 * b3;
            curvePoints.push_back(p);
        }
    }
};


class CatmullRom : public Curves
{
public:
    using Curves::Curves;

    void draw() override
    {
        if (controlPoints.size() < 2)
        {
            std::cout << "CATMULLROM ERROR::CURVE NEEDS 2 POINTS" << std::endl;
            return;
        }

        std::vector<glm::vec2> velocities;

        for (int i = 0; i < (int)controlPoints.size(); i++) {
            glm::vec2 tangent;

            if (i == 0)
                tangent = controlPoints[1] - controlPoints[0];                  // forward diff
            else if (i == controlPoints.size() - 1)
                tangent = controlPoints[i] - controlPoints[i - 1];              // backward diff
            else
                tangent = 0.5f * (controlPoints[i + 1] - controlPoints[i - 1]); // central diff

            velocities.push_back(tangent);
        }

        curvePoints.clear();
        // Stitch Hermite segments
        for (int i = 0; i + 1 < (int)controlPoints.size(); i++) 
            hermiteSegment(
                controlPoints[i], controlPoints[i + 1],
                velocities[i], velocities[i + 1]
            );

        // Upload once
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, curvePoints.size() * sizeof(glm::vec2), curvePoints.data(), GL_DYNAMIC_DRAW);

        shader.setvec3("uCol", color.x, color.y, color.z);
        glDrawArrays(GL_LINE_STRIP, 0, (GLsizei)curvePoints.size());
    }

private:
    void hermiteSegment(
        glm::vec2& p0, glm::vec2& p1,
        glm::vec2& v0, glm::vec2& v1
    ) {

        for (float u = 0.0f; u <= 1.0f; u += 0.001f) {
            float u2 = u * u;
            float u3 = u2 * u;

            // Hermite basis functions
            float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;   // for P0
            float h10 = u3 - 2.0f * u2 + u;            // for v0
            float h01 = -2.0f * u3 + 3.0f * u2;        // for P1
            float h11 = u3 - u2;                       // for v1

            glm::vec2 p = p0 * h00 + v0 * h10 + p1 * h01 + v1 * h11;
            curvePoints.push_back(p);
        }        
    }
};


class BSplines : public Curves
{
public:
    using Curves::Curves;

    void draw()
    {
        if (controlPoints.size() < 4) {
            std::cout << "BSPLINE CURVE ERROR::CURVE NEEDS 4 POINTS" << std::endl;
            return;
        }

        curvePoints.clear();  // Reset each frame
        
        // Slide window of 4 points
        for (int i = 0; i + 3 < controlPoints.size(); i++)        
            bSplineSegments(controlPoints[i], controlPoints[i + 1],
                controlPoints[i + 2], controlPoints[i + 3]);

        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, curvePoints.size() * sizeof(glm::vec2), curvePoints.data(), GL_DYNAMIC_DRAW);

        shader.setvec3("uCol", color.x, color.y, color.z);
        glDrawArrays(GL_LINE_STRIP, 0, (GLsizei)curvePoints.size());
    }

private:
    void bSplineSegments(glm::vec2& p0, glm::vec2& p1,
                       glm::vec2& p2, glm::vec2& p3
        )
    {
        for (float u = 0; u <= 1.0f; u += 0.01f)
        {
            glm::vec4 A(1.0f, u, u * u, u * u * u);
            glm::mat4 B(
                1.0f / 6.0f, 4.0f / 6.0f, 1.0f / 6.0f, 0.0f,
                -3.0f / 6.0f, 0.0f, 3.0f / 6.0f, 0.0f,
                3.0f / 6.0f, -6.0f / 6.0f, 3.0f / 6.0f, 0.0f,
                -1.0f / 6.0f, 3.0f / 6.0f, -3.0f / 6.0f, 1.0f / 6.0f
            );

            glm::vec4 C = B * A;

            glm::vec2 InterpolatedPoint = p0 * C.x +
                                          p1 * C.y +
                                          p2 * C.z +
                                          p3 * C.w;

            curvePoints.push_back(InterpolatedPoint);
        }
    }
};

int main(void)
{
    glfwSetErrorCallback(glfw_error_callback);

    GLFWwindow* window;

    if (!glfwInit())
        return -1;

    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);

    int WIDTH = mode->width;
    int HEIGHT = mode->height;

    window = glfwCreateWindow(mode->width, mode->height, "Spline Engine", monitor, NULL);

    if (!window)
    {
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return -1;
    }
    float main_scale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
    glViewport(0, 0, WIDTH, HEIGHT);

    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, cursor_position_callback);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();

    // Setup scaling
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(main_scale);        // Bake a fixed style scale. (until we have a solution for dynamic style scaling, changing this requires resetting Style + calling this again)
    style.FontScaleDpi = main_scale;

    // Setup Platform/Renderer backends
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init();

    Shader shader("vertexShader.glsl", "fragmentShader.glsl");

    // --- Setup VAO/VBO ONCE ---
    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, 3 * sizeof(glm::vec2), NULL, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(glm::vec2), (void*)0);
    // ---------------------------

    glm::mat4 proj = glm::ortho(0.0f, (float)WIDTH, 0.0f, (float)HEIGHT);

    shader.use();
    shader.set4Matrix("uProjection", proj);

    int pointNo = 0;
    std::vector<glm::vec2> hermSpline, cubicBezeir;

    bool paused = false, loop = false, hidePoints = false;
    float incr = 0.01f;

    std::string drawMode = "Bezier";

    double lastTime = glfwGetTime();

    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();

        glClear(GL_COLOR_BUFFER_BIT);
        glClearColor(0.12f, 0.12f, 0.12f, 1.0f);

        Curves *bc = new BezeirCurves(allPoints, vbo, shader, glm::vec3(1.0f, .5f, .3f));
        Curves *cc = new CatmullRom(allPoints, vbo, shader, glm::vec3(1.0f, .3f, .5f));
        Curves* bsc = new BSplines(allPoints, vbo, shader, glm::vec3(.3f, .5f, .2f));

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Restart");
        ImGui::Text("Resart window");
        if (ImGui::Button("Restart the lines"))
        {
            t = 0.0f;
            pointNo = 0;
            allPoints.clear();
        }
        ImGui::Checkbox("Pause", &paused);
        ImGui::Checkbox("Loop", &loop);
        ImGui::Checkbox("Hide Points", &hidePoints);
        ImGui::SliderFloat("Speed", &incr, 0.0f, 1.0f);
        ImGui::End();

        ImGui::Begin("Mode");

        // Show current drawMode
        ImGui::Text("Mode: %s", drawMode.c_str());

        if (ImGui::Button("Bezier Curves"))
            drawMode = "Bezier";   

        if (ImGui::Button("Hermite Curves"))
            drawMode = "Hermite";

        if (ImGui::Button("B-Spline Curves"))
            drawMode = "BSpline";

        ImGui::End();

        shader.use();
        glBindVertexArray(vao);

        if(!hidePoints)
            renderPoints(allPoints, vbo, shader, glm::vec3(1.0f, 1.0f, 1.0f));


        if (drawMode == "Hermite")
            cc->draw();
        else if (drawMode == "Bezier")
            bc->draw();
        else if (drawMode == "BSpline")
            bsc->draw();

        // --- compute dt ---
        double currentTime = glfwGetTime();
        float dt = (float)(currentTime - lastTime);
        lastTime = currentTime;

        if(!paused)
            incrementT(incr * dt, loop);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }
    
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwTerminate();
    return 0;
}
