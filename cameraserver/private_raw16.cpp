// SPDX-License-Identifier: Apache-2.0

#define LOG_TAG "HoujiCamera"

#include <algorithm>
#include <camera/CameraMetadata.h>
#include <camera/VendorTagDescriptor.h>
#include <log/log.h>
#include <system/graphics.h>

using android::CameraMetadata;
using android::sp;
using android::VendorTagDescriptor;
using android::VendorTagDescriptorCache;

bool supportsPrivateRaw16StreamExt(const CameraMetadata& info, int32_t width, int32_t height) {
    const auto capabilities = info.find(ANDROID_REQUEST_AVAILABLE_CAPABILITIES);
    if (capabilities.count == 0 ||
        std::find(capabilities.data.u8, capabilities.data.u8 + capabilities.count,
                  ANDROID_REQUEST_AVAILABLE_CAPABILITIES_SYSTEM_CAMERA) ==
                capabilities.data.u8 + capabilities.count) {
        return false;
    }

    const auto cache = VendorTagDescriptorCache::getGlobalVendorTagCache();
    sp<VendorTagDescriptor> tags;
    if (cache == nullptr || cache->getVendorTagDescriptor(info.getVendorId(), &tags) != android::OK) {
        return false;
    }
    constexpr int32_t kXiaomiOfflineCameraRole = 108;
    uint32_t roleTag = 0;
    uint32_t streamTag = 0;
    if (CameraMetadata::getTagFromName("com.xiaomi.cameraid.role.cameraId", tags.get(), &roleTag) !=
                android::OK ||
        CameraMetadata::getTagFromName("xiaomi.scaler.availableStreamConfigurations", tags.get(),
                                       &streamTag) != android::OK) {
        return false;
    }
    const auto role = info.find(roleTag);
    if (role.type != TYPE_INT32 || role.count != 1 || role.data.i32[0] != kXiaomiOfflineCameraRole) {
        return false;
    }

    // This system camera publishes offline RAW16 sizes in Xiaomi's own table.
    // Keep the exact size and require an advertised output before sending it to the HAL.
    const auto streams = info.find(streamTag);
    if (streams.type != TYPE_INT32 || streams.count % 4 != 0) return false;
    for (size_t i = 0; i < streams.count; i += 4) {
        const auto* stream = streams.data.i32 + i;
        if (stream[0] == HAL_PIXEL_FORMAT_RAW16 && stream[1] == width && stream[2] == height &&
            stream[3] == ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS_OUTPUT) {
            ALOGI("Using advertised offline RAW16 stream %dx%d", width, height);
            return true;
        }
    }
    return false;
}
