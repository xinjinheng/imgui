// Dear ImGui Vulkan 示例 - 带有资源管理与错误恢复机制

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>
#include <imgui_impl_vulkan_resource_manager.h>
#include <GLFW/glfw3.h>
#include <vulkan/vulkan.h>

// 全局变量
static VkInstance g_Instance = VK_NULL_HANDLE;
static VkPhysicalDevice g_PhysicalDevice = VK_NULL_HANDLE;
static VkDevice g_Device = VK_NULL_HANDLE;
static VkQueue g_GraphicsQueue = VK_NULL_HANDLE;
static uint32_t g_GraphicsQueueFamily = 0;
static VkCommandPool g_CommandPool = VK_NULL_HANDLE;
static VkDescriptorPool g_DescriptorPool = VK_NULL_HANDLE;
static ImGui_ImplVulkan_ResourceManager* g_ResourceManager = nullptr;

// 配置参数
static const uint32_t g_MinImageCount = 2;
static const uint32_t g_ImageCount = g_MinImageCount;
static const uint32_t g_MaxFramesInFlight = g_ImageCount;

// 检查扩展支持
static bool CheckExtensionSupport(const char* const* extensions, uint32_t extensionCount)
{
    uint32_t availableExtensionCount = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &availableExtensionCount, nullptr);
    std::vector<VkExtensionProperties> availableExtensions(availableExtensionCount);
    vkEnumerateInstanceExtensionProperties(nullptr, &availableExtensionCount, availableExtensions.data());

    for (uint32_t i = 0; i < extensionCount; i++)
    {
        bool found = false;
        for (const auto& availableExtension : availableExtensions)
        {
            if (strcmp(extensions[i], availableExtension.extensionName) == 0)
            {
                found = true;
                break;
            }
        }
        if (!found)
            return false;
    }
    return true;
}

// 初始化 Vulkan
static bool InitVulkan()
{
    // 创建实例
    VkInstanceCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;

    const char* extensions[] = { VK_KHR_SURFACE_EXTENSION_NAME };
    createInfo.enabledExtensionCount = IM_ARRAYSIZE(extensions);
    createInfo.ppEnabledExtensionNames = extensions;

    if (!CheckExtensionSupport(extensions, createInfo.enabledExtensionCount))
        return false;

    if (vkCreateInstance(&createInfo, nullptr, &g_Instance) != VK_SUCCESS)
        return false;

    // 选择物理设备
    uint32_t physicalDeviceCount = 0;
    vkEnumeratePhysicalDevices(g_Instance, &physicalDeviceCount, nullptr);
    if (physicalDeviceCount == 0)
        return false;

    std::vector<VkPhysicalDevice> physicalDevices(physicalDeviceCount);
    vkEnumeratePhysicalDevices(g_Instance, &physicalDeviceCount, physicalDevices.data());

    for (const auto& physicalDevice : physicalDevices)
    {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(physicalDevice, &properties);
        if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
        {
            g_PhysicalDevice = physicalDevice;
            break;
        }
    }
    if (g_PhysicalDevice == VK_NULL_HANDLE)
        return false;

    // 查找图形队列族
    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(g_PhysicalDevice, &queueFamilyCount, nullptr);
    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(g_PhysicalDevice, &queueFamilyCount, queueFamilies.data());

    for (uint32_t i = 0; i < queueFamilyCount; i++)
    {
        if (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)
        {
            g_GraphicsQueueFamily = i;
            break;
        }
    }

    // 创建设备
    float queuePriority = 1.0f;
    VkDeviceQueueCreateInfo queueCreateInfo = {};
    queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueCreateInfo.queueFamilyIndex = g_GraphicsQueueFamily;
    queueCreateInfo.queueCount = 1;
    queueCreateInfo.pQueuePriorities = &queuePriority;

    const char* deviceExtensions[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    VkDeviceCreateInfo deviceCreateInfo = {};
    deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceCreateInfo.pQueueCreateInfos = &queueCreateInfo;
    deviceCreateInfo.queueCreateInfoCount = 1;
    deviceCreateInfo.enabledExtensionCount = IM_ARRAYSIZE(deviceExtensions);
    deviceCreateInfo.ppEnabledExtensionNames = deviceExtensions;

    if (vkCreateDevice(g_PhysicalDevice, &deviceCreateInfo, nullptr, &g_Device) != VK_SUCCESS)
        return false;

    vkGetDeviceQueue(g_Device, g_GraphicsQueueFamily, 0, &g_GraphicsQueue);

    // 创建命令池
    VkCommandPoolCreateInfo commandPoolCreateInfo = {};
    commandPoolCreateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    commandPoolCreateInfo.queueFamilyIndex = g_GraphicsQueueFamily;
    commandPoolCreateInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    if (vkCreateCommandPool(g_Device, &commandPoolCreateInfo, nullptr, &g_CommandPool) != VK_SUCCESS)
        return false;

    return true;
}

// 清理 Vulkan
static void CleanupVulkan()
{
    if (g_CommandPool != VK_NULL_HANDLE)
        vkDestroyCommandPool(g_Device, g_CommandPool, nullptr);
    if (g_Device != VK_NULL_HANDLE)
        vkDestroyDevice(g_Device, nullptr);
    if (g_Instance != VK_NULL_HANDLE)
        vkDestroyInstance(g_Instance, nullptr);
}

// 主函数
int main(int argc, char** argv)
{
    // 初始化 GLFW
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    GLFWwindow* window = glfwCreateWindow(1280, 720, "Dear ImGui Vulkan Example with Resource Manager", nullptr, nullptr);

    // 初始化 Vulkan
    if (!InitVulkan())
    {
        printf("Failed to initialize Vulkan!");
        return -1;
    }

    // 初始化 Dear ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // 启用键盘导航
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // 启用游戏手柄导航
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;         // 启用停靠
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;       // 启用多视口

    // 设置样式
    ImGui::StyleColorsDark();

    // 启用多视口时，需要调整窗口圆角大小以匹配平台窗口
    ImGuiStyle& style = ImGui::GetStyle();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
    {
        style.WindowRounding = 0.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    // 初始化 GLFW 后端
    ImGui_ImplGlfw_InitForVulkan(window, true);

    // 初始化资源管理器
    ImGui_ImplVulkan_ResourceManagerConfig rmConfig = {};
    rmConfig.Device = g_Device;
    rmConfig.PhysicalDevice = g_PhysicalDevice;
    rmConfig.Queue = g_GraphicsQueue;
    rmConfig.QueueFamily = g_GraphicsQueueFamily;
    rmConfig.DescriptorPoolSize = 1024;  // 增加描述符池大小
    rmConfig.MaxRetryAttempts = 3;       // 设置最大重试次数
    rmConfig.EnableDebugLogging = true;  // 启用调试日志
    rmConfig.EnableResourceTracking = true;  // 启用资源跟踪

    g_ResourceManager = ImGui_ImplVulkan_CreateResourceManager(&rmConfig);
    if (!g_ResourceManager)
    {
        printf("Failed to create resource manager!");
        return -1;
    }

    // 使用资源管理器初始化 Vulkan 后端
    ImGui_ImplVulkan_InitInfo initInfo = {};
    initInfo.Instance = g_Instance;
    initInfo.PhysicalDevice = g_PhysicalDevice;
    initInfo.Device = g_Device;
    initInfo.Queue = g_GraphicsQueue;
    initInfo.QueueFamily = g_GraphicsQueueFamily;
    initInfo.PipelineCache = VK_NULL_HANDLE;
    initInfo.DescriptorPool = VK_NULL_HANDLE;  // 让资源管理器管理描述符池
    initInfo.Subpass = 0;
    initInfo.MinImageCount = g_MinImageCount;
    initInfo.ImageCount = g_ImageCount;
    initInfo.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    initInfo.Allocator = nullptr;
    initInfo.CheckVkResultFn = nullptr;

    // 新的API要求先创建后端实例，再关联资源管理器
    if (!ImGui_ImplVulkan_Init(&initInfo))
    {
        printf("Failed to initialize ImGui Vulkan backend!");
        return -1;
    }
    ImGui_ImplVulkan_SetResourceManager(g_ResourceManager);

    // 创建命令缓冲区
    VkCommandBuffer commandBuffer;
    VkCommandBufferAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = g_CommandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = 1;
    vkAllocateCommandBuffers(g_Device, &allocInfo, &commandBuffer);

    // 主循环
    while (!glfwWindowShouldClose(window))
    {
        // 处理事件
        glfwPollEvents();

        // 开始新的 ImGui 帧
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // 显示主窗口
        ImGui::Begin("Dear ImGui Vulkan Example with Resource Manager");
        ImGui::Text("Hello, world!");
        ImGui::Text("This example demonstrates the new resource management and error recovery mechanism.");

        // 显示资源统计窗口
        static bool show_stats = false;
        if (ImGui::Button("Show Resource Stats"))
            show_stats = true;
        ImGui_ImplVulkan_ShowResourceStatsWindow(g_ResourceManager, &show_stats);

        // 显示资源统计
        ImGui::Separator();
        ImGui::Text("Resource Statistics:");
        ImGui::Text("  Textures: %d", ImGui_ImplVulkan_GetResourceCount(g_ResourceManager, ImGui_ImplVulkan_ResourceType_Texture));
        ImGui::Text("  Descriptor Sets: %d", ImGui_ImplVulkan_GetResourceCount(g_ResourceManager, ImGui_ImplVulkan_ResourceType_DescriptorSet));
        ImGui::Text("  Active Descriptors: %d", ImGui_ImplVulkan_GetResourceCount(g_ResourceManager, ImGui_ImplVulkan_ResourceType_ActiveDescriptor));

        // 显示错误信息
        const ImGui_ImplVulkan_ErrorInfo* errorInfo = ImGui_ImplVulkan_GetLastError(g_ResourceManager);
        if (errorInfo)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Last Error:");
            ImGui::Text("  Result: %s", errorInfo->ResultString);
            ImGui::Text("  Message: %s", errorInfo->Message);
            ImGui::Text("  File: %s", errorInfo->File);
            ImGui::Text("  Line: %d", errorInfo->Line);
            ImGui::Text("  Timestamp: %lld", errorInfo->Timestamp);
        }

        // 测试纹理创建（模拟动态纹理加载）
        static VkDescriptorSet testTexture = VK_NULL_HANDLE;
        if (ImGui::Button("Create Test Texture"))
        {
            if (testTexture == VK_NULL_HANDLE)
            {
                // 创建一个简单的测试纹理
                VkImage image;
                VkDeviceMemory imageMemory;
                VkImageView imageView;
                VkSampler sampler;

                // 创建图像
                VkImageCreateInfo imageCreateInfo = {};
                imageCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
                imageCreateInfo.imageType = VK_IMAGE_TYPE_2D;
                imageCreateInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
                imageCreateInfo.extent.width = 64;
                imageCreateInfo.extent.height = 64;
                imageCreateInfo.extent.depth = 1;
                imageCreateInfo.mipLevels = 1;
                imageCreateInfo.arrayLayers = 1;
                imageCreateInfo.samples = VK_SAMPLE_COUNT_1_BIT;
                imageCreateInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
                imageCreateInfo.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
                imageCreateInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
                imageCreateInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

                vkCreateImage(g_Device, &imageCreateInfo, nullptr, &image);

                // 分配内存
                VkMemoryRequirements memRequirements;
                vkGetImageMemoryRequirements(g_Device, image, &memRequirements);

                VkMemoryAllocateInfo allocInfo = {};
                allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                allocInfo.allocationSize = memRequirements.size;
                allocInfo.memoryTypeIndex = ImGui_ImplVulkan_MemoryType(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, memRequirements.memoryTypeBits);

                vkAllocateMemory(g_Device, &allocInfo, nullptr, &imageMemory);
                vkBindImageMemory(g_Device, image, imageMemory, 0);

                // 创建图像视图
                VkImageViewCreateInfo viewCreateInfo = {};
                viewCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
                viewCreateInfo.image = image;
                viewCreateInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
                viewCreateInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
                viewCreateInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                viewCreateInfo.subresourceRange.levelCount = 1;
                viewCreateInfo.subresourceRange.layerCount = 1;

                vkCreateImageView(g_Device, &viewCreateInfo, nullptr, &imageView);

                // 创建采样器
                VkSamplerCreateInfo samplerInfo = {};
                samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
                samplerInfo.magFilter = VK_FILTER_LINEAR;
                samplerInfo.minFilter = VK_FILTER_LINEAR;
                samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
                samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
                samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
                samplerInfo.anisotropyEnable = VK_TRUE;
                samplerInfo.maxAnisotropy = 16;
                samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
                samplerInfo.unnormalizedCoordinates = VK_FALSE;
                samplerInfo.compareEnable = VK_FALSE;
                samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
                samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
                samplerInfo.mipLodBias = 0.0f;
                samplerInfo.minLod = 0.0f;
                samplerInfo.maxLod = 0.0f;

                vkCreateSampler(g_Device, &samplerInfo, nullptr, &sampler);

                // 使用资源管理器添加纹理
                testTexture = ImGui_ImplVulkan_AddTexture(sampler, imageView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

                // 跟踪纹理资源
                if (g_ResourceManager)
                {
                    g_ResourceManager->AddResource(VK_OBJECT_TYPE_IMAGE, (uint64_t)image, "TestTextureImage");
                    g_ResourceManager->AddResource(VK_OBJECT_TYPE_DEVICE_MEMORY, (uint64_t)imageMemory, "TestTextureMemory");
                    g_ResourceManager->AddResource(VK_OBJECT_TYPE_IMAGE_VIEW, (uint64_t)imageView, "TestTextureView");
                    g_ResourceManager->AddResource(VK_OBJECT_TYPE_SAMPLER, (uint64_t)sampler, "TestTextureSampler");
                }
            }
        }

        // 显示测试纹理
        if (testTexture != VK_NULL_HANDLE)
        {
            ImGui::Text("Test Texture:");
            ImGui::Image(testTexture, ImVec2(64, 64));
            if (ImGui::Button("Destroy Test Texture"))
                {
                    ImGui_ImplVulkan_RemoveTexture(testTexture);
                    testTexture = VK_NULL_HANDLE;
                }
        }

        ImGui::End();

        // 渲染 ImGui
        ImGui::Render();
        ImDrawData* drawData = ImGui::GetDrawData();

        // 开始命令缓冲区
        VkCommandBufferBeginInfo beginInfo = {};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkBeginCommandBuffer(commandBuffer, &beginInfo);

        // 渲染 ImGui 内容
        ImGui_ImplVulkan_RenderDrawData(drawData, commandBuffer, VK_NULL_HANDLE);

        // 结束命令缓冲区
        vkEndCommandBuffer(commandBuffer);

        // 提交命令缓冲区
        VkSubmitInfo submitInfo = {};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffer;

        vkQueueSubmit(g_GraphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
        vkQueueWaitIdle(g_GraphicsQueue);

        // 更新多视口
        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
        {
            ImGui::UpdatePlatformWindows();
            ImGui::RenderPlatformWindowsDefault(commandBuffer, VK_NULL_HANDLE);
        }
    }

    // 等待设备空闲
    vkDeviceWaitIdle(g_Device);

    // 清理
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    if (g_ResourceManager)
        ImGui_ImplVulkan_DestroyResourceManager(g_ResourceManager);

    CleanupVulkan();

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
