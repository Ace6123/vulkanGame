#include "renderer.h"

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
#include <sstream>

namespace stbi {
	#define STB_IMAGE_IMPLEMENTATION
	#include <stb_image.h> 
}

#define TINYOBJLOADER_DISABLE_FAST_FLOAT
#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

namespace std {
	template<> struct hash<vlkrd::Vertex> {
		size_t operator()(vlkrd::Vertex const& vertex) const {
			return ((hash<glm::vec3>()(vertex.pos) ^ (hash<glm::vec3>()(vertex.color) << 1)) >> 1) ^ (hash<glm::vec2>()(vertex.texCoord) << 1);
		}
	};
}

namespace vlkrd {
	const int RENDERER_SERVERITY_INFO = 0;
	const int RENDERER_SERVERITY_WARN = 1;
	const int RENDERER_SERVERITY_ERROR = 2;

	constexpr uint32_t WIDTH = 640;
	constexpr uint32_t HEIGHT = 400;

	const std::vector<char const*> validationLayers = {
		"VK_LAYER_KHRONOS_validation"
	};

	#ifdef NDEBUG
	constexpr bool enableValidationLayers = false;
	#else
	constexpr bool enableValidationLayers = true;
	#endif

	static constexpr int MAX_FRAMES_IN_FLIGHT = 2;

	std::function<void(std::string, int severity)> logger{};

	bool loggingEnabled{ false };

	//static class logBuf {
	//public:
	//	logBuf() = default;
	//	~logBuf() = default;
	//	using Callback = std::function<void(const std::string&)>;
	//	explicit logBuf(Callback cb) : callback_(std::move(cb)) {}
	//	std::basic_ostream<char>& operator<<(std::string thing) {
	//		if (thing == std::endl) {

	//		}
	//		callback_(thing);
	//		return stream_ << thing;
	//	}
	//private:
	//	std::streambuf* streambuf_;
	//	std::basic_ostream<char, std::char_traits<char>> stream_{ streambuf_ };
	//	Callback callback_;
	//};

	static class mybuf : public std::stringbuf {
	public:
		using Callback = std::function<void(const std::string&)>;
		explicit mybuf(Callback cb) : callback_(std::move(cb)) {}

	protected:
		int sync() override {
			if (callback_) {
				callback_(str());
				str("");
			}
			return std::stringbuf::sync();
		}

	private:
		Callback callback_;
	};

	mybuf error([](const std::string& thing) {
		logger(thing, RENDERER_SERVERITY_ERROR);
		});

	mybuf warn([](const std::string& thing) {
		logger(thing, RENDERER_SERVERITY_WARN);
		});

	mybuf info([](const std::string& thing) {
		logger(thing, RENDERER_SERVERITY_INFO);
		});

	std::ostream errorBuf(&error);
	std::ostream warnBuf(&warn);
	std::ostream infoBuf(&info);

	static std::vector<char> readFile(const std::string& filename) {
		std::ifstream file(filename, std::ios::ate | std::ios::binary);

		if (!file.is_open()) {
			throw std::runtime_error("failed to open file!" + filename);
		}

		std::vector<char> buffer(file.tellg());

		file.seekg(0, std::ios::beg);
		file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
	
		file.close();

		return buffer;
	}

	glm::mat4 gameObject::getModelMatrix() const {
		glm::mat4 model = glm::mat4(1.0f);
		model = glm::translate(model, pos);
		model = glm::rotate(model, rot.x, glm::vec3(1.0f, 0.0f, 0.0f));
		model = glm::rotate(model, rot.y, glm::vec3(0.0f, 1.0f, 0.0f));
		model = glm::rotate(model, rot.z, glm::vec3(0.0f, 0.0f, 1.0f));
		model = glm::scale(model, scale);
		return model;
	}

	namespace render {
		glm::mat4 gameObject::getModelMatrix() const {
			glm::mat4 model = glm::mat4(1.0f);
			model = glm::translate(model, pos);
			model = glm::rotate(model, rot.x, glm::vec3(1.0f, 0.0f, 0.0f));
			model = glm::rotate(model, rot.y, glm::vec3(0.0f, 1.0f, 0.0f));
			model = glm::rotate(model, rot.z, glm::vec3(0.0f, 0.0f, 1.0f));
			model = glm::scale(model, scale);
			return model;
		}
	}

	vk::VertexInputBindingDescription Vertex::getBindingDescription() {
		return { 0, sizeof(Vertex), vk::VertexInputRate::eVertex };
	}

	std::array<vk::VertexInputAttributeDescription, 4> Vertex::getAttributeDescriptions()
	{
		return {
			vk::VertexInputAttributeDescription(0, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, pos)),
			vk::VertexInputAttributeDescription(1, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, color)),
			vk::VertexInputAttributeDescription(2, 0, vk::Format::eR32G32Sfloat, offsetof(Vertex, texCoord)),
			vk::VertexInputAttributeDescription(3, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, normals))
		};
	}

		bool Vertex::operator==(Vertex const& other) const {
			return pos == other.pos and color == other.color and texCoord == other.texCoord;
		}



	void renderer::addGameObject(gameObject& obj, std::string name) {
		render::gameObject obj2{
			.pos = obj.pos,
			.rot = obj.rot,
			.scale = obj.scale,
			.objectPath = obj.objectPath,
			.texturePath = obj.texturePath
		};

		if (not vulkanInited) {
			gameObjectKeys[name] = gameObjects.size();
			gameObjects.emplace_back(std::move(obj2));
			return;
		}

		obj2.uniformBuffers.clear();
		obj2.uniformBuffersMapped.clear();
		obj2.uniformBuffersMemory.clear();


		for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
			vk::DeviceSize bufferSize = sizeof(UniformBufferObject);
			auto [buffer, bufferMem] = createBuffer(bufferSize, vk::BufferUsageFlagBits::eUniformBuffer,
				vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
			obj2.uniformBuffers.emplace_back(std::move(buffer));
			obj2.uniformBuffersMemory.emplace_back(std::move(bufferMem));
			obj2.uniformBuffersMapped.emplace_back(obj2.uniformBuffersMemory[i].mapMemory(0, bufferSize));
		}
		device.waitIdle();

		createObjectTextureImage(obj2);
		createObjectTextureImageView(obj2);
		loadObjectModel(obj2);
		createObjectVertexBuffer(obj2);
		createObjectIndexBuffer(obj2);

		gameObjectKeys[name] = gameObjects.size();
		gameObjects.emplace_back(std::move(obj2));
	
		recreateDescriptorSets();
	}

	void renderer::setObject(std::string name, glm::vec3 irot, glm::vec3 ipos, glm::vec3 iscale) {
		gameObjects.at(gameObjectKeys.at(name)).rot = irot;
		gameObjects.at(gameObjectKeys.at(name)).pos = ipos;
		gameObjects.at(gameObjectKeys.at(name)).scale = iscale;
	}

	void renderer::transformObject(std::string name, glm::vec3 irot, glm::vec3 ipos, glm::vec3 iscale) {
		auto& obj = gameObjects.at(gameObjectKeys.at(name));
		obj.rot += irot;
		obj.pos += ipos;
		obj.scale = glm::max(obj.scale + iscale, glm::vec3(0.0f));
	}

	void setLogger(std::function<void(std::string info, int severity)> inlogger) {
		loggingEnabled = true;
		logger = inlogger;
	}

	void renderer::cleanup() {
		device.waitIdle();

		for (auto& gameObject : gameObjects) {
			for (size_t i = 0; i < gameObject.uniformBuffersMemory.size(); i++) {
				if (gameObject.uniformBuffersMapped[i] != nullptr) {
					gameObject.uniformBuffersMemory[i].unmapMemory();
				}
			}

			gameObject.uniformBuffers.clear();
			gameObject.uniformBuffersMemory.clear();
			gameObject.uniformBuffersMapped.clear();
			gameObject.descriptorSets.clear();
		}

	
		cleanupSwapChain();
	}


	void renderer::setWindow(GLFWwindow* owindow) {
		window = owindow;
	}

	std::string renderer::readostream(std::ostream& stream) {
		std::streambuf* rdbuf = stream.rdbuf();
		char* buf;
		std::streamsize size = rdbuf->pubseekoff(0, std::ios::end);
		rdbuf->pubseekoff(0, std::ios::beg);
		buf = new char[size];
		rdbuf->sgetn(buf, size);
		return std::string(buf);
	}

	void renderer::initVulkan() {
		createInstance();
		setupDebugMessenger();
		createSurface();
		pickPhysicalDevice();
		createLogicalDevice();
		createSwapChain();
		createImageViews();
		createDescriptorSetLayout();
		createGraphicsPipeline();
		createCommandPool();
		createColorResources();
		createDepthResources();
		createTextureImage();
		createTextureImageView();
		createTextureSampler();
		loadModel();
		createVertexBuffer();
		createIndexBuffer();
		createUniformBuffers();
		createDescriptorPool();
		createDescriptorSets();
		createCommandBuffer();
		createSyncObjects();
		vulkanInited = true;
	}

	vk::Extent2D renderer::getSwapChainExtent() const {
		return swapChainExtent;
	}

	void renderer::drawFrame(UniformBufferObject ubo) {
		auto fenceResult = device.waitForFences(*inFlightFences[frameIndex], vk::True, UINT64_MAX);
		if (fenceResult != vk::Result::eSuccess) {
			throw std::runtime_error("failed to wait for fence!");
		}

		auto [result, imageIndex] = swapChain.acquireNextImage(UINT64_MAX, *presentCompleteSemaphores[frameIndex], nullptr);

		if (result == vk::Result::eErrorOutOfDateKHR) {
			recreateSwapChain();
			return;
		}
		if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR) {
			assert(result == vk::Result::eSuccess && result != vk::Result::eNotReady);
			throw std::runtime_error("failed to acquire swap chain image!");
		}

		updateUniformBuffer(frameIndex, ubo);

		device.resetFences(*inFlightFences[frameIndex]);

		commandBuffers[frameIndex].reset();
		recordCommandBuffer(imageIndex);

		vk::PipelineStageFlags waitDestinationStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
		const vk::SubmitInfo submitInfo{
			.waitSemaphoreCount = 1,
			.pWaitSemaphores = &*presentCompleteSemaphores[frameIndex],
			.pWaitDstStageMask = &waitDestinationStageMask,
			.commandBufferCount = 1,
			.pCommandBuffers = &*commandBuffers[frameIndex],
			.signalSemaphoreCount = 1,
			.pSignalSemaphores = &*renderFinishedSemaphores[imageIndex]
		};

		queue.submit(submitInfo, *inFlightFences[frameIndex]);

		const vk::PresentInfoKHR presentInfoKHR{
			.waitSemaphoreCount = 1,
			.pWaitSemaphores = &*renderFinishedSemaphores[imageIndex],
			.swapchainCount = 1,
			.pSwapchains = &*swapChain,
			.pImageIndices = &imageIndex
		};

		result = queue.presentKHR(presentInfoKHR);
		if ((result == vk::Result::eSuboptimalKHR) || (result == vk::Result::eErrorOutOfDateKHR) || frameBufferResized) {
			frameBufferResized = false;
			recreateSwapChain();
		}
		else {
			assert(result == vk::Result::eSuccess);
		}

		frameIndex = (frameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
	}

	void renderer::initWindow() {
		glfwInit();

		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
		glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

		window = glfwCreateWindow(WIDTH, HEIGHT, "My vulkan game", nullptr, nullptr);
		glfwSetWindowUserPointer(window, this);
		glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);
		if (glfwRawMouseMotionSupported()) {
			glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
		}
		else {
			throw std::runtime_error("your computer does not support raw mouse data");
		}
		glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
	}

	void renderer::framebufferResizeCallback(GLFWwindow* window, int width, int height) {
		auto app = reinterpret_cast<renderer*>(glfwGetWindowUserPointer(window));
		app->frameBufferResized = true;
	}

	void renderer::loadModel() {
		for (auto& gameObject : gameObjects) {
			loadObjectModel(gameObject);
		}
	}

	void renderer::loadObjectModel(render::gameObject& obj) {
		tinyobj::attrib_t attrib{};
		std::vector<tinyobj::shape_t> shapes{};
		std::vector<tinyobj::material_t> materials{};
		std::string warn{}, err{};


		std::string baseDir = obj.objectPath.parent_path().string();
		if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, obj.objectPath.string().c_str(), baseDir.c_str())) {
			throw std::runtime_error("error loading: " + obj.objectPath.string() + " warning: " + warn + ", error: " + err);
		}

		if (!warn.empty()) {
			std::cerr << "tinyobj warning: " << warn << std::endl;
		}

		std::unordered_map<Vertex, uint32_t> uniqueVertices{};

		for (auto const& shape : shapes) {
			size_t indexOffset{ 0 };
			for (auto const& index : shape.mesh.indices) {
				Vertex vertex{};

				vertex.pos = {
					attrib.vertices.at(3 * index.vertex_index + 0),
					attrib.vertices.at(3 * index.vertex_index + 1),
					attrib.vertices.at(3 * index.vertex_index + 2)
				};

				vertex.texCoord = {
					attrib.texcoords.at(2 * index.texcoord_index + 0),
					1.0f - attrib.texcoords.at(2 * index.texcoord_index + 1)
				};
				vertex.normals = {
					attrib.normals.at(3 * index.normal_index + 0),
					attrib.normals.at(3 * index.normal_index + 1),
					attrib.normals.at(3 * index.normal_index + 2),
				};

				vertex.color = { 1.0f, 1.0f, 1.0f };

				auto [it, inserted] = uniqueVertices.insert({ vertex, static_cast<uint32_t>(obj.vertices.size()) });
				if (inserted) {
					obj.vertices.push_back(vertex);
				}
				obj.indices.push_back(it->second);
			}
		}
	}

	vk::Format renderer::findDepthFormat() {
		return findSupportedFormat({ vk::Format::eD32Sfloat, vk::Format::eD32SfloatS8Uint, vk::Format::eD24UnormS8Uint },
			vk::ImageTiling::eOptimal,
			vk::FormatFeatureFlagBits::eDepthStencilAttachment);
	}

	vk::Format renderer::findSupportedFormat(const std::vector<vk::Format>& candidates, vk::ImageTiling tiling, vk::FormatFeatureFlags features) {
		for (const auto format : candidates) {
			vk::FormatProperties props = physicalDevice.getFormatProperties(format);
			if (((tiling == vk::ImageTiling::eLinear) and ((props.linearTilingFeatures & features) == features)) or
				((tiling == vk::ImageTiling::eOptimal) and ((props.optimalTilingFeatures & features) == features))) {
				return format;
			}
		}

		throw std::runtime_error("failed to find supported format!");
	}

	void renderer::createDepthResources() {
		vk::Format depthFormat = findDepthFormat();

		std::tie(depthImage, depthImageMemory) = createImage(swapChainExtent.width, swapChainExtent.height, 1, msaaSamples, depthFormat, vk::ImageTiling::eOptimal, vk::ImageUsageFlagBits::eDepthStencilAttachment, vk::MemoryPropertyFlagBits::eDeviceLocal);
		depthImageView = createImageView(depthImage, depthFormat, vk::ImageAspectFlagBits::eDepth, 1);
	}

	void renderer::createObjectTextureImageView(render::gameObject& obj) {
		obj.textureImageView = createImageView(*obj.textureImage, vk::Format::eR8G8B8A8Srgb, vk::ImageAspectFlagBits::eColor, mipLevels);
	}

	void renderer::createTextureImageView() {
		//textureImageView = createImageView(*textureImage, vk::Format::eR8G8B8A8Srgb, vk::ImageAspectFlagBits::eColor, mipLevels);
		for (auto& gameObject : gameObjects) {
			createObjectTextureImageView(gameObject);
		}
	}

	void renderer::copyBufferToImage(vk::raii::CommandBuffer& commandBuffer, const vk::raii::Buffer& buffer, vk::raii::Image& image, uint32_t width, uint32_t height) {
		vk::BufferImageCopy region{ .bufferOffset = 0,
							.bufferRowLength = 0,
							.bufferImageHeight = 0,
							.imageSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1},
							.imageOffset = {0, 0, 0},
							.imageExtent = {width, height, 1} };
		commandBuffer.copyBufferToImage(buffer, image, vk::ImageLayout::eTransferDstOptimal, region);
	}

	void renderer::transitionImageLayout(vk::raii::CommandBuffer& commandBuffer, const vk::raii::Image& image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout, uint32_t mipLevels) {
		vk::ImageMemoryBarrier barrier{
			.oldLayout = oldLayout,
			.newLayout = newLayout,
			.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
			.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
			.image = image,
			.subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = mipLevels, .layerCount = 1}
		};

		vk::PipelineStageFlags sourceStage{};
		vk::PipelineStageFlags destinationStage{};

		if (oldLayout == vk::ImageLayout::eUndefined and newLayout == vk::ImageLayout::eTransferDstOptimal) {
			barrier.srcAccessMask = {};
			barrier.dstAccessMask = vk::AccessFlagBits::eTransferWrite;

			sourceStage = vk::PipelineStageFlagBits::eTopOfPipe;
			destinationStage = vk::PipelineStageFlagBits::eTransfer;
		}
		else if (oldLayout == vk::ImageLayout::eTransferDstOptimal and newLayout == vk::ImageLayout::eShaderReadOnlyOptimal) {
			barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
			barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;

			sourceStage = vk::PipelineStageFlagBits::eTransfer;
			destinationStage = vk::PipelineStageFlagBits::eFragmentShader;
		}
		else {
			throw std::invalid_argument("unsupported layout transition!");
		}
		commandBuffer.pipelineBarrier(sourceStage, destinationStage, {}, {}, {}, barrier);
	}

	vk::raii::CommandBuffer renderer::beginSingleTimeCommands() {
		vk::CommandBufferAllocateInfo allocInfo{
			.commandPool = commandPool,
			.level = vk::CommandBufferLevel::ePrimary,
			.commandBufferCount = 1
		};
		vk::raii::CommandBuffer commandBuffer = std::move(vk::raii::CommandBuffers(device, allocInfo).front());

		vk::CommandBufferBeginInfo beginInfo{
			.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit
		};

		commandBuffer.begin(beginInfo);

		return std::move(commandBuffer);
	}

	void renderer::endSingleTimeCommands(vk::raii::CommandBuffer&& commandBuffer) {
		commandBuffer.end();

		vk::SubmitInfo submitInfo{
			.commandBufferCount = 1,
			.pCommandBuffers = &*commandBuffer
		};
		queue.submit(submitInfo, nullptr);
		queue.waitIdle();
	}

	void renderer::createTextureImage() {
		for (auto& gameObject : gameObjects) {
			createObjectTextureImage(gameObject);
		}
	}

	void renderer::createObjectTextureImage(render::gameObject& obj) {
		int texWidth{}, texHeight{}, texChannels{};
		infoBuf << "loading texture: " << std::filesystem::absolute(obj.texturePath).string().c_str() << std::flush;
		infoBuf << "exists?: " << (std::filesystem::exists(std::filesystem::absolute(obj.texturePath)) ? "yes" : "no") << std::flush;
		stbi::stbi_uc* pixels = stbi::stbi_load(obj.texturePath.string().c_str(), &texWidth, &texHeight, &texChannels, stbi::STBI_rgb_alpha);
		vk::DeviceSize imageSize = static_cast<vk::DeviceSize>(texWidth) * texHeight * 4;
		mipLevels = static_cast<uint32_t>(std::floor(std::log2(std::max(texWidth, texHeight)))) + 1;

		if (!pixels) {
			throw std::runtime_error("failed to find image");
		}

		auto [stagingBuffer, stagingBufferMemory] = createBuffer(imageSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
		void* data = stagingBufferMemory.mapMemory(0, imageSize);
		memcpy(data, pixels, imageSize);
		stagingBufferMemory.unmapMemory();

		stbi::stbi_image_free(pixels);

		std::tie(obj.textureImage, obj.textureImageMemory) = createImage(texWidth,
			texHeight,
			mipLevels,
			vk::SampleCountFlagBits::e1,
			vk::Format::eR8G8B8A8Srgb,
			vk::ImageTiling::eOptimal,
			vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled,
			vk::MemoryPropertyFlagBits::eDeviceLocal);

		vk::raii::CommandBuffer commandBuffer = beginSingleTimeCommands();
		transitionImageLayout(commandBuffer, obj.textureImage, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal, mipLevels);
		copyBufferToImage(commandBuffer, stagingBuffer, obj.textureImage, static_cast<uint32_t>(texWidth), static_cast<uint32_t>(texHeight));

		generateMipmaps(commandBuffer, obj.textureImage, vk::Format::eR8G8B8A8Srgb, texWidth, texHeight, mipLevels);
		endSingleTimeCommands(std::move(commandBuffer));
	}

	void renderer::createTextureSampler() {
		vk::PhysicalDeviceProperties properties = physicalDevice.getProperties();
		vk::SamplerCreateInfo samplerInfo{
			.magFilter = vk::Filter::eLinear,
			.minFilter = vk::Filter::eLinear,
			.mipmapMode = vk::SamplerMipmapMode::eLinear,
			.addressModeU = vk::SamplerAddressMode::eRepeat,
			.addressModeV = vk::SamplerAddressMode::eRepeat,
			.addressModeW = vk::SamplerAddressMode::eRepeat,
			.mipLodBias = 0.0f,
			.anisotropyEnable = vk::True,
			.maxAnisotropy = properties.limits.maxSamplerAnisotropy,
			.compareEnable = vk::False,
			.compareOp = vk::CompareOp::eAlways,
			.minLod = 0.0f,
			.maxLod = vk::LodClampNone
		};
		textureSampler = vk::raii::Sampler(device, samplerInfo);
	}

	void renderer::createColorResources() {
		vk::Format colorFormat = swapChainSurfaceFormat.format;

		std::tie(colorImage, colorImageMemory) = createImage(swapChainExtent.width,
			swapChainExtent.height,
			1,
			msaaSamples,
			colorFormat,
			vk::ImageTiling::eOptimal,
			vk::ImageUsageFlagBits::eTransientAttachment | vk::ImageUsageFlagBits::eColorAttachment,
			vk::MemoryPropertyFlagBits::eDeviceLocal);
		colorImageView = createImageView(colorImage, colorFormat, vk::ImageAspectFlagBits::eColor, 1);
	}

	void renderer::generateMipmaps(vk::raii::CommandBuffer& commandBuffer, vk::raii::Image& image, vk::Format imageFormat, int32_t texWidth, int32_t texHeight, uint32_t mipLevels) {
		vk::FormatProperties formatProperties = physicalDevice.getFormatProperties(imageFormat);

		if (!(formatProperties.optimalTilingFeatures & vk::FormatFeatureFlagBits::eSampledImageFilterLinear)) {
			throw std::runtime_error("texture image format does not support linear blitting");
		}

		vk::ImageMemoryBarrier barrier = {
			.srcAccessMask = vk::AccessFlagBits::eTransferWrite,
			.dstAccessMask = vk::AccessFlagBits::eTransferRead,
			.oldLayout = vk::ImageLayout::eTransferDstOptimal,
			.newLayout = vk::ImageLayout::eTransferSrcOptimal,
			.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
			.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
			.image = image,
			.subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = 1, .layerCount = 1}
		};

		int32_t mipWidth = texWidth;
		int32_t mipHeight = texHeight;

		for (uint32_t i = 1; i < mipLevels; i++) {
			barrier.subresourceRange.baseMipLevel = i - 1;
			barrier.oldLayout = vk::ImageLayout::eTransferDstOptimal;
			barrier.newLayout = vk::ImageLayout::eTransferSrcOptimal;
			barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
			barrier.dstAccessMask = vk::AccessFlagBits::eTransferRead;

			commandBuffer.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eTransfer, {}, {}, {}, barrier);

			vk::ImageBlit blit = { .srcSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = i - 1, .layerCount = 1},
						.srcOffsets = std::array<vk::Offset3D, 2>({{}, {mipWidth, mipHeight, 1}}),
						.dstSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = i, .layerCount = 1},
						.dstOffsets = std::array<vk::Offset3D, 2>({{}, {1 < mipWidth ? mipWidth / 2 : 1, 1 < mipHeight ? mipHeight / 2 : 1, 1}}) };

			commandBuffer.blitImage(image, vk::ImageLayout::eTransferSrcOptimal, image, vk::ImageLayout::eTransferDstOptimal, blit, vk::Filter::eLinear);

			barrier.oldLayout = vk::ImageLayout::eTransferSrcOptimal;
			barrier.newLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
			barrier.srcAccessMask = vk::AccessFlagBits::eTransferRead;
			barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;

			commandBuffer.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eFragmentShader, {}, {}, {}, barrier);

			if (1 < mipWidth) {
				mipWidth /= 2;
			}
			if (1 < mipHeight) {
				mipHeight /= 2;
			}
		}

		barrier.subresourceRange.baseMipLevel = mipLevels - 1;
		barrier.oldLayout = vk::ImageLayout::eTransferDstOptimal;
		barrier.newLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
		barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
		barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;

		commandBuffer.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eFragmentShader, {}, {}, {}, barrier);
		
	}

	std::pair<vk::raii::Image, vk::raii::DeviceMemory> renderer::createImage(uint32_t width, uint32_t height, uint32_t mipLevels, vk::SampleCountFlagBits numSamples, vk::Format format, vk::ImageTiling tiling, vk::ImageUsageFlags usage, vk::MemoryPropertyFlags properties) {
		vk::ImageCreateInfo imageInfo{
			.imageType = vk::ImageType::e2D,
			.format = format,
			.extent = {width, height, 1},
			.mipLevels = mipLevels,
			.arrayLayers = 1,
			.samples = numSamples,
			.tiling = tiling,
			.usage = usage,
			.sharingMode = vk::SharingMode::eExclusive
		};

		vk::raii::Image image = vk::raii::Image(device, imageInfo);

		vk::MemoryRequirements memRequirements = image.getMemoryRequirements();
		vk::MemoryAllocateInfo allocInfo{
			.allocationSize = memRequirements.size,
			.memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties)
		};

		vk::raii::DeviceMemory imageMemory = vk::raii::DeviceMemory(device, allocInfo);
		image.bindMemory(imageMemory, 0);

		return { std::move(image), std::move(imageMemory) };
	}

	void renderer::createDescriptorSets() {
		for (auto& gameObject : gameObjects) {
			std::vector<vk::DescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, *descriptorSetLayout);
			vk::DescriptorSetAllocateInfo allocInfo{
				.descriptorPool = *descriptorPool,
				.descriptorSetCount = static_cast<uint32_t>(layouts.size()),
				.pSetLayouts = layouts.data()
			};

			gameObject.descriptorSets.clear();
			gameObject.descriptorSets = device.allocateDescriptorSets(allocInfo);

			for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
				vk::DescriptorBufferInfo bufferInfo{
					.buffer = *gameObject.uniformBuffers[i],
					.offset = 0,
					.range = sizeof(UniformBufferObject)
				};
				vk::DescriptorImageInfo imageInfo{
					.sampler = *textureSampler,
					.imageView = *gameObject.textureImageView,
					.imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal
				};
				std::array descriptorWrites{
					vk::WriteDescriptorSet{
						.dstSet = *gameObject.descriptorSets[i],
						.dstBinding = 0,
						.dstArrayElement = 0,
						.descriptorCount = 1,
						.descriptorType = vk::DescriptorType::eUniformBuffer,
						.pBufferInfo = &bufferInfo
					},
					vk::WriteDescriptorSet{
						.dstSet = *gameObject.descriptorSets[i],
						.dstBinding = 1,
						.dstArrayElement = 0,
						.descriptorCount = 1,
						.descriptorType = vk::DescriptorType::eCombinedImageSampler,
						.pImageInfo = &imageInfo
					}
				};
				device.updateDescriptorSets(descriptorWrites, {});
			}
		}
	}

	void renderer::recreateDescriptorSets() {
		device.waitIdle();

		for (auto& gameObject : gameObjects) {
			gameObject.descriptorSets.clear();
		}

		createDescriptorPool();

		for (auto& gameObject : gameObjects) {

			std::vector<vk::DescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, *descriptorSetLayout);
			vk::DescriptorSetAllocateInfo allocInfo{
				.descriptorPool = *descriptorPool,
				.descriptorSetCount = static_cast<uint32_t>(layouts.size()),
				.pSetLayouts = layouts.data()
			};

			gameObject.descriptorSets = device.allocateDescriptorSets(allocInfo);

			for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
				vk::DescriptorBufferInfo bufferInfo{
					.buffer = *gameObject.uniformBuffers[i],
					.offset = 0,
					.range = sizeof(UniformBufferObject)
				};
				vk::DescriptorImageInfo imageInfo{
					.sampler = *textureSampler,
					.imageView = *gameObject.textureImageView,
					.imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal
				};
				std::array descriptorWrites{
					vk::WriteDescriptorSet{
						.dstSet = *gameObject.descriptorSets[i],
						.dstBinding = 0,
						.dstArrayElement = 0,
						.descriptorCount = 1,
						.descriptorType = vk::DescriptorType::eUniformBuffer,
						.pBufferInfo = &bufferInfo
					},
					vk::WriteDescriptorSet{
						.dstSet = *gameObject.descriptorSets[i],
						.dstBinding = 1,
						.dstArrayElement = 0,
						.descriptorCount = 1,
						.descriptorType = vk::DescriptorType::eCombinedImageSampler,
						.pImageInfo = &imageInfo
					}
				};
				device.updateDescriptorSets(descriptorWrites, {});
			}
		}

	
	}

	void renderer::createDescriptorPool() {
		std::array<vk::DescriptorPoolSize, 2> poolSize{ {{.type = vk::DescriptorType::eUniformBuffer, .descriptorCount = static_cast<uint32_t>(gameObjects.size()) * MAX_FRAMES_IN_FLIGHT},
														{.type = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = static_cast<uint32_t>(gameObjects.size()) * MAX_FRAMES_IN_FLIGHT}} };
		vk::DescriptorPoolCreateInfo          poolInfo{ .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
														.maxSets = static_cast<uint32_t>(gameObjects.size()) * MAX_FRAMES_IN_FLIGHT,
														.poolSizeCount = static_cast<uint32_t>(poolSize.size()),
														.pPoolSizes = poolSize.data() };
		descriptorPool = vk::raii::DescriptorPool(device, poolInfo);
	}

	void renderer::createUniformBuffers() {
		for (auto& gameObject : gameObjects) {
			gameObject.uniformBuffers.clear();
			gameObject.uniformBuffersMemory.clear();
			gameObject.uniformBuffersMapped.clear();

			for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
				vk::DeviceSize bufferSize = sizeof(UniformBufferObject);
				auto [buffer, bufferMem] = createBuffer(bufferSize, vk::BufferUsageFlagBits::eUniformBuffer,
					vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
				gameObject.uniformBuffers.emplace_back(std::move(buffer));
				gameObject.uniformBuffersMemory.emplace_back(std::move(bufferMem));
				gameObject.uniformBuffersMapped.emplace_back(gameObject.uniformBuffersMemory[i].mapMemory(0, bufferSize));
			}
		}
	}

	void renderer::createDescriptorSetLayout() {
		std::array<vk::DescriptorSetLayoutBinding, 2> bindings{
			{{.binding = 0, .descriptorType = vk::DescriptorType::eUniformBuffer, .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment},
				{.binding = 1, .descriptorType = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eFragment}} };

		vk::DescriptorSetLayoutCreateInfo layoutInfo{ .bindingCount = static_cast<uint32_t>(bindings.size()), .pBindings = bindings.data() };
		descriptorSetLayout = vk::raii::DescriptorSetLayout(device, layoutInfo);
	}

	void renderer::createObjectIndexBuffer(render::gameObject& obj) {
		vk::DeviceSize bufferSize = sizeof(obj.indices[0]) * obj.indices.size();

		auto [stagingBuffer, stagingBufferMemory] = createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

		void* data = stagingBufferMemory.mapMemory(0, bufferSize);
		memcpy(data, obj.indices.data(), static_cast<size_t>(bufferSize));
		stagingBufferMemory.unmapMemory();

		std::tie(obj.indexBuffer, obj.indexBufferMemory) = createBuffer(bufferSize, vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal);

		copyBuffer(stagingBuffer, obj.indexBuffer, bufferSize);
	}

	void renderer::createIndexBuffer() {
		//vk::DeviceSize bufferSize = sizeof(indices[0]) * indices.size();

		//auto [stagingBuffer, stagingBufferMemory] = createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

		//void* data = stagingBufferMemory.mapMemory(0, bufferSize);
		//memcpy(data, indices.data(), static_cast<size_t>(bufferSize));
		//stagingBufferMemory.unmapMemory();

		//std::tie(indexBuffer, indexBufferMemory) = createBuffer(bufferSize, vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal);

		//copyBuffer(stagingBuffer, indexBuffer, bufferSize);
		for (auto& gameObject : gameObjects) {
			createObjectIndexBuffer(gameObject);
		}
	}

	std::pair<vk::raii::Buffer, vk::raii::DeviceMemory> renderer::createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties) {
		vk::BufferCreateInfo bufferInfo{
			.size = size,
			.usage = usage,
			.sharingMode = vk::SharingMode::eExclusive
		};

		vk::raii::Buffer buffer = vk::raii::Buffer(device, bufferInfo);

		vk::MemoryRequirements memRequirements = buffer.getMemoryRequirements();
		vk::MemoryAllocateInfo allocInfo{
			.allocationSize = memRequirements.size,
			.memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties)
		};
		vk::raii::DeviceMemory bufferMemory = vk::raii::DeviceMemory(device, allocInfo);

		buffer.bindMemory(*bufferMemory, 0);
		return { std::move(buffer), std::move(bufferMemory) };
	}

	uint32_t renderer::findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) {
		vk::PhysicalDeviceMemoryProperties memProperties = physicalDevice.getMemoryProperties();

		for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
			if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
				return i;
			}
		}
		throw std::runtime_error("failed to find subtible memory type");
	}

	void renderer::createObjectVertexBuffer(render::gameObject& obj) {
		vk::DeviceSize bufferSize = sizeof(obj.vertices[0]) * obj.vertices.size();

		auto [stagingBuffer, stagingBufferMemory] = createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

		void* dataStaging = stagingBufferMemory.mapMemory(0, bufferSize);
		memcpy(dataStaging, obj.vertices.data(), bufferSize);
		stagingBufferMemory.unmapMemory();
		std::tie(obj.vertexBuffer, obj.vertexBufferMemory) = createBuffer(bufferSize, vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal);
		copyBuffer(stagingBuffer, obj.vertexBuffer, bufferSize);
	}

	void renderer::createVertexBuffer() {
		//vk::DeviceSize bufferSize = sizeof(vertices[0]) * vertices.size();

		//auto [stagingBuffer, stagingBufferMemory] = createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

		//void* dataStaging = stagingBufferMemory.mapMemory(0, bufferSize);
		//memcpy(dataStaging, vertices.data(), bufferSize);
		//stagingBufferMemory.unmapMemory();
		//std::tie(vertexBuffer, vertexBufferMemory) = createBuffer(bufferSize, vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal);
		//copyBuffer(stagingBuffer, vertexBuffer, bufferSize);
		for (auto& gameObject : gameObjects) {
			createObjectVertexBuffer(gameObject);
		}
	}

	void renderer::copyBuffer(vk::raii::Buffer& srcBuffer, vk::raii::Buffer& dstBuffer, vk::DeviceSize size) {
		vk::raii::CommandBuffer commandCopyBuffer = beginSingleTimeCommands();
		commandCopyBuffer.copyBuffer(*srcBuffer, *dstBuffer, vk::BufferCopy({ .size = size }));
		endSingleTimeCommands(std::move(commandCopyBuffer));
	}

	void renderer::cleanupSwapChain() {
		swapChainImageViews.clear();
		swapChain = nullptr;
	}

	void renderer::recreateSwapChain() {
		int width = 0, height = 0;
		while (width == 0 or height == 0) {
			glfwGetFramebufferSize(window, &width, &height);
			glfwWaitEvents();
		}

		device.waitIdle();

		cleanupSwapChain();
		createSwapChain();
		createImageViews();
		createColorResources();
		createDepthResources();
	}

	void renderer::createSyncObjects() {
		assert(presentCompleteSemaphores.empty() && renderFinishedSemaphores.empty() && inFlightFences.empty());

		for (size_t i = 0; i < swapChainImages.size(); i++) {
			renderFinishedSemaphores.emplace_back(device, vk::SemaphoreCreateInfo());
		}

		for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
			presentCompleteSemaphores.emplace_back(device, vk::SemaphoreCreateInfo());
			inFlightFences.emplace_back(device, vk::FenceCreateInfo{ .flags = vk::FenceCreateFlagBits::eSignaled });
		}
	}

	void renderer::transition_image_layout(
		vk::Image               image,
		vk::ImageLayout         old_layout,
		vk::ImageLayout         new_layout,
		vk::AccessFlags2        src_access_mask,
		vk::AccessFlags2        dst_access_mask,
		vk::PipelineStageFlags2 src_stage_mask,
		vk::PipelineStageFlags2 dst_stage_mask,
		vk::ImageAspectFlags image_aspect_flags = vk::ImageAspectFlagBits::eColor)
	{
		vk::ImageMemoryBarrier2 barrier = {
			.srcStageMask = src_stage_mask,
			.srcAccessMask = src_access_mask,
			.dstStageMask = dst_stage_mask,
			.dstAccessMask = dst_access_mask,
			.oldLayout = old_layout,
			.newLayout = new_layout,
			.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
			.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
			.image				 = image,
			.subresourceRange = {
					.aspectMask = image_aspect_flags,
					.baseMipLevel = 0,
					.levelCount = 1,
					.baseArrayLayer = 0,
					.layerCount = 1} };
		vk::DependencyInfo dependency_info = {
			.dependencyFlags = {},
			.imageMemoryBarrierCount = 1,
			.pImageMemoryBarriers = &barrier };
		commandBuffers[frameIndex].pipelineBarrier2(dependency_info);
	}

	void renderer::recordCommandBuffer(uint32_t imageIndex) {
		auto& commandBuffer = commandBuffers[frameIndex];
		commandBuffer.begin({});

		transition_image_layout(
			swapChainImages[imageIndex],
			vk::ImageLayout::eUndefined,
			vk::ImageLayout::eColorAttachmentOptimal,
			{},
			vk::AccessFlagBits2::eColorAttachmentWrite,
			vk::PipelineStageFlagBits2::eColorAttachmentOutput,
			vk::PipelineStageFlagBits2::eColorAttachmentOutput
		);

		transition_image_layout(
			*colorImage,
			vk::ImageLayout::eUndefined,
			vk::ImageLayout::eColorAttachmentOptimal,
			vk::AccessFlagBits2::eColorAttachmentWrite,
			vk::AccessFlagBits2::eColorAttachmentWrite,
			vk::PipelineStageFlagBits2::eColorAttachmentOutput,
			vk::PipelineStageFlagBits2::eColorAttachmentOutput,
			vk::ImageAspectFlagBits::eColor);


		transition_image_layout(
			*depthImage,
			vk::ImageLayout::eUndefined,
			vk::ImageLayout::eDepthAttachmentOptimal,
			vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
			vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
			vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
			vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
			vk::ImageAspectFlagBits::eDepth
		);

		vk::ClearValue clearColor = vk::ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f);
		vk::ClearValue clearDepth = vk::ClearDepthStencilValue(1.0f, 0);

		vk::RenderingAttachmentInfo colorAttachmentInfo = {
			.imageView = colorImageView,
			.imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
			.resolveMode = vk::ResolveModeFlagBits::eAverage,
			.resolveImageView = swapChainImageViews[imageIndex],
			.resolveImageLayout = vk::ImageLayout::eColorAttachmentOptimal,
			.loadOp = vk::AttachmentLoadOp::eClear,
			.storeOp = vk::AttachmentStoreOp::eStore,
			.clearValue = clearColor };

		vk::RenderingAttachmentInfo depthAttachmentInfo = {
			.imageView = depthImageView,
			.imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
			.loadOp = vk::AttachmentLoadOp::eClear,
			.storeOp = vk::AttachmentStoreOp::eDontCare,
			.clearValue = clearDepth
		};

		vk::RenderingInfo renderingInfo = {
			.renderArea = {.offset = {0, 0}, .extent = swapChainExtent},
			.layerCount = 1,
			.colorAttachmentCount = 1,
			.pColorAttachments = &colorAttachmentInfo,
			.pDepthAttachment = &depthAttachmentInfo
		};

		commandBuffer.beginRendering(renderingInfo);
		commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *graphicsPipeline);
		commandBuffer.setViewport(0, vk::Viewport(0.0f, 0.0f, static_cast<float>(swapChainExtent.width), static_cast<float>(swapChainExtent.height), 0.0f, 1.0f));
		commandBuffer.setScissor(0, vk::Rect2D(vk::Offset2D(0, 0), swapChainExtent));


		for (auto const& gameObject : gameObjects) {
			if (frameIndex >= gameObject.descriptorSets.size())
				continue;
			commandBuffer.bindVertexBuffers(0, *gameObject.vertexBuffer, { 0 });
			commandBuffer.bindIndexBuffer(*gameObject.indexBuffer, 0, vk::IndexTypeValue<decltype(gameObject.indices)::value_type>::value);
			commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 0, *gameObject.descriptorSets.at(frameIndex), nullptr);
			commandBuffer.drawIndexed(static_cast<uint32_t>(gameObject.indices.size()), 1, 0, 0, 0);
		}
	
		commandBuffer.endRendering();

		transition_image_layout(
			swapChainImages[imageIndex],
			vk::ImageLayout::eColorAttachmentOptimal,
			vk::ImageLayout::ePresentSrcKHR,
			vk::AccessFlagBits2::eColorAttachmentWrite,
			{},
			vk::PipelineStageFlagBits2::eColorAttachmentOutput,
			vk::PipelineStageFlagBits2::eBottomOfPipe
		);
		commandBuffer.end();
	}

	void renderer::createCommandBuffer() {
		vk::CommandBufferAllocateInfo allocInfo{
			.commandPool = commandPool,
			.level = vk::CommandBufferLevel::ePrimary,
			.commandBufferCount = MAX_FRAMES_IN_FLIGHT
		};

		commandBuffers = vk::raii::CommandBuffers(device, allocInfo);
	}

	void renderer::createCommandPool() {
		vk::CommandPoolCreateInfo poolInfo{
			.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
			.queueFamilyIndex = queueIndex
		};

		commandPool = vk::raii::CommandPool(device, poolInfo);
	}

	void renderer::createGraphicsPipeline() {
		vk::raii::ShaderModule shaderModule = createShaderModule(readFile("shaders/shader.spv"));
		vk::PipelineShaderStageCreateInfo vertShaderStageInfo{
			.stage = vk::ShaderStageFlagBits::eVertex,
			.module = shaderModule,
			.pName = "vertMain"
		};

		vk::PipelineShaderStageCreateInfo fragShaderStageInfo{
			.stage = vk::ShaderStageFlagBits::eFragment,
			.module = shaderModule,
			.pName = "fragMain"
		};

		std::array<vk::PipelineShaderStageCreateInfo, 2> shaderStages = {
			vertShaderStageInfo,
			fragShaderStageInfo
		};

		auto bindingDescription = Vertex::getBindingDescription();
		auto attributeDescriptions = Vertex::getAttributeDescriptions();
		vk::PipelineVertexInputStateCreateInfo vertexInputInfo{
			.vertexBindingDescriptionCount = 1,
			.pVertexBindingDescriptions = &bindingDescription,
			.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size()),
			.pVertexAttributeDescriptions = attributeDescriptions.data()
		};

		vk::PipelineInputAssemblyStateCreateInfo inputAssembly{
			.topology = vk::PrimitiveTopology::eTriangleList
		};

		vk::PipelineViewportStateCreateInfo viewportState{
			.viewportCount = 1,
			.scissorCount = 1
		};

		vk::PipelineRasterizationStateCreateInfo rasterizer{
			.depthClampEnable = vk::False,
			.rasterizerDiscardEnable = vk::False,
			.polygonMode = vk::PolygonMode::eFill,
			.cullMode = vk::CullModeFlagBits::eBack,
			.frontFace = vk::FrontFace::eCounterClockwise,
			.depthBiasEnable = vk::False,
			.lineWidth = 1.0f
		};

		vk::PipelineMultisampleStateCreateInfo multisampling{
			.rasterizationSamples = msaaSamples,
			.sampleShadingEnable = vk::False
		};

		vk::PipelineDepthStencilStateCreateInfo depthStencil{
			.depthTestEnable = vk::True,
			.depthWriteEnable = vk::True,
			.depthCompareOp = vk::CompareOp::eLess,
			.depthBoundsTestEnable = vk::False,
		};

		vk::PipelineColorBlendAttachmentState colorBlendAttachment{
			.blendEnable = vk::False,
			.colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
		};

		vk::PipelineColorBlendStateCreateInfo colorBlending{
			.logicOpEnable = vk::False,
			.logicOp = vk::LogicOp::eCopy,
			.attachmentCount = 1,
			.pAttachments = &colorBlendAttachment
		};

		std::vector<vk::DynamicState> dynamicStates = {
			vk::DynamicState::eViewport,
			vk::DynamicState::eScissor
		};

		vk::PipelineDynamicStateCreateInfo dynamicState{
			.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
			.pDynamicStates = dynamicStates.data()
		};

		vk::PipelineLayoutCreateInfo pipelineLayoutInfo{
			.setLayoutCount = 1,
			.pSetLayouts = &*descriptorSetLayout,
			.pushConstantRangeCount = 0
		};

		pipelineLayout = vk::raii::PipelineLayout(device, pipelineLayoutInfo);

		vk::PipelineRenderingCreateInfo pipelineRenderingCreateInfo{
			.colorAttachmentCount = 1,
			.pColorAttachmentFormats = &swapChainSurfaceFormat.format,
		};

		vk::Format depthFormat = findDepthFormat();

		vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> pipelineCreateInfoChain = {
			{.stageCount = 2,
				.pStages = shaderStages.data(),
				.pVertexInputState = &vertexInputInfo,
				.pInputAssemblyState = &inputAssembly,
				.pViewportState = &viewportState,
				.pRasterizationState = &rasterizer,
				.pMultisampleState = &multisampling,
				.pDepthStencilState = &depthStencil,
				.pColorBlendState = &colorBlending,
				.pDynamicState = &dynamicState,
				.layout = pipelineLayout,
				.renderPass = nullptr},
			{.colorAttachmentCount = 1, .pColorAttachmentFormats = &swapChainSurfaceFormat.format, .depthAttachmentFormat = depthFormat} };

		graphicsPipeline = vk::raii::Pipeline(device, nullptr, pipelineCreateInfoChain.get<vk::GraphicsPipelineCreateInfo>());

	}

	[[nodiscard]] vk::raii::ShaderModule renderer::createShaderModule(const std::vector<char>& code) const {
		vk::ShaderModuleCreateInfo createInfo{
			.codeSize = code.size() * sizeof(char),
			.pCode = reinterpret_cast<const uint32_t*>(code.data())
		};
		vk::raii::ShaderModule shaderModule{
			device,
			createInfo
		};

		return shaderModule;
	}

	vk::raii::ImageView renderer::createImageView(vk::Image const& image, vk::Format format, vk::ImageAspectFlagBits aspectFlags, uint32_t mipLevels) {
		vk::ImageViewCreateInfo viewInfo{
			.image = image,
			.viewType = vk::ImageViewType::e2D,
			.format = format,
			.subresourceRange = {.aspectMask = aspectFlags, .baseMipLevel = 0, .levelCount = mipLevels, .baseArrayLayer = 0, .layerCount = 1} };
		return vk::raii::ImageView(device, viewInfo);
	}

	void renderer::createImageViews() {
		assert(swapChainImageViews.empty());

		swapChainImageViews.reserve(swapChainImages.size());
		for (auto& image : swapChainImages)
		{
			swapChainImageViews.emplace_back(createImageView(image, swapChainSurfaceFormat.format, vk::ImageAspectFlagBits::eColor, 1));
		}
	}

	void renderer::createSwapChain() {
		vk::SurfaceCapabilitiesKHR surfaceCapabilities = physicalDevice.getSurfaceCapabilitiesKHR(*surface);
		swapChainExtent = chooseSwapExtent(surfaceCapabilities);
		uint32_t minImageCount = chooseSwapMinImageCount(surfaceCapabilities);

		std::vector<vk::SurfaceFormatKHR> availableFormats = physicalDevice.getSurfaceFormatsKHR(*surface);
		swapChainSurfaceFormat = chooseSwapSurfaceFormat(availableFormats);

		std::vector<vk::PresentModeKHR> availablePresentModes = physicalDevice.getSurfacePresentModesKHR(*surface);
		vk::PresentModeKHR presentMode = chooseSwapPresentMode(availablePresentModes);
		vk::SwapchainCreateInfoKHR swapChainCreateInfo{
			.surface = *surface,
			.minImageCount = minImageCount,
			.imageFormat = swapChainSurfaceFormat.format,
			.imageColorSpace = swapChainSurfaceFormat.colorSpace,
			.imageExtent = swapChainExtent,
			.imageArrayLayers = 1,
			.imageUsage = vk::ImageUsageFlagBits::eColorAttachment,
			.imageSharingMode = vk::SharingMode::eExclusive,
			.preTransform = surfaceCapabilities.currentTransform,
			.compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque,
			.presentMode = presentMode,
			.clipped = true
		};

		swapChain = vk::raii::SwapchainKHR(device, swapChainCreateInfo);
		swapChainImages = swapChain.getImages();
	}

	void renderer::createSurface() {
		VkSurfaceKHR _surface;
		if (glfwCreateWindowSurface(*instance, window, nullptr, &_surface) != 0) {
			throw std::runtime_error("failed to create window surface!");
		}
		surface = vk::raii::SurfaceKHR(instance, _surface);
	}

	void renderer::createLogicalDevice() {
		std::vector<vk::QueueFamilyProperties> queueFamilyProperties = physicalDevice.getQueueFamilyProperties();

		for (uint32_t qfpIndex = 0; qfpIndex < queueFamilyProperties.size(); qfpIndex++) {
			if ((queueFamilyProperties[qfpIndex].queueFlags & vk::QueueFlagBits::eGraphics) &&
				physicalDevice.getSurfaceSupportKHR(qfpIndex, *surface)) {
				queueIndex = qfpIndex;
				break;
			}
		}
		if (queueIndex == ~0) {
			throw std::runtime_error("Could not find a queue for graphics and present -> terminating");
		}

		vk::StructureChain<vk::PhysicalDeviceFeatures2,
			vk::PhysicalDeviceVulkan13Features,
			vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> featureChain = {
				{.features = {.samplerAnisotropy = true}},
				{.synchronization2 = true, .dynamicRendering = true},
				{.extendedDynamicState = true}
		};

		float queuePriority = 0.5f;
		vk::DeviceQueueCreateInfo deviceQueueCreateInfo{ .queueFamilyIndex = queueIndex, .queueCount = 1, .pQueuePriorities = &queuePriority };

		vk::DeviceCreateInfo deviceCreateInfo{
			.pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>(),
			.queueCreateInfoCount = 1,
			.pQueueCreateInfos = &deviceQueueCreateInfo,
			.enabledExtensionCount = static_cast<uint32_t>(requiredDeviceExtension.size()),
			.ppEnabledExtensionNames = requiredDeviceExtension.data()
		};

		device = vk::raii::Device(physicalDevice, deviceCreateInfo);

		queue = vk::raii::Queue(device, queueIndex, 0);
	}

	void renderer::pickPhysicalDevice() {
		std::vector<vk::raii::PhysicalDevice> physicalDevices = instance.enumeratePhysicalDevices();
		auto const devIter = std::ranges::find_if(physicalDevices, [&](auto const& physicalDevice) { return isDeviceSuitable(physicalDevice); });
		if (devIter == physicalDevices.end()) {
			throw std::runtime_error("failed to find a sutible GPU!");
		}
		physicalDevice = *devIter;
		msaaSamples = getMaxUsableSampleCount();
		deviceName = physicalDevice.getProperties().deviceName;
	}

	bool renderer::isDeviceSuitable(vk::raii::PhysicalDevice const &physicalDevice)
	{
		
		bool supportsVulkan1_3 = physicalDevice.getProperties().apiVersion >= VK_API_VERSION_1_3;

		
		auto queueFamilies = physicalDevice.getQueueFamilyProperties();
		uint32_t qfpIndex = 0;
		bool supportsGraphicsAndPresent =
			std::ranges::any_of(queueFamilies,
								[&physicalDevice, &surface = this->surface, &qfpIndex](auto const &qfp) {
									bool const suitable = (qfp.queueFlags & vk::QueueFlagBits::eGraphics) && physicalDevice.getSurfaceSupportKHR(qfpIndex, *surface);
									qfpIndex++;
									return suitable;
								});

		
		auto availableDeviceExtensions = physicalDevice.enumerateDeviceExtensionProperties();
		bool supportsAllRequiredExtensions =
			std::ranges::all_of(requiredDeviceExtension,
								[&availableDeviceExtensions](auto const &requiredDeviceExtension) {
									return std::ranges::any_of(availableDeviceExtensions,
																[requiredDeviceExtension](auto const &availableDeviceExtension) { return strcmp(availableDeviceExtension.extensionName, requiredDeviceExtension) == 0; });
								});

		
		auto features = physicalDevice.template getFeatures2<vk::PhysicalDeviceFeatures2,
																				vk::PhysicalDeviceVulkan13Features,
																				vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>();
		bool supportsRequiredFeatures = features.template get<vk::PhysicalDeviceFeatures2>().features.samplerAnisotropy &&
										features.template get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering &&
										features.template get<vk::PhysicalDeviceVulkan13Features>().synchronization2 &&
										features.template get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState;

		
		return supportsVulkan1_3 && supportsGraphicsAndPresent && supportsAllRequiredExtensions && supportsRequiredFeatures;
	}

	void renderer::setupDebugMessenger() {
		if (!enableValidationLayers) return;

		vk::DebugUtilsMessageSeverityFlagsEXT severityFlags(vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eError);
		vk::DebugUtilsMessageTypeFlagsEXT     messageTypeFlags(
			vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance | vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation);
		vk::DebugUtilsMessengerCreateInfoEXT debugUtilsMessengerCreateInfoEXT{ .messageSeverity = severityFlags,
																			.messageType = messageTypeFlags,
																			.pfnUserCallback = &debugCallback };
		debugMessenger = instance.createDebugUtilsMessengerEXT(debugUtilsMessengerCreateInfoEXT);
	}

	void renderer::mainLoop() {

		device.waitIdle();
	}

	void renderer::updateUniformBuffer(uint32_t currentImage, UniformBufferObject& ubo) {
	
		for (auto& gameObject : gameObjects) {
			glm::mat4 model = gameObject.getModelMatrix();

			UniformBufferObject objUbo{
				.model = model,
				.view = ubo.view,
				.proj = ubo.proj,
				.normalMatrix = glm::transpose(glm::inverse(model)),
				.lightDir = ubo.lightDir
			};

			memcpy(gameObject.uniformBuffersMapped.at(frameIndex), &objUbo, sizeof(objUbo));
		}
	
	}



	void renderer::createInstance() {
		constexpr vk::ApplicationInfo appInfo{ .pApplicationName = "My vulkan game",
												.applicationVersion = VK_MAKE_VERSION(1, 0, 0),
												.pEngineName = "No Engine",
												.engineVersion = VK_MAKE_VERSION(1, 0, 0),
												.apiVersion = vk::ApiVersion14 };

		// get the required validation layers
		std::vector<char const*> requiredLayers;
		if (enableValidationLayers) {
			requiredLayers.assign(validationLayers.begin(), validationLayers.end());
		}

		// CHeck if those layers are supported by the vulkan imppl
		auto layerProperties = context.enumerateInstanceLayerProperties();
		auto unsupportedLayersIt = std::ranges::find_if(requiredLayers, [&layerProperties](auto const& requiredLayer) {
			return std::ranges::none_of(layerProperties, [requiredLayer](auto const& layerProperty) { return strcmp(layerProperty.layerName, requiredLayer) == 0; });
			});

		if (unsupportedLayersIt != requiredLayers.end()) {
			throw std::runtime_error("Required layer not supported: " + std::string(*unsupportedLayersIt));
		}

		// Get the extensons that are required
		auto requiredExtensions = getRequiredInstanceExtensions();

		// Check if the required extensions are supported by the vulkan imppl
		auto extensionProperties = context.enumerateInstanceExtensionProperties();
		auto unsupportedPropertyIt =
			std::ranges::find_if(requiredExtensions,
				[&extensionProperties](auto const& requiredExtension) {
					return std::ranges::none_of(extensionProperties,
						[requiredExtension](auto const& extensionProperty) { return strcmp(extensionProperty.extensionName, requiredExtension) == 0; });
				});
		if (unsupportedPropertyIt != requiredExtensions.end()) {
			throw std::runtime_error("Required extension not supported: " + std::string(*unsupportedPropertyIt));
		}

		vk::InstanceCreateInfo createInfo{
			.pApplicationInfo = &appInfo,
			.enabledLayerCount = static_cast<uint32_t>(requiredLayers.size()),
			.ppEnabledLayerNames = requiredLayers.data(),
			.enabledExtensionCount = static_cast<uint32_t>(requiredExtensions.size()),
			.ppEnabledExtensionNames = requiredExtensions.data() };

		instance = vk::raii::Instance(context, createInfo);

	}

	std::vector<const char*> renderer::getRequiredInstanceExtensions() {
		uint32_t glfwExtensionCount = 0;
		auto glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

		std::vector extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);
		if (enableValidationLayers) {
			extensions.push_back(vk::EXTDebugUtilsExtensionName);
		}

		return extensions;
	}

	VKAPI_ATTR vk::Bool32 VKAPI_CALL renderer::debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT serverity,
		vk::DebugUtilsMessageTypeFlagsEXT type,
		const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData,
		void* pUserData) {
	
		errorBuf << to_string(serverity) << " validationlayer: type " << to_string(type) << " msg: " << pCallbackData->pMessage << std::flush;
	
		return vk::False;
	}

	vk::SurfaceFormatKHR renderer::chooseSwapSurfaceFormat(std::vector<vk::SurfaceFormatKHR> const& availableFormats) {
		const auto formatIt = std::ranges::find_if(availableFormats,
			[](const auto& format) { return format.format == vk::Format::eB8G8R8A8Srgb && format.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear; });
		return formatIt != availableFormats.end() ? *formatIt : availableFormats[0];
	}

	vk::PresentModeKHR renderer::chooseSwapPresentMode(std::vector<vk::PresentModeKHR> const& availablePresentModes) {
		assert(std::ranges::any_of(availablePresentModes, [](auto presentMode) { return presentMode == vk::PresentModeKHR::eFifo; }));

		auto has = [&](vk::PresentModeKHR mode) {
			return std::ranges::any_of(availablePresentModes, [mode](auto v) { return v == mode; });
		};

		if (vsync) {
			infoBuf << "setting present mode to vsync" << std::flush;
			return vk::PresentModeKHR::eFifo;
		}
		if (has(vk::PresentModeKHR::eMailbox)) {
			infoBuf << "setting present mode to Mailbox" << std::flush;
			return vk::PresentModeKHR::eMailbox;
		}
		if (has(vk::PresentModeKHR::eImmediate)) {
			infoBuf << "setting present mode to Immediate" << std::flush;
			return vk::PresentModeKHR::eImmediate;
		}
		infoBuf << "setting present mode to default(fifo)" << std::flush;
		return vk::PresentModeKHR::eFifo;
	}

	void renderer::setVsync(bool Invsync) {
		vsync = Invsync;
		if (vulkanInited) {
			recreateSwapChain();
		}
	}

	vk::Extent2D renderer::chooseSwapExtent(vk::SurfaceCapabilitiesKHR const& capabilities) {
		if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
			return capabilities.currentExtent;
		}
		int width, height;
		glfwGetFramebufferSize(window, &width, &height);

		return {
			std::clamp<uint32_t>(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
			std::clamp<uint32_t>(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height)
		};
	}

	uint32_t renderer::chooseSwapMinImageCount(vk::SurfaceCapabilitiesKHR const& surfaceCapabilities) {
		auto minImageCount = std::max(3u, surfaceCapabilities.minImageCount);
		if ((0 < surfaceCapabilities.maxImageCount) && (surfaceCapabilities.maxImageCount < minImageCount)) {
			minImageCount = surfaceCapabilities.maxImageCount;
		}
		return minImageCount;
	}

	vk::ArrayWrapper1D<char, vk::MaxPhysicalDeviceNameSize> renderer::getDeviceName() const {
		return deviceName;
	}

	vk::SampleCountFlagBits renderer::getMaxUsableSampleCount() {
		vk::PhysicalDeviceProperties physicalDeviceProperties = physicalDevice.getProperties();

		vk::SampleCountFlags counts = physicalDeviceProperties.limits.framebufferColorSampleCounts & physicalDeviceProperties.limits.framebufferDepthSampleCounts;
		if (counts & vk::SampleCountFlagBits::e64) { return vk::SampleCountFlagBits::e64; }
		if (counts & vk::SampleCountFlagBits::e32) { return vk::SampleCountFlagBits::e32; }
		if (counts & vk::SampleCountFlagBits::e16) { return vk::SampleCountFlagBits::e16; }
		if (counts & vk::SampleCountFlagBits::e8) { return vk::SampleCountFlagBits::e8; }
		if (counts & vk::SampleCountFlagBits::e4) { return vk::SampleCountFlagBits::e4; }
		if (counts & vk::SampleCountFlagBits::e2) { return vk::SampleCountFlagBits::e2; }

		return vk::SampleCountFlagBits::e1;
	}
}
