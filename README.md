# Xiaomi 14 camera

Place this tree at `device/xiaomi/houji-camera` in the Android checkout.
Run the extraction from that directory with the unpacked stock firmware:

```sh
./extract-files.py ~/Downloads/houji-ota_full-OS3.0.307.0.WNCCNXM-user-16.0-8f4e9f2429/
```

This generates `vendor/xiaomi/houji-camera`. The houji product picks up the
camera when both trees are present. The APK fixups were tested with MiuiCamera
6.4.000430.0 from OS3.0.307.0.WNCCNXM. When updating firmware, verify that
the APK patches still apply. The extraction uses the stock camera APK, the
houji feature profile, four app-side libraries, and the provider executable,
listed in `proprietary-files.txt`.
The existing device camera HAL remains in place.

The optional camera product also installs `product/etc/media_codecs_c2.xml`.
It restores the Qualcomm Dolby Vision encoder entry from the houji firmware
without replacing the existing vendor codec configuration or libraries.

The app uses Android runtime permissions on AOSP. It only attempts the
HyperOS LUT-storage probe if the MiSys service exists. The MIVI background
service delivers the final image to the camera app; the app's own SELinux
domain grants it access to the camera services. The standalone HyperOS
MiSys service and its vendor storage access are not part of this port.
The app remains a privileged app with Android's standard
`privapp_data_file` label, which is needed for Xiaomi's downloadable
camera modules.

The HAL advertises binned pixel arrays but also delivers a 3248×2448 telephoto
RAW16 crop and an 8192×6144 main-camera RAW16 frame. For these two exact
geometries and byte counts, the app supplies matching geometry on a private
copy of the metadata passed to DngCreator. The frame, capture result and
the HAL's advertised metadata stay intact.
See also the device-specific RAW analysis in the
[houji MiuiCamera port](https://github.com/spundone/houji-miuicamera-port/blob/main/docs/how-it-works.md).

Ultra RAW uses a second pass through Xiaomi's offline system cameras. The
device adapter in `hal/` copies their vendor-advertised RAW16 output sizes
into the standard static stream table. Extraction adds the adapter dependency
to a separate copy of the stock provider executable. The optional init service
uses that copy, leaving the stock file, HAL and capture pipeline in place.
No AOSP camera framework patch or additional SELinux access is needed.
Check the CamX metadata conversion ABI when updating firmware.
