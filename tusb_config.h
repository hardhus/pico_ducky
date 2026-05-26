#ifndef _TUSB_CONFIG_H_
#define _TUSB_CONFIG_H_

#ifdef __cplusplus
extern "C" {
#endif

// --- Cihaz Ayarları ---
#define CFG_TUSB_RHPORT0_MODE       (OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)

// --- Sınıf Ayarları ---
#define CFG_TUD_CDC                 0
#define CFG_TUD_MSC                 1 // Disk Açık
#define CFG_TUD_HID                 1 // Klavye Açık
#define CFG_TUD_MIDI                0
#define CFG_TUD_VENDOR              0

// --- Buffer Ayarları ---
#define CFG_TUD_MSC_EP_BUFSIZE      512
#define CFG_TUD_HID_EP_BUFSIZE      16

#ifdef __cplusplus
}
#endif

#endif /* _TUSB_CONFIG_H_ */