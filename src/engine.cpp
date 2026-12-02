#include "engine.h"
#include "structs.h"
#include "resources.h"
#include "compute.h"
#include "window.h"
#include "engine-utils.h"
#include "vk-state.h"

#include <iostream>
#include <vector>
#include <array>
#include <cstring>
#include <cmath>
#include <memory>
#include <set>
#include <algorithm>

#include "imgui-master/imconfig.h"
#include "imgui-master/imgui_internal.h"
#include "imgui-master/imgui.h"
#include "imgui-master/imgui_impl_glfw.h"
#include "imgui-master/imgui_impl_vulkan.h"

const std::string shaderPath = "../shaders/";

namespace {

	VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT messageType, const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData) {
		std::cerr << "validation layer: " << pCallbackData->pMessage << std::endl;

		return VK_FALSE;
	}

	void populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT& createInfo) {
		createInfo = {};
		createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
		createInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
		createInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
		createInfo.pfnUserCallback = debugCallback;
	}

	VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& availableFormats) {
		for (const auto& availableFormat : availableFormats) {
			if (availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB && availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
				return availableFormat;
			}
		}

		return availableFormats[0];
	}

	VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR>& availablePresentModes) {
		for (const auto& availablePresentMode : availablePresentModes) {
			if (availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR) {
				return availablePresentMode;
			}
		}

		return VK_PRESENT_MODE_FIFO_KHR;
	}

	VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities) {
		if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
			return capabilities.currentExtent;
		}
		else {
			int width, height;
			Krizzin::VkState& state = Krizzin::VkState::getInstance();
			glfwGetFramebufferSize(state.window, &width, &height);

			VkExtent2D actualExtent = {
				static_cast<uint32_t>(width),
				static_cast<uint32_t>(height)
			};

			actualExtent.width = std::clamp(actualExtent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
			actualExtent.height = std::clamp(actualExtent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);

			return actualExtent;
		}
	}

	VkSampleCountFlagBits getMaxUsableSampleCount(VkPhysicalDevice physicalDevice) {
		VkPhysicalDeviceProperties physicalDeviceProperties;
		vkGetPhysicalDeviceProperties(physicalDevice, &physicalDeviceProperties);

		VkSampleCountFlags counts = physicalDeviceProperties.limits.framebufferColorSampleCounts & physicalDeviceProperties.limits.framebufferDepthSampleCounts;
		if (counts & VK_SAMPLE_COUNT_64_BIT) { return VK_SAMPLE_COUNT_64_BIT; }
		if (counts & VK_SAMPLE_COUNT_32_BIT) { return VK_SAMPLE_COUNT_32_BIT; }
		if (counts & VK_SAMPLE_COUNT_16_BIT) { return VK_SAMPLE_COUNT_16_BIT; }
		if (counts & VK_SAMPLE_COUNT_8_BIT) { return VK_SAMPLE_COUNT_8_BIT; }
		if (counts & VK_SAMPLE_COUNT_4_BIT) { return VK_SAMPLE_COUNT_4_BIT; }
		if (counts & VK_SAMPLE_COUNT_2_BIT) { return VK_SAMPLE_COUNT_2_BIT; }

		return VK_SAMPLE_COUNT_1_BIT;
	}

}//namespace

namespace Krizzin {

	class EngineImpl {
		public:
#ifdef NDEBUG
			const bool enableValidationLayers = false;
#else
			const bool enableValidationLayers = true;
#endif
			std::unique_ptr<Compute> compute;
			std::unique_ptr<Resources> resources;
			std::unique_ptr<Window> window;
			VkState& state;

		public:
			EngineImpl(uint32_t width, uint32_t height, uint32_t max_frames_in_flight, uint32_t particle_count);
			~EngineImpl();

			void createInstance();
			void setupDebugMessenger(); 
			void createSurface(); 
			void initWindow();
			void pickPhysicalDevice(); 
			void createLogicalDevice(); 
			void initCompute(const uint32_t particleCount, const int maxFramesInFlight);
			void initResources();
			void createSwapchain(); 

			void setResourcesThings();

			void createImageViews(); // image view for swap chain 
			void createRenderPass(); 
			void createGraphicsPipeline(); 
			void createParticleGraphicsPipeline(); 
			void createCommandPool(); 

			//void setupCommandBuffer(); // consider

			void createFramebuffers(); 

			void createCommandBuffers();
			void createSyncObjects(); 

			QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device);

			void initVulkan();
			void cleanupSwapChain();
			void cleanup();
			void recreateSwapChain();
			void initImgui();

		private:

			const std::vector<const char*> validationLayers = {
				"VK_LAYER_KHRONOS_validation"//,
				//"VK_LAYER_LUNARG_monitor"    //     this validation layer doesnt work on linux even though apparently it should?? idk man
			};

			const std::vector<const char*> deviceExtensions = {
				VK_KHR_SWAPCHAIN_EXTENSION_NAME
			};

			const uint32_t WIDTH;
			const uint32_t HEIGHT;
			const uint32_t MAX_FRAMES_IN_FLIGHT;
			const uint32_t PARTICLE_COUNT;

			SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device);
			bool checkDeviceExtensionSupport(VkPhysicalDevice device);
			bool isDeviceSuitable(VkPhysicalDevice device);

	};

	EngineImpl::EngineImpl(uint32_t width, uint32_t height, uint32_t max_frames_in_flight, uint32_t particle_count)
		: WIDTH {width}
		, HEIGHT {height}
		, MAX_FRAMES_IN_FLIGHT{max_frames_in_flight}
		, PARTICLE_COUNT{particle_count}
		, state{VkState::getInstance()}
	{ }

	EngineImpl::~EngineImpl(){
		cleanup();
	}

	void EngineImpl::createInstance() {
		if (enableValidationLayers && !checkValidationLayerSupport(validationLayers)) {
			throw std::runtime_error("validation layers requested, but not available!");
		}

		VkApplicationInfo appInfo{};
		appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
		appInfo.pApplicationName = "Hello";
		appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
		appInfo.pEngineName = "No Engine";
		appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
		appInfo.apiVersion = VK_API_VERSION_1_0;

		VkInstanceCreateInfo createInfo{};
		createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
		createInfo.pApplicationInfo = &appInfo;

		auto extensions = getRequiredExtensions(enableValidationLayers);
		createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
		createInfo.ppEnabledExtensionNames = extensions.data();

		VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
		if (enableValidationLayers) {
			createInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
			createInfo.ppEnabledLayerNames = validationLayers.data();

			populateDebugMessengerCreateInfo(debugCreateInfo);
			createInfo.pNext = (VkDebugUtilsMessengerCreateInfoEXT*)&debugCreateInfo;
		}
		else {
			createInfo.enabledLayerCount = 0;

			createInfo.pNext = nullptr;
		}

		if (vkCreateInstance(&createInfo, nullptr, &state.instance) != VK_SUCCESS) {
			throw std::runtime_error("failed to create instance!");
		}
	}

	void EngineImpl::createSurface() {
		if (glfwCreateWindowSurface(state.instance, state.window, nullptr, &state.surface) != VK_SUCCESS) {
			throw std::runtime_error("failed to create window surface!");
		}
	}

	void EngineImpl::pickPhysicalDevice() {
		uint32_t deviceCount = 0;
		vkEnumeratePhysicalDevices(state.instance, &deviceCount, nullptr);

		if (deviceCount == 0) {
			throw std::runtime_error("failed to find GPUs with Vulkan support!");
		}

		std::vector<VkPhysicalDevice> devices(deviceCount);
		vkEnumeratePhysicalDevices(state.instance, &deviceCount, devices.data());

		for (const auto& device : devices) {
			if (isDeviceSuitable(device)) {
				state.physicalDevice = device;
				state.msaaSamples = getMaxUsableSampleCount(state.physicalDevice);
				break;
			}
		}

		if (state.physicalDevice == VK_NULL_HANDLE) {
			throw std::runtime_error("failed to find a suitable GPU!");
		}

	}

	QueueFamilyIndices EngineImpl::findQueueFamilies(VkPhysicalDevice device) {
		QueueFamilyIndices indices;

		uint32_t queueFamilyCount = 0;
		vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);

		std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
		vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

		int i = 0;
		for (const auto& queueFamily : queueFamilies) {
			if ((queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT) && (queueFamily.queueFlags & VK_QUEUE_COMPUTE_BIT)) {
				indices.graphicsAndComputeFamily = i;
			}

			VkBool32 presentSupport = false;
			vkGetPhysicalDeviceSurfaceSupportKHR(device, i, state.surface, &presentSupport);

			if (presentSupport) {
				indices.presentFamily = i;
			}

			if (indices.isComplete()) {
				break;
			}

			i++;
		}

		return indices;
	}
		
	void EngineImpl::createLogicalDevice() {
		QueueFamilyIndices indices = this->findQueueFamilies(state.physicalDevice);

		std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
		std::set<uint32_t> uniqueQueueFamilies = { indices.graphicsAndComputeFamily.value(), indices.presentFamily.value() };

		float queuePriority = 1.0f;
		for (uint32_t queueFamily : uniqueQueueFamilies) {
			VkDeviceQueueCreateInfo queueCreateInfo{};
			queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
			queueCreateInfo.queueFamilyIndex = queueFamily;
			queueCreateInfo.queueCount = 1;
			queueCreateInfo.pQueuePriorities = &queuePriority;
			queueCreateInfos.push_back(queueCreateInfo);
		}

		VkPhysicalDeviceFeatures deviceFeatures{};
		deviceFeatures.samplerAnisotropy = VK_TRUE;
		deviceFeatures.sampleRateShading = VK_TRUE; // enable sample shading feature for the device
		deviceFeatures.shaderFloat64 = VK_TRUE;

		VkDeviceCreateInfo createInfo{};
		createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;

		createInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
		createInfo.pQueueCreateInfos = queueCreateInfos.data();

		createInfo.pEnabledFeatures = &deviceFeatures;

		createInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size());
		createInfo.ppEnabledExtensionNames = deviceExtensions.data();

		if (enableValidationLayers) {
			createInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
			createInfo.ppEnabledLayerNames = validationLayers.data();
		}
		else {
			createInfo.enabledLayerCount = 0;
		}

		if (vkCreateDevice(state.physicalDevice, &createInfo, nullptr, &state.device) != VK_SUCCESS) {
			throw std::runtime_error("failed to create logical device!");
		}


		vkGetDeviceQueue(state.device, indices.graphicsAndComputeFamily.value(), 0, &state.graphicsQueue);
		vkGetDeviceQueue(state.device, indices.graphicsAndComputeFamily.value(), 0, &compute->m_queue); 
		vkGetDeviceQueue(state.device, indices.presentFamily.value(), 0, &state.presentQueue);
	}

	void EngineImpl::initCompute(const uint32_t particleCount, const int maxFramesInFlight){
		compute = std::make_unique<Compute>(maxFramesInFlight, 
											particleCount);
	}

	void EngineImpl::initResources() { 
		resources = std::make_unique<Resources>(PARTICLE_COUNT, MAX_FRAMES_IN_FLIGHT);
	}

	void EngineImpl::initWindow() {
		window = std::make_unique<Window>(WIDTH, HEIGHT);
		window->initWindow();
	}

	bool EngineImpl::checkDeviceExtensionSupport(VkPhysicalDevice device) {
		uint32_t extensionCount;
		vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

		std::vector<VkExtensionProperties> availableExtensions(extensionCount);
		vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, availableExtensions.data());

		std::set<std::string> requiredExtensions(deviceExtensions.begin(), deviceExtensions.end());

		for (const auto& extension : availableExtensions) {
			requiredExtensions.erase(extension.extensionName);
		}

		return requiredExtensions.empty();
	}

	void EngineImpl::createSwapchain() {
		SwapChainSupportDetails swapchainSupport = querySwapChainSupport(state.physicalDevice);

		VkSurfaceFormatKHR surfaceFormat = chooseSwapSurfaceFormat(swapchainSupport.formats);
		VkPresentModeKHR presentMode = chooseSwapPresentMode(swapchainSupport.presentModes);
		VkExtent2D extent = chooseSwapExtent(swapchainSupport.capabilities);

		uint32_t imageCount = swapchainSupport.capabilities.minImageCount + 1;
		if (swapchainSupport.capabilities.maxImageCount > 0 && imageCount > swapchainSupport.capabilities.maxImageCount) {
			imageCount = swapchainSupport.capabilities.maxImageCount;
		}

		VkSwapchainCreateInfoKHR createInfo{};
		createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
		createInfo.surface = state.surface;

		createInfo.minImageCount = imageCount;
		createInfo.imageFormat = surfaceFormat.format;
		createInfo.imageColorSpace = surfaceFormat.colorSpace;
		createInfo.imageExtent = extent;
		createInfo.imageArrayLayers = 1;
		createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

		QueueFamilyIndices indices = findQueueFamilies(state.physicalDevice);
		uint32_t queueFamilyIndices[] = { indices.graphicsAndComputeFamily.value(), indices.presentFamily.value() };

		if (indices.graphicsAndComputeFamily != indices.presentFamily) {
			createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
			createInfo.queueFamilyIndexCount = 2;
			createInfo.pQueueFamilyIndices = queueFamilyIndices;
		}
		else {
			createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
		}

		createInfo.preTransform = swapchainSupport.capabilities.currentTransform;
		createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
		createInfo.presentMode = presentMode;
		createInfo.clipped = VK_TRUE;

		if (vkCreateSwapchainKHR(state.device, &createInfo, nullptr, &state.swapchain) != VK_SUCCESS) {
			throw std::runtime_error("failed to create swap chain!");
		}

		vkGetSwapchainImagesKHR(state.device, state.swapchain, &imageCount, nullptr);
		state.swapchainImages.resize(imageCount);
		vkGetSwapchainImagesKHR(state.device, state.swapchain, &imageCount, state.swapchainImages.data());

		state.swapchainImageFormat = surfaceFormat.format;
		state.swapchainExtent = extent;

	}

	void EngineImpl::createImageViews() {
		state.swapchainImageViews.resize(state.swapchainImages.size());

		for (uint32_t i = 0; i < state.swapchainImages.size(); i++) {
			state.swapchainImageViews[i] = createImageView(state.device, state.swapchainImages[i], state.swapchainImageFormat, VK_IMAGE_ASPECT_COLOR_BIT, 1);
		}
	}

	void EngineImpl::createRenderPass() {
		VkAttachmentDescription colorAttachment{};
		colorAttachment.format = state.swapchainImageFormat;
		colorAttachment.samples = state.msaaSamples;
		colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		colorAttachment.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		VkAttachmentDescription depthAttachment{};
		depthAttachment.format = findDepthFormat(state.physicalDevice);
		depthAttachment.samples = state.msaaSamples;
		depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		VkAttachmentDescription colorAttachmentResolve{};
		colorAttachmentResolve.format = state.swapchainImageFormat;
		colorAttachmentResolve.samples = VK_SAMPLE_COUNT_1_BIT;
		colorAttachmentResolve.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		colorAttachmentResolve.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		colorAttachmentResolve.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		colorAttachmentResolve.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		colorAttachmentResolve.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		colorAttachmentResolve.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

		VkAttachmentReference depthAttachmentRef{};
		depthAttachmentRef.attachment = 1;
		depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		VkAttachmentReference colorAttachmentRef{};
		colorAttachmentRef.attachment = 0;
		colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		VkAttachmentReference colorAttachmentResolveRef{};
		colorAttachmentResolveRef.attachment = 2;
		colorAttachmentResolveRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		
		VkSubpassDescription subpass{};
		subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.colorAttachmentCount = 1;
		subpass.pColorAttachments = &colorAttachmentRef;
		subpass.pDepthStencilAttachment = &depthAttachmentRef;
		subpass.pResolveAttachments = &colorAttachmentResolveRef;

		VkSubpassDependency dependency{};
		dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
		dependency.dstSubpass = 0;
		dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependency.srcAccessMask = 0;
		dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

		std::array<VkAttachmentDescription, 3> attachments = { colorAttachment, depthAttachment, colorAttachmentResolve };
		VkRenderPassCreateInfo renderPassInfo{};
		renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
		renderPassInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
		renderPassInfo.pAttachments = attachments.data();
		renderPassInfo.subpassCount = 1;
		renderPassInfo.pSubpasses = &subpass;
		renderPassInfo.dependencyCount = 1;
		renderPassInfo.pDependencies = &dependency;

		if (vkCreateRenderPass(state.device, &renderPassInfo, nullptr, &state.renderPass) != VK_SUCCESS) {
			throw std::runtime_error("failed to create render pass!");
		}
	}

	SwapChainSupportDetails EngineImpl::querySwapChainSupport(VkPhysicalDevice device) {
		SwapChainSupportDetails details;

		vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, state.surface, &details.capabilities);

		uint32_t formatCount;
		vkGetPhysicalDeviceSurfaceFormatsKHR(device, state.surface, &formatCount, nullptr);

		if (formatCount != 0) {
			details.formats.resize(formatCount);
			vkGetPhysicalDeviceSurfaceFormatsKHR(device, state.surface, &formatCount, details.formats.data());
		}

		uint32_t presentModeCount;
		vkGetPhysicalDeviceSurfacePresentModesKHR(device, state.surface, &presentModeCount, nullptr);

		if (presentModeCount != 0) {
			details.presentModes.resize(presentModeCount);
			vkGetPhysicalDeviceSurfacePresentModesKHR(device, state.surface, &presentModeCount, details.presentModes.data());
		}

		return details;
	}

	bool EngineImpl::isDeviceSuitable(VkPhysicalDevice device) {
		QueueFamilyIndices indices = this->findQueueFamilies(device);

		bool extensionsSupported = this->checkDeviceExtensionSupport(device);

		bool swapchainAdequate = false;
		if (extensionsSupported) {
			SwapChainSupportDetails swapchainSupport = this->querySwapChainSupport(device);
			swapchainAdequate = !swapchainSupport.formats.empty() && !swapchainSupport.presentModes.empty();
		}

		VkPhysicalDeviceFeatures supportedFeatures;
		vkGetPhysicalDeviceFeatures(device, &supportedFeatures);

		return indices.isComplete() && extensionsSupported && swapchainAdequate && supportedFeatures.samplerAnisotropy;
	}

	void EngineImpl::setupDebugMessenger() {
		if (enableValidationLayers == false) return;

		VkDebugUtilsMessengerCreateInfoEXT createInfo;
		populateDebugMessengerCreateInfo(createInfo);

		if (CreateDebugUtilsMessengerEXT(state.instance, &createInfo, nullptr, &state.debugMessenger) != VK_SUCCESS) {
			throw std::runtime_error("failed to set up debug messenger!");
		}
	}

	void EngineImpl::createGraphicsPipeline() {
		auto vertShaderCode = readFile(shaderPath + "vert.spv");
		auto fragShaderCode = readFile(shaderPath + "frag.spv");

		VkShaderModule vertShaderModule = createShaderModule(vertShaderCode, state.device);
		VkShaderModule fragShaderModule = createShaderModule(fragShaderCode, state.device);

		VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
		vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
		vertShaderStageInfo.module = vertShaderModule;
		vertShaderStageInfo.pName = "main";

		VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
		fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
		fragShaderStageInfo.module = fragShaderModule;
		fragShaderStageInfo.pName = "main";

		VkPipelineShaderStageCreateInfo shaderStages[] = { vertShaderStageInfo, fragShaderStageInfo };

		VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
		vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

		auto bindingDescriptions = Vertex::getBindingDescriptions();
		auto attributeDescriptions = Vertex::getAttributeDescriptions();

		vertexInputInfo.vertexBindingDescriptionCount = static_cast<uint32_t>(bindingDescriptions.size());
		vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size());
		vertexInputInfo.pVertexBindingDescriptions = bindingDescriptions.data();
		vertexInputInfo.pVertexAttributeDescriptions = attributeDescriptions.data();

		VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
		inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
		inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
		inputAssembly.primitiveRestartEnable = VK_FALSE;

		VkPipelineViewportStateCreateInfo viewportState{};
		viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
		viewportState.viewportCount = 1;
		viewportState.scissorCount = 1;

		std::vector<VkDynamicState> dynamicStates = {
			VK_DYNAMIC_STATE_VIEWPORT,
			VK_DYNAMIC_STATE_SCISSOR
		};

		VkPipelineDynamicStateCreateInfo dynamicState{};
		dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
		dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
		dynamicState.pDynamicStates = dynamicStates.data();

		VkPipelineRasterizationStateCreateInfo rasterizer{};
		rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
		rasterizer.depthClampEnable = VK_FALSE;
		rasterizer.rasterizerDiscardEnable = VK_FALSE;
		rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
		rasterizer.lineWidth = 1.0f;
		rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;
		rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
		rasterizer.depthBiasEnable = VK_FALSE;

		VkPipelineMultisampleStateCreateInfo multisampling{};
		multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
		multisampling.sampleShadingEnable = VK_TRUE; // enable sample shading in the pipeline
		multisampling.minSampleShading = .2f; // min fraction for sample shading; closer to one is smoother
		multisampling.rasterizationSamples = state.msaaSamples;

		VkPipelineColorBlendAttachmentState colorBlendAttachment{};
		colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
		colorBlendAttachment.blendEnable = VK_FALSE;

		VkPipelineColorBlendStateCreateInfo colorBlending{};
		colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
		colorBlending.logicOpEnable = VK_FALSE;
		colorBlending.logicOp = VK_LOGIC_OP_COPY;
		colorBlending.attachmentCount = 1;
		colorBlending.pAttachments = &colorBlendAttachment;
		colorBlending.blendConstants[0] = 0.0f;
		colorBlending.blendConstants[1] = 0.0f;
		colorBlending.blendConstants[2] = 0.0f;
		colorBlending.blendConstants[3] = 0.0f;

		VkPipelineDepthStencilStateCreateInfo depthStencil{};
		depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
		depthStencil.depthTestEnable = VK_TRUE;
		depthStencil.depthWriteEnable = VK_TRUE;

		VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
		pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;

		std::array<VkDescriptorSetLayout, 2> layouts = { resources->globalDescriptorSetLayout, resources->objectDescriptorSetLayout };
		pipelineLayoutInfo.setLayoutCount = layouts.size();
		pipelineLayoutInfo.pSetLayouts = layouts.data();
		depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
		/*          this is how using multiple ranges would look
		std::array<VkPushConstantRange, 2> pushConstantRanges{};

		pushConstantRanges[0].offset = 0;
		pushConstantRanges[0].size = sizeof(glm::mat4);
		pushConstantRanges[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

		pushConstantRanges[1].offset = sizeof(glm::mat4);
		pushConstantRanges[1].size = sizeof(double);
		pushConstantRanges[1].stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

		pipelineLayoutInfo.pPushConstantRanges = pushConstantRanges.data();
		pipelineLayoutInfo.pushConstantRangeCount = pushConstantRanges.size();
		*/

		VkPushConstantRange pushConsts;
		pushConsts.offset = 0;
		pushConsts.size = sizeof(pushConstans);
		pushConsts.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

		pipelineLayoutInfo.pPushConstantRanges = &pushConsts;
		pipelineLayoutInfo.pushConstantRangeCount = 1;

		depthStencil.depthBoundsTestEnable = VK_FALSE;//keep fragment in dept range
		depthStencil.minDepthBounds = 0.0f; // Optional
		depthStencil.maxDepthBounds = 1.0f; // Optional

		depthStencil.stencilTestEnable = VK_FALSE;
		depthStencil.front = {}; // Optional
		depthStencil.back = {}; // Optional

		if (vkCreatePipelineLayout(state.device, &pipelineLayoutInfo, nullptr, &state.pipelineLayout) != VK_SUCCESS) {
			throw std::runtime_error("failed to create pipeline layout!");
		}

		VkGraphicsPipelineCreateInfo pipelineInfo{};
		pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
		pipelineInfo.stageCount = 2;
		pipelineInfo.pStages = shaderStages;
		pipelineInfo.pVertexInputState = &vertexInputInfo;
		pipelineInfo.pInputAssemblyState = &inputAssembly;
		pipelineInfo.pViewportState = &viewportState;
		pipelineInfo.pDynamicState = &dynamicState;
		pipelineInfo.pRasterizationState = &rasterizer;
		pipelineInfo.pMultisampleState = &multisampling;
		pipelineInfo.pColorBlendState = &colorBlending;
		pipelineInfo.pDepthStencilState = &depthStencil;
		pipelineInfo.layout = state.pipelineLayout;
		pipelineInfo.renderPass = state.renderPass;
		pipelineInfo.subpass = 0;
		pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;

		if (vkCreateGraphicsPipelines(state.device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &state.graphicsPipeline) != VK_SUCCESS) {
			throw std::runtime_error("failed to create graphics pipeline!");
		}

		vkDestroyShaderModule(state.device, fragShaderModule, nullptr);
		vkDestroyShaderModule(state.device, vertShaderModule, nullptr);
	}

	void EngineImpl::createParticleGraphicsPipeline() {
		auto vertShaderCode = readFile("../shaders/partVert.spv");
		auto fragShaderCode = readFile("../shaders/partFrag.spv");

		VkShaderModule vertShaderModule = createShaderModule(vertShaderCode, state.device);
		VkShaderModule fragShaderModule = createShaderModule(fragShaderCode, state.device);

		VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
		vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
		vertShaderStageInfo.module = vertShaderModule;
		vertShaderStageInfo.pName = "main";

		VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
		fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
		fragShaderStageInfo.module = fragShaderModule;
		fragShaderStageInfo.pName = "main";

		VkPipelineShaderStageCreateInfo shaderStages[] = { vertShaderStageInfo, fragShaderStageInfo };

		VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
		vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

		auto bindingDescriptions = Particle::getBindingDescriptions();
		auto attributeDescriptions = Particle::getAttributeDescriptions();

		vertexInputInfo.vertexBindingDescriptionCount = 1;
		vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size());
		vertexInputInfo.pVertexBindingDescriptions = &bindingDescriptions;
		vertexInputInfo.pVertexAttributeDescriptions = attributeDescriptions.data();

		VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
		inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
		inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
		inputAssembly.primitiveRestartEnable = VK_FALSE;

		VkViewport viewport{};
		viewport.x = 0.0f;
		viewport.y = 0.0f;
		viewport.width = (float)state.swapchainExtent.width;
		viewport.height = (float)state.swapchainExtent.height;
		viewport.minDepth = 0.0f;
		viewport.maxDepth = 1.0f;

		VkRect2D scissor{};
		scissor.offset = { 0, 0 };
		scissor.extent = state.swapchainExtent;

		VkPipelineViewportStateCreateInfo viewportState{};
		viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
		viewportState.viewportCount = 1;
		viewportState.pViewports = &viewport;
		viewportState.scissorCount = 1;
		viewportState.pScissors = &scissor;

		VkPipelineRasterizationStateCreateInfo rasterizer{};
		rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
		rasterizer.depthClampEnable = VK_FALSE;
		rasterizer.rasterizerDiscardEnable = VK_FALSE;
		rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
		rasterizer.lineWidth = 1.0f;
		rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;
		rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
		rasterizer.depthBiasEnable = VK_FALSE;

		VkPipelineMultisampleStateCreateInfo multisampling{};
		multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
		multisampling.sampleShadingEnable = VK_TRUE; // enable sample shading in the pipeline
		multisampling.minSampleShading = .2f; // min fraction for sample shading; closer to one is smoother
		multisampling.rasterizationSamples = state.msaaSamples;

		VkPipelineColorBlendAttachmentState colorBlendAttachment{};
		colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
		colorBlendAttachment.blendEnable = VK_TRUE;
		colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
		colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
		colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
		colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;

		VkPipelineColorBlendStateCreateInfo colorBlending{};
		colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
		colorBlending.logicOpEnable = VK_FALSE;
		colorBlending.logicOp = VK_LOGIC_OP_COPY;
		colorBlending.attachmentCount = 1;
		colorBlending.pAttachments = &colorBlendAttachment;
		colorBlending.blendConstants[0] = 0.0f;
		colorBlending.blendConstants[1] = 0.0f;
		colorBlending.blendConstants[2] = 0.0f;
		colorBlending.blendConstants[3] = 0.0f;

		VkPipelineDepthStencilStateCreateInfo depthStencil{};
		depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
		depthStencil.depthTestEnable = VK_FALSE;
		depthStencil.depthWriteEnable = VK_FALSE;

		VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
		pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
		pipelineLayoutInfo.setLayoutCount = 1;
		pipelineLayoutInfo.pSetLayouts = &resources->objectDescriptorSetLayout;
		depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;

		VkPushConstantRange pushConsts;
		pushConsts.offset = 0;
		pushConsts.size = sizeof(pushConstans);
		pushConsts.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

		pipelineLayoutInfo.pPushConstantRanges = &pushConsts;
		pipelineLayoutInfo.pushConstantRangeCount = 1;
		/*
		depthStencil.depthBoundsTestEnable = VK_FALSE;//keep fragment in dept range
		depthStencil.minDepthBounds = 0.0f; // Optional
		depthStencil.maxDepthBounds = 1.0f; // Optional

		depthStencil.stencilTestEnable = VK_FALSE;
		depthStencil.front = {}; // Optional
		depthStencil.back = {}; // Optional
		*/
		if (vkCreatePipelineLayout(state.device, &pipelineLayoutInfo, nullptr, &state.particlePipelineLayout) != VK_SUCCESS) {
			throw std::runtime_error("failed to create pipeline layout!");
		}

		VkGraphicsPipelineCreateInfo pipelineInfo{};
		pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
		pipelineInfo.stageCount = 2;
		pipelineInfo.pStages = shaderStages;
		pipelineInfo.pVertexInputState = &vertexInputInfo;
		pipelineInfo.pInputAssemblyState = &inputAssembly;
		pipelineInfo.pViewportState = &viewportState;
		pipelineInfo.pRasterizationState = &rasterizer;
		pipelineInfo.pMultisampleState = &multisampling;
		pipelineInfo.pColorBlendState = &colorBlending;
		pipelineInfo.pDepthStencilState = &depthStencil;
		pipelineInfo.layout = state.particlePipelineLayout;
		pipelineInfo.renderPass = state.renderPass;
		pipelineInfo.subpass = 0;
		pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;

		if (vkCreateGraphicsPipelines(state.device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &state.particleGraphicsPipeline) != VK_SUCCESS) {
			throw std::runtime_error("failed to create particle graphics pipeline!");
		}

		vkDestroyShaderModule(state.device, fragShaderModule, nullptr);
		vkDestroyShaderModule(state.device, vertShaderModule, nullptr);
	}

	void EngineImpl::createCommandPool() {
		QueueFamilyIndices queueFamilyIndices = findQueueFamilies(state.physicalDevice);

		VkCommandPoolCreateInfo poolInfo{};
		poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
		poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
		poolInfo.queueFamilyIndex = queueFamilyIndices.graphicsAndComputeFamily.value();

		if (vkCreateCommandPool(state.device, &poolInfo, nullptr, &state.commandPool) != VK_SUCCESS) {
			throw std::runtime_error("failed to create command pool!");
		}
	}

	void EngineImpl::createFramebuffers() {
		state.swapchainFramebuffers.resize(state.swapchainImageViews.size());

		for (size_t i = 0; i < state.swapchainImageViews.size(); i++) {
			std::array<VkImageView, 3> attachments = {
				resources->colorImageView,
				resources->depthImageView,
				state.swapchainImageViews[i]
			};

			VkFramebufferCreateInfo framebufferInfo{};
			framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
			framebufferInfo.renderPass = state.renderPass;
			framebufferInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
			framebufferInfo.pAttachments = attachments.data();
			framebufferInfo.width = state.swapchainExtent.width;
			framebufferInfo.height = state.swapchainExtent.height;
			framebufferInfo.layers = 1;

			if (vkCreateFramebuffer(state.device, &framebufferInfo, nullptr, &state.swapchainFramebuffers[i]) != VK_SUCCESS) {
				throw std::runtime_error("failed to create framebuffer!");
			}
		}
	}

	void EngineImpl::createCommandBuffers() {
		state.commandBuffers.resize(MAX_FRAMES_IN_FLIGHT);

		VkCommandBufferAllocateInfo allocInfo{};
		allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
		allocInfo.commandPool = state.commandPool;
		allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
		allocInfo.commandBufferCount = (uint32_t)state.commandBuffers.size();

		if (vkAllocateCommandBuffers(state.device, &allocInfo, state.commandBuffers.data()) != VK_SUCCESS) {
			throw std::runtime_error("failed to allocate command buffers!");
		}
	}

	void EngineImpl::createSyncObjects() {
		state.imageAvailableSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
		state.renderFinishedSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
		state.inFlightFences.resize(MAX_FRAMES_IN_FLIGHT);

		VkSemaphoreCreateInfo semaphoreInfo{};
		semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

		VkFenceCreateInfo fenceInfo{};
		fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
		fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

		for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
			if (vkCreateSemaphore(state.device, &semaphoreInfo, nullptr, &state.imageAvailableSemaphores[i]) != VK_SUCCESS ||
				vkCreateSemaphore(state.device, &semaphoreInfo, nullptr, &state.renderFinishedSemaphores[i]) != VK_SUCCESS ||
				vkCreateFence(state.device, &fenceInfo, nullptr, &state.inFlightFences[i]) != VK_SUCCESS) {
				throw std::runtime_error("failed to create synchronization objects for a frame!");
			}
		}
	}

	void EngineImpl::initVulkan() {

		std::cout << "initialising vulkan! :>\n";

		initWindow();

		createInstance(); 
		initCompute(PARTICLE_COUNT, MAX_FRAMES_IN_FLIGHT);
		setupDebugMessenger(); 
		createSurface(); 
		pickPhysicalDevice(); 
		createLogicalDevice(); 
		initResources();
		createSwapchain(); 

		createImageViews(); // image view for swap chain 
		createRenderPass(); 
		compute->CreateComputeDescriptorSetLayout(); 
		resources->createDescriptorSetLayout(); 
		createGraphicsPipeline(); 
		createParticleGraphicsPipeline(); 
		compute->createComputePipeline(); 
		createCommandPool(); 

		resources->createShaderStorageBuffers(PARTICLE_COUNT); 
		//secommandBuffer(); // consider
		resources->createColorResources(); 
		resources->createDepthResources();

		createFramebuffers(); 
		resources->createTextureImages();
		resources->createTextureImageViews(); 
		resources->createTextureSampler(); 

		resources->loadModel(); 
		resources->createIndexVertexBuffer();
		resources->createInstanceBuffer();
		resources->createUniformBuffers(); 
		compute->createComputeUniformBuffers(state.physicalDevice);

		resources->createDescriptorPool(); 
		resources->createDescriptorSets(); 
		compute->createComputeDescriptorSets(resources->descriptorPool, resources->shaderStorageBuffers); 

		createCommandBuffers(); 
		compute->createComputeCommandBuffers(state.commandPool); 
		createSyncObjects(); 
		compute->createComputeSyncObjects();

		std::cout << "vulkan initialised :]\n";
	}

	void EngineImpl::cleanupSwapChain() {
		vkDestroyImageView(state.device, resources->colorImageView, nullptr);
		vkDestroyImage(state.device, resources->colorImage, nullptr);
		vkFreeMemory(state.device, resources->colorImageMemory, nullptr);

		vkDestroyImageView(state.device, resources->depthImageView, nullptr);
		vkDestroyImage(state.device, resources->depthImage, nullptr);
		vkFreeMemory(state.device, resources->depthImageMemory, nullptr);

		for (auto framebuffer : state.swapchainFramebuffers) {
			vkDestroyFramebuffer(state.device, framebuffer, nullptr);
		}

		vkDestroyPipeline(state.device, state.graphicsPipeline, nullptr);
		vkDestroyPipelineLayout(state.device, state.pipelineLayout, nullptr);
		vkDestroyPipeline(state.device, state.particleGraphicsPipeline, nullptr);
		vkDestroyPipelineLayout(state.device, state.particlePipelineLayout, nullptr);
		vkDestroyRenderPass(state.device, state.renderPass, nullptr);

		for (auto imageView : state.swapchainImageViews) {
			vkDestroyImageView(state.device, imageView, nullptr);
		}

		vkDestroySwapchainKHR(state.device, state.swapchain, nullptr);
	}

	void EngineImpl::cleanup() {
		ImGui_ImplVulkan_Shutdown();
		ImGui_ImplGlfw_Shutdown();
		ImGui::DestroyContext();

		compute.reset();

		cleanupSwapChain();

		resources.reset();

		// sync objects
		for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
			vkDestroySemaphore(state.device, state.renderFinishedSemaphores[i], nullptr);
			vkDestroySemaphore(state.device, state.imageAvailableSemaphores[i], nullptr);
			vkDestroyFence(state.device, state.inFlightFences[i], nullptr);
		}

		vkDestroyCommandPool(state.device, state.commandPool, nullptr);

		vkDestroyDevice(state.device, nullptr);

		if (enableValidationLayers) {
			DestroyDebugUtilsMessengerEXT(state.instance, state.debugMessenger, nullptr);
		}

		vkDestroySurfaceKHR(state.instance, state.surface, nullptr);
		vkDestroyInstance(state.instance, nullptr);

		glfwDestroyWindow(state.window);

		glfwTerminate();
		std::cout << "cleanup complete" << std::endl;
	}

	void EngineImpl::recreateSwapChain() {
		int width = 0, height = 0;
		glfwGetFramebufferSize(state.window, &width, &height);
		while (width == 0 || height == 0) {
			glfwGetFramebufferSize(state.window, &width, &height);
			glfwWaitEvents();
		}

		vkDeviceWaitIdle(state.device);

		cleanupSwapChain();

		createSwapchain();
		createImageViews();
		createRenderPass();
		createGraphicsPipeline();
		createParticleGraphicsPipeline();
		resources->createColorResources();
		resources->createDepthResources();
		createFramebuffers();
	}

	void EngineImpl::initImgui() {

		std::cout << "initialising imgui! :>\n";

		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO();
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;  
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableSetMousePos;
		ImGui::StyleColorsDark();

		ImGui_ImplGlfw_InitForVulkan(state.window, true);

		ImGui_ImplVulkan_InitInfo info = {};
		info.Instance = state.instance;
		info.Queue = state.graphicsQueue;
		info.DescriptorPool = resources->descriptorPool;
		info.RenderPass = state.renderPass;
		info.Subpass = 0;
		info.Device = state.device;
		info.PhysicalDevice = state.physicalDevice;
		info.MinImageCount = MAX_FRAMES_IN_FLIGHT;
		info.ImageCount = MAX_FRAMES_IN_FLIGHT;
		info.MSAASamples = state.msaaSamples;

		ImGui_ImplVulkan_Init(&info);     
		ImGui_ImplVulkan_CreateFontsTexture();

		std::cout << "imgui initialised :]\n";
	}

	// not currently in use
	/*
	void setupCommandBuffer()
	{
		VkCommandBufferAllocateInfo allocInfo{};
		allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
		allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
		allocInfo.commandPool = commandPool;
		allocInfo.commandBufferCount = 1;

		vkAllocateCommandBuffers(device, &allocInfo, &setupBuffer);

		VkCommandBufferBeginInfo beginInfo{};
		beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
		beginInfo.flags = VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT;

		vkBeginCommandBuffer(setupBuffer, &beginInfo);
	}

	void flushSetupCommands()
	{
		vkEndCommandBuffer(setupBuffer);

		VkSubmitInfo submitInfo{};
		submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
		submitInfo.commandBufferCount = 1;
		submitInfo.pCommandBuffers = &setupBuffer;

		vkQueueSubmit(state.graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
		vkQueueWaitIdle(state.graphicsQueue); 

		VkCommandBufferBeginInfo beginInfo{};
		beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
		beginInfo.flags = VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT;

		vkBeginCommandBuffer(setupBuffer, &beginInfo);
	}
	*/

	Engine::Engine(uint32_t width, 
				   uint32_t height, 
				   uint32_t max_frames_in_flight, 
				   uint32_t particle_count)
		: pimpl{std::make_unique<EngineImpl>(width, height, max_frames_in_flight, particle_count)}
	{ }

	Engine::~Engine() = default;

	void Engine::initVulkan() {
		pimpl->initVulkan();
	}

	void Engine::initImgui() {
		pimpl->initImgui();
	}

	void Engine::recreateSwapChain() {
		pimpl->recreateSwapChain();
	}

	// resources
	VkBuffer& Engine::getIndexVertexBuffer() {
		return pimpl->resources->indexVertexBuffer;
	}

	uint32_t Engine::getIndiciesSize() {
		return pimpl->resources->indiciesSize;
	}

	VkBuffer& Engine::getInstanceBuffer() {
		return pimpl->resources->instanceBuffer;
	}

	std::vector<VkDescriptorSet>& Engine::getGlobalDescriptorSets() {
		return pimpl->resources->globalDescriptorSets;
	}

	std::vector<object>& Engine::getObjects() {
		return pimpl->resources->objects;
	}

	std::vector<std::vector<VkDescriptorSet>>& Engine::getObjectDescriptorSets() {
		return pimpl->resources->objectDescriptorSets;
	}

	std::vector<uint32_t> Engine::getIndicieOffsets() {
		return pimpl->resources->indicieOffsets;
	}

	std::vector<VkBuffer>& Engine::getShaderStorageBuffers() {
		return pimpl->resources->shaderStorageBuffers;
	}

	std::vector<VkDeviceMemory>& Engine::getGlobalUniformBuffersMemory() {
		return pimpl->resources->globalUniformBuffersMemory;
	}

	std::vector<std::vector<VkBuffer>>& Engine::getUniformBuffers() {
		return pimpl->resources->uniformBuffers;
	}

	std::vector<std::vector<VkDeviceMemory>>& Engine::getUniformBuffersMemory() {
		return pimpl->resources->uniformBuffersMemory;
	}

	// compute
	void Engine::resetCommandBuffer(uint32_t currentFrame, uint32_t commandBufferResetFlagBits) {
		pimpl->compute->resetCommandBuffer(currentFrame, commandBufferResetFlagBits);
	}

	void Engine::updateComputeUniformBuffer(uint32_t currentImage) {
		pimpl->compute->updateComputeUniformBuffer(currentImage);
	}

	void Engine::recordComputeCommandBuffer(float deltaTime, uint32_t currentFrame) {
		pimpl->compute->recordComputeCommandBuffer(deltaTime, currentFrame);
	}

	void Engine::submitCommandBuffer(uint32_t currentFrame, VkSubmitInfo submitInfo) {
		pimpl->compute->submitCommandBuffer(currentFrame, submitInfo);
	}

	VkQueue& Engine::getComputeQueue() {
		return pimpl->compute->m_queue;
	}

	std::vector<VkSemaphore> Engine::getComputeFinishedSemaphores() {
		return pimpl->compute->m_finishedSemaphores;
	}

	std::vector<VkFence> Engine::getComputeInFlightFences() {
		return pimpl->compute->m_inFlightFences;
	}

	std::vector<VkCommandBuffer> Engine::getComputeCommandBuffers() {
		return pimpl->compute->m_commandBuffers;
	}

}//Krizzin
