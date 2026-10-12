#include "renderer.h"

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/hash.hpp>

#include <GLFW/glfw3.h>

#include <vector>

constexpr uint32_t WIDTH = 640;
constexpr uint32_t HEIGHT = 400;

class game {
public:
	void run() {
		glfwInit();

		Renderer = new renderer();

		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
		glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

		window = glfwCreateWindow(WIDTH, HEIGHT, "My vulkan game", nullptr, nullptr);
		glfwSetWindowUserPointer(window, Renderer);
		glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);

		if (glfwRawMouseMotionSupported()) {
			glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
		}
		else {
			throw std::runtime_error("your computer does not support raw mouse data");
		}

		glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

		GLFWmonitor* primary = glfwGetPrimaryMonitor();

		int width, height;

		glfwGetMonitorPhysicalSize(primary, &width, &height);

		glfwSetWindowMonitor(window, primary, 0, 0, width, height, GLFW_DONT_CARE);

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
	glm::vec3 cameraUp{ 0.0f, 0.0f, 1.0f };
	float cameraSpeed = 0.001f;
	float yaw = glm::radians(-135.0f);
	float pitch = glm::radians(-25.264f);
	float mouseSensitivity = 0.0025f;
	bool firstMouseInput{ true };

	double oldCursorPosX{ 0.0 };
	double oldCursorPosY{ 0.0 };

	bool screenEscaped{ false };
	bool escapeKeyPressed{ false };

	void mainLoop() {
		while (!glfwWindowShouldClose(window)) {
			glfwPollEvents();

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
				double deltaY = newCursorPosY - oldCursorPosY;
				oldCursorPosX = newCursorPosX;
				oldCursorPosY = newCursorPosY;

				yaw -= static_cast<float>(deltaX) * mouseSensitivity;
				pitch -= static_cast<float>(deltaY) * mouseSensitivity;

				float pitchLimit = glm::radians(89.0f);
				pitch = glm::clamp(pitch, -pitchLimit, pitchLimit);
				glm::vec3 newFront{};
				newFront.x = cos(pitch) * cos(yaw);
				newFront.y = cos(pitch) * sin(yaw);
				newFront.z = sin(pitch);
				cameraFront = glm::normalize(newFront);
			}
			else {
				firstMouseInput = true;
			}

			glm::vec3 right = glm::normalize(glm::cross(cameraFront, cameraUp));
			right.z = 0.0f;
			glm::vec3 forwards = cameraFront;
			forwards.z = 0.0f;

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

			oldCursorPosX = newCursorPosX;
			oldCursorPosY = newCursorPosY;
			Renderer->drawFrame(cameraPos, cameraFront, cameraUp);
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
	app.run();
	return 0;
}