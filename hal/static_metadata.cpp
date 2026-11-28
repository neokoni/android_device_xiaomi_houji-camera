// SPDX-License-Identifier: Apache-2.0

#define LOG_TAG "HoujiCameraHal"

#include <algorithm>
#include <array>
#include <cstring>
#include <dlfcn.h>
#include <hardware/camera_common.h>
#include <log/log.h>
#include <memory>
#include <system/camera_metadata.h>
#include <vector>

namespace aidl::android::hardware::camera::device {
class CameraMetadata;
}

namespace android::hardware::camera::device::implementation {

using AidlMetadata = aidl::android::hardware::camera::device::CameraMetadata;
__attribute__((visibility("default")))
void convertToAidl(const camera_metadata_t* metadata, AidlMetadata* output);

namespace {

constexpr int32_t kOfflineCameraRole = 108;
constexpr uint32_t kStreamTag = ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS;
constexpr int32_t kOutput = ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS_OUTPUT;
constexpr size_t kStreamFields = 4;
using Stream = std::array<int32_t, kStreamFields>;
using Metadata = std::unique_ptr<camera_metadata_t, decltype(&free_camera_metadata)>;
using Convert = decltype(&convertToAidl);

constexpr char kConvertSymbol[] =
    "_ZN7android8hardware6camera6device14implementation13convertToAidlEPK15"
    "camera_metadataPN4aidl7android8hardware6camera6device14CameraMetadataE";

Convert stockConvert() {
    static const Convert convert = [] {
        // CamX is already in the provider's link map. Do not load a second copy.
        void* handle = dlopen("camx.device-impl.so", RTLD_NOW | RTLD_NOLOAD);
        void* symbol = handle ? dlsym(handle, kConvertSymbol) : nullptr;
        if (handle) dlclose(handle);
        if (!symbol || symbol == reinterpret_cast<void*>(&convertToAidl)) {
            symbol = dlsym(RTLD_NEXT, kConvertSymbol);
        }
        return reinterpret_cast<Convert>(symbol);
    }();
    return convert;
}

bool readVendorTags(const camera_metadata_t* source, uint32_t* role, uint32_t* streams) {
    const size_t count = get_camera_metadata_entry_count(source);
    for (size_t i = 0; i < count; ++i) {
        camera_metadata_ro_entry_t entry{};
        if (get_camera_metadata_ro_entry(source, i, &entry) || entry.tag < static_cast<uint32_t>(VENDOR_SECTION_START) ||
            entry.type != TYPE_INT32) continue;
        const char* section = get_local_camera_metadata_section_name(entry.tag, source);
        const char* name = get_local_camera_metadata_tag_name(entry.tag, source);
        if (!section || !name) continue;
        if (!strcmp(section, "com.xiaomi.cameraid.role") && !strcmp(name, "cameraId")) {
            *role = entry.tag;
        } else if (!strcmp(section, "xiaomi.scaler") &&
                   !strcmp(name, "availableStreamConfigurations")) {
            *streams = entry.tag;
        }
    }
    return *role != 0 && *streams != 0;
}

Metadata normalize(const camera_metadata_t* source) {
    Metadata result(nullptr, free_camera_metadata);
    if (!source || validate_camera_metadata_structure(source, nullptr) != 0) return result;

    camera_metadata_ro_entry_t capabilities{};
    if (find_camera_metadata_ro_entry(source, ANDROID_REQUEST_AVAILABLE_CAPABILITIES, &capabilities) ||
        capabilities.type != TYPE_BYTE || capabilities.count == 0 ||
        std::find(capabilities.data.u8, capabilities.data.u8 + capabilities.count,
                  ANDROID_REQUEST_AVAILABLE_CAPABILITIES_SYSTEM_CAMERA) ==
            capabilities.data.u8 + capabilities.count) {
        return result;
    }

    uint32_t roleTag = 0;
    uint32_t vendorStreamTag = 0;
    if (!readVendorTags(source, &roleTag, &vendorStreamTag)) return result;

    camera_metadata_ro_entry_t role{}, vendor{}, scaler{};
    if (find_camera_metadata_ro_entry(source, roleTag, &role) || role.type != TYPE_INT32 ||
        role.count != 1 || role.data.i32[0] != kOfflineCameraRole ||
        find_camera_metadata_ro_entry(source, vendorStreamTag, &vendor) ||
        vendor.type != TYPE_INT32 || vendor.count % kStreamFields ||
        find_camera_metadata_ro_entry(source, kStreamTag, &scaler) ||
        scaler.type != TYPE_INT32 || scaler.count % kStreamFields) {
        return result;
    }

    std::vector<Stream> added;
    for (size_t i = 0; i < vendor.count; i += kStreamFields) {
        const auto* tuple = vendor.data.i32 + i;
        if (tuple[0] != HAL_PIXEL_FORMAT_RAW16 || tuple[1] <= 0 ||
            tuple[2] <= 0 || tuple[3] != kOutput) continue;
        const Stream stream{tuple[0], tuple[1], tuple[2], tuple[3]};
        bool listed = false;
        for (size_t j = 0; j < scaler.count; j += kStreamFields) {
            if (std::equal(stream.begin(), stream.end(), scaler.data.i32 + j)) {
                listed = true;
                break;
            }
        }
        if (!listed && std::find(added.begin(), added.end(), stream) == added.end()) {
            added.push_back(stream);
        }
    }
    if (added.empty()) return result;

    std::vector<int32_t> copy;
    if (scaler.count) copy.assign(scaler.data.i32, scaler.data.i32 + scaler.count);
    for (const auto& stream : added) copy.insert(copy.end(), stream.begin(), stream.end());

    const size_t entries = get_camera_metadata_entry_count(source);
    const size_t bytes = get_camera_metadata_data_count(source)
        + calculate_camera_metadata_entry_data_size(TYPE_INT32, copy.size());
    result.reset(allocate_camera_metadata(entries, bytes));
    if (!result || append_camera_metadata(result.get(), source) ||
        update_camera_metadata_entry(result.get(), scaler.index, copy.data(), copy.size(), nullptr) ||
        sort_camera_metadata(result.get())) {
        result.reset();
        return result;
    }
    for (const auto& stream : added) ALOGI("Offline camera: advertise RAW16 %dx%d", stream[1], stream[2]);
    return result;
}


}  // namespace

void convertToAidl(const camera_metadata_t* metadata, AidlMetadata* output) {
    const auto convert = stockConvert();
    if (!convert || convert == &convertToAidl) {
        ALOGE("Cannot locate original CamX metadata converter");
        return;
    }
    auto normalized = normalize(metadata);
    convert(normalized ? normalized.get() : metadata, output);
}

}  // namespace android::hardware::camera::device::implementation
