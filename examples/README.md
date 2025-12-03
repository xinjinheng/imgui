# ImGui Vulkan Resource Manager Example

This example demonstrates the new resource management and error recovery mechanism for the Dear ImGui Vulkan backend.

## Features

### Resource Tracking Management
- **Centralized Resource Management**: All Vulkan resources (textures, descriptor sets, buffers) are managed by the `ImGui_ImplVulkan_ResourceManager` class.
- **Reference Counting**: Each texture resource has a reference count to prevent premature destruction.
- **Automatic Resource Recycling**: Resources are automatically released when their reference count reaches zero.

### Error Handling and Recovery
- **Detailed Error Checking**: All Vulkan API calls include error checking and logging.
- **DescriptorSet Allocation Retry**: Automatic retry mechanism (up to 3 times) when descriptor set allocation fails.
- **Device Lost Recovery**: Graceful recovery from `VK_ERROR_DEVICE_LOST` and other fatal errors.
- **Error Query**: `ImGui_ImplVulkan_GetLastError` function to query recent error information.

### Performance Optimization
- **DescriptorSet Cache Pool**: Reduces overhead from frequent allocation/release.
- **Dynamic DescriptorPool Size**: `ImGui_ImplVulkan_SetDescriptorPoolSize` interface to adjust pool size.
- **Thread Safety**: Resource management operations are thread-safe for multi-threaded texture loading.

### Compatibility Adaptation
- **Vulkan Version Support**: Compatible with Vulkan 1.0 to 1.3.
- **Feature Check**: `ImGui_ImplVulkan_CheckFeatureSupport` function to check device capabilities.

### Debug Enhancement
- **Resource Stats Window**: `ImGui_ImplVulkan_ShowResourceStatsWindow` to display current resource usage.
- **Call Stack Tracking**: In debug mode, resource creation and release call stacks are recorded for leak detection.

## Building the Example

### Prerequisites
- CMake 3.10 or higher
- Vulkan SDK
- GLFW

### Build Steps

1. Create a build directory:
```bash
mkdir build
cd build
```

2. Run CMake:
```bash
cmake ..
```

3. Build the project:
```bash
cmake --build .
```

### Debug Build

To enable debug features including call stack tracking:
```bash
cmake -DCMAKE_BUILD_TYPE=Debug ..
cmake --build .
```

## Usage

### Initialization

```cpp
// Initialize Vulkan
InitVulkan();

// Initialize resource manager
if (!ImGui_ImplVulkan_InitResourceManager(g_Instance, g_PhysicalDevice, g_Device, g_QueueFamily, g_Queue))
{
    fprintf(stderr, "Failed to initialize resource manager\n");
    exit(1);
}

// Enable debug mode (optional)
ImGui_ImplVulkan_GetResourceManager()->EnableDebugMode(true);

// Initialize ImGui
InitImGui();
```

### Device Lost Recovery

```cpp
VkResult err = vkAcquireNextImageKHR(g_Device, g_MainWindowData.Swapchain, UINT64_MAX, imageAcquiredSemaphore, VK_NULL_HANDLE, &g_MainWindowData.FrameIndex);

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
            // ... fill initInfo ...
            ImGui_ImplVulkan_Init(&initInfo);
            ImGui_ImplVulkan_CreateFontsTexture();
        }
    }
    return;
}
```

### Displaying Resource Stats

```cpp
bool show_resource_stats = true;

// In ImGui loop
if (show_resource_stats)
    ImGui_ImplVulkan_ShowResourceStatsWindow(&show_resource_stats);
```

### Cleaning Up

```cpp
// Cleanup ImGui
CleanupImGui();

// Shutdown resource manager
ImGui_ImplVulkan_ShutdownResourceManager();

// Cleanup Vulkan
CleanupVulkan();
```

## API Reference

### Resource Manager Functions

- `ImGui_ImplVulkan_InitResourceManager()` - Initialize the resource manager
- `ImGui_ImplVulkan_ShutdownResourceManager()` - Shutdown the resource manager
- `ImGui_ImplVulkan_GetResourceManager()` - Get the global resource manager instance
- `ImGui_ImplVulkan_GetLastError()` - Get the last error information
- `ImGui_ImplVulkan_SetDescriptorPoolSize()` - Set descriptor pool size
- `ImGui_ImplVulkan_CheckFeatureSupport()` - Check if a feature is supported
- `ImGui_ImplVulkan_ShowResourceStatsWindow()` - Show resource statistics window

### Resource Manager Methods

- `EnableDebugMode(bool enable)` - Enable/disable debug mode
- `HandleDeviceLost()` - Handle device lost error
- `ReinitializeDevice()` - Reinitialize device after loss
- `GetTextureCount()` - Get current texture count
- `GetDescriptorSetCount()` - Get current descriptor set count
- `GetBufferCount()` - Get current buffer count
- `GetTotalAllocatedMemory()` - Get total allocated memory

## License

This example is licensed under the MIT License, same as Dear ImGui.

## Contributing

Contributions are welcome! Please feel free to submit issues and pull requests.