// SPDX-License-Identifier: Apache-2.0

#define LOG_TAG "HoujiCameraHal"

#include <algorithm>
#include <array>
#include <cstring>
#include <hardware/camera_common.h>
#include <log/log.h>
#include <memory>
#include <system/camera_metadata.h>
#include <vector>

namespace {

constexpr int32_t kSatCameraRole = 60;
constexpr int32_t kOfflineCameraRole = 108;
constexpr uint32_t kStreamTag = ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS;
constexpr int32_t kOutput = ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS_OUTPUT;
constexpr size_t kStreamFields = 4;
using Stream = std::array<int32_t, kStreamFields>;
using Metadata = std::unique_ptr<camera_metadata_t, decltype(&free_camera_metadata)>;

camera_metadata_ro_entry_t vendorEntry(const camera_metadata_t* source, const char* section,
                                       const char* name) {
    const size_t count = get_camera_metadata_entry_count(source);
    for (size_t i = 0; i < count; ++i) {
        camera_metadata_ro_entry_t entry{};
        if (get_camera_metadata_ro_entry(source, i, &entry) ||
            entry.tag < static_cast<uint32_t>(VENDOR_SECTION_START)) continue;
        const char* sectionName = get_local_camera_metadata_section_name(entry.tag, source);
        if (!sectionName || strcmp(section, sectionName)) continue;
        const char* tagName = get_local_camera_metadata_tag_name(entry.tag, source);
        if (tagName && !strcmp(name, tagName)) return entry;
    }
    return {};
}

Metadata normalize(const camera_metadata_t* source) {
    Metadata result(nullptr, free_camera_metadata);
    if (!source || validate_camera_metadata_structure(source, nullptr) != 0) return result;

    camera_metadata_ro_entry_t scaler{}, caps{};
    if (find_camera_metadata_ro_entry(source, kStreamTag, &scaler) ||
        scaler.type != TYPE_INT32 || scaler.count % kStreamFields ||
        find_camera_metadata_ro_entry(source, ANDROID_REQUEST_AVAILABLE_CAPABILITIES, &caps) ||
        caps.type != TYPE_BYTE || !caps.count) return result;
    const auto has = [&caps](uint8_t cap) {
        return std::find(caps.data.u8, caps.data.u8 + caps.count, cap) != caps.data.u8 + caps.count;
    };
    const auto role = vendorEntry(source, "com.xiaomi.cameraid.role", "cameraId");
    if (role.type != TYPE_INT32 || role.count != 1) return result;

    std::vector<Stream> candidates;
    if (role.data.i32[0] == kOfflineCameraRole &&
        has(ANDROID_REQUEST_AVAILABLE_CAPABILITIES_SYSTEM_CAMERA)) {
        const auto vendor = vendorEntry(source, "xiaomi.scaler", "availableStreamConfigurations");
        if (vendor.type != TYPE_INT32 || vendor.count % kStreamFields) return result;
        for (size_t i = 0; i < vendor.count; i += kStreamFields) {
            const auto* row = vendor.data.i32 + i;
            if (row[0] == HAL_PIXEL_FORMAT_RAW16 && row[1] > 0 && row[2] > 0 && row[3] == kOutput) {
                candidates.push_back({row[0], row[1], row[2], row[3]});
            }
        }
    } else if (role.data.i32[0] == kSatCameraRole &&
               has(ANDROID_REQUEST_AVAILABLE_CAPABILITIES_LOGICAL_MULTI_CAMERA)) {
        const auto enabled = vendorEntry(source, "com.xiaomi.camera.satmap", "isSupported");
        const auto sizes = vendorEntry(source, "com.xiaomi.camera.satmap", "supportSize");
        if (enabled.type != TYPE_BYTE || enabled.count != 1 || !enabled.data.u8[0] ||
            sizes.type != TYPE_INT32 || sizes.count % 2) return result;
        // Keep the zoom map SurfaceTexture at a size CamX recognizes.
        for (size_t i = 0; i < sizes.count; i += 2) {
            const auto* size = sizes.data.i32 + i;
            if (size[0] > 0 && size[1] > 0) {
                candidates.push_back(
                    {HAL_PIXEL_FORMAT_IMPLEMENTATION_DEFINED, size[0], size[1], kOutput});
            }
        }
    }

    std::vector<Stream> added;
    for (const auto& stream : candidates) {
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
    for (const auto& stream : added) {
        ALOGI("Camera role %d: advertise %#x %dx%d", role.data.i32[0], stream[0],
              stream[1], stream[2]);
    }
    return result;
}

}  // namespace

extern "C" __attribute__((visibility("default")))
camera_metadata_t* houjiAdaptOfflineRawMetadata(const camera_metadata_t* metadata) {
    return normalize(metadata).release();
}
