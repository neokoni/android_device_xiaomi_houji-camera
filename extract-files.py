#!/usr/bin/env -S PYTHONPATH=../../../tools/extract-utils python3
# SPDX-License-Identifier: Apache-2.0

import os

from extract_utils.fixups_blob import blob_fixup
from extract_utils.main import ExtractUtils, ExtractUtilsModule


def system_campostproc(lib: str, partition: str, *args, **kwargs):
    return f'{lib}_system' if partition == 'system' else None


module = ExtractUtilsModule(
    'houji-camera',
    'xiaomi',
    namespace_imports=[
        'device/xiaomi/houji',
        'vendor/xiaomi/houji',
        'vendor/xiaomi/sm8650-common',
    ],
    blob_fixups={
        'system/priv-app/MiuiCamera/MiuiCamera.apk': blob_fixup()
        .apktool_patch('patches'),
        # HIDL transport is part of libhidlbase on AOSP.
        'system/lib64/libmicampostproc_client.so': blob_fixup()
        .remove_needed('libhidltransport.so'),
        'odm/bin/hw/houji-camera/vendor.qti.camera.provider-service_64': blob_fixup()
        .add_needed('libhouji_camera_adapter.so')
        .add_needed('libhouji_camera_shim.so'),
    },
    lib_fixups={
        'vendor.xiaomi.hardware.campostproc@1.0': system_campostproc,
    },
    check_elf=True,
)


if __name__ == '__main__':
    # Cap Apktool parallelism when assembling the seven DEX files.
    os.environ.setdefault('JAVA_TOOL_OPTIONS', '-Xmx4g -XX:ActiveProcessorCount=2')
    ExtractUtils.device(module).run()
