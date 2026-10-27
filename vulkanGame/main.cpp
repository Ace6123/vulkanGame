#include "renderer.h"

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/hash.hpp>

#include <GLFW/glfw3.h>

#include <vector>

#include <fstream>

constexpr uint32_t WIDTH = 640;
constexpr uint32_t HEIGHT = 480;

class game {
public:
	void run() {
		glfwInit();

		Renderer = new renderer();

		GLFWmonitor* monitor = glfwGetPrimaryMonitor();

		const GLFWvidmode* mode = glfwGetVideoMode(monitor);


		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
		glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
		glfwWindowHint(GLFW_RED_BITS, mode->redBits);
		glfwWindowHint(GLFW_GREEN_BITS, mode->greenBits);
		glfwWindowHint(GLFW_BLUE_BITS, mode->blueBits);
		glfwWindowHint(GLFW_REFRESH_RATE, mode->refreshRate);

		window = glfwCreateWindow(WIDTH, HEIGHT, "My vulkan game", nullptr, nullptr);
		glfwSetWindowUserPointer(window, Renderer);
		glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);

		if (glfwRawMouseMotionSupported()) {
			glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
		}
		else {
			throw std::runtime_error("your computer does not support raw mouse data");
		}


		Renderer->setWindow(window);

		Renderer->initVulkan();

		std::cout << Renderer->getDeviceName() << std::endl;

		mainLoop();

		Renderer->cleanup();

		glfwDestroyWindow(window);

		glfwTerminate();

		delete Renderer;
	}

	static void framebufferResizeCallback(GLFWwindow* window, int width, int height) {
		auto app = reinterpret_cast<renderer*>(glfwGetWindowUserPointer(window));
		app->frameBufferResized = true;
	}

	
private:
	GLFWwindow* window{ nullptr };
	renderer* Renderer{};

	glm::vec3 cameraPos{ 2.0f, 2.0f, 2.0f };
	glm::vec3 cameraFront{ glm::normalize(glm::vec3(0.0f, 0.0f, 0.0f) - cameraPos) };
	glm::vec3 cameraUp{ 0.0f, 1.0f, 0.0f };
	float cameraSpeed = 0.001f;
	float yaw = glm::radians(-135.0f);
	float pitch = glm::radians(-25.264f);
	float mouseSensitivity = 0.0025f;
	bool firstMouseInput{ true };

	double oldCursorPosX{ 0.0 };
	double oldCursorPosY{ 0.0 };

	bool screenEscaped{ true };
	bool escapeKeyPressed{ false };

	bool fullScreened{ false };
	bool fullScreenKeyHeld{ false };
	int lastX{ 0 };
	int lastY{ 0 };
	int lastW{ 0 };
	int lastH{ 0 };

	UniformBufferObject ubo{};

	void mainLoop() {
		while (!glfwWindowShouldClose(window)) {
			glfwPollEvents();

			if (glfwGetKey(window, GLFW_KEY_F11) == GLFW_PRESS and not fullScreenKeyHeld) {
				fullScreenKeyHeld = true;
				GLFWmonitor* monitor = glfwGetPrimaryMonitor();

				const GLFWvidmode* mode = glfwGetVideoMode(monitor);

				if (not fullScreened) {
					glfwGetWindowSize(window, &lastW, &lastH);
					glfwGetWindowPos(window, &lastX, &lastY);
					glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
					fullScreened = true;
				}
				else {
					glfwSetWindowMonitor(window, nullptr, lastX, lastY, lastW, lastH, GLFW_DONT_CARE);
					fullScreened = false;
				}
			}

			if (glfwGetKey(window, GLFW_KEY_F11) == GLFW_RELEASE) {
				fullScreenKeyHeld = false;
			}

			if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS and !escapeKeyPressed) {
				if (not screenEscaped) {
					screenEscaped = not screenEscaped;
					glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
				}
				else {
					screenEscaped = not screenEscaped;
					glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
				}
				escapeKeyPressed = true;
			}

			if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_RELEASE) {
				escapeKeyPressed = false;
			}

			double newCursorPosX{ 0 };
			double newCursorPosY{ 0 };
			glfwGetCursorPos(window, &newCursorPosX, &newCursorPosY);

			if (!screenEscaped) {
				if (firstMouseInput) {
					oldCursorPosX = newCursorPosX;
					oldCursorPosY = newCursorPosY;
					firstMouseInput = false;
				}

				double deltaX = newCursorPosX - oldCursorPosX;
				double deltaZ = newCursorPosY - oldCursorPosY;
				oldCursorPosX = newCursorPosX;
				oldCursorPosY = newCursorPosY;

				yaw -= static_cast<float>(deltaX) * mouseSensitivity;
				pitch -= static_cast<float>(deltaZ) * mouseSensitivity;

				float pitchLimit = glm::radians(89.0f);
				pitch = glm::clamp(pitch, -pitchLimit, pitchLimit);
				glm::vec3 newFront{};
				newFront.x = cos(pitch) * sin(yaw);
				newFront.y = sin(pitch);
				newFront.z = cos(pitch) * cos(yaw);
				cameraFront = glm::normalize(newFront);
			}
			else {
				firstMouseInput = true;
			}

			glm::vec3 right = glm::normalize(glm::cross(cameraFront, cameraUp));
			right.y = 0.0f;
			glm::vec3 forwards = cameraFront;
			forwards.y = 0.0f;
			forwards = glm::normalize(forwards);

			if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS and not screenEscaped) {
				cameraPos += forwards * cameraSpeed;
			}
			if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS and not screenEscaped) {
				cameraPos -= forwards * cameraSpeed;
			}
			if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS and not screenEscaped) {
				cameraPos -= right * cameraSpeed;
			}
			if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS and not screenEscaped) {
				cameraPos += right * cameraSpeed;
			}
			if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS and not screenEscaped) {
				cameraPos += cameraUp * cameraSpeed;
			}
			if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS and not screenEscaped) {
				cameraPos -= cameraUp * cameraSpeed;
			}


			oldCursorPosX = newCursorPosX;
			oldCursorPosY = newCursorPosY;

			ubo.model = glm::mat4(1.0f);
			ubo.view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
			ubo.proj = glm::perspective(glm::radians(45.0f), static_cast<float>(Renderer->getSwapChainExtent().width) / static_cast<float>(Renderer->getSwapChainExtent().height), 0.1f, 10000000000000000.0f);
			ubo.proj[1][1] *= -1;
			ubo.normalMatrix = glm::transpose(glm::inverse(ubo.model));

			glm::vec3 dir = glm::normalize(glm::vec3(-cameraFront.x, -cameraFront.y, -cameraFront.z));
			ubo.lightDir = glm::vec4(dir, 0.0f);
			Renderer->drawFrame(ubo);
		}
	}

	void reapplyInputCapture() {
		if (!screenEscaped) {
			glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
			if (glfwRawMouseMotionSupported()) {
				glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
			}
			else {
				throw std::runtime_error("your computer does not support raw mouse data");
			}
			firstMouseInput = true;
		}
	}
};

int main() {
	game app;
	try {
		app.run();
	}
	catch (const std::exception& e) {
		std::cerr << e.what() << std::endl;
		std::ofstream errorFile{};
		errorFile << e.what();
		errorFile.close();
		std::cin.get();
		return EXIT_FAILURE;
	}
	return EXIT_SUCCESS;
}