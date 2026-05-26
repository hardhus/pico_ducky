#include "tusb.h"

// --- Cihaz Tanımlayıcıları (Kimlik Kartı) ---
tusb_desc_device_t const desc_device = {
	.bLength = sizeof(tusb_desc_device_t),
	.bDescriptorType = TUSB_DESC_DEVICE,
	.bcdUSB = 0x0200,
	.bDeviceClass = 0x00,
	.bDeviceSubClass = 0x00,
	.bDeviceProtocol = 0x00,
	.bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
	.idVendor = 0xCAFE, // Rastgele bir Vendor ID
	.idProduct = 0x4000, // Rastgele bir Product ID
	.bcdDevice = 0x0100,
	.iManufacturer = 0x01,
	.iProduct = 0x02,
	.iSerialNumber = 0x03,
	.bNumConfigurations = 0x01
};

uint8_t const *tud_descriptor_device_cb(void) {
	return (uint8_t const *)&desc_device;
}

// --- HID Rapor Tanımlayıcısı (Klavye Düzeni) ---
uint8_t const desc_hid_report[] = { TUD_HID_REPORT_DESC_KEYBOARD() };
uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance) {
	return desc_hid_report;
}

// --- Konfigürasyon Tanımlayıcısı (EN KRİTİK KISIM) ---
// Artık toplam uzunluk: Config + MSC + HID
#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_MSC_DESC_LEN + TUD_HID_DESC_LEN)

// Endpoint Numaraları
#define EPNUM_MSC_OUT 0x01
#define EPNUM_MSC_IN 0x81
#define EPNUM_HID 0x82 // HID numarasını değiştirdik, çakışmasın

uint8_t const desc_configuration[] = {
	// Config Header
	TUD_CONFIG_DESCRIPTOR(1, 2, 0, CONFIG_TOTAL_LEN, 0x00, 100),

	// 1. Arayüz: Mass Storage (USB Bellek)
	TUD_MSC_DESCRIPTOR(0, 0, EPNUM_MSC_OUT, EPNUM_MSC_IN, 64),

	// 2. Arayüz: HID (Klavye)
	TUD_HID_DESCRIPTOR(1, 0, HID_ITF_PROTOCOL_KEYBOARD, sizeof(desc_hid_report), EPNUM_HID, CFG_TUD_HID_EP_BUFSIZE, 10)
};

uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
	return desc_configuration;
}

// --- String Tanımları ---
char const *string_desc_arr[] = {
	(const char[]){ 0x09, 0x04 }, // 0: English
	"AhmetCemil", // 1: Manufacturer
	"Pico Ducky v2", // 2: Product
	"123456", // 3: Serials
};

uint16_t _desc_str[32];
uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
	(void)langid;
	uint8_t chr_count;

	if (index == 0) {
		memcpy(&_desc_str[1], string_desc_arr[0], 2);
		chr_count = 1;
	} else {
		if (!(index < sizeof(string_desc_arr) / sizeof(string_desc_arr[0]))) {
			return NULL;
		}
		const char *str = string_desc_arr[index];
		chr_count = strlen(str);
		if (chr_count > 31) {
			chr_count = 31;
		}
		for (uint8_t i = 0; i < chr_count; i++) {
			_desc_str[1 + i] = str[i];
		}
	}

	_desc_str[0] = (TUSB_DESC_STRING << 8) | (2 * chr_count + 2);
	return _desc_str;
}