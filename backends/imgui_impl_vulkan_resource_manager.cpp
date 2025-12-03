// dear imgui: Vulkan Backend Resource Manager Implementation

#include "imgui_impl_vulkan_resource_manager.h"
#include "imgui_internal.h"
#include <cstdio>
#include <cstring>
#include <ctime>

// Global resource manager instance
ImGui_ImplVulkan_ResourceManager* g_ImGui_ImplVulkan_ResourceManager = nullptr;

// Helper function to get Vulkan result string
static const char* GetVkResultString(VkResult result)
{
    switch (result)
    {
        case VK_SUCCESS: return "VK_SUCCESS";
        case VK_NOT_READY: return "VK_NOT_READY";
        case VK_TIMEOUT: return "VK_TIMEOUT";
        case VK_EVENT_SET: return "VK_EVENT_SET";
        case VK_EVENT_RESET: return "VK_EVENT_RESET";
        case VK_INCOMPLETE: return "VK_INCOMPLETE";
        case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
        case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
        case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
        case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
        case VK_ERROR_MEMORY_MAP_FAILED: return "VK_ERROR_MEMORY_MAP_FAILED";
        case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
        case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
        case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
        case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
        case VK_ERROR_TOO_MANY_OBJECTS: return "VK_ERROR_TOO_MANY_OBJECTS";
        case VK_ERROR_FORMAT_NOT_SUPPORTED: return "VK_ERROR_FORMAT_NOT_SUPPORTED";
        case VK_ERROR_FRAGMENTED_POOL: return "VK_ERROR_FRAGMENTED_POOL";
        case VK_ERROR_UNKNOWN: return "VK_ERROR_UNKNOWN";
        default: return "VK_UNKNOWN_RESULT";
    }
}

// Helper function to get resource type string
static const char* GetResourceTypeString(ImGui_ImplVulkan_ResourceType type)
{
    switch (type)
    {
        case IMGUI_IMPL_VULKAN_RESOURCE_TYPE_TEXTURE: return "Texture";
        case IMGUI_IMPL_VULKAN_RESOURCE_TYPE_DESCRIPTOR_SET: return "DescriptorSet";
        case IMGUI_IMPL_VULKAN_RESOURCE_TYPE_BUFFER: return "Buffer";
        default: return "Unknown";
    }
}

// Helper function to get callstack (simplified implementation)
static std::string GetCallstack()
{
    // In a real implementation, you would use platform-specific APIs to get the callstack
    // For this example, we'll just return a placeholder
    return "Callstack not available in this build";
}

// ImGui_ImplVulkan_ResourceManager implementation
ImGui_ImplVulkan_ResourceManager::ImGui_ImplVulkan_ResourceManager()
    : m_Instance(VK_NULL_HANDLE),
      m_PhysicalDevice(VK_NULL_HANDLE),
      m_Device(VK_NULL_HANDLE),
      m_QueueFamily(0),
      m_Queue(VK_NULL_HANDLE),
      m_Allocator(nullptr),
      m_DescriptorPool(VK_NULL_HANDLE),
      m_CommandPool(VK_NULL_HANDLE),
      m_DebugMode(false)
{
    memset(&m_DescriptorPoolConfig, 0, sizeof(m_DescriptorPoolConfig));
}

ImGui_ImplVulkan_ResourceManager::~ImGui_ImplVulkan_ResourceManager()
{
    Shutdown();
}

bool ImGui_ImplVulkan_ResourceManager::Init(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device, uint32_t queueFamily, VkQueue queue, const VkAllocationCallbacks* allocator)
{
    m_Instance = instance;
    m_PhysicalDevice = physicalDevice;
    m_Device = device;
    m_QueueFamily = queueFamily;
    m_Queue = queue;
    m_Allocator = allocator;

    // Create command pool
    VkCommandPoolCreateInfo poolInfo = {};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = queueFamily;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    VkResult result = vkCreateCommandPool(m_Device, &poolInfo, m_Allocator, &m_CommandPool);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkCreateCommandPool", "Failed to create command pool");
        return false;
    }

    // Initialize descriptor pool with default configuration
    ImGui_ImplVulkan_DescriptorPoolConfig config;
    config.MaxSets = 1024;
    config.PoolSizes[0].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    config.PoolSizes[0].descriptorCount = 1024;
    config.PoolSizeCount = 1;

    if (!CreateDescriptorPool(config))
    {
        RecordError(VK_ERROR_INITIALIZATION_FAILED, "ImGui_ImplVulkan_ResourceManager::Init", "Failed to create descriptor pool");
        return false;
    }

    return true;
}

void ImGui_ImplVulkan_ResourceManager::Shutdown()
{
    ImGuiMutexLock lock(m_Mutex);

    // Destroy all resources
    for (auto texture : m_Textures)
        DestroyTexture(texture);
    m_Textures.clear();

    for (auto descriptorSet : m_DescriptorSets)
        FreeDescriptorSet(descriptorSet);
    m_DescriptorSets.clear();

    for (auto buffer : m_Buffers)
        DestroyBuffer(buffer);
    m_Buffers.clear();

    // Destroy descriptor pool
    DestroyDescriptorPool();

    // Destroy command pool
    if (m_CommandPool != VK_NULL_HANDLE)
    {
        vkDestroyCommandPool(m_Device, m_CommandPool, m_Allocator);
        m_CommandPool = VK_NULL_HANDLE;
    }

    // Clear errors
    m_Errors.clear();

    // Reset Vulkan handles
    m_Instance = VK_NULL_HANDLE;
    m_PhysicalDevice = VK_NULL_HANDLE;
    m_Device = VK_NULL_HANDLE;
    m_Queue = VK_NULL_HANDLE;
}

ImGui_ImplVulkan_TextureResource* ImGui_ImplVulkan_ResourceManager::CreateTexture(uint32_t width, uint32_t height, VkFormat format, VkImageUsageFlags usage, VkSampler sampler)
{
    ImGuiMutexLock lock(m_Mutex);

    ImGui_ImplVulkan_TextureResource* texture = IM_NEW(ImGui_ImplVulkan_TextureResource);
    memset(texture, 0, sizeof(*texture));

    texture->Width = width;
    texture->Height = height;
    texture->Format = format;
    texture->Sampler = sampler;

    // Create image
    VkImageCreateInfo imageInfo = {};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent.width = width;
    imageInfo.extent.height = height;
    imageInfo.extent.depth = 1;
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = format;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = usage;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkResult result = vkCreateImage(m_Device, &imageInfo, m_Allocator, &texture->Image);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkCreateImage", "Failed to create texture image");
        IM_DELETE(texture);
        return nullptr;
    }

    // Allocate memory for image
    VkMemoryRequirements memRequirements;
    vkGetImageMemoryRequirements(m_Device, texture->Image, &memRequirements);

    VkMemoryAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = FindMemoryType(memRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    result = vkAllocateMemory(m_Device, &allocInfo, m_Allocator, &texture->Memory);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkAllocateMemory", "Failed to allocate texture memory");
        vkDestroyImage(m_Device, texture->Image, m_Allocator);
        IM_DELETE(texture);
        return nullptr;
    }

    result = vkBindImageMemory(m_Device, texture->Image, texture->Memory, 0);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkBindImageMemory", "Failed to bind texture memory");
        vkFreeMemory(m_Device, texture->Memory, m_Allocator);
        vkDestroyImage(m_Device, texture->Image, m_Allocator);
        IM_DELETE(texture);
        return nullptr;
    }

    // Create image view
    VkImageViewCreateInfo viewInfo = {};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = texture->Image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = format;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    result = vkCreateImageView(m_Device, &viewInfo, m_Allocator, &texture->ImageView);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkCreateImageView", "Failed to create texture image view");
        vkFreeMemory(m_Device, texture->Memory, m_Allocator);
        vkDestroyImage(m_Device, texture->Image, m_Allocator);
        IM_DELETE(texture);
        return nullptr;
    }

    // Create descriptor set if sampler is provided
    if (sampler != VK_NULL_HANDLE)
    {
        // Get descriptor set layout from ImGui Vulkan backend
        // (Note: This assumes access to internal backend data, which may not be available)
        // For this example, we'll skip descriptor set creation here
        texture->DescriptorSet = VK_NULL_HANDLE;
    }

    // Add to texture list
    m_Textures.push_back(texture);

    return texture;
}

void ImGui_ImplVulkan_ResourceManager::DestroyTexture(ImGui_ImplVulkan_TextureResource* texture)
{
    if (!texture) return;

    ImGuiMutexLock lock(m_Mutex);

    // Remove from texture list
    for (int i = 0; i < m_Textures.size(); i++)
    {
        if (m_Textures[i] == texture)
        {
            m_Textures.erase(m_Textures.begin() + i);
            break;
        }
    }

    // Destroy resources
    if (texture->DescriptorSet != VK_NULL_HANDLE)
    {
        // Free descriptor set
        for (int i = 0; i < m_DescriptorSets.size(); i++)
        {
            if (m_DescriptorSets[i]->DescriptorSet == texture->DescriptorSet)
            {
                FreeDescriptorSet(m_DescriptorSets[i]);
                break;
            }
        }
    }

    if (texture->ImageView != VK_NULL_HANDLE)
        vkDestroyImageView(m_Device, texture->ImageView, m_Allocator);
    if (texture->Image != VK_NULL_HANDLE)
        vkDestroyImage(m_Device, texture->Image, m_Allocator);
    if (texture->Memory != VK_NULL_HANDLE)
        vkFreeMemory(m_Device, texture->Memory, m_Allocator);

    IM_DELETE(texture);
}

void ImGui_ImplVulkan_ResourceManager::AddTextureReference(ImGui_ImplVulkan_TextureResource* texture)
{
    if (!texture) return;

    ImGuiMutexLock lock(m_Mutex);
    texture->ReferenceCount++;
}

void ImGui_ImplVulkan_ResourceManager::RemoveTextureReference(ImGui_ImplVulkan_TextureResource* texture)
{
    if (!texture) return;

    ImGuiMutexLock lock(m_Mutex);
    if (texture->ReferenceCount > 0)
    {
        texture->ReferenceCount--;
        if (texture->ReferenceCount == 0)
        {
            DestroyTexture(texture);
        }
    }
}

ImGui_ImplVulkan_TextureResource* ImGui_ImplVulkan_ResourceManager::FindTextureByDescriptorSet(VkDescriptorSet descriptorSet)
{
    if (descriptorSet == VK_NULL_HANDLE) return nullptr;

    ImGuiMutexLock lock(m_Mutex);

    for (auto texture : m_Textures)
    {
        if (texture->DescriptorSet == descriptorSet)
            return texture;
    }

    return nullptr;
}

ImGui_ImplVulkan_DescriptorSetResource* ImGui_ImplVulkan_ResourceManager::AllocateDescriptorSet(VkDescriptorSetLayout layout, ImGui_ImplVulkan_ResourceType resourceType, void* ownerResource)
{
    if (layout == VK_NULL_HANDLE) return nullptr;

    ImGuiMutexLock lock(m_Mutex);

    ImGui_ImplVulkan_DescriptorSetResource* descriptorSetResource = IM_NEW(ImGui_ImplVulkan_DescriptorSetResource);
    memset(descriptorSetResource, 0, sizeof(*descriptorSetResource));

    descriptorSetResource->DescriptorSetLayout = layout;
    descriptorSetResource->ResourceType = resourceType;
    descriptorSetResource->OwnerResource = ownerResource;

    // Allocate descriptor set with retry mechanism
    VkDescriptorSetAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = m_DescriptorPool;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &layout;

    VkResult result;
    const int maxRetries = 3;
    for (int retry = 0; retry < maxRetries; retry++)
    {
        result = vkAllocateDescriptorSets(m_Device, &allocInfo, &descriptorSetResource->DescriptorSet);
        if (result == VK_SUCCESS)
            break;

        if (result == VK_ERROR_FRAGMENTED_POOL || result == VK_ERROR_OUT_OF_POOL_MEMORY)
        {
            // Try to recreate descriptor pool
            DestroyDescriptorPool();
            if (CreateDescriptorPool(m_DescriptorPoolConfig))
            {
                allocInfo.descriptorPool = m_DescriptorPool;
                continue;
            }
        }

        // Allocation failed
        RecordError(result, "vkAllocateDescriptorSets", "Failed to allocate descriptor set");
        IM_DELETE(descriptorSetResource);
        return nullptr;
    }

    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkAllocateDescriptorSets", "Failed to allocate descriptor set after multiple retries");
        IM_DELETE(descriptorSetResource);
        return nullptr;
    }

    // Add to descriptor set list
    m_DescriptorSets.push_back(descriptorSetResource);

    return descriptorSetResource;
}

void ImGui_ImplVulkan_ResourceManager::FreeDescriptorSet(ImGui_ImplVulkan_DescriptorSetResource* descriptorSetResource)
{
    if (!descriptorSetResource) return;

    ImGuiMutexLock lock(m_Mutex);

    // Remove from descriptor set list
    for (int i = 0; i < m_DescriptorSets.size(); i++)
    {
        if (m_DescriptorSets[i] == descriptorSetResource)
        {
            m_DescriptorSets.erase(m_DescriptorSets.begin() + i);
            break;
        }
    }

    // Free descriptor set
    if (descriptorSetResource->DescriptorSet != VK_NULL_HANDLE)
    {
        vkFreeDescriptorSets(m_Device, m_DescriptorPool, 1, &descriptorSetResource->DescriptorSet);
    }

    IM_DELETE(descriptorSetResource);
}

void ImGui_ImplVulkan_ResourceManager::AddDescriptorSetReference(ImGui_ImplVulkan_DescriptorSetResource* descriptorSetResource)
{
    if (!descriptorSetResource) return;

    ImGuiMutexLock lock(m_Mutex);
    descriptorSetResource->ReferenceCount++;
}

void ImGui_ImplVulkan_ResourceManager::RemoveDescriptorSetReference(ImGui_ImplVulkan_DescriptorSetResource* descriptorSetResource)
{
    if (!descriptorSetResource) return;

    ImGuiMutexLock lock(m_Mutex);
    if (descriptorSetResource->ReferenceCount > 0)
    {
        descriptorSetResource->ReferenceCount--;
        if (descriptorSetResource->ReferenceCount == 0)
        {
            FreeDescriptorSet(descriptorSetResource);
        }
    }
}

ImGui_ImplVulkan_BufferResource* ImGui_ImplVulkan_ResourceManager::CreateBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties)
{
    if (size == 0) return nullptr;

    ImGuiMutexLock lock(m_Mutex);

    ImGui_ImplVulkan_BufferResource* buffer = IM_NEW(ImGui_ImplVulkan_BufferResource);
    memset(buffer, 0, sizeof(*buffer));

    buffer->Size = size;
    buffer->Usage = usage;

    // Create buffer
    VkBufferCreateInfo bufferInfo = {};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkResult result = vkCreateBuffer(m_Device, &bufferInfo, m_Allocator, &buffer->Buffer);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkCreateBuffer", "Failed to create buffer");
        IM_DELETE(buffer);
        return nullptr;
    }

    // Allocate memory for buffer
    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(m_Device, buffer->Buffer, &memRequirements);

    VkMemoryAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = FindMemoryType(memRequirements.memoryTypeBits, properties);

    result = vkAllocateMemory(m_Device, &allocInfo, m_Allocator, &buffer->Memory);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkAllocateMemory", "Failed to allocate buffer memory");
        vkDestroyBuffer(m_Device, buffer->Buffer, m_Allocator);
        IM_DELETE(buffer);
        return nullptr;
    }

    result = vkBindBufferMemory(m_Device, buffer->Buffer, buffer->Memory, 0);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkBindBufferMemory", "Failed to bind buffer memory");
        vkFreeMemory(m_Device, buffer->Memory, m_Allocator);
        vkDestroyBuffer(m_Device, buffer->Buffer, m_Allocator);
        IM_DELETE(buffer);
        return nullptr;
    }

    // Map memory if needed
    if (properties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)
    {
        result = vkMapMemory(m_Device, buffer->Memory, 0, size, 0, &buffer->MappedData);
        if (result != VK_SUCCESS)
        {
            RecordError(result, "vkMapMemory", "Failed to map buffer memory");
            // Continue even if mapping fails, as the buffer may still be usable for device-side operations
        }
    }

    // Add to buffer list
    m_Buffers.push_back(buffer);

    return buffer;
}

void ImGui_ImplVulkan_ResourceManager::DestroyBuffer(ImGui_ImplVulkan_BufferResource* buffer)
{
    if (!buffer) return;

    ImGuiMutexLock lock(m_Mutex);

    // Remove from buffer list
    for (int i = 0; i < m_Buffers.size(); i++)
    {
        if (m_Buffers[i] == buffer)
        {
            m_Buffers.erase(m_Buffers.begin() + i);
            break;
        }
    }

    // Unmap memory if mapped
    if (buffer->MappedData != nullptr)
    {
        vkUnmapMemory(m_Device, buffer->Memory);
    }

    // Destroy buffer and free memory
    if (buffer->Buffer != VK_NULL_HANDLE)
        vkDestroyBuffer(m_Device, buffer->Buffer, m_Allocator);
    if (buffer->Memory != VK_NULL_HANDLE)
        vkFreeMemory(m_Device, buffer->Memory, m_Allocator);

    IM_DELETE(buffer);
}

void* ImGui_ImplVulkan_ResourceManager::MapBuffer(ImGui_ImplVulkan_BufferResource* buffer)
{
    if (!buffer || buffer->MappedData != nullptr) return buffer->MappedData;

    ImGuiMutexLock lock(m_Mutex);

    VkResult result = vkMapMemory(m_Device, buffer->Memory, 0, buffer->Size, 0, &buffer->MappedData);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkMapMemory", "Failed to map buffer memory");
        return nullptr;
    }

    return buffer->MappedData;
}

void ImGui_ImplVulkan_ResourceManager::UnmapBuffer(ImGui_ImplVulkan_BufferResource* buffer)
{
    if (!buffer || buffer->MappedData == nullptr) return;

    ImGuiMutexLock lock(m_Mutex);

    vkUnmapMemory(m_Device, buffer->Memory);
    buffer->MappedData = nullptr;
}

bool ImGui_ImplVulkan_ResourceManager::CreateDescriptorPool(const ImGui_ImplVulkan_DescriptorPoolConfig& config)
{
    ImGuiMutexLock lock(m_Mutex);

    // Destroy existing descriptor pool if any
    DestroyDescriptorPool();

    // Create new descriptor pool
    VkDescriptorPoolCreateInfo poolInfo = {};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    poolInfo.maxSets = config.MaxSets;
    poolInfo.poolSizeCount = config.PoolSizeCount;
    poolInfo.pPoolSizes = config.PoolSizes;

    VkResult result = vkCreateDescriptorPool(m_Device, &poolInfo, m_Allocator, &m_DescriptorPool);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkCreateDescriptorPool", "Failed to create descriptor pool");
        return false;
    }

    // Save configuration
    m_DescriptorPoolConfig = config;

    return true;
}

void ImGui_ImplVulkan_ResourceManager::DestroyDescriptorPool()
{
    ImGuiMutexLock lock(m_Mutex);

    if (m_DescriptorPool != VK_NULL_HANDLE)
    {
        vkDestroyDescriptorPool(m_Device, m_DescriptorPool, m_Allocator);
        m_DescriptorPool = VK_NULL_HANDLE;
    }
}

void ImGui_ImplVulkan_ResourceManager::SetDescriptorPoolSize(uint32_t maxSets, const VkDescriptorPoolSize* poolSizes, uint32_t poolSizeCount)
{
    ImGuiMutexLock lock(m_Mutex);

    // Update descriptor pool configuration
    m_DescriptorPoolConfig.MaxSets = maxSets;
    m_DescriptorPoolConfig.PoolSizeCount = poolSizeCount;
    if (poolSizes && poolSizeCount > 0)
    {
        memcpy(m_DescriptorPoolConfig.PoolSizes, poolSizes, sizeof(VkDescriptorPoolSize) * poolSizeCount);
    }

    // Recreate descriptor pool
    CreateDescriptorPool(m_DescriptorPoolConfig);
}

void ImGui_ImplVulkan_ResourceManager::RecordError(VkResult result, const char* functionName, const char* message) const
{
    ImGuiMutexLock lock(m_Mutex);

    ImGui_ImplVulkan_ErrorInfo error;
    error.Result = result;
    error.FunctionName = functionName;
    error.Message = message;
    error.Callstack = GetCallstack().c_str();
    error.Time = (uint64_t)time(nullptr);

    m_Errors.push_back(error);

    // Keep only the last 100 errors
    if (m_Errors.size() > 100)
    {
        m_Errors.erase(m_Errors.begin());
    }

    // Log error to console
    fprintf(stderr, "[ImGui Vulkan] Error in %s: %s", functionName, GetVkResultString(result));
    if (message)
    {
        fprintf(stderr, " - %s", message);
    }
    fprintf(stderr, "\n");
}

ImGui_ImplVulkan_ErrorInfo ImGui_ImplVulkan_ResourceManager::GetLastError() const
{
    ImGuiMutexLock lock(m_Mutex);

    if (m_Errors.empty())
    {
        ImGui_ImplVulkan_ErrorInfo error;
        memset(&error, 0, sizeof(error));
        error.Result = VK_SUCCESS;
        return error;
    }

    return m_Errors.back();
}

void ImGui_ImplVulkan_ResourceManager::ClearErrors()
{
    ImGuiMutexLock lock(m_Mutex);
    m_Errors.clear();
}

bool ImGui_ImplVulkan_ResourceManager::HandleDeviceLost()
{
    ImGuiMutexLock lock(m_Mutex);

    // Log device lost error
    RecordError(VK_ERROR_DEVICE_LOST, "ImGui_ImplVulkan_ResourceManager::HandleDeviceLost", "Device lost, attempting recovery");

    // Destroy all resources
    for (auto texture : m_Textures)
        DestroyTexture(texture);
    m_Textures.clear();

    for (auto descriptorSet : m_DescriptorSets)
        FreeDescriptorSet(descriptorSet);
    m_DescriptorSets.clear();

    for (auto buffer : m_Buffers)
        DestroyBuffer(buffer);
    m_Buffers.clear();

    // Destroy descriptor pool
    DestroyDescriptorPool();

    // Reset Vulkan handles
    m_Device = VK_NULL_HANDLE;
    m_Queue = VK_NULL_HANDLE;

    return true;
}

bool ImGui_ImplVulkan_ResourceManager::ReinitializeDevice(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device, uint32_t queueFamily, VkQueue queue)
{
    ImGuiMutexLock lock(m_Mutex);

    m_Instance = instance;
    m_PhysicalDevice = physicalDevice;
    m_Device = device;
    m_QueueFamily = queueFamily;
    m_Queue = queue;

    // Recreate descriptor pool
    if (!CreateDescriptorPool(m_DescriptorPoolConfig))
    {
        RecordError(VK_ERROR_INITIALIZATION_FAILED, "ImGui_ImplVulkan_ResourceManager::ReinitializeDevice", "Failed to recreate descriptor pool");
        return false;
    }

    return true;
}

bool ImGui_ImplVulkan_ResourceManager::CheckFeatureSupport(VkPhysicalDevice physicalDevice, VkPhysicalDeviceFeatures2* features) const
{
    if (!physicalDevice || !features) return false;

    vkGetPhysicalDeviceFeatures2(physicalDevice, features);
    return true;
}

bool ImGui_ImplVulkan_ResourceManager::CheckExtensionSupport(VkPhysicalDevice physicalDevice, const char* extensionName) const
{
    if (!physicalDevice || !extensionName) return false;

    uint32_t extensionCount;
    vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extensionCount, nullptr);

    ImVector<VkExtensionProperties> extensions;
    extensions.resize(extensionCount);
    vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &extensionCount, extensions.Data);

    for (const auto& extension : extensions)
    {
        if (strcmp(extension.extensionName, extensionName) == 0)
            return true;
    }

    return false;
}

void ImGui_ImplVulkan_ResourceManager::GetResourceStatistics(uint32_t* textureCount, uint32_t* descriptorSetCount, uint32_t* bufferCount, uint64_t* totalMemoryUsage) const
{
    ImGuiMutexLock lock(m_Mutex);

    if (textureCount)
        *textureCount = (uint32_t)m_Textures.size();

    if (descriptorSetCount)
        *descriptorSetCount = (uint32_t)m_DescriptorSets.size();

    if (bufferCount)
        *bufferCount = (uint32_t)m_Buffers.size();

    if (totalMemoryUsage)
    {
        *totalMemoryUsage = 0;

        // Calculate texture memory usage
        for (const auto& texture : m_Textures)
        {
            if (texture->Memory != VK_NULL_HANDLE)
            {
                VkMemoryRequirements memRequirements;
                vkGetImageMemoryRequirements(m_Device, texture->Image, &memRequirements);
                *totalMemoryUsage += memRequirements.size;
            }
        }

        // Calculate buffer memory usage
        for (const auto& buffer : m_Buffers)
        {
            if (buffer->Memory != VK_NULL_HANDLE)
            {
                VkMemoryRequirements memRequirements;
                vkGetBufferMemoryRequirements(m_Device, buffer->Buffer, &memRequirements);
                *totalMemoryUsage += memRequirements.size;
            }
        }
    }
}

void ImGui_ImplVulkan_ResourceManager::ShowResourceStatsWindow(bool* pOpen)
{
    ImGui::Begin("ImGui Vulkan Resource Stats", pOpen);

    uint32_t textureCount, descriptorSetCount, bufferCount;
    uint64_t totalMemoryUsage;
    GetResourceStatistics(&textureCount, &descriptorSetCount, &bufferCount, &totalMemoryUsage);

    ImGui::Text("Resource Counts:");
    ImGui::BulletText("Textures: %u", textureCount);
    ImGui::BulletText("Descriptor Sets: %u", descriptorSetCount);
    ImGui::BulletText("Buffers: %u", bufferCount);

    ImGui::Text("\nMemory Usage:");
    ImGui::BulletText("Total: %.2f MB", (float)totalMemoryUsage / (1024 * 1024));

    // Show texture details
    if (ImGui::CollapsingHeader("Texture Details"))
    {
        for (int i = 0; i < m_Textures.size(); i++)
        {
            const auto& texture = m_Textures[i];
            ImGui::Text("Texture %d: %ux%u, Format: %d", i, texture->Width, texture->Height, texture->Format);
            ImGui::Text("  Reference Count: %u", texture->ReferenceCount);
            ImGui::Text("  Descriptor Set: %p", texture->DescriptorSet);
        }
    }

    // Show descriptor set details
    if (ImGui::CollapsingHeader("Descriptor Set Details"))
    {
        for (int i = 0; i < m_DescriptorSets.size(); i++)
        {
            const auto& descriptorSet = m_DescriptorSets[i];
            ImGui::Text("Descriptor Set %d: %p", i, descriptorSet->DescriptorSet);
            ImGui::Text("  Reference Count: %u", descriptorSet->ReferenceCount);
            ImGui::Text("  Resource Type: %s", GetResourceTypeString(descriptorSet->ResourceType));
        }
    }

    // Show buffer details
    if (ImGui::CollapsingHeader("Buffer Details"))
    {
        for (int i = 0; i < m_Buffers.size(); i++)
        {
            const auto& buffer = m_Buffers[i];
            ImGui::Text("Buffer %d: %.2f KB, Usage: %d", i, (float)buffer->Size / 1024, buffer->Usage);
            ImGui::Text("  Mapped: %s", buffer->MappedData ? "Yes" : "No");
        }
    }

    // Show error history
    if (ImGui::CollapsingHeader("Error History"))
    {
        for (int i = (int)m_Errors.size() - 1; i >= 0; i--)
        {
            const auto& error = m_Errors[i];
            ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.5f, 1.0f), "Error in %s: %s", error.FunctionName, GetVkResultString(error.Result));
            if (error.Message)
            {
                ImGui::Text("  %s", error.Message);
            }
            if (error.Callstack)
            {
                ImGui::Text("  Callstack: %s", error.Callstack);
            }
        }
    }

    ImGui::End();
}

uint32_t ImGui_ImplVulkan_ResourceManager::FindMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) const
{
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(m_PhysicalDevice, &memProperties);

    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
    {
        if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
        {
            return i;
        }
    }

    IM_ASSERT(0 && "Failed to find suitable memory type");
    return 0;
}

VkCommandBuffer ImGui_ImplVulkan_ResourceManager::BeginSingleTimeCommands() const
{
    VkCommandBufferAllocateInfo allocInfo = {};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = m_CommandPool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer;
    VkResult result = vkAllocateCommandBuffers(m_Device, &allocInfo, &commandBuffer);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkAllocateCommandBuffers", "Failed to allocate command buffer");
        return VK_NULL_HANDLE;
    }

    VkCommandBufferBeginInfo beginInfo = {};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    result = vkBeginCommandBuffer(commandBuffer, &beginInfo);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkBeginCommandBuffer", "Failed to begin command buffer");
        vkFreeCommandBuffers(m_Device, m_CommandPool, 1, &commandBuffer);
        return VK_NULL_HANDLE;
    }

    return commandBuffer;
}

void ImGui_ImplVulkan_ResourceManager::EndSingleTimeCommands(VkCommandBuffer commandBuffer) const
{
    if (commandBuffer == VK_NULL_HANDLE)
        return;

    VkResult result = vkEndCommandBuffer(commandBuffer);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkEndCommandBuffer", "Failed to end command buffer");
        vkFreeCommandBuffers(m_Device, m_CommandPool, 1, &commandBuffer);
        return;
    }

    VkSubmitInfo submitInfo = {};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    result = vkQueueSubmit(m_Queue, 1, &submitInfo, VK_NULL_HANDLE);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkQueueSubmit", "Failed to submit command buffer");
        vkFreeCommandBuffers(m_Device, m_CommandPool, 1, &commandBuffer);
        return;
    }

    result = vkQueueWaitIdle(m_Queue);
    if (result != VK_SUCCESS)
    {
        RecordError(result, "vkQueueWaitIdle", "Failed to wait for queue idle");
    }

    vkFreeCommandBuffers(m_Device, m_CommandPool, 1, &commandBuffer);
}

void ImGui_ImplVulkan_ResourceManager::TransitionImageLayout(VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout) const
{
    VkCommandBuffer commandBuffer = BeginSingleTimeCommands();

    VkImageMemoryBarrier barrier = {};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = 1;

    VkPipelineStageFlags sourceStage;
    VkPipelineStageFlags destinationStage;

    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
    {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

        sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    }
    else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
    {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    }
    else
    {
        IM_ASSERT(0 && "Unsupported layout transition");
    }

    vkCmdPipelineBarrier(commandBuffer, sourceStage, destinationStage, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    EndSingleTimeCommands(commandBuffer);
}

// Helper functions implementation
IMGUI_IMPL_API bool ImGui_ImplVulkan_InitResourceManager(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device, uint32_t queueFamily, VkQueue queue, const VkAllocationCallbacks* allocator)
{
    if (g_ImGui_ImplVulkan_ResourceManager)
    {
        g_ImGui_ImplVulkan_ResourceManager->Shutdown();
        IM_DELETE(g_ImGui_ImplVulkan_ResourceManager);
    }

    g_ImGui_ImplVulkan_ResourceManager = IM_NEW(ImGui_ImplVulkan_ResourceManager);
    return g_ImGui_ImplVulkan_ResourceManager->Init(instance, physicalDevice, device, queueFamily, queue, allocator);
}

IMGUI_IMPL_API void ImGui_ImplVulkan_ShutdownResourceManager()
{
    if (g_ImGui_ImplVulkan_ResourceManager)
    {
        g_ImGui_ImplVulkan_ResourceManager->Shutdown();
        IM_DELETE(g_ImGui_ImplVulkan_ResourceManager);
        g_ImGui_ImplVulkan_ResourceManager = nullptr;
    }
}

IMGUI_IMPL_API ImGui_ImplVulkan_ResourceManager* ImGui_ImplVulkan_GetResourceManager()
{
    return g_ImGui_ImplVulkan_ResourceManager;
}

IMGUI_IMPL_API void ImGui_ImplVulkan_SetDescriptorPoolSize(uint32_t maxSets, const VkDescriptorPoolSize* poolSizes, uint32_t poolSizeCount)
{
    if (g_ImGui_ImplVulkan_ResourceManager)
    {
        g_ImGui_ImplVulkan_ResourceManager->SetDescriptorPoolSize(maxSets, poolSizes, poolSizeCount);
    }
}

IMGUI_IMPL_API bool ImGui_ImplVulkan_CheckFeatureSupport(VkPhysicalDevice physicalDevice, VkPhysicalDeviceFeatures2* features)
{
    if (g_ImGui_ImplVulkan_ResourceManager)
    {
        return g_ImGui_ImplVulkan_ResourceManager->CheckFeatureSupport(physicalDevice, features);
    }
    return false;
}

IMGUI_IMPL_API bool ImGui_ImplVulkan_CheckExtensionSupport(VkPhysicalDevice physicalDevice, const char* extensionName)
{
    if (g_ImGui_ImplVulkan_ResourceManager)
    {
        return g_ImGui_ImplVulkan_ResourceManager->CheckExtensionSupport(physicalDevice, extensionName);
    }
    return false;
}

IMGUI_IMPL_API void ImGui_ImplVulkan_ShowResourceStatsWindow(bool* pOpen)
{
    if (g_ImGui_ImplVulkan_ResourceManager)
    {
        g_ImGui_ImplVulkan_ResourceManager->ShowResourceStatsWindow(pOpen);
    }
}

IMGUI_IMPL_API ImGui_ImplVulkan_ErrorInfo ImGui_ImplVulkan_GetLastError()
{
    if (g_ImGui_ImplVulkan_ResourceManager)
    {
        return g_ImGui_ImplVulkan_ResourceManager->GetLastError();
    }

    ImGui_ImplVulkan_ErrorInfo error;
    memset(&error, 0, sizeof(error));
    error.Result = VK_SUCCESS;
    return error;
}