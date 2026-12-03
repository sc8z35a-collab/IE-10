#pragma once
#include "../ep2/PbrMeshBuilder.hpp"
#include "../story/StoryEngine.hpp"
#include "../voxel/VoxelSceneBuilder.hpp"
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#ifdef __ANDROID__
#define VK_USE_PLATFORM_ANDROID_KHR
#include <android/native_window.h>
#endif
#include <vulkan/vulkan.h>

namespace ie10::vk {

struct RendererTelemetry {
  std::string gpuName;
  uint32_t vulkanMajor = 1;
  uint32_t vulkanMinor = 3;
  uint32_t renderWidth = 0;
  uint32_t renderHeight = 0;
  uint32_t displayWidth = 0;
  uint32_t displayHeight = 0;
  float drsScale = 1.0f;
  float activeDebrisRatio = 1.0f;
  uint32_t totalVoxels = 0;
  uint32_t ep2TotalTris = 0;
  uint32_t ep2TextureSize = 512;
  uint32_t gpuDebrisCount = 65536u;
  uint32_t validationErrors = 0;
  uint32_t validationWarnings = 0;
  bool preRotationActive = false;
  bool recordingSurfaceActive = false;
};

class VulkanRenderer {
public:
  VulkanRenderer() = default;
  ~VulkanRenderer();

  VulkanRenderer(const VulkanRenderer&) = delete;
  VulkanRenderer& operator=(const VulkanRenderer&) = delete;

#ifdef __ANDROID__
  bool initAndroid(ANativeWindow* window, const voxel::VoxelAssetLibrary& assets, const ep2::Ep2AssetLibrary& ep2Assets);
  bool recreateSwapchain(ANativeWindow* window);
  bool attachRecordingSurface(ANativeWindow* mediaCodecWindow, uint32_t width, uint32_t height);
  void detachRecordingSurface();
#else
  bool initHeadless(uint32_t width, uint32_t height, bool enableValidation,
                    const voxel::VoxelAssetLibrary& assets, const ep2::Ep2AssetLibrary& ep2Assets);
  void setHeadlessPreRotateMode(float mode) { preRotateMode_ = mode; }
  bool readbackRgba(std::vector<uint8_t>& outRgba, uint32_t& outW, uint32_t& outH);
#endif

  bool renderFrame(const story::FrameSceneOutput& scene);
  void setTargetDrsScale(float scale);
  RendererTelemetry getTelemetry() const;
  void shutdown();

private:
  struct BufferObj {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    void* mapped = nullptr;
    VkDeviceSize size = 0;
  };

  struct ImageObj {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;
    uint32_t width = 0, height = 0, depth = 1;
    uint32_t mipLevels = 1, arrayLayers = 1;
    VkImageLayout currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  };

  struct MeshPush {
    math::Mat4 model;
    math::Vec4 tintEmissive;
  };

  bool initCoreVulkan(bool enableValidation, bool needAndroidSurface);
  bool createStaticAssets(const voxel::VoxelAssetLibrary& assets, const ep2::Ep2AssetLibrary& ep2Assets);
  bool uploadTextureArray2D(uint32_t baseSize, uint32_t mipLevels, uint32_t layerCount,
                            VkFormat format, const std::vector<ep2::MipLevelData>& slices, ImageObj& out);
  bool createRenderTargets(uint32_t hdrW, uint32_t hdrH);
  void destroyRenderTargets();
  bool createPipelinesAndDescriptors();
  void updateDynamicDescriptors();

  uint32_t findMemoryType(uint32_t typeBits, VkMemoryPropertyFlags props) const;
  bool createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props, BufferObj& out);
  void destroyBuffer(BufferObj& b);
  bool uploadBuffer(const void* data, VkDeviceSize size, VkBufferUsageFlags usage, BufferObj& out);
  bool createImage(uint32_t w, uint32_t h, uint32_t d, VkImageType type, VkImageViewType viewType,
                   VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags aspect, ImageObj& out);
  void destroyImage(ImageObj& img);

  VkShaderModule createShaderModule(std::span<const uint32_t> spv);
  void cmdTransitionImage(VkCommandBuffer cmd, ImageObj& img, VkImageLayout newLayout,
                          VkPipelineStageFlags srcStage, VkPipelineStageFlags dstStage,
                          VkAccessFlags srcAccess, VkAccessFlags dstAccess, VkImageAspectFlags aspect);
  void recordComputeAndScenePasses(VkCommandBuffer cmd, const story::FrameSceneOutput& scene);
  void recordPostPass(VkCommandBuffer cmd, VkRenderPass rp, VkFramebuffer fb, uint32_t w, uint32_t h, float preRotateMode);

  VkInstance instance_ = VK_NULL_HANDLE;
  VkDebugUtilsMessengerEXT debugMessenger_ = VK_NULL_HANDLE;
  VkPhysicalDevice physDevice_ = VK_NULL_HANDLE;
  VkDevice device_ = VK_NULL_HANDLE;
  VkQueue queue_ = VK_NULL_HANDLE;
  uint32_t queueFamily_ = 0;
  VkCommandPool cmdPool_ = VK_NULL_HANDLE;
  VkCommandBuffer cmdBuf_ = VK_NULL_HANDLE;
  VkFence inFlightFence_ = VK_NULL_HANDLE;
  VkSemaphore imgAvailSem_ = VK_NULL_HANDLE;
  VkSemaphore renderDoneSem_ = VK_NULL_HANDLE;
  bool anisotropySupported_ = false;
  float maxAnisotropy_ = 1.0f;

  // Samplers
  VkSampler linearClampSampler_ = VK_NULL_HANDLE;
  VkSampler shadowSampler_ = VK_NULL_HANDLE;
  VkSampler pbrRepeatSampler_ = VK_NULL_HANDLE;

  // Static GPU Geometry & Persistent Compute SSBO
  BufferObj opaqueVbo_{}, opaqueIbo_{};
  BufferObj transVbo_{}, transIbo_{};
  BufferObj ep2OpaqueVbo_{}, ep2OpaqueIbo_{};
  BufferObj ep2TransVbo_{}, ep2TransIbo_{};
  BufferObj vfxVbo_{}, vfxIbo_{};
  BufferObj debrisUnitVbo_{}, debrisUnitIbo_{};
  BufferObj debrisSsbo_{};
  BufferObj frameUbo_{};
  BufferObj vxgiUbo_{};
  BufferObj ep2DebrisUbo_{};

  // Episode 2 Pre-baked High-Res Mipmapped PBR 2D Texture Arrays (12 material layers)
  ImageObj texPbrAlbedo_{}, texPbrNormal_{}, texPbrOrm_{};

  // Cached mesh slice metadata
  std::vector<voxel::MeshEntry> meshTable_;
  std::vector<ep2::PbrMeshEntry> ep2MeshTable_;
  voxel::MeshSlice vfxSlices_[5]{};
  uint32_t totalVoxels_ = 0;

  // Fixed-size Compute/Shadow Render Targets
  static constexpr uint32_t VXGI_W = 32, VXGI_H = 16, VXGI_D = 32;
  static constexpr uint32_t SHADOW_SIZE = 2048;
  static constexpr uint32_t DEBRIS_COUNT = 65536;
  ImageObj vxgiRaw_{}, vxgiFinal_{};
  ImageObj shadowImg_{};
  VkRenderPass shadowPass_ = VK_NULL_HANDLE;
  VkFramebuffer shadowFb_ = VK_NULL_HANDLE;

  // Resolution-dependent HDR & Bloom/AO Targets
  uint32_t displayW_ = 1386, displayH_ = 640;
  uint32_t hdrW_ = 1386, hdrH_ = 640;
  uint32_t bloomW_ = 693, bloomH_ = 320;
  float drsScale_ = 1.0f;
  float preRotateMode_ = 0.0f;

  ImageObj hdrColor_{}, sceneDepth_{};
  ImageObj bloomA_{}, bloomB_{};
  VkRenderPass hdrPass_ = VK_NULL_HANDLE;
  VkFramebuffer hdrFb_ = VK_NULL_HANDLE;

  // Final presentation target (Android Swapchain OR Headless Offscreen RGBA8)
  VkFormat presentFormat_ = VK_FORMAT_R8G8B8A8_UNORM;
  VkRenderPass presentPass_ = VK_NULL_HANDLE;
#ifdef __ANDROID__
  VkSurfaceKHR surface_ = VK_NULL_HANDLE;
  VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
  std::vector<VkImage> swapImages_;
  std::vector<VkImageView> swapViews_;
  std::vector<VkFramebuffer> swapFbs_;
  VkExtent2D swapExtent_{0, 0};
  VkExtent2D lastSurfaceExtent_{0, 0};
  VkSurfaceTransformFlagBitsKHR currentTransform_ = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;

  // Direct Hardware MediaCodec InputSurface Recording Swapchain!
  VkSurfaceKHR recSurface_ = VK_NULL_HANDLE;
  VkSwapchainKHR recSwapchain_ = VK_NULL_HANDLE;
  VkFormat recFormat_ = VK_FORMAT_R8G8B8A8_UNORM;
  VkRenderPass recPass_ = VK_NULL_HANDLE;
  std::vector<VkImage> recImages_;
  std::vector<VkImageView> recViews_;
  std::vector<VkFramebuffer> recFbs_;
  VkExtent2D recExtent_{0, 0};
  VkSemaphore recAvailSem_ = VK_NULL_HANDLE;
  VkSemaphore recDoneSem_ = VK_NULL_HANDLE;
#else
  ImageObj headlessOut_{};
  VkFramebuffer headlessFb_ = VK_NULL_HANDLE;
  BufferObj readbackBuf_{};
#endif

  // Descriptor Pool, Layouts, Sets & Pipelines
  VkDescriptorPool descPool_ = VK_NULL_HANDLE;
  VkDescriptorSetLayout vxgiInjectDsl_ = VK_NULL_HANDLE;
  VkDescriptorSetLayout vxgiBlurDsl_ = VK_NULL_HANDLE;
  VkDescriptorSetLayout debrisSimDsl_ = VK_NULL_HANDLE;
  VkDescriptorSetLayout ep2DebrisSimDsl_ = VK_NULL_HANDLE;
  VkDescriptorSetLayout sceneDsl_ = VK_NULL_HANDLE;
  VkDescriptorSetLayout bloomDsl_ = VK_NULL_HANDLE;
  VkDescriptorSetLayout postDsl_ = VK_NULL_HANDLE;

  VkDescriptorSet vxgiInjectSet_ = VK_NULL_HANDLE;
  VkDescriptorSet vxgiBlurSet_ = VK_NULL_HANDLE;
  VkDescriptorSet debrisSimSet_ = VK_NULL_HANDLE;
  VkDescriptorSet ep2DebrisSimSet_ = VK_NULL_HANDLE;
  VkDescriptorSet sceneSet_ = VK_NULL_HANDLE;
  VkDescriptorSet bloomSetAtoB_ = VK_NULL_HANDLE; // reads hdr, depth, bloomA -> writes bloomB
  VkDescriptorSet bloomSetBtoA_ = VK_NULL_HANDLE; // reads hdr, depth, bloomB -> writes bloomA
  VkDescriptorSet postSet_ = VK_NULL_HANDLE;

  VkPipelineLayout vxgiInjectPl_ = VK_NULL_HANDLE;
  VkPipelineLayout vxgiBlurPl_ = VK_NULL_HANDLE;
  VkPipelineLayout debrisSimPl_ = VK_NULL_HANDLE;
  VkPipelineLayout ep2DebrisSimPl_ = VK_NULL_HANDLE;
  VkPipelineLayout scenePl_ = VK_NULL_HANDLE;
  VkPipelineLayout bloomPl_ = VK_NULL_HANDLE;
  VkPipelineLayout postPl_ = VK_NULL_HANDLE;

  VkPipeline vxgiInjectPipe_ = VK_NULL_HANDLE;
  VkPipeline vxgiBlurPipe_ = VK_NULL_HANDLE;
  VkPipeline debrisSimPipe_ = VK_NULL_HANDLE;
  VkPipeline ep2DebrisSimPipe_ = VK_NULL_HANDLE;
  VkPipeline shadowPipe_ = VK_NULL_HANDLE;
  VkPipeline ep2ShadowPipe_ = VK_NULL_HANDLE;
  VkPipeline skyPipe_ = VK_NULL_HANDLE;
  VkPipeline opaquePipe_ = VK_NULL_HANDLE;
  VkPipeline ep2OpaquePipe_ = VK_NULL_HANDLE;
  VkPipeline debrisPipe_ = VK_NULL_HANDLE;
  VkPipeline transPipe_ = VK_NULL_HANDLE;
  VkPipeline ep2TransPipe_ = VK_NULL_HANDLE;
  VkPipeline vfxPipe_ = VK_NULL_HANDLE;
  VkPipeline bloomPipe_ = VK_NULL_HANDLE;
  VkPipeline postPipe_ = VK_NULL_HANDLE;
#ifdef __ANDROID__
  VkPipeline recPostPipe_ = VK_NULL_HANDLE;
#endif

  RendererTelemetry telemetry_{};
  bool initialized_ = false;
};

} // namespace ie10::vk
