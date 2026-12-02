#pragma once
#include <memory>
#include <vector>
#include "vulkan/vulkan.h"
#include "structs.h"

namespace Krizzin {

	class EngineImpl;

	class Engine {
		public:
			Engine(uint32_t width, 
						   uint32_t height, 
						   uint32_t max_frames_in_flight, 
						   uint32_t particle_count);
			~Engine();

			void initVulkan();

			void initImgui();
			void recreateSwapChain();

			// resources
			VkBuffer& getIndexVertexBuffer();
			uint32_t getIndiciesSize();
			VkBuffer& getInstanceBuffer();
			std::vector<VkDescriptorSet>& getGlobalDescriptorSets();
			std::vector<object>& getObjects();
			std::vector<std::vector<VkDescriptorSet>>& getObjectDescriptorSets();
			std::vector<uint32_t> getIndicieOffsets();
			std::vector<VkBuffer>& getShaderStorageBuffers();
			std::vector<VkDeviceMemory>& getGlobalUniformBuffersMemory();
			std::vector<std::vector<VkBuffer>>& getUniformBuffers();
			std::vector<std::vector<VkDeviceMemory>>& getUniformBuffersMemory();

			// compute
			void resetCommandBuffer(uint32_t currentFrame, uint32_t commandBufferResetFlagBits);
			void updateComputeUniformBuffer(uint32_t currentImage);
			void recordComputeCommandBuffer(float deltaTime, uint32_t currentFrame);
			void submitCommandBuffer(uint32_t currentFrame, VkSubmitInfo submitInfo);
			VkQueue& getComputeQueue();
			std::vector<VkSemaphore> getComputeFinishedSemaphores();
			std::vector<VkFence> getComputeInFlightFences();
			std::vector<VkCommandBuffer> getComputeCommandBuffers();
		
		private:
			std::unique_ptr<EngineImpl> pimpl;
	};

}//Krizzin
