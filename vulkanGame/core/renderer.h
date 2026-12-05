#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>
#include <filesystem>
#include <unordered_map>
#include <map>
#include <functional>
#include <cstdarg>

#define RENDERER_SERVERITY_INFO 0
#define RENDERER_SERVERITY_WARN 1
#define RENDERER_SERVERITY_ERROR 2

constexpr int MAX_OBJECTS = 3;

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/hash.hpp>

#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#define VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS

#if defined(__INTELLISENSE__) || !defined(USE_CPP20_MOLDULES)
#include <vulkan/vulkan_raii.hpp>
#else
import vulkan_hpp
#endif

#define GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

static std::vector<char> readFile(const std::string& filename);

struct UniformBufferObject {
	glm::mat4 model;
	glm::mat4 view;
	glm::mat4 proj;
	glm::mat4 normalMatrix;
	glm::vec4 lightDir;
};

struct Vertex {
	glm::vec3 pos;
	glm::vec3 color;
	glm::vec2 texCoord;
	glm::vec3 normals;

	static vk::VertexInputBindingDescription getBindingDescription();

	static std::array<vk::VertexInputAttributeDescription, 4> getAttributeDescriptions();

	bool operator==(Vertex const& other) const;
};

namespace render {
	struct gameObject {
		glm::vec3 pos;
		glm::vec3 rot;
		glm::vec3 scale;

		std::filesystem::path objectPath{};
		std::filesystem::path texturePath{};

		std::vector<vk::raii::Buffer> uniformBuffers;
		std::vector<vk::raii::DeviceMemory> uniformBuffersMemory;
		std::vector<void*> uniformBuffersMapped;

		std::vector<vk::raii::DescriptorSet> descriptorSets;

		vk::raii::Buffer vertexBuffer{ nullptr };
		vk::raii::Buffer indexBuffer{ nullptr };

		std::vector<uint32_t> indices{};
		std::vector<Vertex> vertices{};

		vk::raii::DeviceMemory vertexBufferMemory{ nullptr };
		vk::raii::DeviceMemory indexBufferMemory{ nullptr };

		vk::raii::Image textureImage{ nullptr };
		vk::raii::DeviceMemory textureImageMemory{ nullptr };
		vk::raii::ImageView textureImageView{ nullptr };

		glm::mat4 getModelMatrix() const;


		bool loaded{};
	};
}

struct gameObject {
	glm::vec3 pos;
	glm::vec3 rot;
	glm::vec3 scale;

	glm::mat4 getModelMatrix() const;

	std::filesystem::path objectPath{};
	std::filesystem::path texturePath{};
	bool loaded{};
};

class renderer {
public:
	void cleanup();

	void setWindow(GLFWwindow* owindow);

	void initVulkan();

	void drawFrame(UniformBufferObject ubo);

	bool frameBufferResized{ false };

	renderer() = default;

	~renderer() = default;

	vk::ArrayWrapper1D<char, vk::MaxPhysicalDeviceNameSize> getDeviceName() const;

	vk::Extent2D getSwapChainExtent() const;

	void setVsync(bool Invsync);

	void addGameObject(gameObject& obj, std::string name);

	void setObject(std::string name, glm::vec3 irot, glm::vec3 ipos, glm::vec3 iscale);

	void transformObject(std::string name, glm::vec3 rot, glm::vec3 pos, glm::vec3 scale);

	void setLogger(std::function<void(std::string info, int severity)> logger);

private:
	void initWindow();

	static void framebufferResizeCallback(GLFWwindow* window, int width, int height);

	void loadModel();

	void loadObjectModel(render::gameObject& obj);

	vk::Format findDepthFormat();

	vk::Format findSupportedFormat(const std::vector<vk::Format>& candidates, vk::ImageTiling tiling, vk::FormatFeatureFlags features);

	void createDepthResources();

	void createObjectTextureImageView(render::gameObject& obj);

	void createTextureSampler();

	void createTextureImageView();

	void copyBufferToImage(vk::raii::CommandBuffer& commandBuffer, const vk::raii::Buffer& buffer, vk::raii::Image& image, uint32_t width, uint32_t height);

	void transitionImageLayout(vk::raii::CommandBuffer& commandBuffer, const vk::raii::Image& image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout, uint32_t mipLevels);

	vk::raii::CommandBuffer beginSingleTimeCommands();

	void endSingleTimeCommands(vk::raii::CommandBuffer&& commandBuffer);

	void createTextureImage();

	void createObjectTextureImage(render::gameObject& obj);

	std::pair<vk::raii::Image, vk::raii::DeviceMemory> createImage(uint32_t width, uint32_t height, uint32_t mipLevels, vk::SampleCountFlagBits numSamples, vk::Format format, vk::ImageTiling tiling, vk::ImageUsageFlags usage, vk::MemoryPropertyFlags properties);

	void createDescriptorSets();

	void recreateDescriptorSets();

	void createDescriptorPool();

	void createUniformBuffers();

	void createDescriptorSetLayout();

	void createObjectIndexBuffer(render::gameObject& obj);

	void createIndexBuffer();

	void recordCommandBuffer(uint32_t imageIndex);

	std::pair<vk::raii::Buffer, vk::raii::DeviceMemory> createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties);

	uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties);

	void createObjectVertexBuffer(render::gameObject& obj);

	void createVertexBuffer();

	void copyBuffer(vk::raii::Buffer& srcBuffer, vk::raii::Buffer& dstBuffer, vk::DeviceSize size);

	void cleanupSwapChain();

	void recreateSwapChain();

	void createSyncObjects();

	void transition_image_layout(
		vk::Image               image,
		vk::ImageLayout         old_layout,
		vk::ImageLayout         new_layout,
		vk::AccessFlags2        src_access_mask,
		vk::AccessFlags2        dst_access_mask,
		vk::PipelineStageFlags2 src_stage_mask,
		vk::PipelineStageFlags2 dst_stage_mask,
		vk::ImageAspectFlags image_aspect_flags);

	void createCommandBuffer();

	void createCommandPool();

	void createGraphicsPipeline();

	[[nodiscard]] vk::raii::ShaderModule createShaderModule(const std::vector<char>& code) const;

	void createImageViews();

	vk::raii::ImageView createImageView(vk::Image const& image, vk::Format format, vk::ImageAspectFlagBits aspectFlags, uint32_t mipLevels);

	void createSwapChain();

	void createSurface();

	void createLogicalDevice();

	void pickPhysicalDevice();

	bool isDeviceSuitable(vk::raii::PhysicalDevice const& physicalDevice);

	void setupDebugMessenger();

	void mainLoop();

	void updateUniformBuffer(uint32_t currentImage, UniformBufferObject& ubo);

	void createInstance();

	std::vector<const char*> getRequiredInstanceExtensions();

	vk::SurfaceFormatKHR chooseSwapSurfaceFormat(std::vector<vk::SurfaceFormatKHR> const& availableFormats);

	vk::PresentModeKHR chooseSwapPresentMode(std::vector<vk::PresentModeKHR> const& availablePresentModes);

	vk::Extent2D chooseSwapExtent(vk::SurfaceCapabilitiesKHR const& capabilities);

	uint32_t chooseSwapMinImageCount(vk::SurfaceCapabilitiesKHR const& surfaceCapabilities);

	static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT serverity,
		vk::DebugUtilsMessageTypeFlagsEXT type,
		const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData,
		void* pUserData);

	void generateMipmaps(vk::raii::CommandBuffer& commandBuffer, vk::raii::Image& image, vk::Format imageFormat, int32_t texWidth, int32_t texHeight, uint32_t mipLevels);

	vk::SampleCountFlagBits getMaxUsableSampleCount();

	void createColorResources();

	void INFO_MSG(const char* format, ...);
	void ERROR_MSG(const char* format, ...);
	void WARN_MSG(const char* format, ...);

	std::function<void(std::string, int severity)> logger{};

private:
	std::vector<std::filesystem::path> modelsToload{};
	std::vector<std::filesystem::path> texturesToLoad{};
	std::vector<const char*> requiredDeviceExtension = { vk::KHRSwapchainExtensionName };

	GLFWwindow* window{ nullptr };

	vk::raii::Context context{};
	vk::raii::Instance instance{ nullptr };
	vk::raii::DebugUtilsMessengerEXT debugMessenger{ nullptr };
	vk::raii::SurfaceKHR surface{ nullptr };

	vk::raii::PhysicalDevice physicalDevice{ nullptr };
	vk::raii::Device device{ nullptr };

	uint32_t queueIndex = ~0;
	uint32_t frameIndex{ 0 };

	vk::raii::Queue queue{ nullptr };

	vk::raii::SwapchainKHR swapChain{ nullptr };
	std::vector<vk::Image> swapChainImages{};
	vk::SurfaceFormatKHR swapChainSurfaceFormat{};
	vk::Extent2D swapChainExtent{};
	std::vector<vk::raii::ImageView> swapChainImageViews{};

	vk::raii::DescriptorSetLayout descriptorSetLayout{ nullptr };
	vk::raii::PipelineLayout pipelineLayout{ nullptr };
	vk::raii::Pipeline graphicsPipeline{ nullptr };

	vk::raii::CommandPool commandPool{ nullptr };
	std::vector<vk::raii::CommandBuffer> commandBuffers{};

	std::vector<vk::raii::Semaphore> presentCompleteSemaphores{};
	std::vector<vk::raii::Semaphore> renderFinishedSemaphores{};
	std::vector<vk::raii::Fence> inFlightFences{};

	//vk::raii::Buffer vertexBuffer{ nullptr };
	//vk::raii::DeviceMemory vertexBufferMemory{ nullptr };
	//vk::raii::Buffer indexBuffer{ nullptr };
	//vk::raii::DeviceMemory indexBufferMemory{ nullptr };

	std::vector<vk::raii::Buffer> uniformBuffers{};
	std::vector<vk::raii::DeviceMemory> uniformBuffersMemory{};
	std::vector<void*> uniformBuffersMapped{};

	vk::raii::DescriptorPool descriptorPool{ nullptr };
	std::vector<vk::raii::DescriptorSet> descriptorSets{};

	//vk::raii::Image textureImage{ nullptr };
	//vk::raii::DeviceMemory textureImageMemory{ nullptr };
	//vk::raii::ImageView textureImageView{ nullptr };
	vk::raii::Sampler textureSampler{ nullptr };

	vk::raii::Image depthImage{ nullptr };
	vk::raii::DeviceMemory depthImageMemory{ nullptr };
	vk::raii::ImageView depthImageView{ nullptr };

	//std::vector<Vertex> vertices{};

	//std::vector<uint32_t> indices{};

	vk::ArrayWrapper1D<char, vk::MaxPhysicalDeviceNameSize> deviceName;

	uint32_t mipLevels{ 1 };

	vk::SampleCountFlagBits msaaSamples{ vk::SampleCountFlagBits::e1 };

	vk::raii::Image colorImage{ nullptr };
	vk::raii::DeviceMemory colorImageMemory{ nullptr };
	vk::raii::ImageView colorImageView{ nullptr };

	std::vector<render::gameObject> gameObjects{};
	std::map<std::string, uint32_t> gameObjectKeys{};

	bool vsync{ true };
	bool vulkanInited{ false };

	bool loggingEnabled{ false };
};
