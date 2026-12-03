#include "VulkanRenderer.hpp"
#include "../shaders/CompiledShaders.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

#ifdef __ANDROID__
#include <android/log.h>
#define IE10_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "IE10Vulkan", __VA_ARGS__)
#define IE10_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "IE10Vulkan", __VA_ARGS__)
#else
#define IE10_LOGI(...) do { std::fprintf(stdout, "[IE10Vulkan] " __VA_ARGS__); std::fprintf(stdout, "\n"); } while (0)
#define IE10_LOGE(...) do { std::fprintf(stderr, "[IE10Vulkan ERROR] " __VA_ARGS__); std::fprintf(stderr, "\n"); } while (0)
#endif

namespace ie10::vk {

namespace {

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
  VkDebugUtilsMessageSeverityFlagBitsEXT severity,
  VkDebugUtilsMessageTypeFlagsEXT /*type*/,
  const VkDebugUtilsMessengerCallbackDataEXT* data,
  void* userData
) {
  auto* tel = static_cast<RendererTelemetry*>(userData);
  if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
    if (tel) ++tel->validationErrors;
    IE10_LOGE("VK_VALIDATION_ERROR: %s", data->pMessage);
  } else if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
    if (tel) ++tel->validationWarnings;
    IE10_LOGI("VK_VALIDATION_WARN: %s", data->pMessage);
  }
  return VK_FALSE;
}

#define VK_CHECK(expr) do { \
  VkResult _r = (expr); \
  if (_r != VK_SUCCESS) { \
    IE10_LOGE("Vulkan error %d at %s:%d (%s)", static_cast<int>(_r), __FILE__, __LINE__, #expr); \
    return false; \
  } \
} while (0)

} // namespace

VulkanRenderer::~VulkanRenderer() {
  shutdown();
}

uint32_t VulkanRenderer::findMemoryType(uint32_t typeBits, VkMemoryPropertyFlags props) const {
  VkPhysicalDeviceMemoryProperties memProps{};
  vkGetPhysicalDeviceMemoryProperties(physDevice_, &memProps);
  for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
    if ((typeBits & (1u << i)) && ((memProps.memoryTypes[i].propertyFlags & props) == props)) {
      return i;
    }
  }
  return 0;
}

bool VulkanRenderer::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props, BufferObj& out) {
  VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
  ci.size = std::max<VkDeviceSize>(size, 64);
  ci.usage = usage;
  ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  VK_CHECK(vkCreateBuffer(device_, &ci, nullptr, &out.buffer));

  VkMemoryRequirements req{};
  vkGetBufferMemoryRequirements(device_, out.buffer, &req);
  VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
  ai.allocationSize = req.size;
  ai.memoryTypeIndex = findMemoryType(req.memoryTypeBits, props);
  VK_CHECK(vkAllocateMemory(device_, &ai, nullptr, &out.memory));
  VK_CHECK(vkBindBufferMemory(device_, out.buffer, out.memory, 0));
  out.size = ci.size;
  if (props & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) {
    VK_CHECK(vkMapMemory(device_, out.memory, 0, out.size, 0, &out.mapped));
  }
  return true;
}

void VulkanRenderer::destroyBuffer(BufferObj& b) {
  if (b.mapped && b.memory != VK_NULL_HANDLE) {
    vkUnmapMemory(device_, b.memory);
    b.mapped = nullptr;
  }
  if (b.buffer != VK_NULL_HANDLE) { vkDestroyBuffer(device_, b.buffer, nullptr); b.buffer = VK_NULL_HANDLE; }
  if (b.memory != VK_NULL_HANDLE) { vkFreeMemory(device_, b.memory, nullptr); b.memory = VK_NULL_HANDLE; }
  b.size = 0;
}

bool VulkanRenderer::uploadBuffer(const void* data, VkDeviceSize size, VkBufferUsageFlags usage, BufferObj& out) {
  const VkDeviceSize allocSize = std::max<VkDeviceSize>(size, 64);
  BufferObj staging{};
  if (!createBuffer(allocSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, staging)) {
    return false;
  }
  if (data && size > 0) {
    std::memcpy(staging.mapped, data, static_cast<size_t>(size));
  } else {
    std::memset(staging.mapped, 0, static_cast<size_t>(allocSize));
  }
  if (!createBuffer(allocSize, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, out)) {
    destroyBuffer(staging);
    return false;
  }

  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  VK_CHECK(vkResetCommandBuffer(cmdBuf_, 0));
  VK_CHECK(vkBeginCommandBuffer(cmdBuf_, &bi));
  VkBufferCopy region{0, 0, allocSize};
  vkCmdCopyBuffer(cmdBuf_, staging.buffer, out.buffer, 1, &region);
  VK_CHECK(vkEndCommandBuffer(cmdBuf_));

  VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
  si.commandBufferCount = 1;
  si.pCommandBuffers = &cmdBuf_;
  VK_CHECK(vkQueueSubmit(queue_, 1, &si, VK_NULL_HANDLE));
  VK_CHECK(vkQueueWaitIdle(queue_));
  destroyBuffer(staging);
  return true;
}

bool VulkanRenderer::createImage(uint32_t w, uint32_t h, uint32_t d, VkImageType type, VkImageViewType viewType,
                                 VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags aspect, ImageObj& out) {
  VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
  ci.imageType = type;
  ci.format = format;
  ci.extent = {std::max(1u, w), std::max(1u, h), std::max(1u, d)};
  ci.mipLevels = 1;
  ci.arrayLayers = 1;
  ci.samples = VK_SAMPLE_COUNT_1_BIT;
  ci.tiling = VK_IMAGE_TILING_OPTIMAL;
  ci.usage = usage;
  ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  VK_CHECK(vkCreateImage(device_, &ci, nullptr, &out.image));

  VkMemoryRequirements req{};
  vkGetImageMemoryRequirements(device_, out.image, &req);
  VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
  ai.allocationSize = req.size;
  ai.memoryTypeIndex = findMemoryType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  VK_CHECK(vkAllocateMemory(device_, &ai, nullptr, &out.memory));
  VK_CHECK(vkBindImageMemory(device_, out.image, out.memory, 0));

  VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
  vi.image = out.image;
  vi.viewType = viewType;
  vi.format = format;
  vi.subresourceRange = {aspect, 0, 1, 0, 1};
  VK_CHECK(vkCreateImageView(device_, &vi, nullptr, &out.view));

  out.format = format;
  out.width = ci.extent.width;
  out.height = ci.extent.height;
  out.depth = ci.extent.depth;
  out.currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  return true;
}

void VulkanRenderer::destroyImage(ImageObj& img) {
  if (img.view != VK_NULL_HANDLE) { vkDestroyImageView(device_, img.view, nullptr); img.view = VK_NULL_HANDLE; }
  if (img.image != VK_NULL_HANDLE) { vkDestroyImage(device_, img.image, nullptr); img.image = VK_NULL_HANDLE; }
  if (img.memory != VK_NULL_HANDLE) { vkFreeMemory(device_, img.memory, nullptr); img.memory = VK_NULL_HANDLE; }
  img.currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
}

VkShaderModule VulkanRenderer::createShaderModule(std::span<const uint32_t> spv) {
  VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
  ci.codeSize = spv.size_bytes();
  ci.pCode = spv.data();
  VkShaderModule mod = VK_NULL_HANDLE;
  if (vkCreateShaderModule(device_, &ci, nullptr, &mod) != VK_SUCCESS) return VK_NULL_HANDLE;
  return mod;
}

void VulkanRenderer::cmdTransitionImage(VkCommandBuffer cmd, ImageObj& img, VkImageLayout newLayout,
                                        VkPipelineStageFlags srcStage, VkPipelineStageFlags dstStage,
                                        VkAccessFlags srcAccess, VkAccessFlags dstAccess, VkImageAspectFlags aspect) {
  if (img.currentLayout == newLayout && srcAccess == 0) return;
  VkImageMemoryBarrier bar{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  bar.oldLayout = img.currentLayout;
  bar.newLayout = newLayout;
  bar.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  bar.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  bar.image = img.image;
  bar.subresourceRange = {aspect, 0, 1, 0, 1};
  bar.srcAccessMask = srcAccess;
  bar.dstAccessMask = dstAccess;
  vkCmdPipelineBarrier(cmd, srcStage, dstStage, 0, 0, nullptr, 0, nullptr, 1, &bar);
  img.currentLayout = newLayout;
}

bool VulkanRenderer::initCoreVulkan(bool enableValidation, bool needAndroidSurface) {
  VkApplicationInfo appInfo{VK_STRUCTURE_TYPE_APPLICATION_INFO};
  appInfo.pApplicationName = "IE-10 Voxel Stand Chronicles";
  appInfo.applicationVersion = VK_MAKE_VERSION(3, 0, 0);
  appInfo.pEngineName = "IE10-Vulkan13";
  appInfo.engineVersion = VK_MAKE_VERSION(3, 0, 0);
  appInfo.apiVersion = VK_API_VERSION_1_3;

  std::vector<const char*> instExts;
  if (needAndroidSurface) {
    instExts.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
#ifdef __ANDROID__
    instExts.push_back(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME);
#endif
  }

  std::vector<const char*> layers;
  if (enableValidation) {
    uint32_t layerCount = 0;
    vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
    std::vector<VkLayerProperties> avail(layerCount);
    vkEnumerateInstanceLayerProperties(&layerCount, avail.data());
    for (const auto& lp : avail) {
      if (std::strcmp(lp.layerName, "VK_LAYER_KHRONOS_validation") == 0) {
        layers.push_back("VK_LAYER_KHRONOS_validation");
        instExts.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        break;
      }
    }
  }

  VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
  ici.pApplicationInfo = &appInfo;
  ici.enabledExtensionCount = static_cast<uint32_t>(instExts.size());
  ici.ppEnabledExtensionNames = instExts.data();
  ici.enabledLayerCount = static_cast<uint32_t>(layers.size());
  ici.ppEnabledLayerNames = layers.data();
  VK_CHECK(vkCreateInstance(&ici, nullptr, &instance_));

  if (!layers.empty()) {
    auto createDebug = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
      vkGetInstanceProcAddr(instance_, "vkCreateDebugUtilsMessengerEXT"));
    if (createDebug) {
      VkDebugUtilsMessengerCreateInfoEXT dci{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
      dci.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
      dci.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
      dci.pfnUserCallback = debugCallback;
      dci.pUserData = &telemetry_;
      createDebug(instance_, &dci, nullptr, &debugMessenger_);
    }
  }

  uint32_t devCount = 0;
  VK_CHECK(vkEnumeratePhysicalDevices(instance_, &devCount, nullptr));
  if (devCount == 0) {
    IE10_LOGE("No Vulkan physical devices found");
    return false;
  }
  std::vector<VkPhysicalDevice> devs(devCount);
  VK_CHECK(vkEnumeratePhysicalDevices(instance_, &devCount, devs.data()));
  physDevice_ = devs[0];
  for (auto d : devs) {
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(d, &props);
    if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ||
        props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
      physDevice_ = d;
      break;
    }
  }

  VkPhysicalDeviceProperties props{};
  vkGetPhysicalDeviceProperties(physDevice_, &props);
  telemetry_.gpuName = props.deviceName;
  telemetry_.vulkanMajor = VK_API_VERSION_MAJOR(props.apiVersion);
  telemetry_.vulkanMinor = VK_API_VERSION_MINOR(props.apiVersion);
  IE10_LOGI("Selected Vulkan GPU: %s (API %u.%u)", telemetry_.gpuName.c_str(), telemetry_.vulkanMajor, telemetry_.vulkanMinor);

  uint32_t qfCount = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(physDevice_, &qfCount, nullptr);
  std::vector<VkQueueFamilyProperties> qfs(qfCount);
  vkGetPhysicalDeviceQueueFamilyProperties(physDevice_, &qfCount, qfs.data());
  bool foundQ = false;
  for (uint32_t i = 0; i < qfCount; ++i) {
    if ((qfs[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) == (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) {
      queueFamily_ = i;
      foundQ = true;
      break;
    }
  }
  if (!foundQ) return false;

  float prio = 1.0f;
  VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
  qci.queueFamilyIndex = queueFamily_;
  qci.queueCount = 1;
  qci.pQueuePriorities = &prio;

  VkPhysicalDeviceFeatures supportedFeatures{};
  vkGetPhysicalDeviceFeatures(physDevice_, &supportedFeatures);
  VkPhysicalDeviceFeatures enabledFeatures{};
  anisotropySupported_ = (supportedFeatures.samplerAnisotropy == VK_TRUE);
  if (anisotropySupported_) {
    enabledFeatures.samplerAnisotropy = VK_TRUE;
    maxAnisotropy_ = std::min(8.0f, props.limits.maxSamplerAnisotropy);
  } else {
    maxAnisotropy_ = 1.0f;
  }

  std::vector<const char*> devExts;
  if (needAndroidSurface) devExts.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);

  VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
  dci.queueCreateInfoCount = 1;
  dci.pQueueCreateInfos = &qci;
  dci.enabledExtensionCount = static_cast<uint32_t>(devExts.size());
  dci.ppEnabledExtensionNames = devExts.data();
  dci.pEnabledFeatures = &enabledFeatures;
  VK_CHECK(vkCreateDevice(physDevice_, &dci, nullptr, &device_));
  vkGetDeviceQueue(device_, queueFamily_, 0, &queue_);

  VkCommandPoolCreateInfo cpci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
  cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  cpci.queueFamilyIndex = queueFamily_;
  VK_CHECK(vkCreateCommandPool(device_, &cpci, nullptr, &cmdPool_));

  VkCommandBufferAllocateInfo cbai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
  cbai.commandPool = cmdPool_;
  cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  cbai.commandBufferCount = 1;
  VK_CHECK(vkAllocateCommandBuffers(device_, &cbai, &cmdBuf_));

  VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
  fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
  VK_CHECK(vkCreateFence(device_, &fci, nullptr, &inFlightFence_));

  VkSemaphoreCreateInfo sci{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
  VK_CHECK(vkCreateSemaphore(device_, &sci, nullptr, &imgAvailSem_));
  VK_CHECK(vkCreateSemaphore(device_, &sci, nullptr, &renderDoneSem_));
#ifdef __ANDROID__
  VK_CHECK(vkCreateSemaphore(device_, &sci, nullptr, &recAvailSem_));
  VK_CHECK(vkCreateSemaphore(device_, &sci, nullptr, &recDoneSem_));
#endif

  // Samplers
  VkSamplerCreateInfo linS{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
  linS.magFilter = VK_FILTER_LINEAR;
  linS.minFilter = VK_FILTER_LINEAR;
  linS.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
  linS.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  linS.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  linS.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  VK_CHECK(vkCreateSampler(device_, &linS, nullptr, &linearClampSampler_));

  VkSamplerCreateInfo shS = linS;
  shS.compareEnable = VK_TRUE;
  shS.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
  VK_CHECK(vkCreateSampler(device_, &shS, nullptr, &shadowSampler_));

  VkSamplerCreateInfo pbrS{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
  pbrS.magFilter = VK_FILTER_LINEAR;
  pbrS.minFilter = VK_FILTER_LINEAR;
  pbrS.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
  pbrS.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
  pbrS.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
  pbrS.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
  pbrS.anisotropyEnable = anisotropySupported_ ? VK_TRUE : VK_FALSE;
  pbrS.maxAnisotropy = maxAnisotropy_;
  pbrS.minLod = 0.0f;
  pbrS.maxLod = VK_LOD_CLAMP_NONE;
  VK_CHECK(vkCreateSampler(device_, &pbrS, nullptr, &pbrRepeatSampler_));

  return true;
}

bool VulkanRenderer::uploadTextureArray2D(uint32_t baseSize, uint32_t mipLevels, uint32_t layerCount,
                                          VkFormat format, const std::vector<ep2::MipLevelData>& slices, ImageObj& out) {
  if (slices.size() < static_cast<size_t>(layerCount) * mipLevels) return false;

  VkDeviceSize totalBytes = 0;
  std::vector<VkBufferImageCopy> copies;
  copies.reserve(slices.size());
  for (uint32_t layer = 0; layer < layerCount; ++layer) {
    for (uint32_t mip = 0; mip < mipLevels; ++mip) {
      const auto& s = slices[static_cast<size_t>(layer) * mipLevels + mip];
      VkBufferImageCopy reg{};
      reg.bufferOffset = totalBytes;
      reg.bufferRowLength = 0;
      reg.bufferImageHeight = 0;
      reg.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, layer, 1};
      reg.imageOffset = {0, 0, 0};
      reg.imageExtent = {std::max(1u, s.width), std::max(1u, s.height), 1};
      copies.push_back(reg);
      totalBytes += s.rgba.size();
    }
  }

  BufferObj staging{};
  if (!createBuffer(totalBytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, staging)) {
    return false;
  }
  uint8_t* dstPtr = static_cast<uint8_t*>(staging.mapped);
  size_t offset = 0;
  for (uint32_t layer = 0; layer < layerCount; ++layer) {
    for (uint32_t mip = 0; mip < mipLevels; ++mip) {
      const auto& s = slices[static_cast<size_t>(layer) * mipLevels + mip];
      std::memcpy(dstPtr + offset, s.rgba.data(), s.rgba.size());
      offset += s.rgba.size();
    }
  }

  VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
  ci.imageType = VK_IMAGE_TYPE_2D;
  ci.format = format;
  ci.extent = {baseSize, baseSize, 1};
  ci.mipLevels = mipLevels;
  ci.arrayLayers = layerCount;
  ci.samples = VK_SAMPLE_COUNT_1_BIT;
  ci.tiling = VK_IMAGE_TILING_OPTIMAL;
  ci.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
  ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  if (vkCreateImage(device_, &ci, nullptr, &out.image) != VK_SUCCESS) {
    destroyBuffer(staging);
    return false;
  }

  VkMemoryRequirements req{};
  vkGetImageMemoryRequirements(device_, out.image, &req);
  VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
  ai.allocationSize = req.size;
  ai.memoryTypeIndex = findMemoryType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  if (vkAllocateMemory(device_, &ai, nullptr, &out.memory) != VK_SUCCESS ||
      vkBindImageMemory(device_, out.image, out.memory, 0) != VK_SUCCESS) {
    destroyBuffer(staging);
    return false;
  }

  VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
  vi.image = out.image;
  vi.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
  vi.format = format;
  vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, mipLevels, 0, layerCount};
  if (vkCreateImageView(device_, &vi, nullptr, &out.view) != VK_SUCCESS) {
    destroyBuffer(staging);
    return false;
  }

  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  VK_CHECK(vkResetCommandBuffer(cmdBuf_, 0));
  VK_CHECK(vkBeginCommandBuffer(cmdBuf_, &bi));

  VkImageMemoryBarrier toDst{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  toDst.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  toDst.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
  toDst.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  toDst.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  toDst.image = out.image;
  toDst.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, mipLevels, 0, layerCount};
  toDst.srcAccessMask = 0;
  toDst.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
  vkCmdPipelineBarrier(cmdBuf_, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toDst);

  vkCmdCopyBufferToImage(cmdBuf_, staging.buffer, out.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                         static_cast<uint32_t>(copies.size()), copies.data());

  VkImageMemoryBarrier toRead{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
  toRead.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
  toRead.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  toRead.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  toRead.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  toRead.image = out.image;
  toRead.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, mipLevels, 0, layerCount};
  toRead.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
  toRead.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
  vkCmdPipelineBarrier(cmdBuf_, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toRead);

  VK_CHECK(vkEndCommandBuffer(cmdBuf_));
  VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
  si.commandBufferCount = 1;
  si.pCommandBuffers = &cmdBuf_;
  VK_CHECK(vkQueueSubmit(queue_, 1, &si, VK_NULL_HANDLE));
  VK_CHECK(vkQueueWaitIdle(queue_));
  destroyBuffer(staging);

  out.format = format;
  out.width = baseSize;
  out.height = baseSize;
  out.depth = 1;
  out.mipLevels = mipLevels;
  out.arrayLayers = layerCount;
  out.currentLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  return true;
}

bool VulkanRenderer::createStaticAssets(const voxel::VoxelAssetLibrary& assets, const ep2::Ep2AssetLibrary& ep2Assets) {
  meshTable_ = assets.meshes;
  ep2MeshTable_ = ep2Assets.meshes;
  vfxSlices_[0] = assets.vfxBoxSlice;
  vfxSlices_[1] = assets.vfxQuadXZSlice;
  vfxSlices_[2] = assets.vfxQuadXYSlice;
  vfxSlices_[3] = assets.vfxRingSlice;
  vfxSlices_[4] = assets.vfxConeSlice;
  totalVoxels_ = assets.totalVoxels;
  telemetry_.totalVoxels = totalVoxels_;
  telemetry_.ep2TotalTris = static_cast<uint32_t>((ep2Assets.allOpaqueIndices.size() + ep2Assets.allTransIndices.size()) / 3u);
  telemetry_.ep2TextureSize = ep2Assets.textureBank.baseSize;

  if (!uploadBuffer(assets.allOpaqueVerts.data(), assets.allOpaqueVerts.size() * sizeof(voxel::VoxelVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, opaqueVbo_)) return false;
  if (!uploadBuffer(assets.allOpaqueIndices.data(), assets.allOpaqueIndices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, opaqueIbo_)) return false;
  if (!uploadBuffer(assets.allTransVerts.data(), assets.allTransVerts.size() * sizeof(voxel::VoxelVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, transVbo_)) return false;
  if (!uploadBuffer(assets.allTransIndices.data(), assets.allTransIndices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, transIbo_)) return false;

  // Episode 2 High-Poly Smooth PBR Geometry Buffers
  if (!uploadBuffer(ep2Assets.allOpaqueVerts.data(), ep2Assets.allOpaqueVerts.size() * sizeof(ep2::PbrVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, ep2OpaqueVbo_)) return false;
  if (!uploadBuffer(ep2Assets.allOpaqueIndices.data(), ep2Assets.allOpaqueIndices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, ep2OpaqueIbo_)) return false;
  if (!uploadBuffer(ep2Assets.allTransVerts.data(), ep2Assets.allTransVerts.size() * sizeof(ep2::PbrVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, ep2TransVbo_)) return false;
  if (!uploadBuffer(ep2Assets.allTransIndices.data(), ep2Assets.allTransIndices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, ep2TransIbo_)) return false;

  // Episode 2 Pre-baked 12-Layer High-Res Mipmapped PBR Texture Arrays
  const auto& tb = ep2Assets.textureBank;
  if (!uploadTextureArray2D(tb.baseSize, tb.mipLevels, tb.layerCount, VK_FORMAT_R8G8B8A8_SRGB,  tb.albedoSrgb,   texPbrAlbedo_)) return false;
  if (!uploadTextureArray2D(tb.baseSize, tb.mipLevels, tb.layerCount, VK_FORMAT_R8G8B8A8_UNORM, tb.normalLinear, texPbrNormal_)) return false;
  if (!uploadTextureArray2D(tb.baseSize, tb.mipLevels, tb.layerCount, VK_FORMAT_R8G8B8A8_UNORM, tb.ormLinear,    texPbrOrm_)) return false;

  if (!uploadBuffer(assets.vfxVerts.data(), assets.vfxVerts.size() * sizeof(voxel::VfxVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, vfxVbo_)) return false;
  if (!uploadBuffer(assets.vfxIndices.data(), assets.vfxIndices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, vfxIbo_)) return false;
  if (!uploadBuffer(assets.debrisUnitVerts.data(), assets.debrisUnitVerts.size() * sizeof(voxel::DebrisVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, debrisUnitVbo_)) return false;
  if (!uploadBuffer(assets.debrisUnitIndices.data(), assets.debrisUnitIndices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, debrisUnitIbo_)) return false;

  // Persistent 65,536-Voxel Compute Debris SSBO (64 bytes * 65536 = 4 MiB)
  if (!createBuffer(static_cast<VkDeviceSize>(DEBRIS_COUNT) * 64u,
                    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, debrisSsbo_)) return false;

  // Dynamic per-frame UBOs
  if (!createBuffer(sizeof(story::FrameUBO), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, frameUbo_)) return false;
  if (!createBuffer(sizeof(story::VxgiUBO), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, vxgiUbo_)) return false;
  if (!createBuffer(sizeof(story::Ep2DebrisUBO), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, ep2DebrisUbo_)) return false;

  // Fixed 3D VXGI Radiance Volume (32 x 16 x 32 RGBA16F)
  if (!createImage(VXGI_W, VXGI_H, VXGI_D, VK_IMAGE_TYPE_3D, VK_IMAGE_VIEW_TYPE_3D, VK_FORMAT_R16G16B16A16_SFLOAT,
                   VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, vxgiRaw_)) return false;
  if (!createImage(VXGI_W, VXGI_H, VXGI_D, VK_IMAGE_TYPE_3D, VK_IMAGE_VIEW_TYPE_3D, VK_FORMAT_R16G16B16A16_SFLOAT,
                   VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, vxgiFinal_)) return false;

  // 2048x2048 Directional Shadow Map (D32_SFLOAT)
  if (!createImage(SHADOW_SIZE, SHADOW_SIZE, 1, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_D32_SFLOAT,
                   VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_DEPTH_BIT, shadowImg_)) return false;

  // Shadow RenderPass + Framebuffer
  {
    VkAttachmentDescription dep{};
    dep.format = VK_FORMAT_D32_SFLOAT;
    dep.samples = VK_SAMPLE_COUNT_1_BIT;
    dep.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    dep.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    dep.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    dep.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    dep.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    dep.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

    VkAttachmentReference depRef{0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp{};
    sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sp.pDepthStencilAttachment = &depRef;

    VkSubpassDependency d0{};
    d0.srcSubpass = VK_SUBPASS_EXTERNAL;
    d0.dstSubpass = 0;
    d0.srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    d0.dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    d0.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
    d0.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    VkSubpassDependency d1{};
    d1.srcSubpass = 0;
    d1.dstSubpass = VK_SUBPASS_EXTERNAL;
    d1.srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    d1.dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    d1.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    d1.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    VkSubpassDependency deps[2] = {d0, d1};
    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpci.attachmentCount = 1;
    rpci.pAttachments = &dep;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sp;
    rpci.dependencyCount = 2;
    rpci.pDependencies = deps;
    VK_CHECK(vkCreateRenderPass(device_, &rpci, nullptr, &shadowPass_));

    VkFramebufferCreateInfo fbci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fbci.renderPass = shadowPass_;
    fbci.attachmentCount = 1;
    fbci.pAttachments = &shadowImg_.view;
    fbci.width = SHADOW_SIZE;
    fbci.height = SHADOW_SIZE;
    fbci.layers = 1;
    VK_CHECK(vkCreateFramebuffer(device_, &fbci, nullptr, &shadowFb_));
  }

  // HDR Scene RenderPass (Color RGBA16F + Depth D32F)
  {
    VkAttachmentDescription atts[2]{};
    atts[0].format = VK_FORMAT_R16G16B16A16_SFLOAT;
    atts[0].samples = VK_SAMPLE_COUNT_1_BIT;
    atts[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    atts[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[0].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    atts[1].format = VK_FORMAT_D32_SFLOAT;
    atts[1].samples = VK_SAMPLE_COUNT_1_BIT;
    atts[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    atts[1].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    atts[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    atts[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    atts[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    atts[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

    VkAttachmentReference colRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference depRef{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp{};
    sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sp.colorAttachmentCount = 1;
    sp.pColorAttachments = &colRef;
    sp.pDepthStencilAttachment = &depRef;

    VkSubpassDependency dep{};
    dep.srcSubpass = 0;
    dep.dstSubpass = VK_SUBPASS_EXTERNAL;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dep.dstStageMask = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dep.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dep.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpci.attachmentCount = 2;
    rpci.pAttachments = atts;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sp;
    rpci.dependencyCount = 1;
    rpci.pDependencies = &dep;
    VK_CHECK(vkCreateRenderPass(device_, &rpci, nullptr, &hdrPass_));
  }

  return true;
}

bool VulkanRenderer::createRenderTargets(uint32_t hdrW, uint32_t hdrH) {
  destroyRenderTargets();
  hdrW_ = std::max(64u, hdrW);
  hdrH_ = std::max(64u, hdrH);
  bloomW_ = std::max(32u, hdrW_ / 2);
  bloomH_ = std::max(32u, hdrH_ / 2);
  telemetry_.renderWidth = hdrW_;
  telemetry_.renderHeight = hdrH_;

  if (!createImage(hdrW_, hdrH_, 1, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_R16G16B16A16_SFLOAT,
                   VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, hdrColor_)) return false;
  if (!createImage(hdrW_, hdrH_, 1, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_D32_SFLOAT,
                   VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_DEPTH_BIT, sceneDepth_)) return false;
  if (!createImage(bloomW_, bloomH_, 1, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_R16G16B16A16_SFLOAT,
                   VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, bloomA_)) return false;
  if (!createImage(bloomW_, bloomH_, 1, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_R16G16B16A16_SFLOAT,
                   VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT, bloomB_)) return false;

  VkImageView views[2] = {hdrColor_.view, sceneDepth_.view};
  VkFramebufferCreateInfo fbci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
  fbci.renderPass = hdrPass_;
  fbci.attachmentCount = 2;
  fbci.pAttachments = views;
  fbci.width = hdrW_;
  fbci.height = hdrH_;
  fbci.layers = 1;
  VK_CHECK(vkCreateFramebuffer(device_, &fbci, nullptr, &hdrFb_));

  if (postSet_ != VK_NULL_HANDLE) updateDynamicDescriptors();
  return true;
}

void VulkanRenderer::destroyRenderTargets() {
  if (hdrFb_ != VK_NULL_HANDLE) { vkDestroyFramebuffer(device_, hdrFb_, nullptr); hdrFb_ = VK_NULL_HANDLE; }
  destroyImage(hdrColor_);
  destroyImage(sceneDepth_);
  destroyImage(bloomA_);
  destroyImage(bloomB_);
}

bool VulkanRenderer::createPipelinesAndDescriptors() {
  // 1. Descriptor Pool
  VkDescriptorPoolSize poolSizes[] = {
    {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 24},
    {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 16},
    {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 16},
    {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 40},
  };
  VkDescriptorPoolCreateInfo dpci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
  dpci.maxSets = 24;
  dpci.poolSizeCount = 4;
  dpci.pPoolSizes = poolSizes;
  VK_CHECK(vkCreateDescriptorPool(device_, &dpci, nullptr, &descPool_));

  auto makeDsl = [&](std::initializer_list<VkDescriptorSetLayoutBinding> bindings, VkDescriptorSetLayout& out) -> bool {
    std::vector<VkDescriptorSetLayoutBinding> vec(bindings);
    VkDescriptorSetLayoutCreateInfo ci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    ci.bindingCount = static_cast<uint32_t>(vec.size());
    ci.pBindings = vec.data();
    VK_CHECK(vkCreateDescriptorSetLayout(device_, &ci, nullptr, &out));
    return true;
  };

  if (!makeDsl({
        {0, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}
      }, vxgiInjectDsl_)) return false;
  if (!makeDsl({
        {0, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}
      }, vxgiBlurDsl_)) return false;
  if (!makeDsl({
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}
      }, debrisSimDsl_)) return false;
  if (!makeDsl({
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}
      }, ep2DebrisSimDsl_)) return false;
  if (!makeDsl({
        {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr},
        {4, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {5, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {6, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}
      }, sceneDsl_)) return false;
  if (!makeDsl({
        {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {3, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}
      }, bloomDsl_)) return false;
  if (!makeDsl({
        {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {3, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}
      }, postDsl_)) return false;

  // Allocate Descriptor Sets
  auto allocSet = [&](VkDescriptorSetLayout dsl, VkDescriptorSet& set) -> bool {
    VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    ai.descriptorPool = descPool_;
    ai.descriptorSetCount = 1;
    ai.pSetLayouts = &dsl;
    VK_CHECK(vkAllocateDescriptorSets(device_, &ai, &set));
    return true;
  };
  if (!allocSet(vxgiInjectDsl_, vxgiInjectSet_)) return false;
  if (!allocSet(vxgiBlurDsl_, vxgiBlurSet_)) return false;
  if (!allocSet(debrisSimDsl_, debrisSimSet_)) return false;
  if (!allocSet(ep2DebrisSimDsl_, ep2DebrisSimSet_)) return false;
  if (!allocSet(sceneDsl_, sceneSet_)) return false;
  if (!allocSet(bloomDsl_, bloomSetAtoB_)) return false;
  if (!allocSet(bloomDsl_, bloomSetBtoA_)) return false;
  if (!allocSet(postDsl_, postSet_)) return false;

  // Write Static Descriptor Sets (VXGI, Debris, Ep2 Debris, Scene + PBR 2D Texture Arrays)
  {
    VkDescriptorImageInfo vxgiRawInf{VK_NULL_HANDLE, vxgiRaw_.view, VK_IMAGE_LAYOUT_GENERAL};
    VkDescriptorImageInfo vxgiFinInf{VK_NULL_HANDLE, vxgiFinal_.view, VK_IMAGE_LAYOUT_GENERAL};
    VkDescriptorBufferInfo vxgiUboInf{vxgiUbo_.buffer, 0, sizeof(story::VxgiUBO)};
    VkDescriptorBufferInfo debrisInf{debrisSsbo_.buffer, 0, debrisSsbo_.size};
    VkDescriptorBufferInfo ep2DebUboInf{ep2DebrisUbo_.buffer, 0, sizeof(story::Ep2DebrisUBO)};
    VkDescriptorBufferInfo frameInf{frameUbo_.buffer, 0, sizeof(story::FrameUBO)};
    VkDescriptorImageInfo vxgiSampInf{linearClampSampler_, vxgiFinal_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorImageInfo shSampInf{shadowSampler_, shadowImg_.view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
    VkDescriptorImageInfo pbrAlbInf{pbrRepeatSampler_, texPbrAlbedo_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorImageInfo pbrNrmInf{pbrRepeatSampler_, texPbrNormal_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorImageInfo pbrOrmInf{pbrRepeatSampler_, texPbrOrm_.view,    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};

    VkWriteDescriptorSet w[14]{};
    w[0]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, vxgiInjectSet_,   0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, &vxgiRawInf, nullptr, nullptr};
    w[1]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, vxgiInjectSet_,   1, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &vxgiUboInf, nullptr};
    w[2]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, vxgiBlurSet_,     0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, &vxgiRawInf, nullptr, nullptr};
    w[3]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, vxgiBlurSet_,     1, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, &vxgiFinInf, nullptr, nullptr};
    w[4]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, debrisSimSet_,    0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &debrisInf, nullptr};
    w[5]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ep2DebrisSimSet_, 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &debrisInf, nullptr};
    w[6]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ep2DebrisSimSet_, 1, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &ep2DebUboInf, nullptr};
    w[7]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sceneSet_,        0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &frameInf, nullptr};
    w[8]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sceneSet_,        1, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &vxgiSampInf, nullptr, nullptr};
    w[9]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sceneSet_,        2, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &shSampInf, nullptr, nullptr};
    w[10] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sceneSet_,        3, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &debrisInf, nullptr};
    w[11] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sceneSet_,        4, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &pbrAlbInf, nullptr, nullptr};
    w[12] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sceneSet_,        5, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &pbrNrmInf, nullptr, nullptr};
    w[13] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sceneSet_,        6, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &pbrOrmInf, nullptr, nullptr};
    vkUpdateDescriptorSets(device_, 14, w, 0, nullptr);
  }
  updateDynamicDescriptors();

  // Pipeline Layouts
  auto makePl = [&](VkDescriptorSetLayout dsl, uint32_t pushSize, VkShaderStageFlags pushStages, VkPipelineLayout& out) -> bool {
    VkPushConstantRange pcr{pushStages, 0, pushSize};
    VkPipelineLayoutCreateInfo ci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    ci.setLayoutCount = 1;
    ci.pSetLayouts = &dsl;
    ci.pushConstantRangeCount = pushSize > 0 ? 1u : 0u;
    ci.pPushConstantRanges = pushSize > 0 ? &pcr : nullptr;
    VK_CHECK(vkCreatePipelineLayout(device_, &ci, nullptr, &out));
    return true;
  };
  if (!makePl(vxgiInjectDsl_, 0, 0, vxgiInjectPl_)) return false;
  if (!makePl(vxgiBlurDsl_, 0, 0, vxgiBlurPl_)) return false;
  if (!makePl(debrisSimDsl_, sizeof(story::DebrisPushParams), VK_SHADER_STAGE_COMPUTE_BIT, debrisSimPl_)) return false;
  if (!makePl(ep2DebrisSimDsl_, 0, 0, ep2DebrisSimPl_)) return false;
  if (!makePl(sceneDsl_, sizeof(MeshPush), VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, scenePl_)) return false;
  if (!makePl(bloomDsl_, sizeof(math::Vec4), VK_SHADER_STAGE_COMPUTE_BIT, bloomPl_)) return false;
  if (!makePl(postDsl_, sizeof(math::Vec4), VK_SHADER_STAGE_FRAGMENT_BIT, postPl_)) return false;

  // Helper: Create Compute Pipeline
  auto makeCompute = [&](std::span<const uint32_t> spv, VkPipelineLayout pl, VkPipeline& out) -> bool {
    VkShaderModule mod = createShaderModule(spv);
    if (!mod) return false;
    VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    ci.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, mod, "main", nullptr};
    ci.layout = pl;
    VkResult res = vkCreateComputePipelines(device_, VK_NULL_HANDLE, 1, &ci, nullptr, &out);
    vkDestroyShaderModule(device_, mod, nullptr);
    VK_CHECK(res);
    return true;
  };
  if (!makeCompute(shaders::SPV_VXGI_INJECT_COMP(), vxgiInjectPl_, vxgiInjectPipe_)) return false;
  if (!makeCompute(shaders::SPV_VXGI_BLUR_COMP(), vxgiBlurPl_, vxgiBlurPipe_)) return false;
  if (!makeCompute(shaders::SPV_DEBRIS_SIM_COMP(), debrisSimPl_, debrisSimPipe_)) return false;
  if (!makeCompute(shaders::SPV_EP2_DEBRIS_SIM_COMP(), ep2DebrisSimPl_, ep2DebrisSimPipe_)) return false;
  if (!makeCompute(shaders::SPV_BLOOM_AO_COMP(), bloomPl_, bloomPipe_)) return false;

  // Dynamic viewport & scissor state shared across all graphics pipelines
  VkDynamicState dynStates[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
  VkPipelineDynamicStateCreateInfo dynCi{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
  dynCi.dynamicStateCount = 2;
  dynCi.pDynamicStates = dynStates;

  VkPipelineViewportStateCreateInfo vpCi{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
  vpCi.viewportCount = 1;
  vpCi.scissorCount = 1;

  VkPipelineInputAssemblyStateCreateInfo iaCi{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
  iaCi.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

  VkPipelineMultisampleStateCreateInfo msCi{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
  msCi.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

  // Episode 1 Voxel vertex format (56 bytes)
  VkVertexInputBindingDescription voxBind{0, sizeof(voxel::VoxelVertex), VK_VERTEX_INPUT_RATE_VERTEX};
  VkVertexInputAttributeDescription voxAttrs[4] = {
    {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0},
    {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12},
    {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 24},
    {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 40},
  };
  VkPipelineVertexInputStateCreateInfo voxVi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  voxVi.vertexBindingDescriptionCount = 1; voxVi.pVertexBindingDescriptions = &voxBind;
  voxVi.vertexAttributeDescriptionCount = 4; voxVi.pVertexAttributeDescriptions = voxAttrs;

  // Episode 2 High-Poly Smooth PBR vertex format (80 bytes)
  VkVertexInputBindingDescription pbrBind{0, sizeof(ep2::PbrVertex), VK_VERTEX_INPUT_RATE_VERTEX};
  VkVertexInputAttributeDescription pbrAttrs[6] = {
    {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0},
    {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12},
    {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 24},
    {3, 0, VK_FORMAT_R32G32_SFLOAT, 40},
    {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 48},
    {5, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 64},
  };
  VkPipelineVertexInputStateCreateInfo pbrVi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  pbrVi.vertexBindingDescriptionCount = 1; pbrVi.pVertexBindingDescriptions = &pbrBind;
  pbrVi.vertexAttributeDescriptionCount = 6; pbrVi.pVertexAttributeDescriptions = pbrAttrs;

  // 1. Directional Shadow Map Pipelines (Ep1 Voxel + Ep2 High-Poly PBR, depth-only)
  auto makeShadowPipe = [&](std::span<const uint32_t> spv, const VkPipelineVertexInputStateCreateInfo& vi, VkPipeline& out) -> bool {
    VkShaderModule vs = createShaderModule(spv);
    VkPipelineShaderStageCreateInfo st{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vs, "main", nullptr};
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_BACK_BIT;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.depthBiasEnable = VK_TRUE;
    rs.depthBiasConstantFactor = 1.4f;
    rs.depthBiasSlopeFactor = 2.0f;
    rs.lineWidth = 1.0f;

    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = VK_TRUE;
    ds.depthWriteEnable = VK_TRUE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

    VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pci.stageCount = 1; pci.pStages = &st;
    pci.pVertexInputState = &vi; pci.pInputAssemblyState = &iaCi;
    pci.pViewportState = &vpCi; pci.pRasterizationState = &rs;
    pci.pMultisampleState = &msCi; pci.pDepthStencilState = &ds;
    pci.pDynamicState = &dynCi; pci.layout = scenePl_; pci.renderPass = shadowPass_;
    VkResult r = vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pci, nullptr, &out);
    vkDestroyShaderModule(device_, vs, nullptr);
    VK_CHECK(r);
    return true;
  };
  if (!makeShadowPipe(shaders::SPV_SHADOW_VERT(), voxVi, shadowPipe_)) return false;
  if (!makeShadowPipe(shaders::SPV_EP2_SHADOW_VERT(), pbrVi, ep2ShadowPipe_)) return false;

  // Helper for Color+Depth Graphics Pipelines
  auto makeGfx = [&](std::span<const uint32_t> vsSpv, std::span<const uint32_t> fsSpv,
                     const VkPipelineVertexInputStateCreateInfo& vi, VkCullModeFlags cull,
                     bool depthTest, bool depthWrite, VkCompareOp depthOp, int blendMode,
                     VkPipelineLayout pl, VkRenderPass rp, VkPipeline& out) -> bool {
    VkShaderModule vs = createShaderModule(vsSpv);
    VkShaderModule fs = createShaderModule(fsSpv);
    VkPipelineShaderStageCreateInfo stages[2] = {
      {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vs, "main", nullptr},
      {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, fs, "main", nullptr},
    };
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = cull;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;

    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = depthTest ? VK_TRUE : VK_FALSE;
    ds.depthWriteEnable = depthWrite ? VK_TRUE : VK_FALSE;
    ds.depthCompareOp = depthOp;

    VkPipelineColorBlendAttachmentState cba{};
    cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    if (blendMode == 1) { // standard alpha blend
      cba.blendEnable = VK_TRUE;
      cba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
      cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
      cba.colorBlendOp = VK_BLEND_OP_ADD;
      cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
      cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
      cba.alphaBlendOp = VK_BLEND_OP_ADD;
    } else if (blendMode == 2) { // additive HDR glow
      cba.blendEnable = VK_TRUE;
      cba.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
      cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
      cba.colorBlendOp = VK_BLEND_OP_ADD;
      cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
      cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
      cba.alphaBlendOp = VK_BLEND_OP_ADD;
    }
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount = 1; cb.pAttachments = &cba;

    VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pci.stageCount = 2; pci.pStages = stages;
    pci.pVertexInputState = &vi; pci.pInputAssemblyState = &iaCi;
    pci.pViewportState = &vpCi; pci.pRasterizationState = &rs;
    pci.pMultisampleState = &msCi; pci.pDepthStencilState = &ds;
    pci.pColorBlendState = &cb; pci.pDynamicState = &dynCi;
    pci.layout = pl; pci.renderPass = rp;
    VkResult r = vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pci, nullptr, &out);
    vkDestroyShaderModule(device_, vs, nullptr);
    vkDestroyShaderModule(device_, fs, nullptr);
    VK_CHECK(r);
    return true;
  };

  VkPipelineVertexInputStateCreateInfo emptyVi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  if (!makeGfx(shaders::SPV_SKY_VERT(), shaders::SPV_SKY_FRAG(), emptyVi, VK_CULL_MODE_NONE, false, false, VK_COMPARE_OP_ALWAYS, 0, scenePl_, hdrPass_, skyPipe_)) return false;
  if (!makeGfx(shaders::SPV_SCENE_VERT(), shaders::SPV_SCENE_FRAG(), voxVi, VK_CULL_MODE_BACK_BIT, true, true, VK_COMPARE_OP_LESS, 0, scenePl_, hdrPass_, opaquePipe_)) return false;
  if (!makeGfx(shaders::SPV_SCENE_VERT(), shaders::SPV_SCENE_FRAG(), voxVi, VK_CULL_MODE_NONE, true, false, VK_COMPARE_OP_LESS, 1, scenePl_, hdrPass_, transPipe_)) return false;
  if (!makeGfx(shaders::SPV_EP2_SCENE_VERT(), shaders::SPV_EP2_SCENE_FRAG(), pbrVi, VK_CULL_MODE_BACK_BIT, true, true, VK_COMPARE_OP_LESS, 0, scenePl_, hdrPass_, ep2OpaquePipe_)) return false;
  if (!makeGfx(shaders::SPV_EP2_SCENE_VERT(), shaders::SPV_EP2_SCENE_FRAG(), pbrVi, VK_CULL_MODE_NONE, true, false, VK_COMPARE_OP_LESS, 1, scenePl_, hdrPass_, ep2TransPipe_)) return false;

  // Debris instanced pipeline (24 bytes vertex)
  VkVertexInputBindingDescription debBind{0, sizeof(voxel::DebrisVertex), VK_VERTEX_INPUT_RATE_VERTEX};
  VkVertexInputAttributeDescription debAttrs[2] = {
    {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0},
    {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12},
  };
  VkPipelineVertexInputStateCreateInfo debVi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  debVi.vertexBindingDescriptionCount = 1; debVi.pVertexBindingDescriptions = &debBind;
  debVi.vertexAttributeDescriptionCount = 2; debVi.pVertexAttributeDescriptions = debAttrs;
  if (!makeGfx(shaders::SPV_DEBRIS_VERT(), shaders::SPV_DEBRIS_FRAG(), debVi, VK_CULL_MODE_BACK_BIT, true, true, VK_COMPARE_OP_LESS, 0, scenePl_, hdrPass_, debrisPipe_)) return false;

  // Additive VFX pipeline (40 bytes vertex)
  VkVertexInputBindingDescription vfxBind{0, sizeof(voxel::VfxVertex), VK_VERTEX_INPUT_RATE_VERTEX};
  VkVertexInputAttributeDescription vfxAttrs[3] = {
    {0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0},
    {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12},
    {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 24},
  };
  VkPipelineVertexInputStateCreateInfo vfxVi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  vfxVi.vertexBindingDescriptionCount = 1; vfxVi.pVertexBindingDescriptions = &vfxBind;
  vfxVi.vertexAttributeDescriptionCount = 3; vfxVi.pVertexAttributeDescriptions = vfxAttrs;
  if (!makeGfx(shaders::SPV_VFX_VERT(), shaders::SPV_VFX_FRAG(), vfxVi, VK_CULL_MODE_NONE, true, false, VK_COMPARE_OP_LESS_OR_EQUAL, 2, scenePl_, hdrPass_, vfxPipe_)) return false;

  // Post-Process Presentation Pipeline
  if (!makeGfx(shaders::SPV_POST_VERT(), shaders::SPV_POST_FRAG(), emptyVi, VK_CULL_MODE_NONE, false, false, VK_COMPARE_OP_ALWAYS, 0, postPl_, presentPass_, postPipe_)) return false;

  return true;
}

void VulkanRenderer::updateDynamicDescriptors() {
  VkDescriptorBufferInfo frameInf{frameUbo_.buffer, 0, sizeof(story::FrameUBO)};
  VkDescriptorImageInfo hdrInf{linearClampSampler_, hdrColor_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
  VkDescriptorImageInfo depInf{linearClampSampler_, sceneDepth_.view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
  VkDescriptorImageInfo blASamp{linearClampSampler_, bloomA_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
  VkDescriptorImageInfo blBSamp{linearClampSampler_, bloomB_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
  VkDescriptorImageInfo blAStor{VK_NULL_HANDLE, bloomA_.view, VK_IMAGE_LAYOUT_GENERAL};
  VkDescriptorImageInfo blBStor{VK_NULL_HANDLE, bloomB_.view, VK_IMAGE_LAYOUT_GENERAL};

  VkWriteDescriptorSet w[12]{};
  // bloomSetBtoA_: reads hdr, depth, bloomB -> writes bloomA
  w[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, bloomSetBtoA_, 0, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &hdrInf, nullptr, nullptr};
  w[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, bloomSetBtoA_, 1, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &depInf, nullptr, nullptr};
  w[2] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, bloomSetBtoA_, 2, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &blBSamp, nullptr, nullptr};
  w[3] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, bloomSetBtoA_, 3, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, &blAStor, nullptr, nullptr};
  // bloomSetAtoB_: reads hdr, depth, bloomA -> writes bloomB
  w[4] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, bloomSetAtoB_, 0, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &hdrInf, nullptr, nullptr};
  w[5] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, bloomSetAtoB_, 1, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &depInf, nullptr, nullptr};
  w[6] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, bloomSetAtoB_, 2, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &blASamp, nullptr, nullptr};
  w[7] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, bloomSetAtoB_, 3, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, &blBStor, nullptr, nullptr};
  // postSet_: reads frameUbo, hdr, bloomA, depth
  w[8]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, postSet_, 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &frameInf, nullptr};
  w[9]  = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, postSet_, 1, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &hdrInf, nullptr, nullptr};
  w[10] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, postSet_, 2, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &blASamp, nullptr, nullptr};
  w[11] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, postSet_, 3, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &depInf, nullptr, nullptr};
  vkUpdateDescriptorSets(device_, 12, w, 0, nullptr);
}

void VulkanRenderer::recordComputeAndScenePasses(VkCommandBuffer cmd, const story::FrameSceneOutput& scene) {
  const bool isEp2 = (scene.episodeIndex == 2u);
  // Update Frame & VXGI uniform buffers
  std::memcpy(frameUbo_.mapped, &scene.frameUbo, sizeof(story::FrameUBO));
  std::memcpy(vxgiUbo_.mapped, &scene.vxgiUbo, sizeof(story::VxgiUBO));
  if (isEp2) {
    std::memcpy(ep2DebrisUbo_.mapped, &scene.ep2DebrisUbo, sizeof(story::Ep2DebrisUBO));
  }

  // === PASS 1: GPU COMPUTE 3D VXGI RADIANCE VOLUME (32x16x32) ===
  cmdTransitionImage(cmd, vxgiRaw_, VK_IMAGE_LAYOUT_GENERAL,
                     VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                     0, VK_ACCESS_SHADER_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
  cmdTransitionImage(cmd, vxgiFinal_, VK_IMAGE_LAYOUT_GENERAL,
                     VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                     0, VK_ACCESS_SHADER_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, vxgiInjectPipe_);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, vxgiInjectPl_, 0, 1, &vxgiInjectSet_, 0, nullptr);
  vkCmdDispatch(cmd, VXGI_W / 4, VXGI_H / 4, VXGI_D / 4);

  {
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.oldLayout = VK_IMAGE_LAYOUT_GENERAL; b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = vxgiRaw_.image; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    b.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT; b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
  }

  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, vxgiBlurPipe_);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, vxgiBlurPl_, 0, 1, &vxgiBlurSet_, 0, nullptr);
  vkCmdDispatch(cmd, VXGI_W / 4, VXGI_H / 4, VXGI_D / 4);

  cmdTransitionImage(cmd, vxgiFinal_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                     VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

  // === PASS 2: GPU COMPUTE 65,536 DESTRUCTION DEBRIS, WEATHER & SPARKS ===
  if (isEp2) {
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ep2DebrisSimPipe_);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ep2DebrisSimPl_, 0, 1, &ep2DebrisSimSet_, 0, nullptr);
    vkCmdDispatch(cmd, DEBRIS_COUNT / 256, 1, 1);
  } else {
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, debrisSimPipe_);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, debrisSimPl_, 0, 1, &debrisSimSet_, 0, nullptr);
    vkCmdPushConstants(cmd, debrisSimPl_, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(story::DebrisPushParams), &scene.debrisPush);
    vkCmdDispatch(cmd, DEBRIS_COUNT / 256, 1, 1);
  }

  {
    VkBufferMemoryBarrier bb{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
    bb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    bb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    bb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bb.buffer = debrisSsbo_.buffer;
    bb.size = VK_WHOLE_SIZE;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_VERTEX_SHADER_BIT, 0, 0, nullptr, 1, &bb, 0, nullptr);
  }

  // === PASS 3: 2048x2048 DIRECTIONAL PCF SHADOW MAP ===
  {
    VkClearValue clearDep{};
    clearDep.depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo rpbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rpbi.renderPass = shadowPass_;
    rpbi.framebuffer = shadowFb_;
    rpbi.renderArea = {{0, 0}, {SHADOW_SIZE, SHADOW_SIZE}};
    rpbi.clearValueCount = 1;
    rpbi.pClearValues = &clearDep;
    vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport vp{0, 0, static_cast<float>(SHADOW_SIZE), static_cast<float>(SHADOW_SIZE), 0.0f, 1.0f};
    VkRect2D sc{{0, 0}, {SHADOW_SIZE, SHADOW_SIZE}};
    vkCmdSetViewport(cmd, 0, 1, &vp);
    vkCmdSetScissor(cmd, 0, 1, &sc);

    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, scenePl_, 0, 1, &sceneSet_, 0, nullptr);
    VkDeviceSize zeroOff = 0;

    if (isEp2) {
      vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ep2ShadowPipe_);
      vkCmdBindVertexBuffers(cmd, 0, 1, &ep2OpaqueVbo_.buffer, &zeroOff);
      vkCmdBindIndexBuffer(cmd, ep2OpaqueIbo_.buffer, 0, VK_INDEX_TYPE_UINT32);
      for (const auto& d : scene.ep2OpaqueDraws) {
        if (!d.castsShadow || d.meshId >= ep2MeshTable_.size()) continue;
        const auto& sl = ep2MeshTable_[d.meshId].opaque;
        if (sl.indexCount == 0) continue;
        MeshPush pc{d.model, d.tintEmissive};
        vkCmdPushConstants(cmd, scenePl_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(MeshPush), &pc);
        vkCmdDrawIndexed(cmd, sl.indexCount, 1, sl.firstIndex, sl.vertexOffset, 0);
      }
    } else {
      vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPipe_);
      vkCmdBindVertexBuffers(cmd, 0, 1, &opaqueVbo_.buffer, &zeroOff);
      vkCmdBindIndexBuffer(cmd, opaqueIbo_.buffer, 0, VK_INDEX_TYPE_UINT32);
      for (const auto& d : scene.opaqueDraws) {
        if (!d.castsShadow || d.meshId >= meshTable_.size()) continue;
        const auto& sl = meshTable_[d.meshId].opaque;
        if (sl.indexCount == 0) continue;
        MeshPush pc{d.model, d.tintEmissive};
        vkCmdPushConstants(cmd, scenePl_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(MeshPush), &pc);
        vkCmdDrawIndexed(cmd, sl.indexCount, 1, sl.firstIndex, sl.vertexOffset, 0);
      }
    }
    vkCmdEndRenderPass(cmd);
    shadowImg_.currentLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
  }

  // === PASS 4: HDR SCENE FORWARD PBR + VXGI + SKY + 65K DEBRIS + VFX ===
  {
    VkClearValue clears[2]{};
    clears[0].color = {{0.02f, 0.02f, 0.03f, 1.0f}};
    clears[1].depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo rpbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rpbi.renderPass = hdrPass_;
    rpbi.framebuffer = hdrFb_;
    rpbi.renderArea = {{0, 0}, {hdrW_, hdrH_}};
    rpbi.clearValueCount = 2;
    rpbi.pClearValues = clears;
    vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport vp{0, 0, static_cast<float>(hdrW_), static_cast<float>(hdrH_), 0.0f, 1.0f};
    VkRect2D sc{{0, 0}, {hdrW_, hdrH_}};
    vkCmdSetViewport(cmd, 0, 1, &vp);
    vkCmdSetScissor(cmd, 0, 1, &sc);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, scenePl_, 0, 1, &sceneSet_, 0, nullptr);

    // 4a. Procedural HDR Sky Dome
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, skyPipe_);
    vkCmdDraw(cmd, 3, 1, 0, 0);

    // 4b. Opaque World, Characters & Destructible Structures
    VkDeviceSize zeroOff = 0;
    if (isEp2) {
      vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ep2OpaquePipe_);
      vkCmdBindVertexBuffers(cmd, 0, 1, &ep2OpaqueVbo_.buffer, &zeroOff);
      vkCmdBindIndexBuffer(cmd, ep2OpaqueIbo_.buffer, 0, VK_INDEX_TYPE_UINT32);
      for (const auto& d : scene.ep2OpaqueDraws) {
        if (d.meshId >= ep2MeshTable_.size()) continue;
        const auto& sl = ep2MeshTable_[d.meshId].opaque;
        if (sl.indexCount == 0) continue;
        MeshPush pc{d.model, d.tintEmissive};
        vkCmdPushConstants(cmd, scenePl_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(MeshPush), &pc);
        vkCmdDrawIndexed(cmd, sl.indexCount, 1, sl.firstIndex, sl.vertexOffset, 0);
      }
    } else {
      vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, opaquePipe_);
      vkCmdBindVertexBuffers(cmd, 0, 1, &opaqueVbo_.buffer, &zeroOff);
      vkCmdBindIndexBuffer(cmd, opaqueIbo_.buffer, 0, VK_INDEX_TYPE_UINT32);
      for (const auto& d : scene.opaqueDraws) {
        if (d.meshId >= meshTable_.size()) continue;
        const auto& sl = meshTable_[d.meshId].opaque;
        if (sl.indexCount == 0) continue;
        MeshPush pc{d.model, d.tintEmissive};
        vkCmdPushConstants(cmd, scenePl_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(MeshPush), &pc);
        vkCmdDrawIndexed(cmd, sl.indexCount, 1, sl.firstIndex, sl.vertexOffset, 0);
      }
    }

    // 4c. Single-Draw 65,536-Instance GPU Compute Destruction Debris, Sparks & Weather!
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, debrisPipe_);
    vkCmdBindVertexBuffers(cmd, 0, 1, &debrisUnitVbo_.buffer, &zeroOff);
    vkCmdBindIndexBuffer(cmd, debrisUnitIbo_.buffer, 0, VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(cmd, 36, DEBRIS_COUNT, 0, 0, 0);

    // 4d. Translucent Glass Curtain Walls, Water Cascades & Ethereal Meshes
    if (isEp2) {
      if (!scene.ep2TransDraws.empty()) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, ep2TransPipe_);
        vkCmdBindVertexBuffers(cmd, 0, 1, &ep2TransVbo_.buffer, &zeroOff);
        vkCmdBindIndexBuffer(cmd, ep2TransIbo_.buffer, 0, VK_INDEX_TYPE_UINT32);
        for (const auto& d : scene.ep2TransDraws) {
          if (d.meshId >= ep2MeshTable_.size()) continue;
          const auto& sl = ep2MeshTable_[d.meshId].translucent;
          if (sl.indexCount == 0) continue;
          MeshPush pc{d.model, d.tintEmissive};
          vkCmdPushConstants(cmd, scenePl_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(MeshPush), &pc);
          vkCmdDrawIndexed(cmd, sl.indexCount, 1, sl.firstIndex, sl.vertexOffset, 0);
        }
      }
    } else {
      vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, transPipe_);
      vkCmdBindVertexBuffers(cmd, 0, 1, &transVbo_.buffer, &zeroOff);
      vkCmdBindIndexBuffer(cmd, transIbo_.buffer, 0, VK_INDEX_TYPE_UINT32);
      for (const auto& d : scene.translucentDraws) {
        if (d.meshId >= meshTable_.size()) continue;
        const auto& sl = meshTable_[d.meshId].translucent;
        if (sl.indexCount == 0) continue;
        MeshPush pc{d.model, d.tintEmissive};
        vkCmdPushConstants(cmd, scenePl_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(MeshPush), &pc);
        vkCmdDrawIndexed(cmd, sl.indexCount, 1, sl.firstIndex, sl.vertexOffset, 0);
      }
    }

    // 4e. Additive HDR Clash Sparks, Shockwave Rings, Kinetic Weapon Trails, God-Rays
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, vfxPipe_);
    vkCmdBindVertexBuffers(cmd, 0, 1, &vfxVbo_.buffer, &zeroOff);
    vkCmdBindIndexBuffer(cmd, vfxIbo_.buffer, 0, VK_INDEX_TYPE_UINT32);
    for (const auto& v : scene.vfxDraws) {
      const auto& sl = vfxSlices_[static_cast<size_t>(v.geom)];
      MeshPush pc{v.model, v.colorAlpha};
      vkCmdPushConstants(cmd, scenePl_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(MeshPush), &pc);
      vkCmdDrawIndexed(cmd, sl.indexCount, 1, sl.firstIndex, sl.vertexOffset, 0);
    }

    vkCmdEndRenderPass(cmd);
    hdrColor_.currentLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    sceneDepth_.currentLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
  }

  // === PASS 5: HALF-RES SELECTIVE HDR BLOOM + DEPTH SCREEN-SPACE AO COMPUTE ===
  const uint32_t gx = (bloomW_ + 7) / 8;
  const uint32_t gy = (bloomH_ + 7) / 8;

  // Ensure bloomB is SHADER_READ_ONLY (bound in bloomSetBtoA_) and bloomA is GENERAL (output)
  cmdTransitionImage(cmd, bloomB_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                     0, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
  cmdTransitionImage(cmd, bloomA_, VK_IMAGE_LAYOUT_GENERAL,
                     VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                     0, VK_ACCESS_SHADER_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

  // Mode 0: Extract Selective HDR Bloom (> 1.28) + 8-Dir Horizon SSAO -> bloomA
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, bloomPipe_);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, bloomPl_, 0, 1, &bloomSetBtoA_, 0, nullptr);
  math::Vec4 p0{0.0f, 1.28f, scene.frameUbo.dofParams.z, scene.frameUbo.dofParams.w};
  vkCmdPushConstants(cmd, bloomPl_, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(math::Vec4), &p0);
  vkCmdDispatch(cmd, gx, gy, 1);

  // Mode 1: Horizontal Separable Blur (bloomA -> bloomB)
  cmdTransitionImage(cmd, bloomA_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                     VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
  cmdTransitionImage(cmd, bloomB_, VK_IMAGE_LAYOUT_GENERAL,
                     VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                     VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_SHADER_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, bloomPl_, 0, 1, &bloomSetAtoB_, 0, nullptr);
  math::Vec4 p1{1.0f, 1.28f, scene.frameUbo.dofParams.z, scene.frameUbo.dofParams.w};
  vkCmdPushConstants(cmd, bloomPl_, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(math::Vec4), &p1);
  vkCmdDispatch(cmd, gx, gy, 1);

  // Mode 2: Vertical Separable Blur (bloomB -> bloomA)
  cmdTransitionImage(cmd, bloomB_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                     VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
  cmdTransitionImage(cmd, bloomA_, VK_IMAGE_LAYOUT_GENERAL,
                     VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                     VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_SHADER_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, bloomPl_, 0, 1, &bloomSetBtoA_, 0, nullptr);
  math::Vec4 p2{2.0f, 1.28f, scene.frameUbo.dofParams.z, scene.frameUbo.dofParams.w};
  vkCmdPushConstants(cmd, bloomPl_, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(math::Vec4), &p2);
  vkCmdDispatch(cmd, gx, gy, 1);

  cmdTransitionImage(cmd, bloomA_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                     VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
}

void VulkanRenderer::recordPostPass(VkCommandBuffer cmd, VkRenderPass rp, VkFramebuffer fb, uint32_t w, uint32_t h, float preRotateMode) {
  VkClearValue cl{};
  cl.color = {{0.0f, 0.0f, 0.0f, 1.0f}};
  VkRenderPassBeginInfo rpbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
  rpbi.renderPass = rp;
  rpbi.framebuffer = fb;
  rpbi.renderArea = {{0, 0}, {w, h}};
  rpbi.clearValueCount = 1;
  rpbi.pClearValues = &cl;
  vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);

  VkViewport vp{0, 0, static_cast<float>(w), static_cast<float>(h), 0.0f, 1.0f};
  VkRect2D sc{{0, 0}, {w, h}};
  vkCmdSetViewport(cmd, 0, 1, &vp);
  vkCmdSetScissor(cmd, 0, 1, &sc);
#ifdef __ANDROID__
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, (rp == recPass_ && recPostPipe_ != VK_NULL_HANDLE) ? recPostPipe_ : postPipe_);
#else
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, postPipe_);
#endif
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, postPl_, 0, 1, &postSet_, 0, nullptr);
  math::Vec4 postPc{preRotateMode, 0.0f, 0.0f, 0.0f};
  vkCmdPushConstants(cmd, postPl_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(math::Vec4), &postPc);
  vkCmdDraw(cmd, 3, 1, 0, 0);
  vkCmdEndRenderPass(cmd);
}

void VulkanRenderer::setTargetDrsScale(float scale) {
  const float clamped = std::clamp(scale, 0.65f, 1.0f);
  if (std::abs(clamped - drsScale_) < 0.05f || !initialized_) return;
  drsScale_ = clamped;
  telemetry_.drsScale = drsScale_;
  vkDeviceWaitIdle(device_);
  const uint32_t newW = std::max(320u, static_cast<uint32_t>(static_cast<float>(displayW_) * drsScale_) & ~1u);
  const uint32_t newH = std::max(180u, static_cast<uint32_t>(static_cast<float>(displayH_) * drsScale_) & ~1u);
  createRenderTargets(newW, newH);
}

RendererTelemetry VulkanRenderer::getTelemetry() const {
  return telemetry_;
}

#ifdef __ANDROID__

bool VulkanRenderer::initAndroid(ANativeWindow* window, const voxel::VoxelAssetLibrary& assets, const ep2::Ep2AssetLibrary& ep2Assets) {
  if (!window) return false;
  if (!initCoreVulkan(false, true)) return false;

  VkAndroidSurfaceCreateInfoKHR sci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
  sci.window = window;
  VK_CHECK(vkCreateAndroidSurfaceKHR(instance_, &sci, nullptr, &surface_));

  // Query surface format for presentPass creation
  uint32_t fmtCount = 0;
  vkGetPhysicalDeviceSurfaceFormatsKHR(physDevice_, surface_, &fmtCount, nullptr);
  std::vector<VkSurfaceFormatKHR> fmts(fmtCount);
  vkGetPhysicalDeviceSurfaceFormatsKHR(physDevice_, surface_, &fmtCount, fmts.data());
  presentFormat_ = VK_FORMAT_R8G8B8A8_UNORM;
  for (const auto& f : fmts) {
    if (f.format == VK_FORMAT_R8G8B8A8_UNORM || f.format == VK_FORMAT_B8G8R8A8_UNORM) {
      presentFormat_ = f.format;
      break;
    }
  }

  // Create Present RenderPass
  {
    VkAttachmentDescription att{};
    att.format = presentFormat_;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp{};
    sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sp.colorAttachmentCount = 1;
    sp.pColorAttachments = &ref;
    VkSubpassDependency dep{};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dep.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT;

    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpci.attachmentCount = 1; rpci.pAttachments = &att;
    rpci.subpassCount = 1; rpci.pSubpasses = &sp;
    rpci.dependencyCount = 1; rpci.pDependencies = &dep;
    VK_CHECK(vkCreateRenderPass(device_, &rpci, nullptr, &presentPass_));
  }

  if (!createStaticAssets(assets, ep2Assets)) return false;
  if (!recreateSwapchain(window)) return false;
  if (!createPipelinesAndDescriptors()) return false;
  initialized_ = true;
  return true;
}

bool VulkanRenderer::recreateSwapchain(ANativeWindow* window) {
  vkDeviceWaitIdle(device_);
  for (auto fb : swapFbs_) vkDestroyFramebuffer(device_, fb, nullptr);
  for (auto iv : swapViews_) vkDestroyImageView(device_, iv, nullptr);
  swapFbs_.clear(); swapViews_.clear(); swapImages_.clear();
  if (swapchain_ != VK_NULL_HANDLE) { vkDestroySwapchainKHR(device_, swapchain_, nullptr); swapchain_ = VK_NULL_HANDLE; }
  if (window && surface_ == VK_NULL_HANDLE) {
    VkAndroidSurfaceCreateInfoKHR sci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
    sci.window = window;
    VK_CHECK(vkCreateAndroidSurfaceKHR(instance_, &sci, nullptr, &surface_));
  }

  VkSurfaceCapabilitiesKHR caps{};
  VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physDevice_, surface_, &caps));

  // Official Android/Adreno Vulkan Pre-Rotation (Khronos spec + Android Developers guide)
  VkSurfaceTransformFlagBitsKHR preT = caps.currentTransform;
  if (!(caps.supportedTransforms & preT)) {
    preT = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
  }
  if (preT == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR) preRotateMode_ = 1.0f;
  else if (preT == VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR) preRotateMode_ = 2.0f;
  else if (preT == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR) preRotateMode_ = 3.0f;
  else {
    preT = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    preRotateMode_ = 0.0f;
  }
  currentTransform_ = preT;
  telemetry_.preRotationActive = (preRotateMode_ > 0.5f);

  VkExtent2D curExtent = caps.currentExtent;
  if (curExtent.width == 0xFFFFFFFFu || curExtent.width == 0 || curExtent.height == 0) {
    curExtent.width = static_cast<uint32_t>(std::max(1, ANativeWindow_getWidth(window)));
    curExtent.height = static_cast<uint32_t>(std::max(1, ANativeWindow_getHeight(window)));
  }
  lastSurfaceExtent_ = curExtent;

  // Logical landscape dimensions for internal HDR rendering (current rotated window dimensions)
  const uint32_t logicalW = std::max(curExtent.width, curExtent.height);
  const uint32_t logicalH = std::min(curExtent.width, curExtent.height);

  // Per Android Vulkan Pre-Rotation spec, swapchain imageExtent MUST match the display's
  // identity (unrotated) dimensions whenever preTransform is ROTATE_90 or ROTATE_270!
  swapExtent_ = curExtent;
  if (preT == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR || preT == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR) {
    std::swap(swapExtent_.width, swapExtent_.height);
  }
  swapExtent_.width = std::clamp(swapExtent_.width, caps.minImageExtent.width, caps.maxImageExtent.width);
  swapExtent_.height = std::clamp(swapExtent_.height, caps.minImageExtent.height, caps.maxImageExtent.height);

  IE10_LOGI("Swapchain preTransform=0x%x (mode=%.0f) curExtent=%ux%u -> swapExtent=%ux%u logical=%ux%u",
            static_cast<unsigned>(preT), preRotateMode_,
            curExtent.width, curExtent.height, swapExtent_.width, swapExtent_.height, logicalW, logicalH);

  // Cap internal render height gracefully at 1080p for blazing 120Hz thermal headroom on 1.5K AMOLED
  const float scaleCap = (logicalH > 1080u) ? (1080.0f / static_cast<float>(logicalH)) : 1.0f;
  displayW_ = std::max(640u, static_cast<uint32_t>(static_cast<float>(logicalW) * scaleCap) & ~1u);
  displayH_ = std::max(360u, static_cast<uint32_t>(static_cast<float>(logicalH) * scaleCap) & ~1u);
  telemetry_.displayWidth = logicalW;
  telemetry_.displayHeight = logicalH;

  uint32_t imgCount = std::max(caps.minImageCount, 3u);
  if (caps.maxImageCount > 0 && imgCount > caps.maxImageCount) imgCount = caps.maxImageCount;

  VkCompositeAlphaFlagBitsKHR compAlpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
  if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) compAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;

  VkSwapchainCreateInfoKHR swci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
  swci.surface = surface_;
  swci.minImageCount = imgCount;
  swci.imageFormat = presentFormat_;
  swci.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
  swci.imageExtent = swapExtent_;
  swci.imageArrayLayers = 1;
  swci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  swci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
  swci.preTransform = preT;
  swci.compositeAlpha = compAlpha;
  swci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
  swci.clipped = VK_TRUE;
  VK_CHECK(vkCreateSwapchainKHR(device_, &swci, nullptr, &swapchain_));

  uint32_t actualCount = 0;
  VK_CHECK(vkGetSwapchainImagesKHR(device_, swapchain_, &actualCount, nullptr));
  swapImages_.resize(actualCount);
  VK_CHECK(vkGetSwapchainImagesKHR(device_, swapchain_, &actualCount, swapImages_.data()));

  swapViews_.resize(actualCount);
  swapFbs_.resize(actualCount);
  for (uint32_t i = 0; i < actualCount; ++i) {
    VkImageViewCreateInfo ivci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    ivci.image = swapImages_[i];
    ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    ivci.format = presentFormat_;
    ivci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VK_CHECK(vkCreateImageView(device_, &ivci, nullptr, &swapViews_[i]));

    VkFramebufferCreateInfo fbci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fbci.renderPass = presentPass_;
    fbci.attachmentCount = 1;
    fbci.pAttachments = &swapViews_[i];
    fbci.width = swapExtent_.width;
    fbci.height = swapExtent_.height;
    fbci.layers = 1;
    VK_CHECK(vkCreateFramebuffer(device_, &fbci, nullptr, &swapFbs_[i]));
  }

  const uint32_t targetHdrW = std::max(320u, static_cast<uint32_t>(static_cast<float>(displayW_) * drsScale_) & ~1u);
  const uint32_t targetHdrH = std::max(180u, static_cast<uint32_t>(static_cast<float>(displayH_) * drsScale_) & ~1u);
  if (hdrFb_ != VK_NULL_HANDLE && hdrW_ == targetHdrW && hdrH_ == targetHdrH) {
    return true;
  }
  return createRenderTargets(targetHdrW, targetHdrH);
}

bool VulkanRenderer::attachRecordingSurface(ANativeWindow* mediaCodecWindow, uint32_t width, uint32_t height) {
  detachRecordingSurface();
  if (!mediaCodecWindow || !initialized_) return false;
  vkDeviceWaitIdle(device_);

  VkAndroidSurfaceCreateInfoKHR sci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
  sci.window = mediaCodecWindow;
  if (vkCreateAndroidSurfaceKHR(instance_, &sci, nullptr, &recSurface_) != VK_SUCCESS) {
    recSurface_ = VK_NULL_HANDLE;
    return false;
  }

  VkSurfaceCapabilitiesKHR caps{};
  if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physDevice_, recSurface_, &caps) != VK_SUCCESS) {
    detachRecordingSurface();
    return false;
  }

  uint32_t fmtCount = 0;
  vkGetPhysicalDeviceSurfaceFormatsKHR(physDevice_, recSurface_, &fmtCount, nullptr);
  std::vector<VkSurfaceFormatKHR> fmts(fmtCount);
  if (fmtCount > 0) vkGetPhysicalDeviceSurfaceFormatsKHR(physDevice_, recSurface_, &fmtCount, fmts.data());
  recFormat_ = VK_FORMAT_R8G8B8A8_UNORM;
  for (const auto& f : fmts) {
    if (f.format == VK_FORMAT_R8G8B8A8_UNORM || f.format == VK_FORMAT_B8G8R8A8_UNORM) {
      recFormat_ = f.format;
      break;
    }
  }

  recExtent_ = {width, height};
  if (caps.currentExtent.width != 0xFFFFFFFFu && caps.currentExtent.width > 0) {
    recExtent_ = caps.currentExtent;
  }

  // Create RenderPass matching recFormat_
  {
    VkAttachmentDescription att{};
    att.format = recFormat_;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp{};
    sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sp.colorAttachmentCount = 1; sp.pColorAttachments = &ref;
    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpci.attachmentCount = 1; rpci.pAttachments = &att;
    rpci.subpassCount = 1; rpci.pSubpasses = &sp;
    if (vkCreateRenderPass(device_, &rpci, nullptr, &recPass_) != VK_SUCCESS) { detachRecordingSurface(); return false; }
  }

  // Create matching post pipeline for encoder surface
  {
    VkShaderModule vs = createShaderModule(shaders::SPV_POST_VERT());
    VkShaderModule fs = createShaderModule(shaders::SPV_POST_FRAG());
    VkPipelineShaderStageCreateInfo st[2] = {
      {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vs, "main", nullptr},
      {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, fs, "main", nullptr},
    };
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = 1; vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState cba{};
    cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount = 1; cb.pAttachments = &cba;
    VkDynamicState ds[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dyn.dynamicStateCount = 2; dyn.pDynamicStates = ds;
    VkGraphicsPipelineCreateInfo pci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pci.stageCount = 2; pci.pStages = st; pci.pVertexInputState = &vi; pci.pInputAssemblyState = &ia;
    pci.pViewportState = &vp; pci.pRasterizationState = &rs; pci.pMultisampleState = &ms;
    pci.pColorBlendState = &cb; pci.pDynamicState = &dyn; pci.layout = postPl_; pci.renderPass = recPass_;
    VkResult r = vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pci, nullptr, &recPostPipe_);
    vkDestroyShaderModule(device_, vs, nullptr);
    vkDestroyShaderModule(device_, fs, nullptr);
    if (r != VK_SUCCESS) { detachRecordingSurface(); return false; }
  }

  VkSwapchainCreateInfoKHR swci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
  swci.surface = recSurface_;
  swci.minImageCount = std::max(caps.minImageCount, 2u);
  if (caps.maxImageCount > 0 && swci.minImageCount > caps.maxImageCount) swci.minImageCount = caps.maxImageCount;
  swci.imageFormat = recFormat_;
  swci.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
  swci.imageExtent = recExtent_;
  swci.imageArrayLayers = 1;
  swci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  swci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
  swci.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
  swci.compositeAlpha = (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
  swci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
  swci.clipped = VK_TRUE;
  if (vkCreateSwapchainKHR(device_, &swci, nullptr, &recSwapchain_) != VK_SUCCESS) {
    detachRecordingSurface();
    return false;
  }

  uint32_t cnt = 0;
  vkGetSwapchainImagesKHR(device_, recSwapchain_, &cnt, nullptr);
  recImages_.resize(cnt);
  vkGetSwapchainImagesKHR(device_, recSwapchain_, &cnt, recImages_.data());
  recViews_.resize(cnt);
  recFbs_.resize(cnt);
  for (uint32_t i = 0; i < cnt; ++i) {
    VkImageViewCreateInfo ivci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    ivci.image = recImages_[i]; ivci.viewType = VK_IMAGE_VIEW_TYPE_2D; ivci.format = recFormat_;
    ivci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCreateImageView(device_, &ivci, nullptr, &recViews_[i]);
    VkFramebufferCreateInfo fbci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fbci.renderPass = recPass_; fbci.attachmentCount = 1; fbci.pAttachments = &recViews_[i];
    fbci.width = recExtent_.width; fbci.height = recExtent_.height; fbci.layers = 1;
    vkCreateFramebuffer(device_, &fbci, nullptr, &recFbs_[i]);
  }

  telemetry_.recordingSurfaceActive = true;
  IE10_LOGI("Attached MediaCodec Hardware Recording Swapchain (%ux%u)", recExtent_.width, recExtent_.height);
  return true;
}

void VulkanRenderer::detachRecordingSurface() {
  if (device_ != VK_NULL_HANDLE) vkDeviceWaitIdle(device_);
  for (auto fb : recFbs_) vkDestroyFramebuffer(device_, fb, nullptr);
  for (auto iv : recViews_) vkDestroyImageView(device_, iv, nullptr);
  recFbs_.clear(); recViews_.clear(); recImages_.clear();
  if (recSwapchain_ != VK_NULL_HANDLE) { vkDestroySwapchainKHR(device_, recSwapchain_, nullptr); recSwapchain_ = VK_NULL_HANDLE; }
  if (recPostPipe_ != VK_NULL_HANDLE) { vkDestroyPipeline(device_, recPostPipe_, nullptr); recPostPipe_ = VK_NULL_HANDLE; }
  if (recPass_ != VK_NULL_HANDLE) { vkDestroyRenderPass(device_, recPass_, nullptr); recPass_ = VK_NULL_HANDLE; }
  if (recSurface_ != VK_NULL_HANDLE) { vkDestroySurfaceKHR(instance_, recSurface_, nullptr); recSurface_ = VK_NULL_HANDLE; }
  telemetry_.recordingSurfaceActive = false;
}

bool VulkanRenderer::renderFrame(const story::FrameSceneOutput& scene) {
  if (!initialized_ || swapchain_ == VK_NULL_HANDLE) return false;
  vkWaitForFences(device_, 1, &inFlightFence_, VK_TRUE, UINT64_MAX);

  uint32_t imgIdx = 0;
  VkResult acq = vkAcquireNextImageKHR(device_, swapchain_, 100000000ULL, imgAvailSem_, VK_NULL_HANDLE, &imgIdx);
  if (acq == VK_ERROR_OUT_OF_DATE_KHR) return false;
  if (acq != VK_SUCCESS && acq != VK_SUBOPTIMAL_KHR) return false;
  bool suboptimal = (acq == VK_SUBOPTIMAL_KHR);

  uint32_t recIdx = 0;
  bool recordThisFrame = false;
  if (recSwapchain_ != VK_NULL_HANDLE) {
    VkResult racq = vkAcquireNextImageKHR(device_, recSwapchain_, 25000000ULL, recAvailSem_, VK_NULL_HANDLE, &recIdx);
    if (racq == VK_SUCCESS || racq == VK_SUBOPTIMAL_KHR) {
      recordThisFrame = true;
    }
  }

  vkResetFences(device_, 1, &inFlightFence_);
  vkResetCommandBuffer(cmdBuf_, 0);
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  VK_CHECK(vkBeginCommandBuffer(cmdBuf_, &bi));

  recordComputeAndScenePasses(cmdBuf_, scene);
  recordPostPass(cmdBuf_, presentPass_, swapFbs_[imgIdx], swapExtent_.width, swapExtent_.height, preRotateMode_);
  if (recordThisFrame) {
    // Always upright landscape (preRotateMode = 0.0f) for hardware MP4 encoder!
    recordPostPass(cmdBuf_, recPass_, recFbs_[recIdx], recExtent_.width, recExtent_.height, 0.0f);
  }

  VK_CHECK(vkEndCommandBuffer(cmdBuf_));

  VkSemaphore waitSems[2] = {imgAvailSem_, recAvailSem_};
  VkPipelineStageFlags waitStages[2] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
  VkSemaphore sigSems[2] = {renderDoneSem_, recDoneSem_};

  VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
  si.waitSemaphoreCount = recordThisFrame ? 2u : 1u;
  si.pWaitSemaphores = waitSems;
  si.pWaitDstStageMask = waitStages;
  si.commandBufferCount = 1;
  si.pCommandBuffers = &cmdBuf_;
  si.signalSemaphoreCount = recordThisFrame ? 2u : 1u;
  si.pSignalSemaphores = sigSems;
  VK_CHECK(vkQueueSubmit(queue_, 1, &si, inFlightFence_));

  VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
  pi.waitSemaphoreCount = 1;
  pi.pWaitSemaphores = &renderDoneSem_;
  pi.swapchainCount = 1;
  pi.pSwapchains = &swapchain_;
  pi.pImageIndices = &imgIdx;
  const VkResult pres = vkQueuePresentKHR(queue_, &pi);

  if (recordThisFrame) {
    VkPresentInfoKHR rpi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    rpi.waitSemaphoreCount = 1;
    rpi.pWaitSemaphores = &recDoneSem_;
    rpi.swapchainCount = 1;
    rpi.pSwapchains = &recSwapchain_;
    rpi.pImageIndices = &recIdx;
    vkQueuePresentKHR(queue_, &rpi);
  }

  if (pres == VK_ERROR_OUT_OF_DATE_KHR) {
    return false;
  }
  if (suboptimal || pres == VK_SUBOPTIMAL_KHR) {
    // Recreate swapchain when Android reports an orientation/size change (including 180 deg
    // landscape <-> reverse-landscape flips that do not trigger surfaceChanged).
    VkSurfaceCapabilitiesKHR caps{};
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physDevice_, surface_, &caps) == VK_SUCCESS) {
      if (caps.currentTransform != currentTransform_ ||
          caps.currentExtent.width != lastSurfaceExtent_.width ||
          caps.currentExtent.height != lastSurfaceExtent_.height) {
        return false;
      }
    }
  }
  return true;
}

#else // Linux Headless Lavapipe Validation & Visual QA Mode

bool VulkanRenderer::initHeadless(uint32_t width, uint32_t height, bool enableValidation,
                                  const voxel::VoxelAssetLibrary& assets, const ep2::Ep2AssetLibrary& ep2Assets) {
  displayW_ = width;
  displayH_ = height;
  telemetry_.displayWidth = width;
  telemetry_.displayHeight = height;
  presentFormat_ = VK_FORMAT_R8G8B8A8_UNORM;

  if (!initCoreVulkan(enableValidation, false)) return false;

  // Offscreen RGBA8 Present RenderPass (finalLayout = TRANSFER_SRC_OPTIMAL for PNG readback!)
  {
    VkAttachmentDescription att{};
    att.format = presentFormat_;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

    VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp{};
    sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sp.colorAttachmentCount = 1; sp.pColorAttachments = &ref;

    VkSubpassDependency dep{};
    dep.srcSubpass = 0; dep.dstSubpass = VK_SUBPASS_EXTERNAL;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
    dep.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dep.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rpci.attachmentCount = 1; rpci.pAttachments = &att;
    rpci.subpassCount = 1; rpci.pSubpasses = &sp;
    rpci.dependencyCount = 1; rpci.pDependencies = &dep;
    VK_CHECK(vkCreateRenderPass(device_, &rpci, nullptr, &presentPass_));
  }

  if (!createImage(width, height, 1, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D, presentFormat_,
                   VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_ASPECT_COLOR_BIT, headlessOut_)) return false;

  VkFramebufferCreateInfo fbci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
  fbci.renderPass = presentPass_;
  fbci.attachmentCount = 1; fbci.pAttachments = &headlessOut_.view;
  fbci.width = width; fbci.height = height; fbci.layers = 1;
  VK_CHECK(vkCreateFramebuffer(device_, &fbci, nullptr, &headlessFb_));

  if (!createBuffer(static_cast<VkDeviceSize>(width) * height * 4u, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, readbackBuf_)) return false;

  if (!createStaticAssets(assets, ep2Assets)) return false;
  if (!createRenderTargets(width, height)) return false;
  if (!createPipelinesAndDescriptors()) return false;
  initialized_ = true;
  return true;
}

bool VulkanRenderer::renderFrame(const story::FrameSceneOutput& scene) {
  if (!initialized_) return false;
  vkWaitForFences(device_, 1, &inFlightFence_, VK_TRUE, UINT64_MAX);
  vkResetFences(device_, 1, &inFlightFence_);
  vkResetCommandBuffer(cmdBuf_, 0);

  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  VK_CHECK(vkBeginCommandBuffer(cmdBuf_, &bi));

  recordComputeAndScenePasses(cmdBuf_, scene);
  recordPostPass(cmdBuf_, presentPass_, headlessFb_, displayW_, displayH_, preRotateMode_);
  headlessOut_.currentLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

  VkBufferImageCopy region{};
  region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
  region.imageExtent = {displayW_, displayH_, 1};
  vkCmdCopyImageToBuffer(cmdBuf_, headlessOut_.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readbackBuf_.buffer, 1, &region);

  VK_CHECK(vkEndCommandBuffer(cmdBuf_));
  VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
  si.commandBufferCount = 1; si.pCommandBuffers = &cmdBuf_;
  VK_CHECK(vkQueueSubmit(queue_, 1, &si, inFlightFence_));
  VK_CHECK(vkWaitForFences(device_, 1, &inFlightFence_, VK_TRUE, UINT64_MAX));
  return true;
}

bool VulkanRenderer::readbackRgba(std::vector<uint8_t>& outRgba, uint32_t& outW, uint32_t& outH) {
  if (!initialized_ || !readbackBuf_.mapped) return false;
  outW = displayW_;
  outH = displayH_;
  const size_t bytes = static_cast<size_t>(displayW_) * displayH_ * 4u;
  outRgba.resize(bytes);
  std::memcpy(outRgba.data(), readbackBuf_.mapped, bytes);
  return true;
}

#endif

void VulkanRenderer::shutdown() {
  if (device_ != VK_NULL_HANDLE) vkDeviceWaitIdle(device_);
#ifdef __ANDROID__
  detachRecordingSurface();
  for (auto fb : swapFbs_) vkDestroyFramebuffer(device_, fb, nullptr);
  for (auto iv : swapViews_) vkDestroyImageView(device_, iv, nullptr);
  swapFbs_.clear(); swapViews_.clear(); swapImages_.clear();
  if (swapchain_ != VK_NULL_HANDLE) { vkDestroySwapchainKHR(device_, swapchain_, nullptr); swapchain_ = VK_NULL_HANDLE; }
#else
  if (headlessFb_ != VK_NULL_HANDLE) { vkDestroyFramebuffer(device_, headlessFb_, nullptr); headlessFb_ = VK_NULL_HANDLE; }
  destroyImage(headlessOut_);
  destroyBuffer(readbackBuf_);
#endif

  destroyRenderTargets();
  auto dp = [&](VkPipeline& p) { if (p != VK_NULL_HANDLE) { vkDestroyPipeline(device_, p, nullptr); p = VK_NULL_HANDLE; } };
  dp(vxgiInjectPipe_); dp(vxgiBlurPipe_); dp(debrisSimPipe_); dp(ep2DebrisSimPipe_);
  dp(shadowPipe_); dp(ep2ShadowPipe_); dp(skyPipe_); dp(opaquePipe_); dp(ep2OpaquePipe_);
  dp(debrisPipe_); dp(transPipe_); dp(ep2TransPipe_); dp(vfxPipe_);
  dp(bloomPipe_); dp(postPipe_);

  auto dpl = [&](VkPipelineLayout& l) { if (l != VK_NULL_HANDLE) { vkDestroyPipelineLayout(device_, l, nullptr); l = VK_NULL_HANDLE; } };
  dpl(vxgiInjectPl_); dpl(vxgiBlurPl_); dpl(debrisSimPl_); dpl(ep2DebrisSimPl_); dpl(scenePl_); dpl(bloomPl_); dpl(postPl_);

  auto ddsl = [&](VkDescriptorSetLayout& l) { if (l != VK_NULL_HANDLE) { vkDestroyDescriptorSetLayout(device_, l, nullptr); l = VK_NULL_HANDLE; } };
  ddsl(vxgiInjectDsl_); ddsl(vxgiBlurDsl_); ddsl(debrisSimDsl_); ddsl(ep2DebrisSimDsl_); ddsl(sceneDsl_); ddsl(bloomDsl_); ddsl(postDsl_);

  if (descPool_ != VK_NULL_HANDLE) { vkDestroyDescriptorPool(device_, descPool_, nullptr); descPool_ = VK_NULL_HANDLE; }
  if (shadowFb_ != VK_NULL_HANDLE) { vkDestroyFramebuffer(device_, shadowFb_, nullptr); shadowFb_ = VK_NULL_HANDLE; }
  if (shadowPass_ != VK_NULL_HANDLE) { vkDestroyRenderPass(device_, shadowPass_, nullptr); shadowPass_ = VK_NULL_HANDLE; }
  if (hdrPass_ != VK_NULL_HANDLE) { vkDestroyRenderPass(device_, hdrPass_, nullptr); hdrPass_ = VK_NULL_HANDLE; }
  if (presentPass_ != VK_NULL_HANDLE) { vkDestroyRenderPass(device_, presentPass_, nullptr); presentPass_ = VK_NULL_HANDLE; }

  destroyImage(vxgiRaw_); destroyImage(vxgiFinal_); destroyImage(shadowImg_);
  destroyImage(texPbrAlbedo_); destroyImage(texPbrNormal_); destroyImage(texPbrOrm_);
  destroyBuffer(opaqueVbo_); destroyBuffer(opaqueIbo_);
  destroyBuffer(transVbo_); destroyBuffer(transIbo_);
  destroyBuffer(ep2OpaqueVbo_); destroyBuffer(ep2OpaqueIbo_);
  destroyBuffer(ep2TransVbo_); destroyBuffer(ep2TransIbo_);
  destroyBuffer(vfxVbo_); destroyBuffer(vfxIbo_);
  destroyBuffer(debrisUnitVbo_); destroyBuffer(debrisUnitIbo_);
  destroyBuffer(debrisSsbo_); destroyBuffer(frameUbo_); destroyBuffer(vxgiUbo_); destroyBuffer(ep2DebrisUbo_);

  if (linearClampSampler_ != VK_NULL_HANDLE) { vkDestroySampler(device_, linearClampSampler_, nullptr); linearClampSampler_ = VK_NULL_HANDLE; }
  if (shadowSampler_ != VK_NULL_HANDLE) { vkDestroySampler(device_, shadowSampler_, nullptr); shadowSampler_ = VK_NULL_HANDLE; }
  if (pbrRepeatSampler_ != VK_NULL_HANDLE) { vkDestroySampler(device_, pbrRepeatSampler_, nullptr); pbrRepeatSampler_ = VK_NULL_HANDLE; }
  if (imgAvailSem_ != VK_NULL_HANDLE) { vkDestroySemaphore(device_, imgAvailSem_, nullptr); imgAvailSem_ = VK_NULL_HANDLE; }
  if (renderDoneSem_ != VK_NULL_HANDLE) { vkDestroySemaphore(device_, renderDoneSem_, nullptr); renderDoneSem_ = VK_NULL_HANDLE; }
#ifdef __ANDROID__
  if (recAvailSem_ != VK_NULL_HANDLE) { vkDestroySemaphore(device_, recAvailSem_, nullptr); recAvailSem_ = VK_NULL_HANDLE; }
  if (recDoneSem_ != VK_NULL_HANDLE) { vkDestroySemaphore(device_, recDoneSem_, nullptr); recDoneSem_ = VK_NULL_HANDLE; }
#endif
  if (inFlightFence_ != VK_NULL_HANDLE) { vkDestroyFence(device_, inFlightFence_, nullptr); inFlightFence_ = VK_NULL_HANDLE; }
  if (cmdPool_ != VK_NULL_HANDLE) { vkDestroyCommandPool(device_, cmdPool_, nullptr); cmdPool_ = VK_NULL_HANDLE; }
  if (device_ != VK_NULL_HANDLE) { vkDestroyDevice(device_, nullptr); device_ = VK_NULL_HANDLE; }
#ifdef __ANDROID__
  if (surface_ != VK_NULL_HANDLE) { vkDestroySurfaceKHR(instance_, surface_, nullptr); surface_ = VK_NULL_HANDLE; }
#endif
  if (debugMessenger_ != VK_NULL_HANDLE && instance_ != VK_NULL_HANDLE) {
    auto destroyDbg = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
      vkGetInstanceProcAddr(instance_, "vkDestroyDebugUtilsMessengerEXT"));
    if (destroyDbg) destroyDbg(instance_, debugMessenger_, nullptr);
    debugMessenger_ = VK_NULL_HANDLE;
  }
  if (instance_ != VK_NULL_HANDLE) { vkDestroyInstance(instance_, nullptr); instance_ = VK_NULL_HANDLE; }
  initialized_ = false;
}

} // namespace ie10::vk
