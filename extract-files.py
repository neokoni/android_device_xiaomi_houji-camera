#!/usr/bin/env -S PYTHONPATH=../../../tools/extract-utils python3
# SPDX-License-Identifier: Apache-2.0

import hashlib
import os

from extract_utils.fixups_blob import blob_fixup
from extract_utils.main import ExtractUtils, ExtractUtilsModule


def system_campostproc(lib: str, partition: str, *args, **kwargs):
    return f'{lib}_system' if partition == 'system' else None


def check_stock_hash(file, file_path, expected):
    with open(file_path, 'rb') as apk:
        digest = hashlib.file_digest(apk, 'sha256').hexdigest()
    if digest != expected:
        raise ValueError(f'{file.dst}: patches require houji OS3.0.307.0.WNCCNXM, got {digest}')


def check_stock_camera(_ctx, file, file_path, *args, **kwargs):
    check_stock_hash(file, file_path, '482ec59e74f8f8c6fd27170870612f9087c712dd4b8df4064922d3d1c4c28117')


def check_stock_provider(_ctx, file, file_path, *args, **kwargs):
    check_stock_hash(file, file_path, 'eb8f101e42e28f3421fc78babe092553363a77105e839428bd50520c7d3f1124')


module = ExtractUtilsModule(
    'houji-camera',
    'xiaomi',
    namespace_imports=[
        'vendor/xiaomi/houji',
        'vendor/xiaomi/sm8650-common',
    ],
    blob_fixups={
        'system/priv-app/MiuiCamera/MiuiCamera.apk': blob_fixup()
        .call(check_stock_camera)
        .apktool_patch('patches'),
        # HIDL transport is part of libhidlbase on AOSP.
        'system/lib64/libmicampostproc_client.so': blob_fixup()
        .remove_needed('libhidltransport.so'),
        'odm/bin/hw/houji-camera/vendor.qti.camera.provider-service_64': blob_fixup()
        .call(check_stock_provider)
        .add_needed('libhouji_camera_adapter.so'),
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
