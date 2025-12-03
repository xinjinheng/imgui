// dear imgui: Vulkan Backend Resource Manager
// This file provides additional resource management and error recovery functionality for the Vulkan backend.
// It is designed to be used along with the standard imgui_impl_vulkan.h/.cpp files.

#pragma once
#ifndef IMGUI_DISABLE
#include "imgui.h"
#include "imgui_impl_vulkan.h"

// Forward declarations
class ImGui_ImplVulkan_ResourceManager;
struct ImGui_ImplVulkan_TextureResource;
struct ImGui_ImplVulkan_DescriptorSetResource;
struct ImGui_ImplVulkan_BufferResource;

// Resource types
enum ImGui_ImplVulkan_ResourceType
{
    IMGUI_IMPL_VULKAN_RESOURCE_TYPE_TEXTURE,
    IMGUI_IMPL_VULKAN_RESOURCE_TYPE_DESCRIPTOR_SET,
    IMGUI_IMPL_VULKAN_RESOURCE_TYPE_BUFFER,
    IMGUI_IMPL_VULKAN_RESOURCE_TYPE_COUNT
};

// Resource information structure
struct ImGui_ImplVulkan_ResourceInfo
{
    ImGui_ImplVulkan_ResourceType Type;
    void* Resource;
    uint32_t ReferenceCount;
    const char* CreateCallstack;
    const char* LastUseCallstack;
    uint64_t CreateTime;
    uint64_t LastUseTime;
};

// Texture resource structure
struct ImGui_ImplVulkan_TextureResource
{
    VkSampler Sampler;
    VkImageView ImageView;
    VkImage Image;
    VkDeviceMemory Memory;
    VkDescriptorSet DescriptorSet;
    VkImageLayout ImageLayout;
    uint32_t Width;
    uint32_t Height;
    VkFormat Format;
    uint32_t ReferenceCount;
};

// DescriptorSet resource structure
struct ImGui_ImplVulkan_DescriptorSetResource
{
    VkDescriptorSet DescriptorSet;
    VkDescriptorPool DescriptorPool;
    VkDescriptorSetLayout DescriptorSetLayout;
    ImGui_ImplVulkan_ResourceType ResourceType;
    void* OwnerResource;
    uint32_t ReferenceCount;
};

// Buffer resource structure
struct ImGui_ImplVulkan_BufferResource
{
    VkBuffer Buffer;
    VkDeviceMemory Memory;
    VkBufferUsageFlags Usage;
    VkDeviceSize Size;
    void* MappedData;
    uint32_t ReferenceCount;
};

// Error information structure
struct ImGui_ImplVulkan_ErrorInfo
{
    VkResult Result;
    const char* FunctionName;
    const char* Message;
    const char* Callstack;
    uint64_t Time;
};

// DescriptorPool configuration structure
struct ImGui_ImplVulkan_DescriptorPoolConfig
{
    uint32_t MaxSets;
    VkDescriptorPoolSize PoolSizes[10];
    uint32_t PoolSizeCount;
};

// Resource manager class
class ImGui_ImplVulkan_ResourceManager
{
public:
    ImGui_ImplVulkan_ResourceManager();
    ~ImGui_ImplVulkan_ResourceManager();

    // Initialize the resource manager
    bool Init(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device, uint32_t queueFamily, VkQueue queue, const VkAllocationCallbacks* allocator = nullptr);

    // Shutdown the resource manager
    void Shutdown();

    // Texture management
    ImGui_ImplVulkan_TextureResource* CreateTexture(uint32_t width, uint32_t height, VkFormat format, VkImageUsageFlags usage, VkSampler sampler = nullptr);
    void DestroyTexture(ImGui_ImplVulkan_TextureResource* texture);
    void AddTextureReference(ImGui_ImplVulkan_TextureResource* texture);
    void RemoveTextureReference(ImGui_ImplVulkan_TextureResource* texture);
    ImGui_ImplVulkan_TextureResource* FindTextureByDescriptorSet(VkDescriptorSet descriptorSet);

    // DescriptorSet management
    ImGui_ImplVulkan_DescriptorSetResource* AllocateDescriptorSet(VkDescriptorSetLayout layout, ImGui_ImplVulkan_ResourceType resourceType = IMGUI_IMPL_VULKAN_RESOURCE_TYPE_DESCRIPTOR_SET, void* ownerResource = nullptr);
    void FreeDescriptorSet(ImGui_ImplVulkan_DescriptorSetResource* descriptorSetResource);
    void AddDescriptorSetReference(ImGui_ImplVulkan_DescriptorSetResource* descriptorSetResource);
    void RemoveDescriptorSetReference(ImGui_ImplVulkan_DescriptorSetResource* descriptorSetResource);

    // Buffer management
    ImGui_ImplVulkan_BufferResource* CreateBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties);
    void DestroyBuffer(ImGui_ImplVulkan_BufferResource* buffer);
    void* MapBuffer(ImGui_ImplVulkan_BufferResource* buffer);
    void UnmapBuffer(ImGui_ImplVulkan_BufferResource* buffer);

    // DescriptorPool management
    bool CreateDescriptorPool(const ImGui_ImplVulkan_DescriptorPoolConfig& config);
    void DestroyDescriptorPool();
    void SetDescriptorPoolSize(uint32_t maxSets, const VkDescriptorPoolSize* poolSizes, uint32_t poolSizeCount);
    VkDescriptorPool GetDescriptorPool() const { return m_DescriptorPool; }

    // Error handling
    void RecordError(VkResult result, const char* functionName, const char* message = nullptr) const;
    ImGui_ImplVulkan_ErrorInfo GetLastError() const;
    void ClearErrors();

    // Device lost recovery
    bool HandleDeviceLost();
    bool ReinitializeDevice(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device, uint32_t queueFamily, VkQueue queue);

    // Feature support
    bool CheckFeatureSupport(VkPhysicalDevice physicalDevice, VkPhysicalDeviceFeatures2* features) const;
    bool CheckExtensionSupport(VkPhysicalDevice physicalDevice, const char* extensionName) const;

    // Resource statistics
    void GetResourceStatistics(uint32_t* textureCount, uint32_t* descriptorSetCount, uint32_t* bufferCount, uint64_t* totalMemoryUsage) const;
    void ShowResourceStatsWindow(bool* pOpen = nullptr);

    // Debugging
    void EnableDebugMode(bool enable) { m_DebugMode = enable; }
    bool IsDebugModeEnabled() const { return m_DebugMode; }

private:
    // Private helper functions
    const char* GetVkResultString(VkResult result) const;
    const char* GetResourceTypeString(ImGui_ImplVulkan_ResourceType type) const;
    void* AllocateMemory(size_t size, bool zeroInitialize = false);
    void FreeMemory(void* ptr);
    uint32_t FindMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) const;
    VkCommandBuffer BeginSingleTimeCommands() const;
    void EndSingleTimeCommands(VkCommandBuffer commandBuffer) const;
    void TransitionImageLayout(VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout) const;
    std::string GetCallstack() const;

    // Member variables
    VkInstance m_Instance;
    VkPhysicalDevice m_PhysicalDevice;
    VkDevice m_Device;
    uint32_t m_QueueFamily;
    VkQueue m_Queue;
    const VkAllocationCallbacks* m_Allocator;

    VkDescriptorPool m_DescriptorPool;
    ImGui_ImplVulkan_DescriptorPoolConfig m_DescriptorPoolConfig;

    VkCommandPool m_CommandPool;

    ImVector<ImGui_ImplVulkan_TextureResource*> m_Textures;
    ImVector<ImGui_ImplVulkan_DescriptorSetResource*> m_DescriptorSets;
    ImVector<ImGui_ImplVulkan_BufferResource*> m_Buffers;

    ImVector<ImGui_ImplVulkan_ErrorInfo> m_Errors;

    bool m_DebugMode;
    mutable ImGuiMutex m_Mutex;
};

// Global resource manager instance
IMGUI_IMPL_API extern ImGui_ImplVulkan_ResourceManager* g_ImGui_ImplVulkan_ResourceManager;

// Helper functions
IMGUI_IMPL_API bool ImGui_ImplVulkan_InitResourceManager(VkInstance instance, VkPhysicalDevice physicalDevice, VkDevice device, uint32_t queueFamily, VkQueue queue, const VkAllocationCallbacks* allocator = nullptr);
IMGUI_IMPL_API void ImGui_ImplVulkan_ShutdownResourceManager();
IMGUI_IMPL_API ImGui_ImplVulkan_ResourceManager* ImGui_ImplVulkan_GetResourceManager();
IMGUI_IMPL_API void ImGui_ImplVulkan_SetDescriptorPoolSize(uint32_t maxSets, const VkDescriptorPoolSize* poolSizes, uint32_t poolSizeCount);
IMGUI_IMPL_API bool ImGui_ImplVulkan_CheckFeatureSupport(VkPhysicalDevice physicalDevice, VkPhysicalDeviceFeatures2* features);
IMGUI_IMPL_API bool ImGui_ImplVulkan_CheckExtensionSupport(VkPhysicalDevice physicalDevice, const char* extensionName);
IMGUI_IMPL_API void ImGui_ImplVulkan_ShowResourceStatsWindow(bool* pOpen = nullptr);
IMGUI_IMPL_API ImGui_ImplVulkan_ErrorInfo ImGui_ImplVulkan_GetLastError();

#endif // #ifndef IMGUI_DISABLE