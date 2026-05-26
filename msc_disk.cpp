#include "hardware/flash.h"
#include "hardware/sync.h" // Interrupt kapatmak için
#include "pico/stdlib.h"
#include "tusb.h"
#include <string.h> // memcpy için

// main.cpp'deki değişken
extern bool maintenance_mode;

// --- FLASH AYARLARI ---
#define FLASH_SIZE (4 * 1024 * 1024)
#define DISK_SIZE (1536 * 1024) // 1.5 MB
#define DISK_BLOCK_SIZE 512
#define DISK_BLOCK_COUNT (DISK_SIZE / DISK_BLOCK_SIZE)
#define DISK_FLASH_OFFSET (FLASH_SIZE - DISK_SIZE)
#define FILESYSTEM_BASE (XIP_BASE + DISK_FLASH_OFFSET)

// // Flash Sektör Boyutu (Pico için 4KB)
// #define FLASH_SECTOR_SIZE 4096

// --- TinyUSB MSC Callbacks ---

void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor_id[8], uint8_t product_id[16], uint8_t product_rev[4]) {
	(void)lun;
	const char vid[] = "Pico";
	const char pid[] = "Ducky v2";
	const char rev[] = "2.0";
	memcpy(vendor_id, vid, strlen(vid));
	memcpy(product_id, pid, strlen(pid));
	memcpy(product_rev, rev, strlen(rev));
}

bool tud_msc_test_unit_ready_cb(uint8_t lun) {
	(void)lun;
	// Sadece Bakım Modunda disk görünür
	return maintenance_mode;
}

void tud_msc_capacity_cb(uint8_t lun, uint32_t *block_count, uint16_t *block_size) {
	(void)lun;
	*block_count = DISK_BLOCK_COUNT;
	*block_size = DISK_BLOCK_SIZE;
}

// OKUMA İŞLEMİ (Doğrudan Flash'tan)
int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset, void *buffer, uint32_t bufsize) {
	(void)lun;
	uint8_t const *addr = (uint8_t const *)(FILESYSTEM_BASE + (lba * DISK_BLOCK_SIZE) + offset);
	memcpy(buffer, addr, bufsize);
	return bufsize;
}

// YAZMA İŞLEMİ (4KB Güvenli Yazma)
int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize) {
	(void)lun;

	// Yazılacak hedefin Flash üzerindeki mutlak adresi
	uint32_t target_offset = DISK_FLASH_OFFSET + (lba * DISK_BLOCK_SIZE) + offset;

	// Hangi 4KB'lık sektördeyiz? (Sektör başlangıcını bul)
	uint32_t sector_start_offset = target_offset & ~(FLASH_SECTOR_SIZE - 1);

	// Sektör içindeki pozisyonumuz
	uint32_t offset_in_sector = target_offset - sector_start_offset;

	// 4KB Geçici Buffer (RAM'de)
	// Flash'tan silmeden önce verileri buraya yedeklemeliyiz
	uint8_t temp_buffer[FLASH_SECTOR_SIZE];

	// 1. Mevcut Sektörü RAM'e kopyala (Yedekle)
	memcpy(temp_buffer, (void const *)(XIP_BASE + sector_start_offset), FLASH_SECTOR_SIZE);

	// 2. RAM'deki kopyayı güncelle (Yeni veriyi üzerine yaz)
	memcpy(temp_buffer + offset_in_sector, buffer, bufsize);

	// 3. Flash'a Yazma İşlemi (Kritik Bölge)
	uint32_t ints = save_and_disable_interrupts();

	// a. Sektörü Sil (Erase 4KB)
	flash_range_erase(sector_start_offset, FLASH_SECTOR_SIZE);

	// b. Güncellenmiş veriyi geri yaz (Program 4KB)
	flash_range_program(sector_start_offset, temp_buffer, FLASH_SECTOR_SIZE);

	restore_interrupts(ints);

	return bufsize;
}

int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const scsi_cmd[16], void *buffer, uint16_t bufsize) {
	return 0;
}

bool tud_msc_is_writable_cb(uint8_t lun) {
	return true;
}