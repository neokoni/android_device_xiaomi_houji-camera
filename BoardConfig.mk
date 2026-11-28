# SPDX-License-Identifier: Apache-2.0

BOARD_VENDOR_SEPOLICY_DIRS += device/xiaomi/houji-camera/sepolicy/vendor

$(call soong_config_set,libcameraservice,ext_lib,libcameraservice_houji_camera_ext)
$(call soong_config_set_bool,libcameraservice,private_raw16_streams,true)
