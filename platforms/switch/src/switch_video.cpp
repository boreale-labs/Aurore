// SPDX-FileCopyrightText: 2020 Adubbz
// SPDX-FileCopyrightText: 2020-2021 Luis Scheurenbrand
// SPDX-FileCopyrightText: 2021 natinusala
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/application.hpp>
#include <aurore/platforms/switch/switch_video.hpp>

#include <cmath>

// nanovg implementation
#include <nanovg_dk.h>

#define HANDHELD_WIDTH 1280.0f
#define HANDHELD_HEIGHT 720.0f

#define DOCKED_WIDTH 1920.f
#define DOCKED_HEIGHT 1080.f

#define IMAGES_POOL_SIZE 4 * 1024 * 1024
#define CODE_POOL_SIZE 128 * 1024
#define DATA_POOL_SIZE 1 * 1024 * 1024

namespace aurore
{

static constexpr const unsigned STATIC_CMD_SIZE = 0x1000;

SwitchVideoContext::SwitchVideoContext()
{
    // Get display resolution change event
    Result rc = appletGetDefaultDisplayResolutionChangeEvent(&this->defaultDisplayResolutionChangeEvent);

    if (R_FAILED(rc))
    {
        Logger::warning("switch: failed to get default display resolution change event ({:#x}), falling back to operation mode change event", rc);
        Logger::warning("switch: resolution might not change properly when docking while the app is running using 3rd party docks!");
        this->displayResolutionChangeEventReady = false; // default is true
    }

    // Setup scaling
    this->updateWindowSize();

    // Init deko
    this->device = dk::DeviceMaker {}.create();
    this->queue  = dk::QueueMaker { this->device }.setFlags(DkQueueFlags_Graphics | DkQueueFlags_HighPrio | DkQueueFlags_DisableZcull).create();

    this->imagesPool.emplace(device, DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image, IMAGES_POOL_SIZE);
    this->codePool.emplace(device, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Code, CODE_POOL_SIZE);
    this->dataPool.emplace(device, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached, DATA_POOL_SIZE);

    this->cmdbuf            = dk::CmdBufMaker { device }.create();
    CMemPool::Handle cmdmem = this->dataPool->allocate(STATIC_CMD_SIZE);
    cmdbuf.addMemory(cmdmem.getMemBlock(), cmdmem.getOffset(), cmdmem.getSize());

    // The commands recorded again at each theme change have a buffer of their
    // own, so that it can be cleared without losing the framebuffers' lists
    this->renderCmdbuf            = dk::CmdBufMaker { device }.create();
    CMemPool::Handle renderCmdmem = this->dataPool->allocate(STATIC_CMD_SIZE);
    renderCmdbuf.addMemory(renderCmdmem.getMemBlock(), renderCmdmem.getOffset(), renderCmdmem.getSize());

    // Create framebuffer resources
    this->createFramebufferResources();

    // Create renderer and nvg context
    this->renderer.emplace(this->framebufferWidth, this->framebufferHeight, this->device, this->queue, *this->imagesPool, *this->codePool, *this->dataPool);
    // No NVG_STENCIL_STROKES: a stroke is then drawn in one call (and merged
    // with the next one of the same paint) instead of three stencil passes.
    // What it gives up is only a stroke crossing itself, drawn twice where it
    // is translucent; the UI's strokes are outlines and focus rings.
    this->nvgContext = nvgCreateDk(&*this->renderer, NVG_ANTIALIAS);

    Application::setWindowSize(this->framebufferWidth, this->framebufferHeight);

    setSwapInterval(VideoContext::swapInterval);
}

void SwitchVideoContext::createFramebufferResources()
{
    // Create layout for the depth buffer
    dk::ImageLayout depthBufferLayout;
    dk::ImageLayoutMaker { this->device }
        .setFlags(DkImageFlags_UsageRender | DkImageFlags_Usage2DEngine)
        .setFormat(DkImageFormat_S8)
        .setDimensions(this->framebufferWidth, this->framebufferHeight)
        .initialize(depthBufferLayout);

    // Create the depth buffer
    this->depthBufferHandle = this->imagesPool->allocate(depthBufferLayout.getSize(), depthBufferLayout.getAlignment());
    this->depthBuffer.initialize(depthBufferLayout, depthBufferHandle.getMemBlock(), depthBufferHandle.getOffset());

    // Create layout for the framebuffers
    dk::ImageLayout framebufferLayout;
    dk::ImageLayoutMaker { device }
        .setFlags(DkImageFlags_UsageRender | DkImageFlags_UsagePresent | DkImageFlags_Usage2DEngine)
        .setFormat(DkImageFormat_RGBA8_Unorm)
        .setDimensions(this->framebufferWidth, this->framebufferHeight)
        .initialize(framebufferLayout);

    // Create the framebuffers
    std::array<DkImage const*, FRAMEBUFFERS_COUNT> fbArray;
    uint64_t fbSize  = framebufferLayout.getSize();
    uint32_t fbAlign = framebufferLayout.getAlignment();

    for (unsigned i = 0; i < FRAMEBUFFERS_COUNT; i++)
    {
        // Allocate a framebuffer
        framebuffersHandles[i] = this->imagesPool->allocate(fbSize, fbAlign);
        this->framebuffers[i].initialize(framebufferLayout, framebuffersHandles[i].getMemBlock(), framebuffersHandles[i].getOffset());

        // Generate a command list that binds it
        dk::ImageView colorTarget { this->framebuffers[i] }, depthTarget { depthBuffer };
        this->cmdbuf.bindRenderTargets(&colorTarget, &depthTarget);
        framebuffersCmdLists[i] = this->cmdbuf.finishList();

        // Fill in the array for use later by the swapchain creation code
        fbArray[i] = &this->framebuffers[i];
    }

    // Create the swapchain using the framebuffers
    this->swapchain = dk::SwapchainMaker { this->device, nwindowGetDefault(), fbArray }.create();

    // Generate the main rendering cmdlist
    this->recordStaticCommands();
}

void SwitchVideoContext::recordStaticCommands()
{
    // This method should always be called AFTER initializing the theme variant
    // since the static clear command uses the theme background color

    // Recorded again: the memory of the list before is taken back, once the GPU
    // is done with it. Without this each theme change used a bit more of it,
    // and deko3d stopped the app (2359-0003, out of memory) when it ran out.
    if (this->renderCmdlist)
    {
        this->queue.waitIdle();
        this->renderCmdbuf.clear();
    }

    // Initialize state structs with deko3d defaults
    dk::RasterizerState rasterizerState;
    dk::ColorState colorState;
    dk::ColorWriteState colorWriteState;
    dk::BlendState blendState;

    // Configure the viewport and scissor
    this->renderCmdbuf.setViewports(0, { { 0.0f, 0.0f, this->framebufferWidth, this->framebufferHeight, 0.0f, 1.0f } });
    this->renderCmdbuf.setScissors(0, { { 0, 0, static_cast<uint32_t>(this->framebufferWidth), static_cast<uint32_t>(this->framebufferHeight) } });

    // Clear the color and depth buffers
    Theme theme              = Application::getTheme();
    NVGcolor backgroundColor = theme["aurore/background"];
    this->renderCmdbuf.clearColor(0, DkColorMask_RGBA, backgroundColor.r, backgroundColor.g, backgroundColor.b, 1.0f);

    this->renderCmdbuf.clearDepthStencil(true, 1.0f, 0xFF, 0);

    // Bind required state
    this->renderCmdbuf.bindRasterizerState(rasterizerState);
    this->renderCmdbuf.bindColorState(colorState);
    this->renderCmdbuf.bindColorWriteState(colorWriteState);

    this->renderCmdlist = this->renderCmdbuf.finishList();
}

void SwitchVideoContext::updateWindowSize()
{
    // First try to get actual resolution with GetDefaultDisplayResolution
    int32_t width, height;
    Result rc = appletGetDefaultDisplayResolution(&width, &height);
    if (R_SUCCEEDED(rc))
    {
        this->framebufferWidth  = (float)width;
        this->framebufferHeight = (float)height;
    }
    // If it failed, use hardcoded resolutions as fallback
    else
    {
        Logger::warning("switch: failed to detect display resolution ({:#x}), falling back to hardcoded resolution", rc);

        switch (appletGetOperationMode())
        {
            case AppletOperationMode_Handheld:
                this->framebufferWidth  = HANDHELD_WIDTH;
                this->framebufferHeight = HANDHELD_HEIGHT;
                break;
            case AppletOperationMode_Console:
                this->framebufferWidth  = DOCKED_WIDTH;
                this->framebufferHeight = DOCKED_HEIGHT;
                break;
            default:
                return;
        }
    }

    Application::onWindowResized(roundf(this->framebufferWidth), roundf(this->framebufferHeight));

    if (this->renderer.has_value())
        this->renderer->UpdateViewBounds(this->framebufferWidth, this->framebufferHeight);
}

void SwitchVideoContext::clear(NVGcolor color)
{
    // Unimplemented here (clear is made using a static command ran every frame)
}

void SwitchVideoContext::resetState()
{
    // Unimplemented
}

void SwitchVideoContext::resetFramebuffer()
{
    aurore::Logger::error("resetFramebuffer");
    this->destroyFramebufferResources();
    this->updateWindowSize();
    this->createFramebufferResources();
}

void SwitchVideoContext::beginFrame()
{
    // Poll the display resolution change event
    bool resize = this->displayResolutionChangeEventReady && R_SUCCEEDED(eventWait(&this->defaultDisplayResolutionChangeEvent, 0));

    // The event can be missed (a third-party dock does not raise it, or it
    // came while the app was suspended): twice a second the size is read as
    // well, and the framebuffer made again when it is not the one in use.
    // Source: Switch fork work, "poll actual Switch display dimensions".
    if (!resize && ++this->displaySizeCheckFrames >= 30)
    {
        this->displaySizeCheckFrames = 0;
        int32_t width = 0, height = 0;
        if (R_SUCCEEDED(appletGetDefaultDisplayResolution(&width, &height)) && width > 0 && height > 0
            && (width != (int32_t)roundf(this->framebufferWidth) || height != (int32_t)roundf(this->framebufferHeight)))
        {
            Logger::info("switch: display size is {}x{}, was {}x{}", width, height, roundf(this->framebufferWidth), roundf(this->framebufferHeight));
            resize = true;
        }
    }

    if (resize)
        this->resetFramebuffer();

    this->imageSlot = this->queue.acquireImage(this->swapchain);

    // Run the command list that attaches said framebuffer to the queue
    this->queue.submitCommands(this->framebuffersCmdLists[this->imageSlot]);

    // Run the main rendering command list
    queue.submitCommands(this->renderCmdlist);
}

void SwitchVideoContext::endFrame()
{
    // Now that we are done rendering, present it to the screen
    queue.presentImage(this->swapchain, this->imageSlot);
}

void SwitchVideoContext::setSwapInterval(int interval)
{
    VideoContext::swapInterval = interval;
    swapchain.setSwapInterval(interval);
}

void SwitchVideoContext::destroyFramebufferResources()
{
    // Return early if we have nothing to destroy
    if (!this->swapchain)
        return;

    // Make sure the queue is idle before destroying anything
    this->queue.waitIdle();

    // Clear the static cmdbuf, destroying the static cmdlists in the process
    this->cmdbuf.clear();

    // Destroy the swapchain
    this->swapchain.destroy();

    // Destroy the framebuffers
    for (unsigned i = 0; i < FRAMEBUFFERS_COUNT; i++)
        framebuffersHandles[i].destroy();

    // Destroy the depth buffer
    depthBufferHandle.destroy();
}

void SwitchVideoContext::appletCallback(AppletHookType hookType)
{
    // Only reset framebuffer if the display resolution change event isn't ready
    if (hookType == AppletHookType_OnOperationMode && !this->displayResolutionChangeEventReady)
        resetFramebuffer();
}

NVGcontext* SwitchVideoContext::getNVGContext()
{
    return this->nvgContext;
}

SwitchVideoContext::~SwitchVideoContext()
{
    // Destroy the framebuffer resources. This should be done first.
    this->destroyFramebufferResources();

    // Cleanup vg. This needs to be done first as it relies on the renderer.
    nvgDeleteDk(this->nvgContext);

    // Destroy the renderer
    this->renderer.reset();
}

double SwitchVideoContext::getScaleFactor()
{
    return 1.0;
}

dk::Device SwitchVideoContext::getDeko3dDevice() { return device; }

dk::Queue SwitchVideoContext::getQueue() { return queue; }

dk::Image* SwitchVideoContext::getFramebuffer()
{
    return &framebuffers[imageSlot];
}

dk::Image* SwitchVideoContext::getDepthBuffer()
{
    return &depthBuffer;
}

int SwitchVideoContext::allocateImageIndex() { return renderer->AllocateImageIndex(); }

bool SwitchVideoContext::freeImageIndex(int index) { return renderer->FreeImageIndex(index); }

bool SwitchVideoContext::updateImageDescriptor(dk::CmdBuf cmdbuf, int index, dk::ImageDescriptor const& descriptor)
{
    return renderer->UpdateImageDescriptor(cmdbuf, index, descriptor);
}

void SwitchVideoContext::invalidateImageDescriptors(dk::CmdBuf cmdbuf)
{
    renderer->InvalidateImageDescriptors(cmdbuf);
}

void SwitchVideoContext::queueWaitFence(DkFence* fence)
{
    dkQueueWaitFence(this->queue, fence);
}

void SwitchVideoContext::queueSignalFence(DkFence* fence, bool flash)
{
    dkQueueSignalFence(this->queue, fence, flash);
}

void SwitchVideoContext::queueFlush()
{
    dkQueueFlush(this->queue);
}

} // namespace aurore
