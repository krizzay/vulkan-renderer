#pragma once
#include <vulkan/vulkan.h>
#include <vector>
#include <memory>

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include "vk-state.h"
#include "structs.h"

namespace Krizzin {

	class Window {
	public:

			Window(uint32_t width, uint32_t height);
			void initWindow();
		
			static void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
			static void cursor_position_callback(GLFWwindow* window, double xpos, double ypos);
			static void framebufferResizeCallback(GLFWwindow* window, int width, int height);

	private:
			VkState& state;
			const uint32_t WIDTH;
			const uint32_t HEIGHT;

	};

}//Krizzin
