#include "engine-utils.h"
#include "vk-state.h"
#include "structs.h"

#include <iostream>
#include <vector>
#include <array>
#include <cstring>
#include <memory>
#include <set>
#include <algorithm>
#include <optional>

namespace Krizzin {

	class Resources {
		public:
			VkDescriptorSetLayout globalDescriptorSetLayout;
			VkDescriptorSetLayout objectDescriptorSetLayout;

			VkBuffer indexVertexBuffer;
			VkDeviceMemory indexVertexBufferMemory;

			std::vector<VkBuffer> shaderStorageBuffers;
			std::vector<VkDeviceMemory> shaderStorageBuffersMemory;

			VkBuffer instanceBuffer;
			VkDeviceMemory instanceBufferMemory;
			uint32_t instanceCount = 100;

			std::vector<Vertex> vertices;
			std::vector<uint32_t> indices;
			std::vector<uint32_t> indicieOffsets;
			std::vector<uint32_t> vertexOffsets;
			uint32_t indiciesSize;

			VkImage depthImage;
			VkDeviceMemory depthImageMemory;
			VkImageView depthImageView;

			VkImage colorImage;
			VkDeviceMemory colorImageMemory;
			VkImageView colorImageView;

			std::vector<uint32_t> mipLevels;
			std::vector<VkImage> textureImages;
			std::vector<VkDeviceMemory> textureImagesMemory;

			std::vector<VkImageView> textureImageViews;
			std::vector<VkSampler> textureSamplers;

			std::vector<VkBuffer> globalUniformBuffers;
			std::vector<VkDeviceMemory> globalUniformBuffersMemory;
			std::vector<std::vector<VkBuffer>> uniformBuffers;
			std::vector<std::vector<VkDeviceMemory>> uniformBuffersMemory;

			const std::string modelPath = "../models/";
			const std::string texturePath = "../textures/";

			// render objects
			std::vector<object> objects = { 
				//object("models/aubrey.obj", "textures/aubrey.png", glm::vec3(0,0,0), glm::vec3(0.5, 0, 0.5), true, 1),
				//object("models/model.obj", "textures/texture.png", glm::vec3(0,80,0), glm::vec3(0, 0.5, 0.5), true, 5),
				object(modelPath + "aubrey.obj", texturePath + "aubrey.png", glm::vec3(0,1000,0), 1),
				object(modelPath + "/cubeoid.obj",texturePath + "debug.png", glm::vec3(0, -500, 0), 4),
				object(modelPath + "/aubrey.obj", texturePath + "aubrey.png", glm::vec3(0,500,0), 2),
				object(modelPath + "/aubrey.obj", texturePath + "aubrey.png", glm::vec3(0,0,0), 4),
				object(modelPath + "/aubrey.obj", texturePath + "aubrey.png", glm::vec3(0,-1000,0), 2),
				object(modelPath + "/aubrey.obj", texturePath + "aubrey.png", glm::vec3(0,-1500,0), 2),
				object(modelPath + "/aubrey.obj", texturePath + "aubrey.png", glm::vec3(0,0,5), 2, 100)
			};

			VkDescriptorPool descriptorPool;
			std::vector<std::vector<VkDescriptorSet>> objectDescriptorSets;
			// objectDescriptorSets[object index][frame in flight index]
			std::vector<VkDescriptorSet> globalDescriptorSets;

		public:
			Resources(uint32_t particleCount, uint32_t framesInFlight);
			~Resources();

			void createDescriptorSetLayout();

			void createShaderStorageBuffers(uint32_t particle_count);
			void createIndexVertexBuffer();
			void createInstanceBuffer();

			void createColorResources();
			void createDepthResources();

			void createTextureImages();
			void createUniformBuffers();
			void createTextureImageViews();
			void createTextureSampler();

			void loadModel();

			void createDescriptorPool();
			void createDescriptorSets();

		private:
			const VkState& state;

			const uint32_t WIDTH = 800; // these are only used for initialising particle positions
			const uint32_t HEIGHT = 600;

			const uint32_t PARTICLE_COUNT;
			const uint32_t MAX_FRAMES_IN_FLIGHT;

		private:
			void cleanup();

	};

}//Krizzin
