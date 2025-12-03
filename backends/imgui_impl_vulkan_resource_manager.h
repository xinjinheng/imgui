// dear imgui: Vulkan Backend Resource Manager
// This file adds comprehensive resource management and error recovery mechanisms to the Vulkan backend.

#pragma once
#ifndef IMGUI_DISABLE
#include "imgui_impl_vulkan.h"

// Maximum number of retry attempts for descriptor set allocation
#define IMGUI_IMPL_VULKAN_MAX_DESCRIPTOR_ALLOC_RETRIES 3

// Resource types for tracking
typedef enum ImGui_ImplVulkan_ResourceType
{
    ImGui_ImplVulkan_ResourceType_Texture,
    ImGui_ImplVulkan_ResourceType_DescriptorSet,
    ImGui_ImplVulkan_ResourceType_Buffer,
    ImGui_ImplVulkan_ResourceType_Other
} ImGui_ImplVulkan_ResourceType;

// Resource tracking structure
struct ImGui_ImplVulkan_Resource
{
    ImGui_ImplVulkan_ResourceType Type;
    void* Handle;
    int ReferenceCount;
    char DebugName[64];
    #ifdef _DEBUG
    void* AllocationStack[16]; // Call stack at allocation time (debug mode only)
    #endif
};

// Descriptor set cache entry
struct ImGui_ImplVulkan_DescriptorSetCacheEntry
{
    VkDescriptorSet DescriptorSet;
    bool IsUsed;
    uint64_t LastUsedFrame;
};

// Resource manager configuration
struct ImGui_ImplVulkan_ResourceManagerConfig
{
    VkDevice Device;                     // Vulkan device handle
    VkPhysicalDevice PhysicalDevice;     // Vulkan physical device handle
    VkQueue Queue;                       // Vulkan queue handle
    uint32_t QueueFamily;                // Vulkan queue family index
    bool EnableResourceTracking;         // Enable detailed resource tracking
    bool EnableDescriptorSetCaching;     // Enable descriptor set caching
    uint32_t DescriptorSetCacheSize;     // Maximum size of descriptor set cache
    uint32_t DescriptorPoolSize;         // Size of the main descriptor pool
    bool EnableThreadSafety;            // Enable thread-safe resource operations
    bool EnableDebugStackTrace;         // Enable debug stack traces for resources
    bool EnableDebugLogging;            // Enable debug logging
    uint32_t MaxRetryAttempts;          // Maximum number of retry attempts for operations
};

// Error information structure
struct ImGui_ImplVulkan_ErrorInfo
{
    VkResult Result;                     // Vulkan API result code
    char FunctionName[64];               // Name of the Vulkan function that failed
    char Message[256];                   // Detailed error message
    uint64_t Timestamp;                  // Time when the error occurred
};

// Resource manager class
class ImGui_ImplVulkan_ResourceManager
{
private:
    ImGui_ImplVulkan_Data*               m_BackendData;
    ImGui_ImplVulkan_ResourceManagerConfig m_Config;
    ImVector<ImGui_ImplVulkan_Resource>  m_Resources;
    ImVector<ImGui_ImplVulkan_DescriptorSetCacheEntry> m_DescriptorSetCache;
    VkDescriptorPool                     m_FallbackDescriptorPool;
    ImGui_ImplVulkan_ErrorInfo           m_LastError;
    ImMutex                              m_Mutex; // For thread safety
    uint64_t                             m_CurrentFrame;

    // Helper functions
    void AddResource(ImGui_ImplVulkan_ResourceType type, void* handle, const char* debug_name);
    void RemoveResource(void* handle);
    ImGui_ImplVulkan_Resource* FindResource(void* handle);
    VkDescriptorSet AllocateDescriptorSetFromPool(VkDescriptorPool pool);
    void CreateFallbackDescriptorPool();
    void DestroyFallbackDescriptorPool();
    void LogError(VkResult result, const char* function_name, const char* message);

public:
    ImGui_ImplVulkan_ResourceManager();
    ~ImGui_ImplVulkan_ResourceManager();

    // Initialization and shutdown
    bool Initialize(ImGui_ImplVulkan_Data* backend_data, const ImGui_ImplVulkan_ResourceManagerConfig* config = nullptr);
    void Shutdown();

    // Resource management
    VkDescriptorSet AllocateDescriptorSet();
    void FreeDescriptorSet(VkDescriptorSet descriptor_set);
    void AddTextureReference(VkDescriptorSet descriptor_set);
    void RemoveTextureReference(VkDescriptorSet descriptor_set);
    void TrackBuffer(VkBuffer buffer, const char* debug_name = "Buffer");
    void UntrackBuffer(VkBuffer buffer);

    // Error handling and recovery
    bool HandleDeviceLost();
    bool RecoverFromError(VkResult result, const char* function_name);
    const ImGui_ImplVulkan_ErrorInfo* GetLastError() const;
    void ClearLastError();

    // Performance optimization
    void SetDescriptorPoolSize(uint32_t new_size);
    void FlushDescriptorSetCache();

    // Compatibility and feature checking
    bool CheckFeatureSupport(VkPhysicalDeviceFeatures features);
    bool CheckExtensionSupport(const char* extension_name);

    // Debug and statistics
    void ShowResourceStatsWindow(bool* p_open = nullptr);
    void LogResourceUsage();
    int GetResourceCount(ImGui_ImplVulkan_ResourceType type = ImGui_ImplVulkan_ResourceType_Other) const;
    int GetActiveDescriptorSetCount() const;

    // Frame management
    void BeginFrame();
    void EndFrame();
};

// Global resource manager instance (extern for access from implementation)
extern ImGui_ImplVulkan_ResourceManager g_ImGuiVulkanResourceManager;

// New API functions to be added to imgui_impl_vulkan.h
IMGUI_IMPL_API ImGui_ImplVulkan_ResourceManager* ImGui_ImplVulkan_CreateResourceManager(const ImGui_ImplVulkan_ResourceManagerConfig* config);
IMGUI_IMPL_API void             ImGui_ImplVulkan_DestroyResourceManager(ImGui_ImplVulkan_ResourceManager* resource_manager);
IMGUI_IMPL_API bool             ImGui_ImplVulkan_InitWithResourceManager(ImGui_ImplVulkan_InitInfo* info, ImGui_ImplVulkan_ResourceManager* resource_manager);
IMGUI_IMPL_API void             ImGui_ImplVulkan_SetResourceManagerConfig(ImGui_ImplVulkan_ResourceManager* resource_manager, const ImGui_ImplVulkan_ResourceManagerConfig* config);
IMGUI_IMPL_API const ImGui_ImplVulkan_ErrorInfo* ImGui_ImplVulkan_GetLastError(ImGui_ImplVulkan_ResourceManager* resource_manager);
IMGUI_IMPL_API void             ImGui_ImplVulkan_ShowResourceStatsWindow(ImGui_ImplVulkan_ResourceManager* resource_manager, bool* p_open = nullptr);
IMGUI_IMPL_API bool             ImGui_ImplVulkan_CheckFeatureSupport(ImGui_ImplVulkan_ResourceManager* resource_manager, VkPhysicalDeviceFeatures features);
IMGUI_IMPL_API bool             ImGui_ImplVulkan_CheckExtensionSupport(ImGui_ImplVulkan_ResourceManager* resource_manager, const char* extension_name);
IMGUI_IMPL_API void             ImGui_ImplVulkan_SetDescriptorPoolSize(ImGui_ImplVulkan_ResourceManager* resource_manager, uint32_t new_size);
IMGUI_IMPL_API int              ImGui_ImplVulkan_GetResourceCount(ImGui_ImplVulkan_ResourceManager* resource_manager, ImGui_ImplVulkan_ResourceType type);

#endif // IMGUI_DISABLE
