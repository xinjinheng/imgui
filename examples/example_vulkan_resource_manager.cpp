// dear imgui: Vulkan Backend Resource Manager Example
// This example demonstrates how to use the new resource management and error recovery mechanism
// for the Vulkan backend.

#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_vulkan.h"
#include "backends/imgui_impl_vulkan_resource_manager.h"
#include <GLFW/glfw3.h>
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>

// Vulkan data
VkInstance g_Instance = VK_NULL_HANDLE;
VkPhysicalDevice g_PhysicalDevice = VK_NULL_HANDLE;
VkDevice g_Device = VK_NULL_HANDLE;
VkQueue g_Queue = VK_NULL_HANDLE;
uint32_t g_QueueFamily = 0;
VkDescriptorPool g_DescriptorPool = VK_NULL_HANDLE;
ImGui_ImplVulkanH_Window g_MainWindowData;

// Forward declarations
static void glfw_error_callback(int error, const char* description);
static void InitVulkan();
static void CleanupVulkan();
static void InitImGui();
static void CleanupImGui();
static void RenderFrame();

int main(int argc, char** argv)
{
    // Setup window
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

    // Create window with Vulkan context
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    GLFWwindow* window = glfwCreateWindow(1280, 720, "ImGui Vulkan Resource Manager Example", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }

    // Initialize Vulkan
    InitVulkan();

    // Initialize ImGui
    InitImGui();

    // Main loop
    bool show_demo_window = true;
    bool show_resource_stats = true;
    ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);

    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();

        // Start the Dear ImGui frame
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // Show demo window
        if (show_demo_window)
            ImGui::ShowDemoWindow(&show_demo_window);

        // Show resource stats window
        if (show_resource_stats)
            ImGui_ImplVulkan_ShowResourceStatsWindow(&show_resource_stats);

        // Show our own window
        ImGui::Begin("Vulkan Resource Manager Example");
        ImGui::Text("This example demonstrates the new resource management and error recovery mechanism.");
        ImGui::Text("Check the 'ImGui Vulkan Resource Stats' window to see resource usage.");
        ImGui::ColorEdit3("clear color", (float*)&clear_color);
        ImGui::End();

        // Rendering
        ImGui::Render();
        RenderFrame(window, clear_color);
    }

    // Cleanup
    CleanupImGui();
    CleanupVulkan();
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}

static void glfw_error_callback(int error, const char* description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

static void InitVulkan()
{
    // Create Vulkan instance
    VkInstanceCreateInfo instanceInfo = {};
    instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;

    // Enable required extensions
    const char* extensions[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_WIN32_SURFACE_EXTENSION_NAME // For Windows
    };
    instanceInfo.enabledExtensionCount = (uint32_t)IM_ARRAYSIZE(extensions);
    instanceInfo.ppEnabledExtensionNames = extensions;

    VkResult err = vkCreateInstance(&instanceInfo, nullptr, &g_Instance);
    if (err != VK_SUCCESS)
    {
        fprintf(stderr, "Failed to create Vulkan instance: %s\n", GetVkResultString(err));
        exit(1);
    }

    // Select physical device
    g_PhysicalDevice = ImGui_ImplVulkanH_SelectPhysicalDevice(g_Instance);
    if (g_PhysicalDevice == VK_NULL_HANDLE)
    {
        fprintf(stderr, "Failed to select physical device\n");
        exit(1);
    }

    // Select queue family
    g_QueueFamily = ImGui_ImplVulkanH_SelectQueueFamilyIndex(g_PhysicalDevice);
    if (g_QueueFamily == (uint32_t)-1)
    {
        fprintf(stderr, "Failed to select queue family\n");
        exit(1);
    }

    // Create device
    float queuePriority = 1.0f;
    VkDeviceQueueCreateInfo queueInfo = {};
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = g_QueueFamily;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &queuePriority;

    const char* deviceExtensions[] = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME
    };

    VkDeviceCreateInfo deviceInfo = {};
    deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueInfo;
    deviceInfo.enabledExtensionCount = (uint32_t)IM_ARRAYSIZE(deviceExtensions);
    deviceInfo.ppEnabledExtensionNames = deviceExtensions;

    err = vkCreateDevice(g_PhysicalDevice, &deviceInfo, nullptr, &g_Device);
    if (err != VK_SUCCESS)
    {
        fprintf(stderr, "Failed to create device: %s\n", GetVkResultString(err));
        exit(1);
    }

    // Get queue
    vkGetDeviceQueue(g_Device, g_QueueFamily, 0, &g_Queue);

    // Initialize resource manager
    if (!ImGui_ImplVulkan_InitResourceManager(g_Instance, g_PhysicalDevice, g_Device, g_QueueFamily, g_Queue))
    {
        fprintf(stderr, "Failed to initialize resource manager\n");
        exit(1);
    }

    // Enable debug mode for resource manager
    ImGui_ImplVulkan_GetResourceManager()->EnableDebugMode(true);
}

static void CleanupVulkan()
{
    // Shutdown resource manager
    ImGui_ImplVulkan_ShutdownResourceManager();

    // Cleanup Vulkan resources
    if (g_Device != VK_NULL_HANDLE)
    {
        vkDeviceWaitIdle(g_Device);
        vkDestroyDevice(g_Device, nullptr);
    }
    if (g_Instance != VK_NULL_HANDLE)
    {
        vkDestroyInstance(g_Instance, nullptr);
    }
}

static void InitImGui()
{
    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();

    // Setup Platform/Renderer backends
    ImGui_ImplGlfw_InitForVulkan(window, true);

    // Initialize Vulkan backend
    ImGui_ImplVulkan_InitInfo initInfo = {};
    initInfo.Instance = g_Instance;
    initInfo.PhysicalDevice = g_PhysicalDevice;
    initInfo.Device = g_Device;
    initInfo.QueueFamily = g_QueueFamily;
    initInfo.Queue = g_Queue;
    initInfo.DescriptorPool = g_DescriptorPool;
    initInfo.MinImageCount = 2;
    initInfo.ImageCount = g_MainWindowData.ImageCount;
    initInfo.MSAASamples = VK_SAMPLE_COUNT_1_BIT;

    ImGui_ImplVulkan_Init(&initInfo);

    // Load fonts
    ImGui_ImplVulkan_CreateFontsTexture();
}

static void CleanupImGui()
{
    // Cleanup Vulkan backend
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

static void RenderFrame(GLFWwindow* window, ImVec4 clear_color)
{
    // Get framebuffer size
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);

    // Resize swap chain if needed
    if (width != g_MainWindowData.Width || height != g_MainWindowData.Height)
    {
        ImGui_ImplVulkanH_CreateOrResizeWindow(g_Instance, g_PhysicalDevice, g_Device, &g_MainWindowData, g_QueueFamily, nullptr, width, height, 2, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
        g_MainWindowData.Width = width;
        g_MainWindowData.Height = height;
    }

    // Acquire next image
    VkSemaphore imageAcquiredSemaphore = g_MainWindowData.FrameSemaphores[g_MainWindowData.SemaphoreIndex].ImageAcquiredSemaphore;
    VkSemaphore renderCompleteSemaphore = g_MainWindowData.FrameSemaphores[g_MainWindowData.SemaphoreIndex].RenderCompleteSemaphore;
    VkResult err = vkAcquireNextImageKHR(g_Device, g_MainWindowData.Swapchain, UINT64_MAX, imageAcquiredSemaphore, VK_NULL_HANDLE, &g_MainWindowData.FrameIndex);

    // Handle device lost error
    if (err == VK_ERROR_DEVICE_LOST)
    {
        fprintf(stderr, "Device lost, attempting recovery\n");
        if (ImGui_ImplVulkan_GetResourceManager()->HandleDeviceLost())
        {
            // Reinitialize device
            if (ImGui_ImplVulkan_GetResourceManager()->ReinitializeDevice(g_Instance, g_PhysicalDevice, g_Device, g_QueueFamily, g_Queue))
            {
                // Recreate ImGui Vulkan backend
                ImGui_ImplVulkan_InitInfo initInfo = {};
                initInfo.Instance = g_Instance;
                initInfo.PhysicalDevice = g_PhysicalDevice;
                initInfo.Device = g_Device;
                initInfo.QueueFamily = g_QueueFamily;
                initInfo.Queue = g_Queue;
                initInfo.DescriptorPool = g_DescriptorPool;
                initInfo.MinImageCount = 2;
                initInfo.ImageCount = g_MainWindowData.ImageCount;
                initInfo.MSAASamples = VK_SAMPLE_COUNT_1_BIT;

                ImGui_ImplVulkan_Init(&initInfo);
                ImGui_ImplVulkan_CreateFontsTexture();
            }
        }
        return;
    }

    // Check for other errors
    if (err != VK_SUCCESS && err != VK_SUBOPTIMAL_KHR)
    {
        fprintf(stderr, "Failed to acquire next image: %s\n", GetVkResultString(err));
        return;
    }

    // Get current frame
    ImGui_ImplVulkanH_Frame* frame = &g_MainWindowData.Frames[g_MainWindowData.FrameIndex];

    // Wait for fence
    err = vkWaitForFences(g_Device, 1, &frame->Fence, VK_TRUE, UINT64_MAX);
    if (err != VK_SUCCESS)
    {
        fprintf(stderr, "Failed to wait for fence: %s\n", GetVkResultString(err));
        return;
    }

    // Reset fence
    err = vkResetFences(g_Device, 1, &frame->Fence);
    if (err != VK_SUCCESS)
    {
        fprintf(stderr, "Failed to reset fence: %s\n", GetVkResultString(err));
        return;
    }

    // Reset command buffer
    err = vkResetCommandBuffer(frame->CommandBuffer, 0);
    if (err != VK_SUCCESS)
    {
        fprintf(stderr, "Failed to reset command buffer: %s\n", GetVkResultString(err));
        return;
    }

    // Begin command buffer
    VkCommandBufferBeginInfo beginInfo = {};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    err = vkBeginCommandBuffer(frame->CommandBuffer, &beginInfo);
    if (err != VK_SUCCESS)
    {
        fprintf(stderr, "Failed to begin command buffer: %s\n", GetVkResultString(err));
        return;
    }

    // Begin render pass
    VkRenderPassBeginInfo renderPassInfo = {};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = g_MainWindowData.RenderPass;
    renderPassInfo.framebuffer = frame->Framebuffer;
    renderPassInfo.renderArea.offset = { 0, 0 };
    renderPassInfo.renderArea.extent = { (uint32_t)width, (uint32_t)height };
    renderPassInfo.clearValueCount = 1;
    renderPassInfo.pClearValues = &g_MainWindowData.ClearValue;

    vkCmdBeginRenderPass(frame->CommandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

    // Render ImGui
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), frame->CommandBuffer);

    // End render pass
    vkCmdEndRenderPass(frame->CommandBuffer);

    // End command buffer
    err = vkEndCommandBuffer(frame->CommandBuffer);
    if (err != VK_SUCCESS)
    {
        fprintf(stderr, "Failed to end command buffer: %s\n", GetVkResultString(err));
        return;
    }

    // Submit command buffer
    VkSubmitInfo submitInfo = {};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = &imageAcquiredSemaphore;
    submitInfo.pWaitDstStageMask = &(VkPipelineStageFlags){ VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &frame->CommandBuffer;
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = &renderCompleteSemaphore;

    err = vkQueueSubmit(g_Queue, 1, &submitInfo, frame->Fence);
    if (err != VK_SUCCESS)
    {
        fprintf(stderr, "Failed to submit queue: %s\n", GetVkResultString(err));
        return;
    }

    // Present
    VkPresentInfoKHR presentInfo = {};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = &renderCompleteSemaphore;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &g_MainWindowData.Swapchain;
    presentInfo.pImageIndices = &g_MainWindowData.FrameIndex;

    err = vkQueuePresentKHR(g_Queue, &presentInfo);
    if (err != VK_SUCCESS && err != VK_SUBOPTIMAL_KHR && err != VK_ERROR_OUT_OF_DATE_KHR)
    {
        fprintf(stderr, "Failed to present: %s\n", GetVkResultString(err));
        return;
    }

    // Update semaphore index
    g_MainWindowData.SemaphoreIndex = (g_MainWindowData.SemaphoreIndex + 1) % g_MainWindowData.SemaphoreCount;
}