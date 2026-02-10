/**
 * Basic OpenGL 3.3 renderer that draws a triangle and two line segments.
 *
 * Initialization order matters:
 *   1. GLFW  – creates a window and an OpenGL context
 *   2. GLEW  – loads OpenGL function pointers (must happen *after* a context exists)
 *   3. Geometry & shaders – uploaded to the GPU before the render loop starts
 */

#include <iostream>
#include <memory>
#include <string.h>
// GLEW_STATIC must be defined before including glew.h when linking against the
// static GLEW library; otherwise the linker will look for DLL-exported symbols.
#define GLEW_STATIC
#include "GL/glew.h"
#include <GLFW/glfw3.h>
#include <glm/mat4x4.hpp>
#include "hello.h"

const GLint WIDTH = 800, HEIGHT = 600;

// Triangle GPU handles
GLuint VBO, VAO, shader;

// Line GPU handles (separate VAO/VBO so each primitive can be drawn independently)
GLuint VBOLine, VAOLine, shaderLine;

// ---------------------------------------------------------------------------
// Shaders (GLSL 3.30, core profile)
// ---------------------------------------------------------------------------

// Vertex shader: transforms incoming vertex positions.
// NOTE: `pos1` at location 2 is declared but never read — it can safely be removed.
// The 0.4 scale factor shrinks all geometry to 40% of clip-space, keeping it
// centred and visible regardless of the vertex coordinates used below.
static const char* vShader = "                                                \n\
#version 330                                                                  \n\
                                                                              \n\
layout (location = 1) in vec3 pos;	layout (location = 2) in vec3 pos1;		  \n\
                                                                              \n\
void main()                                                                   \n\
{                                                                             \n\
    gl_Position = vec4(0.4 * pos.x, 0.4 * pos.y, pos.z, 1.0);				  \n\
}";

// Fragment shader: outputs a flat colour for every fragment.
// The colour comes from a uniform so it can be changed per-draw-call from C++.
static const char* fShader = "                                                \n\
#version 330                                                                  \n\
                                                                              \n\
uniform vec4 uColor;  // Color passed as a uniform								\n\
out vec4 colour;                                                               \n\
                                                                              \n\
void main()                                                                   \n\
{                                                                             \n\
    colour = uColor;                                         \n\
}";

// ---------------------------------------------------------------------------
// Geometry setup helpers
// ---------------------------------------------------------------------------

// Uploads a small triangle (±0.2 in clip-space) to the GPU.
// After the 0.4x vertex-shader scale this becomes ±0.08 on screen.
void CreateTriangle()
{
	GLfloat vertices[] = {
		-0.20f, -0.20f, 0.0f,
		0.20f, -0.20f, 0.0f,
		0.0f, 0.20f, 0.0f
	};

	// VAO stores the vertex format + VBO binding so we can restore it with a
	// single glBindVertexArray call at draw time.
	glGenVertexArrays(1, &VAO);
	glBindVertexArray(VAO);

	// VBO holds the raw vertex data on the GPU.
	glGenBuffers(1, &VBO);
	glBindBuffer(GL_ARRAY_BUFFER, VBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

	// Attribute location 1 matches "layout (location = 1) in vec3 pos" in the
	// vertex shader.  Stride 0 = tightly packed (equivalent to 3 * sizeof(GLfloat)).
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0);
	glEnableVertexAttribArray(1);

	// Unbind to prevent accidental modification elsewhere.
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glBindVertexArray(0);
}

// Uploads four vertices that form two separate line segments (GL_LINES draws
// each consecutive pair as an independent line).
//   Line 1: vertices[0] -> vertices[1]   (bottom-left to bottom-right, off-screen)
//   Line 2: vertices[2] -> vertices[3]   (top-centre to mid-left)
// NOTE: vertex[1].y = -2.0 is outside clip-space [-1,1], so Line 1 will be
// clipped by the GPU — only the visible portion is rasterised.
void CreateLine()
{
	GLfloat vertices[] = {
		-1.0f, -1.0f, 0.0f,
		1.0f, -2.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		-0.8f, 0.0f, 0.0f
	};

	glGenVertexArrays(1, &VAOLine);
	glBindVertexArray(VAOLine);

	glGenBuffers(1, &VBOLine);
	glBindBuffer(GL_ARRAY_BUFFER, VBOLine);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0);
	glEnableVertexAttribArray(1);

	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glBindVertexArray(0);
}

// ---------------------------------------------------------------------------
// Shader compilation / linking
// ---------------------------------------------------------------------------

// Compiles a single shader stage and attaches it to `theProgram`.
// On failure the GL info log is printed but execution continues — the
// subsequent link step will also fail and report the root cause.
void AddShader(GLuint theProgram, const char* shaderCode, GLenum shaderType)
{
	GLuint theShader = glCreateShader(shaderType);

	const GLchar* theCode[1];
	theCode[0] = shaderCode;

	GLint codeLength[1];
	codeLength[0] = strlen(shaderCode);

	glShaderSource(theShader, 1, theCode, codeLength);
	glCompileShader(theShader);

	GLint result = 0;
	GLchar eLog[1024] = { 0 };

	glGetShaderiv(theShader, GL_COMPILE_STATUS, &result);
	if (!result)
	{
		glGetShaderInfoLog(theShader, 1024, NULL, eLog);
		fprintf(stderr, "Error compiling the %d shader: '%s'\n", shaderType, eLog);
		return;
	}

	glAttachShader(theProgram, theShader);
}

// Creates a shader program, attaches vertex + fragment stages, links, and
// validates.  The resulting program handle is stored in the global `shader`.
void CompileShaders()
{
	shader = glCreateProgram();

	if (!shader)
	{
		printf("Failed to create shader\n");
		return;
	}

	AddShader(shader, vShader, GL_VERTEX_SHADER);
	AddShader(shader, fShader, GL_FRAGMENT_SHADER);

	GLint result = 0;
	GLchar eLog[1024] = { 0 };

	// Linking resolves cross-stage references (e.g. vertex outputs → fragment inputs).
	glLinkProgram(shader);
	glGetProgramiv(shader, GL_LINK_STATUS, &result);
	if (!result)
	{
		glGetProgramInfoLog(shader, sizeof(eLog), NULL, eLog);
		printf("Error linking program: '%s'\n", eLog);
		return;
	}

	// Validation checks the program against the current GL state.  Useful for
	// debugging, but can be removed in release builds.
	glValidateProgram(shader);
	glGetProgramiv(shader, GL_VALIDATE_STATUS, &result);
	if (!result)
	{
		glGetProgramInfoLog(shader, sizeof(eLog), NULL, eLog);
		printf("Error validating program: '%s'\n", eLog);
		return;
	}

}

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------

int main(int, char**) {
    std::string helloJim = generateHelloString("Jim");
    std::cout << helloJim << std::endl;

    // --- GLFW init ---
	if (!glfwInit())
	{
		printf("GLFW initialisation failed!");
		glfwTerminate();
		return 1;
	}

	// Request an OpenGL 3.3 core-profile context (no deprecated fixed-function API).
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	// Forward compat is required on macOS to get a 3.3 context.
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

	GLFWwindow *mainWindow = glfwCreateWindow(WIDTH, HEIGHT, "Test Window", NULL, NULL);
	if (!mainWindow)
	{
		printf("GLFW window creation failed!");
		glfwTerminate();
		return 1;
	}

	// The framebuffer size may differ from the window size on HiDPI displays.
	int bufferWidth, bufferHeight;
	glfwGetFramebufferSize(mainWindow, &bufferWidth, &bufferHeight);

	// Make this window's context current so subsequent GL calls target it.
	glfwMakeContextCurrent(mainWindow);

	// glewExperimental enables access to modern GL extensions that GLEW's
	// default extension-string parsing might miss.
	glewExperimental = GL_TRUE;

	if (glewInit() != GLEW_OK)
	{
		printf("GLEW initialisation failed!");
		glfwDestroyWindow(mainWindow);
		glfwTerminate();
		return 1;
	}

	// Map the full framebuffer to the OpenGL viewport.
	glViewport(0, 0, bufferWidth, bufferHeight);

	// Upload geometry and compile shaders *before* entering the render loop.
	CreateTriangle();
	CreateLine();
	CompileShaders();

	// --- Render loop ---
	while (!glfwWindowShouldClose(mainWindow))
	{
		glfwPollEvents();

		// Clear to black each frame.
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);

		glUseProgram(shader);

		// Set the draw colour via uniform.
		// NOTE: alpha is 0.0 here — this is fine because blending is disabled by
		// default, so alpha is ignored.  Set to 1.0 if you enable blending later.
		GLint colorLocation = glGetUniformLocation(shader, "uColor");
		if (colorLocation != -1)
		{
			glUniform4f(colorLocation, 1.0f, 0.0f, 0.0f, 0.0f);  // Red color (RGBA)
		}
		else
		{
			std::cerr << "Error: Unable to locate uniform variable 'uColor'\n";
		}

		// Draw lines first (behind), then triangle (on top).
		glBindVertexArray(VAOLine);
		glDrawArrays(GL_LINES, 0, 2);   // Line 1: vertices 0-1
		glDrawArrays(GL_LINES, 2, 2);   // Line 2: vertices 2-3
		glBindVertexArray(VAO);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glBindVertexArray(0);

		glUseProgram(0);

		// Swap front/back buffers to present the rendered frame.
		glfwSwapBuffers(mainWindow);
	}

    return 0;
}
