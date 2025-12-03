// dear imgui: Vulkan Backend Resource Manager Implementation

#include "imgui_impl_vulkan_resource_manager.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cstring>

// Global resource manager instance
ImGui_ImplVulkan_ResourceManager g_ImGuiVulkanResourceManager;

// Helper function to get current timestamp
static uint64_t GetCurrentTimestamp()
{
    return ImGui::GetTime() * 1000000; // Convert to microseconds
}

// Helper function to format Vulkan result code to string
static const char* VkResultToString(VkResult result)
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
        case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
        case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR: return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
        case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
        case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
        case VK_ERROR_INCOMPATIBLE_DISPLAY_KHR: return "VK_ERROR_INCOMPATIBLE_DISPLAY_KHR";
        case VK_ERROR_VALIDATION_FAILED_EXT: return "VK_ERROR_VALIDATION_FAILED_EXT";
        case VK_ERROR_INVALID_SHADER_NV: return "VK_ERROR_INVALID_SHADER_NV";
        default: return "Unknown VkResult";
    }
}

//-----------------------------------------------------------------------------\n// ImGui_ImplVulkan_ResourceManager Implementation\n//-----------------------------------------------------------------------------\n
ImGui_ImplVulkan_ResourceManager::ImGui_ImplVulkan_ResourceManager()
    : m_BackendData(nullptr)
    , m_FallbackDescriptorPool(VK_NULL_HANDLE)
    , m_CurrentFrame(0)
{
    memset(&m_LastError, 0, sizeof(m_LastError));
    memset(&m_Config, 0, sizeof(m_Config));
    
    // Set default configuration
    m_Config.Device = VK_NULL_HANDLE;
    m_Config.PhysicalDevice = VK_NULL_HANDLE;
    m_Config.Queue = VK_NULL_HANDLE;
    m_Config.QueueFamily = 0;
    m_Config.EnableResourceTracking = true;
    m_Config.EnableDescriptorSetCaching = true;
    m_Config.DescriptorSetCacheSize = 64;
    m_Config.DescriptorPoolSize = 1024;
    m_Config.EnableThreadSafety = false;
    m_Config.EnableDebugStackTrace = false;
    m_Config.EnableDebugLogging = true;
    m_Config.MaxRetryAttempts = 3;
}

ImGui_ImplVulkan_ResourceManager::~ImGui_ImplVulkan_ResourceManager()
{
    Shutdown();
}

bool ImGui_ImplVulkan_ResourceManager::Initialize(ImGui_ImplVulkan_Data* backend_data, const ImGui_ImplVulkan_ResourceManagerConfig* config)
{
    // Apply configuration if provided
    if (config)
        m_Config = *config;

    // Validate configuration
    if (!m_Config.Device || !m_Config.PhysicalDevice || !m_Config.Queue)
    {
        LogError(VK_ERROR_INITIALIZATION_FAILED, "ImGui_ImplVulkan_ResourceManager::Initialize", "Invalid device, physical device, or queue in config");
        return false;
    }

    m_BackendData = backend_data;

    // Create fallback descriptor pool
    CreateFallbackDescriptorPool();

    // Reserve space for resources and cache
    if (m_Config.EnableResourceTracking)
        m_Resources.reserve(128);
    if (m_Config.EnableDescriptorSetCaching)
        m_DescriptorSetCache.reserve(m_Config.DescriptorSetCacheSize);

    if (m_Config.EnableDebugLogging)
        IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Initialized with config: tracking=%d, caching=%d, cache_size=%d, pool_size=%d, thread_safe=%d, debug_stack=%d, debug_log=%d, max_retries=%d\n",
            m_Config.EnableResourceTracking, m_Config.EnableDescriptorSetCaching, m_Config.DescriptorSetCacheSize,
            m_Config.DescriptorPoolSize, m_Config.EnableThreadSafety, m_Config.EnableDebugStackTrace,
            m_Config.EnableDebugLogging, m_Config.MaxRetryAttempts);

    return true;
}

void ImGui_ImplVulkan_ResourceManager::Shutdown()
{
    if (!m_BackendData || !m_BackendData->Device)
        return;

    // Flush and destroy descriptor set cache
    FlushDescriptorSetCache();
    m_DescriptorSetCache.clear();

    // Destroy fallback descriptor pool
    DestroyFallbackDescriptorPool();

    // Log resource leaks if any
    if (m_Config.EnableResourceTracking && !m_Resources.empty())
    {
        IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Shutdown: %d resources not properly released!\n", m_Resources.size());
        for (const auto& resource : m_Resources)
        {
            IMGUI_DEBUG_LOG("  Leaked resource: type=%d, handle=%p, ref_count=%d, name=%s\n",
                resource.Type, resource.Handle, resource.ReferenceCount, resource.DebugName);
        }
    }

    // Clear resources
    m_Resources.clear();
    m_BackendData = nullptr;
    m_CurrentFrame = 0;
}

void ImGui_ImplVulkan_ResourceManager::AddResource(ImGui_ImplVulkan_ResourceType type, void* handle, const char* debug_name)
{
    if (!m_Config.EnableResourceTracking || !handle)
        return;

    if (m_Config.EnableThreadSafety)
        m_Mutex.Lock();

    // Check if resource already exists
    for (auto& resource : m_Resources)
    {
        if (resource.Handle == handle)
        {
            resource.ReferenceCount++;
            if (m_Config.EnableThreadSafety)
                m_Mutex.Unlock();
            return;
        }
    }

    // Add new resource
    ImGui_ImplVulkan_Resource new_resource;
    new_resource.Type = type;
    new_resource.Handle = handle;
    new_resource.ReferenceCount = 1;
    strncpy(new_resource.DebugName, debug_name, sizeof(new_resource.DebugName) - 1);
    new_resource.DebugName[sizeof(new_resource.DebugName) - 1] = '\0';

    #ifdef _DEBUG
    if (m_Config.EnableDebugStackTrace)
    {
        // Capture call stack (simplified implementation)
        memset(new_resource.AllocationStack, 0, sizeof(new_resource.AllocationStack));
        // Note: In a real implementation, you would use platform-specific APIs to capture call stack
    }
    #endif

    m_Resources.push_back(new_resource);

    if (m_Config.EnableThreadSafety)
        m_Mutex.Unlock();
}

void ImGui_ImplVulkan_ResourceManager::RemoveResource(void* handle)
{
    if (!m_Config.EnableResourceTracking || !handle)
        return;

    if (m_Config.EnableThreadSafety)
        m_Mutex.Lock();

    for (auto it = m_Resources.begin(); it != m_Resources.end(); ++it)
    {
        if (it->Handle == handle)
        {
            it->ReferenceCount--;
            if (it->ReferenceCount <= 0)
            {
                IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Resource released: type=%d, handle=%p, name=%s\n",
                    it->Type, it->Handle, it->DebugName);
                m_Resources.erase(it);
            }
            break;
        }
    }

    if (m_Config.EnableThreadSafety)
        m_Mutex.Unlock();
}

ImGui_ImplVulkan_Resource* ImGui_ImplVulkan_ResourceManager::FindResource(void* handle)
{
    if (!m_Config.EnableResourceTracking || !handle)
        return nullptr;

    if (m_Config.EnableThreadSafety)
        m_Mutex.Lock();

    for (auto& resource : m_Resources)
    {
        if (resource.Handle == handle)
        {
            if (m_Config.EnableThreadSafety)
                m_Mutex.Unlock();
            return &resource;
        }
    }

    if (m_Config.EnableThreadSafety)
        m_Mutex.Unlock();
    return nullptr;
}

VkDescriptorSet ImGui_ImplVulkan_ResourceManager::AllocateDescriptorSetFromPool(VkDescriptorPool pool)
{
    if (!m_BackendData || !m_BackendData->Device || pool == VK_NULL_HANDLE)
        return VK_NULL_HANDLE;

    VkDescriptorSet descriptor_set;
    VkDescriptorSetAllocateInfo alloc_info = {};
    alloc_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    alloc_info.descriptorPool = pool;
    alloc_info.descriptorSetCount = 1;
    alloc_info.pSetLayouts = &m_BackendData->DescriptorSetLayout;

    VkResult err = vkAllocateDescriptorSets(m_BackendData->Device, &alloc_info, &descriptor_set);
    if (err != VK_SUCCESS)
    {
        LogError(err, "vkAllocateDescriptorSets", "Failed to allocate descriptor set from pool");
        return VK_NULL_HANDLE;
    }

    return descriptor_set;
}

VkDescriptorSet ImGui_ImplVulkan_ResourceManager::AllocateDescriptorSet()
{
    if (!m_BackendData || !m_BackendData->Device)
        return VK_NULL_HANDLE;

    // Try to find a free descriptor set in cache first
    if (m_Config.EnableDescriptorSetCaching)
    {
        if (m_Config.EnableThreadSafety)
            m_Mutex.Lock();

        for (auto& entry : m_DescriptorSetCache)
        {
            if (!entry.IsUsed)
            {
                entry.IsUsed = true;
                entry.LastUsedFrame = m_CurrentFrame;
                if (m_Config.EnableThreadSafety)
                    m_Mutex.Unlock();
                return entry.DescriptorSet;
            }
        }

        if (m_Config.EnableThreadSafety)
            m_Mutex.Unlock();
    }

    // Try to allocate from main pool with retries
    VkDescriptorSet descriptor_set = VK_NULL_HANDLE;
    for (int retry = 0; retry < IMGUI_IMPL_VULKAN_MAX_DESCRIPTOR_ALLOC_RETRIES; retry++)
    {
        descriptor_set = AllocateDescriptorSetFromPool(m_BackendData->DescriptorPool);
        if (descriptor_set != VK_NULL_HANDLE)
            break;

        // Wait a bit before retrying (simplified)
        if (retry < IMGUI_IMPL_VULKAN_MAX_DESCRIPTOR_ALLOC_RETRIES - 1)
            ImGui::GetIO().IniSaver->WaitForChanges(10);
    }

    // If main pool failed, try fallback pool
    if (descriptor_set == VK_NULL_HANDLE)
    {
        IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Main descriptor pool exhausted, using fallback pool\n");
        descriptor_set = AllocateDescriptorSetFromPool(m_FallbackDescriptorPool);
    }

    // Add to cache if enabled and there's space
    if (m_Config.EnableDescriptorSetCaching && descriptor_set != VK_NULL_HANDLE)
    {
        if (m_Config.EnableThreadSafety)
            m_Mutex.Lock();

        if (m_DescriptorSetCache.size() < m_Config.DescriptorSetCacheSize)
        {
            ImGui_ImplVulkan_DescriptorSetCacheEntry entry;
            entry.DescriptorSet = descriptor_set;
            entry.IsUsed = true;
            entry.LastUsedFrame = m_CurrentFrame;
            m_DescriptorSetCache.push_back(entry);
        }

        if (m_Config.EnableThreadSafety)
            m_Mutex.Unlock();
    }

    // Track resource if enabled
    if (m_Config.EnableResourceTracking && descriptor_set != VK_NULL_HANDLE)
        AddResource(ImGui_ImplVulkan_ResourceType_DescriptorSet, descriptor_set, "DescriptorSet");

    return descriptor_set;
}

void ImGui_ImplVulkan_ResourceManager::FreeDescriptorSet(VkDescriptorSet descriptor_set)
{
    if (!m_BackendData || !m_BackendData->Device || descriptor_set == VK_NULL_HANDLE)
        return;

    // If caching is enabled, mark as unused instead of freeing
    if (m_Config.EnableDescriptorSetCaching)
    {
        if (m_Config.EnableThreadSafety)
            m_Mutex.Lock();

        for (auto& entry : m_DescriptorSetCache)
        {
            if (entry.DescriptorSet == descriptor_set)
            {
                entry.IsUsed = false;
                if (m_Config.EnableThreadSafety)
                    m_Mutex.Unlock();
                return;
            }
        }

        if (m_Config.EnableThreadSafety)
            m_Mutex.Unlock();
    }

    // If not in cache, free directly from main pool
    VkResult err = vkFreeDescriptorSets(m_BackendData->Device, m_BackendData->DescriptorPool, 1, &descriptor_set);
    if (err != VK_SUCCESS)
    {
        // If main pool failed, try fallback pool
        err = vkFreeDescriptorSets(m_BackendData->Device, m_FallbackDescriptorPool, 1, &descriptor_set);
        if (err != VK_SUCCESS)
            LogError(err, "vkFreeDescriptorSets", "Failed to free descriptor set");
    }

    // Untrack resource if enabled
    if (m_Config.EnableResourceTracking)
        RemoveResource(descriptor_set);
}

void ImGui_ImplVulkan_ResourceManager::AddTextureReference(VkDescriptorSet descriptor_set)
{
    if (m_Config.EnableResourceTracking)
    {
        ImGui_ImplVulkan_Resource* resource = FindResource(descriptor_set);
        if (resource && resource->Type == ImGui_ImplVulkan_ResourceType_DescriptorSet)
        {
            // Convert to texture resource type when first used as texture
            if (resource->ReferenceCount == 1)
            {
                resource->Type = ImGui_ImplVulkan_ResourceType_Texture;
                strncpy(resource->DebugName, "Texture", sizeof(resource->DebugName) - 1);
            }
            resource->ReferenceCount++;
        }
        else if (!resource)
        {
            // Add new texture resource
            AddResource(ImGui_ImplVulkan_ResourceType_Texture, descriptor_set, "Texture");
        }
    }
}

void ImGui_ImplVulkan_ResourceManager::RemoveTextureReference(VkDescriptorSet descriptor_set)
{
    if (m_Config.EnableResourceTracking)
    {
        ImGui_ImplVulkan_Resource* resource = FindResource(descriptor_set);
        if (resource && resource->Type == ImGui_ImplVulkan_ResourceType_Texture)
        {
            resource->ReferenceCount--;
            if (resource->ReferenceCount <= 1)
            {
                // Convert back to descriptor set when no longer used as texture
                resource->Type = ImGui_ImplVulkan_ResourceType_DescriptorSet;
                strncpy(resource->DebugName, "DescriptorSet", sizeof(resource->DebugName) - 1);
            }
            if (resource->ReferenceCount <= 0)
            {
                RemoveResource(descriptor_set);
                FreeDescriptorSet(descriptor_set);
            }
        }
    }
    else
    {
        // If not tracking, just free the descriptor set
        FreeDescriptorSet(descriptor_set);
    }
}

void ImGui_ImplVulkan_ResourceManager::TrackBuffer(VkBuffer buffer, const char* debug_name)
{
    AddResource(ImGui_ImplVulkan_ResourceType_Buffer, buffer, debug_name ? debug_name : "Buffer");
}

void ImGui_ImplVulkan_ResourceManager::UntrackBuffer(VkBuffer buffer)
{
    RemoveResource(buffer);
}

bool ImGui_ImplVulkan_ResourceManager::HandleDeviceLost()
{
    IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Handling device lost event...\n");

    if (!m_BackendData)
        return false;

    // Log the error
    LogError(VK_ERROR_DEVICE_LOST, "HandleDeviceLost", "Device lost detected, attempting recovery");

    // Flush all caches
    FlushDescriptorSetCache();

    // Clear resource tracking
    m_Resources.clear();

    // Note: Full device recovery would require reinitializing the entire Vulkan context
    // This is a simplified implementation - in a real application, you would:
    // 1. Destroy all Vulkan objects
    // 2. Recreate the device and swap chain
    // 3. Recreate all pipelines, descriptor sets, and resources
    // 4. Restore any application-specific state

    IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Device lost recovery completed (simplified implementation)\n");
    return true;
}

bool ImGui_ImplVulkan_ResourceManager::RecoverFromError(VkResult result, const char* function_name)
{
    switch (result)
    {
        case VK_ERROR_DEVICE_LOST:
            return HandleDeviceLost();
        
        case VK_ERROR_OUT_OF_HOST_MEMORY:
        case VK_ERROR_OUT_OF_DEVICE_MEMORY:
            IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Out of memory error in %s, attempting to free resources...\n", function_name);
            FlushDescriptorSetCache();
            return true; // Return true to indicate recovery attempt
        
        case VK_ERROR_FRAGMENTED_POOL:
            IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Fragmented pool error in %s, attempting to flush cache...\n", function_name);
            FlushDescriptorSetCache();
            return true;
        
        default:
            // Other errors may not be recoverable
            return false;
    }
}

const ImGui_ImplVulkan_ErrorInfo* ImGui_ImplVulkan_ResourceManager::GetLastError() const
{
    return &m_LastError;
}

void ImGui_ImplVulkan_ResourceManager::ClearLastError()
{
    memset(&m_LastError, 0, sizeof(m_LastError));
}

void ImGui_ImplVulkan_ResourceManager::SetDescriptorPoolSize(uint32_t new_size)
{
    m_Config.DescriptorSetCacheSize = new_size;
    
    if (m_Config.EnableDescriptorSetCaching && m_DescriptorSetCache.capacity() < new_size)
        m_DescriptorSetCache.reserve(new_size);
    
    IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Descriptor pool size set to %d\n", new_size);
}

void ImGui_ImplVulkan_ResourceManager::FlushDescriptorSetCache()
{
    if (!m_Config.EnableDescriptorSetCaching || m_DescriptorSetCache.empty())
        return;

    IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Flushing descriptor set cache...\n");

    if (m_Config.EnableThreadSafety)
        m_Mutex.Lock();

    // Collect all used descriptor sets to free
    ImVector<VkDescriptorSet> used_sets;
    ImVector<VkDescriptorSet> unused_sets;
    
    for (const auto& entry : m_DescriptorSetCache)
    {
        if (entry.IsUsed)
            used_sets.push_back(entry.DescriptorSet);
        else
            unused_sets.push_back(entry.DescriptorSet);
    }

    // Free unused sets
    if (!unused_sets.empty())
    {
        VkResult err = vkFreeDescriptorSets(m_BackendData->Device, m_BackendData->DescriptorPool, unused_sets.size(), unused_sets.Data);
        if (err != VK_SUCCESS)
        {
            // Try fallback pool
            err = vkFreeDescriptorSets(m_BackendData->Device, m_FallbackDescriptorPool, unused_sets.size(), unused_sets.Data);
            if (err != VK_SUCCESS)
                LogError(err, "vkFreeDescriptorSets", "Failed to free descriptor sets during cache flush");
        }
        
        IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Freed %d unused descriptor sets\n", unused_sets.size());
    }

    // Keep used sets but mark them as unused for next frame
    m_DescriptorSetCache.clear();
    for (const auto& set : used_sets)
    {
        ImGui_ImplVulkan_DescriptorSetCacheEntry entry;
        entry.DescriptorSet = set;
        entry.IsUsed = false;
        entry.LastUsedFrame = m_CurrentFrame;
        m_DescriptorSetCache.push_back(entry);
    }

    if (m_Config.EnableThreadSafety)
        m_Mutex.Unlock();
}

bool ImGui_ImplVulkan_ResourceManager::CheckFeatureSupport(VkPhysicalDeviceFeatures features)
{
    if (!m_BackendData || !m_BackendData->VulkanInitInfo.PhysicalDevice)
        return false;

    VkPhysicalDeviceFeatures available_features;
    vkGetPhysicalDeviceFeatures(m_BackendData->VulkanInitInfo.PhysicalDevice, &available_features);

    // Check if all requested features are available
    // Note: This is a simplified check - you may need to check specific features based on your needs
    return memcmp(&features, &available_features, sizeof(VkPhysicalDeviceFeatures)) == 0;
}

bool ImGui_ImplVulkan_ResourceManager::CheckExtensionSupport(const char* extension_name)
{
    if (!m_BackendData || !m_BackendData->VulkanInitInfo.PhysicalDevice || !extension_name)
        return false;

    uint32_t extension_count = 0;
    vkEnumerateDeviceExtensionProperties(m_BackendData->VulkanInitInfo.PhysicalDevice, nullptr, &extension_count, nullptr);
    
    if (extension_count == 0)
        return false;

    ImVector<VkExtensionProperties> extensions;
    extensions.resize(extension_count);
    vkEnumerateDeviceExtensionProperties(m_BackendData->VulkanInitInfo.PhysicalDevice, nullptr, &extension_count, extensions.Data);

    for (const auto& extension : extensions)
    {
        if (strcmp(extension.extensionName, extension_name) == 0)
            return true;
    }

    return false;
}

void ImGui_ImplVulkan_ResourceManager::ShowResourceStatsWindow(bool* p_open)
{
    ImGui::SetNextWindowSize(ImVec2(500, 400), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("ImGui Vulkan Resource Stats", p_open))
    {
        ImGui::End();
        return;
    }

    // General statistics
    ImGui::Text("General:");
    ImGui::Indent();
    ImGui::Text("Current Frame: %llu", m_CurrentFrame);
    ImGui::Text("Resource Tracking: %s", m_Config.EnableResourceTracking ? "Enabled" : "Disabled");
    ImGui::Text("Descriptor Caching: %s", m_Config.EnableDescriptorSetCaching ? "Enabled" : "Disabled");
    ImGui::Text("Thread Safety: %s", m_Config.EnableThreadSafety ? "Enabled" : "Disabled");
    ImGui::Unindent();

    ImGui::Separator();

    // Resource counts
    ImGui::Text("Resource Counts:");
    ImGui::Indent();
    ImGui::Text("Total Resources: %d", GetResourceCount());
    ImGui::Text("Textures: %d", GetResourceCount(ImGui_ImplVulkan_ResourceType_Texture));
    ImGui::Text("Descriptor Sets: %d", GetResourceCount(ImGui_ImplVulkan_ResourceType_DescriptorSet));
    ImGui::Text("Buffers: %d", GetResourceCount(ImGui_ImplVulkan_ResourceType_Buffer));
    ImGui::Unindent();

    ImGui::Separator();

    // Descriptor set cache statistics
    if (m_Config.EnableDescriptorSetCaching)
    {
        ImGui::Text("Descriptor Set Cache:");
        ImGui::Indent();
        ImGui::Text("Cache Size: %d / %d", m_DescriptorSetCache.size(), m_Config.DescriptorSetCacheSize);
        ImGui::Text("Active Sets: %d", GetActiveDescriptorSetCount());
        ImGui::Unindent();
    }

    ImGui::Separator();

    // Last error information
    if (m_LastError.Result != VK_SUCCESS)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Last Error:");
        ImGui::Indent();
        ImGui::Text("Result: %s", VkResultToString(m_LastError.Result));
        ImGui::Text("Function: %s", m_LastError.FunctionName);
        ImGui::Text("Message: %s", m_LastError.Message);
        ImGui::Text("Time: %llu us", m_LastError.Timestamp);
        if (ImGui::Button("Clear Error"))
            ClearLastError();
        ImGui::Unindent();
    }

    ImGui::Separator();

    // Resource list (debug only)
    #ifdef _DEBUG
    if (m_Config.EnableResourceTracking && ImGui::CollapsingHeader("Resource List"))
    {
        ImGui::BeginChild("Resources", ImVec2(0, 200), true);
        for (const auto& resource : m_Resources)
        {
            const char* type_str = "Unknown";
            switch (resource.Type)
            {
                case ImGui_ImplVulkan_ResourceType_Texture: type_str = "Texture";
 break;
                case ImGui_ImplVulkan_ResourceType_DescriptorSet: type_str = "DescriptorSet";
 break;
                case ImGui_ImplVulkan_ResourceType_Buffer: type_str = "Buffer";
 break;
            }
            ImGui::Text("%s: %p (ref: %d) - %s", type_str, resource.Handle, resource.ReferenceCount, resource.DebugName);
        }
        ImGui::EndChild();
    }
    #endif

    ImGui::End();
}

void ImGui_ImplVulkan_ResourceManager::LogResourceUsage()
{
    IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Resource Usage Report:\n");
    IMGUI_DEBUG_LOG("  Total Resources: %d\n", GetResourceCount());
    IMGUI_DEBUG_LOG("  Textures: %d\n", GetResourceCount(ImGui_ImplVulkan_ResourceType_Texture));
    IMGUI_DEBUG_LOG("  Descriptor Sets: %d\n", GetResourceCount(ImGui_ImplVulkan_ResourceType_DescriptorSet));
    IMGUI_DEBUG_LOG("  Buffers: %d\n", GetResourceCount(ImGui_ImplVulkan_ResourceType_Buffer));
    
    if (m_Config.EnableDescriptorSetCaching)
    {
        IMGUI_DEBUG_LOG("  Descriptor Cache: %d / %d (active: %d)\n", 
            m_DescriptorSetCache.size(), m_Config.DescriptorSetCacheSize, GetActiveDescriptorSetCount());
    }
}

int ImGui_ImplVulkan_ResourceManager::GetResourceCount(ImGui_ImplVulkan_ResourceType type) const
{
    if (!m_Config.EnableResourceTracking)
        return -1; // Indicate tracking is disabled

    if (type == ImGui_ImplVulkan_ResourceType_Other)
        return m_Resources.size();

    int count = 0;
    for (const auto& resource : m_Resources)
    {
        if (resource.Type == type)
            count++;
    }
    return count;
}

int ImGui_ImplVulkan_ResourceManager::GetActiveDescriptorSetCount() const
{
    if (!m_Config.EnableDescriptorSetCaching)
        return -1;

    int count = 0;
    for (const auto& entry : m_DescriptorSetCache)
    {
        if (entry.IsUsed)
            count++;
    }
    return count;
}

void ImGui_ImplVulkan_ResourceManager::BeginFrame()
{
    m_CurrentFrame++;
}

void ImGui_ImplVulkan_ResourceManager::EndFrame()
{
    // Optional: Perform per-frame maintenance
    if (m_CurrentFrame % 60 == 0) // Every second at 60fps
    {
        LogResourceUsage();
    }
}

void ImGui_ImplVulkan_ResourceManager::CreateFallbackDescriptorPool()
{
    if (!m_BackendData || !m_BackendData->Device)
        return;

    // Create a fallback descriptor pool with fixed size
    VkDescriptorPoolSize pool_sizes[] = {
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 32 },
    };

    VkDescriptorPoolCreateInfo pool_info = {};
    pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool_info.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    pool_info.maxSets = 32;
    pool_info.poolSizeCount = IM_ARRAYSIZE(pool_sizes);
    pool_info.pPoolSizes = pool_sizes;

    VkResult err = vkCreateDescriptorPool(m_BackendData->Device, &pool_info, m_BackendData->VulkanInitInfo.Allocator, &m_FallbackDescriptorPool);
    if (err != VK_SUCCESS)
        LogError(err, "vkCreateDescriptorPool", "Failed to create fallback descriptor pool");
    else
        IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Fallback descriptor pool created\n");
}

void ImGui_ImplVulkan_ResourceManager::DestroyFallbackDescriptorPool()
{
    if (m_BackendData && m_BackendData->Device && m_FallbackDescriptorPool != VK_NULL_HANDLE)
    {
        vkDestroyDescriptorPool(m_BackendData->Device, m_FallbackDescriptorPool, m_BackendData->VulkanInitInfo.Allocator);
        m_FallbackDescriptorPool = VK_NULL_HANDLE;
        IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Fallback descriptor pool destroyed\n");
    }
}

void ImGui_ImplVulkan_ResourceManager::LogError(VkResult result, const char* function_name, const char* message)
{
    m_LastError.Result = result;
    strncpy(m_LastError.FunctionName, function_name, sizeof(m_LastError.FunctionName) - 1);
    m_LastError.FunctionName[sizeof(m_LastError.FunctionName) - 1] = '\0';
    strncpy(m_LastError.Message, message, sizeof(m_LastError.Message) - 1);
    m_LastError.Message[sizeof(m_LastError.Message) - 1] = '\0';
    m_LastError.Timestamp = GetCurrentTimestamp();

    if (m_Config.EnableDebugLogging)
        IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] ERROR: %s in %s - %s\n", 
            VkResultToString(result), function_name, message);
}

//-----------------------------------------------------------------------------
// API Functions Implementation
//-----------------------------------------------------------------------------

ImGui_ImplVulkan_ResourceManager* ImGui_ImplVulkan_CreateResourceManager(const ImGui_ImplVulkan_ResourceManagerConfig* config)
{
    ImGui_ImplVulkan_ResourceManager* rm = new ImGui_ImplVulkan_ResourceManager();
    if (rm && !rm->Initialize(nullptr, config))
    {
        delete rm;
        return nullptr;
    }
    return rm;
}

void ImGui_ImplVulkan_DestroyResourceManager(ImGui_ImplVulkan_ResourceManager* resource_manager)
{
    if (resource_manager)
    {
        resource_manager->Shutdown();
        delete resource_manager;
    }
}

bool ImGui_ImplVulkan_InitWithResourceManager(ImGui_ImplVulkan_InitInfo* info, ImGui_ImplVulkan_ResourceManager* resource_manager)
{
    if (!resource_manager)
        return false;

    // First initialize the standard Vulkan backend
    if (!ImGui_ImplVulkan_Init(info))
        return false;

    // Then link the resource manager to the backend data
    ImGui_ImplVulkan_Data* bd = ImGui_ImplVulkan_GetBackendData();
    if (!bd)
    {
        ImGui_ImplVulkan_Shutdown();
        return false;
    }

    // Update the resource manager with backend data
    ImGui_ImplVulkan_ResourceManagerConfig rm_config = resource_manager->m_Config;
    if (!resource_manager->Initialize(bd, &rm_config))
    {
        ImGui_ImplVulkan_Shutdown();
        return false;
    }

    return true;
}

void ImGui_ImplVulkan_SetResourceManagerConfig(ImGui_ImplVulkan_ResourceManager* resource_manager, const ImGui_ImplVulkan_ResourceManagerConfig* config)
{
    if (resource_manager && config)
    {
        // Note: Runtime config changes should be handled carefully
        resource_manager->m_Config = *config;
        if (resource_manager->m_Config.EnableDebugLogging)
            IMGUI_DEBUG_LOG("[ImGuiVulkanResourceManager] Resource manager config updated at runtime\n");
    }
}

const ImGui_ImplVulkan_ErrorInfo* ImGui_ImplVulkan_GetLastError(ImGui_ImplVulkan_ResourceManager* resource_manager)
{
    return resource_manager ? resource_manager->GetLastError() : nullptr;
}

void ImGui_ImplVulkan_ShowResourceStatsWindow(ImGui_ImplVulkan_ResourceManager* resource_manager, bool* p_open)
{
    if (resource_manager)
        resource_manager->ShowResourceStatsWindow(p_open);
}

bool ImGui_ImplVulkan_CheckFeatureSupport(ImGui_ImplVulkan_ResourceManager* resource_manager, VkPhysicalDeviceFeatures features)
{
    return resource_manager ? resource_manager->CheckFeatureSupport(features) : false;
}

bool ImGui_ImplVulkan_CheckExtensionSupport(ImGui_ImplVulkan_ResourceManager* resource_manager, const char* extension_name)
{
    return resource_manager ? resource_manager->CheckExtensionSupport(extension_name) : false;
}

void ImGui_ImplVulkan_SetDescriptorPoolSize(ImGui_ImplVulkan_ResourceManager* resource_manager, uint32_t new_size)
{
    if (resource_manager)
        resource_manager->SetDescriptorPoolSize(new_size);
}

int ImGui_ImplVulkan_GetResourceCount(ImGui_ImplVulkan_ResourceManager* resource_manager, ImGui_ImplVulkan_ResourceType type)
{
    return resource_manager ? resource_manager->GetResourceCount(type) : -1;
}
