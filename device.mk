# SPDX-License-Identifier: Apache-2.0

HOUJI_CAMERA_PATH := device/xiaomi/houji-camera

$(call inherit-product, vendor/xiaomi/houji-camera/houji-camera-vendor.mk)

PRODUCT_PACKAGES += \
    houji-camera-provider-init \
    libhouji_camera_adapter \
    vendor.qti.camera.provider-service_64_houji_camera

PRODUCT_COPY_FILES += \
    $(HOUJI_CAMERA_PATH)/configs/miuicamera-sysconfig.xml:$(TARGET_COPY_OUT_SYSTEM)/etc/sysconfig/miuicamera-sysconfig.xml \
    $(HOUJI_CAMERA_PATH)/configs/privapp-permissions-miuicamera.xml:$(TARGET_COPY_OUT_SYSTEM)/etc/permissions/privapp-permissions-miuicamera.xml \
    $(HOUJI_CAMERA_PATH)/configs/public.libraries-xiaomi.txt:$(TARGET_COPY_OUT_SYSTEM)/etc/public.libraries-xiaomi.txt \
    $(HOUJI_CAMERA_PATH)/configs/media_codecs_c2.xml:$(TARGET_COPY_OUT_PRODUCT)/etc/media_codecs_c2.xml

PRODUCT_PRODUCT_PROPERTIES += \
    ro.miui.notch=1 \
    ro.miui.ui.version.code=816 \
    ro.miui.ui.version.name=V816 \
    ro.product.mod_device=houji

PRODUCT_VENDOR_PROPERTIES += \
    ro.hardware.camera=xiaomi \
    vendor.camera.support.mivi=true \
    persist.vendor.camera.privapp.list=com.android.camera
