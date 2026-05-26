#include "hardware/flash.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include "tusb.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

// ============================================================
// GLOBAL AYARLAR
// ============================================================
bool maintenance_mode = false;
uint32_t last_trigger_time = 0;
int trigger_count = 0;

// Flash Arama Ayarları
#define FLASH_SIZE (4 * 1024 * 1024)
#define DISK_SIZE (1536 * 1024)
#define DISK_FLASH_OFFSET (FLASH_SIZE - DISK_SIZE)
#define SEARCH_START_ADDR (XIP_BASE + DISK_FLASH_OFFSET)

// İmzalar (Temiz Hali)
const char *SIGNATURE_START = "<<<YAKA_START>>>";
const char *SIGNATURE_END = "<<<YAKA_END>>>";

const int WRITE_SPEED = 5;

// --- ZAMANLAYICI ---
uint32_t board_millis(void) {
	return to_ms_since_boot(get_absolute_time());
}

// ============================================================
// ASCII/UTF-8 -> HID ÇEVİRİCİ (TR-Q NOKTA ATIŞI)
// ============================================================
struct HidCode {
	uint8_t code;
	uint8_t modifier;
};

HidCode charToHid(uint8_t c) {
	HidCode ret = { 0, 0 };

	// --- GARANTİ TUŞLAR (NUMPAD KULLANIMI) ---
	// Karışıklığı önlemek için matematiksel işaretleri Numpad'den basıyoruz
	if (c == '-') {
		ret.code = 86;
	} // Numpad -
	else if (c == '+') {
		ret.code = 87;
	} // Numpad +
	else if (c == '*') {
		ret.code = 85;
	} // Numpad *
	else if (c == '/') {
		ret.code = 84;
	} // Numpad /

	// --- ÖZEL İŞARETLER (TR-Q DÜZENİ) ---
	else if (c == ' ') {
		ret.code = 44;
	} else if (c == '\n') {
		ret.code = 40;
	} else if (c == 34) {
		ret.code = 53;
	} // " (Çift Tırnak) -> é tuşu
	else if (c == 39) {
		ret.code = 31;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // ' (Tek Tırnak) -> Shift+2

	// Rakamlar
	else if (c >= '1' && c <= '9') {
		ret.code = 30 + (c - '1');
	} else if (c == '0') {
		ret.code = 39;
	}

	// --- HARFLER ---
	else if (c == 'i') {
		ret.code = 52;
	} // i (US ' tuşu)
	else if (c == 'I') {
		ret.code = 12;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // I (Shift + ı)

	// UTF-8 ve ANSI TR Karakterler
	else if (c == 'c') {
		ret.code = 6;
	} else if (c == 0xE7 || c == 0xA7) {
		ret.code = 55;
	} // ç
	else if (c == 'C') {
		ret.code = 6;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} else if (c == 0xC7 || c == 0x87) {
		ret.code = 55;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // Ç

	else if (c == 's') {
		ret.code = 22;
	} else if (c == 0xFE || c == 0x9F) {
		ret.code = 51;
	} // ş
	else if (c == 'S') {
		ret.code = 22;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} else if (c == 0xDE || c == 0x5E) {
		ret.code = 51;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // Ş

	else if (c == 'g') {
		ret.code = 10;
	} else if (c == 0xF0 || c == 0x9E) {
		ret.code = 47;
	} // ğ
	else if (c == 'G') {
		ret.code = 10;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} else if (c == 0xD0 || c == 0x98) {
		ret.code = 47;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // Ğ

	else if (c == 'u') {
		ret.code = 24;
	} else if (c == 0xFC || c == 0xBC) {
		ret.code = 48;
	} // ü
	else if (c == 'U') {
		ret.code = 24;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} else if (c == 0xDC || c == 0x9C) {
		ret.code = 48;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // Ü

	else if (c == 'o') {
		ret.code = 18;
	} else if (c == 0xF6 || c == 0xB6) {
		ret.code = 54;
	} // ö
	else if (c == 'O') {
		ret.code = 18;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} else if (c == 0xD6 || c == 0x96) {
		ret.code = 54;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // Ö

	else if (c == 'l') {
		ret.code = 15;
	} else if (c == 'k') {
		ret.code = 14;
	}

	// ı (küçük I) -> TR klavyede 'i' tuşundadır
	else if (c == 0xFD || c == 0xB1) {
		ret.code = 12;
	} // ı
	else if (c == 0xDD || c == 0xB0) {
		ret.code = 52;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // İ

	// Standart a-z
	else if (c >= 'a' && c <= 'z') {
		ret.code = 4 + (c - 'a');
	} else if (c >= 'A' && c <= 'Z') {
		ret.code = 4 + (c - 'A');
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	}

	// NOKTALAMA (TR-Q)
	else if (c == '.') {
		ret.code = 56;
	} // . (US / tuşu)
	else if (c == ',') {
		ret.code = 49;
	} // , (Bazen karışabilir ama standart budur)
	else if (c == '(') {
		ret.code = 37;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // ( -> Shift + 8
	else if (c == ')') {
		ret.code = 38;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // ) -> Shift + 9
	// Köşeli Parantezler [ ] -> TR-Q'da AltGr + 8 ve AltGr + 9
	else if (c == '[') {
		ret.code = 37;
		ret.modifier = KEYBOARD_MODIFIER_RIGHTALT;
	} // [
	else if (c == ']') {
		ret.code = 38;
		ret.modifier = KEYBOARD_MODIFIER_RIGHTALT;
	} // ]

	// Süslü Parantezler { } -> TR-Q'da AltGr + 7 ve AltGr + 0 (Lazım olur diye ekledim)
	else if (c == '{') {
		ret.code = 36;
		ret.modifier = KEYBOARD_MODIFIER_RIGHTALT;
	} // {
	else if (c == '}') {
		ret.code = 39;
		ret.modifier = KEYBOARD_MODIFIER_RIGHTALT;
	} // }
	else if (c == '=') {
		ret.code = 39;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // = -> Shift + 0
	else if (c == '?') {
		ret.code = 45;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // ? -> Shift + -
	else if (c == '!') {
		ret.code = 30;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // ! -> Shift + 1
	else if (c == ':') {
		ret.code = 56;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // : -> Shift + .
	else if (c == ';') {
		ret.code = 49;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	} // ; -> Shift + ,

	else if (c == '$') {
		ret.code = 33;
		ret.modifier = KEYBOARD_MODIFIER_RIGHTALT;
	} // $ -> AltGr + 4

	else if (c == '|') {
		ret.code = 46;
		ret.modifier = KEYBOARD_MODIFIER_RIGHTALT;
	} // | -> AltGr + - (Tirenin olduğu tuş)

	else if (c == '\\') {
		ret.code = 45;
		ret.modifier = KEYBOARD_MODIFIER_RIGHTALT;
	} // \ -> AltGr + * (Yıldızın olduğu tuş)

	else if (c == '<') {
		ret.code = 100;
	} else if (c == '>') {
		ret.code = 100;
		ret.modifier = KEYBOARD_MODIFIER_LEFTSHIFT;
	}

	return ret;
}

// ============================================================
// DUCKY ENGINE
// ============================================================
enum CommandType { CMD_DELAY,
	CMD_KEY_PRESS,
	CMD_COMBO,
	CMD_STRING,
	CMD_END };

struct Command {
	CommandType type;
	uint32_t value;
	uint8_t modifier;
	std::string text;
};

class DuckyEngine {
private:
	std::vector<Command> payload;
	int currentStep = 0;
	size_t charIndex = 0;
	uint32_t lastActionTime = 0;
	bool isFinished = false;
	enum State { STATE_IDLE,
		STATE_PRESSING,
		STATE_RELEASING,
		STATE_WAITING };
	State engineState = STATE_IDLE;

public:
	DuckyEngine() { lastActionTime = board_millis(); }
	void addDelay(uint32_t ms) { payload.push_back({ CMD_DELAY, ms, 0, "" }); }
	void addKeyPress(uint8_t keycode) { payload.push_back({ CMD_KEY_PRESS, keycode, 0, "" }); }
	void addCombo(uint8_t modifier, uint8_t keycode) { payload.push_back({ CMD_COMBO, keycode, modifier, "" }); }
	void addString(std::string text) { payload.push_back({ CMD_STRING, 0, 0, text }); }

	void run() {
		if (!tud_hid_ready() || isFinished) {
			return;
		}
		uint32_t now = board_millis();

		if (engineState == STATE_IDLE) {
			if (currentStep >= payload.size()) {
				isFinished = true;
				return;
			}
			Command &cmd = payload[currentStep];

			switch (cmd.type) {
				case CMD_DELAY:
					engineState = STATE_WAITING;
					lastActionTime = now + cmd.value;
					break;
				case CMD_KEY_PRESS:
				case CMD_COMBO:
					sendReport(cmd.modifier, cmd.value);
					lastActionTime = now;
					engineState = STATE_PRESSING;
					break;
				case CMD_STRING:
					if (charIndex >= cmd.text.length()) {
						currentStep++;
						charIndex = 0;
					} else {
						// UTF-8 Header Byte Kontrolü
						unsigned char c = (unsigned char)cmd.text[charIndex];
						if (c >= 0xC0) {
							charIndex++;
							if (charIndex >= cmd.text.length()) {
								currentStep++;
								charIndex = 0;
								break;
							}
							c = (unsigned char)cmd.text[charIndex];
						}

						HidCode hc = charToHid(c);
						if (hc.code != 0) {
							sendReport(hc.modifier, hc.code);
							lastActionTime = now;
							engineState = STATE_PRESSING;
						} else {
							charIndex++; // Bilinmeyeni atla
						}
					}
					break;
				case CMD_END:
					isFinished = true;
					break;
			}
		} else if (engineState == STATE_PRESSING) {
			// Tuş basma süresi 40ms (Kararlılık için)
			if (now - lastActionTime > WRITE_SPEED) {
				sendReport(0, 0);
				engineState = STATE_RELEASING;
				lastActionTime = now;
			}
		} else if (engineState == STATE_RELEASING) {
			if (now - lastActionTime > WRITE_SPEED) {
				if (payload[currentStep].type == CMD_STRING) {
					charIndex++;
					engineState = STATE_IDLE;
				} else {
					currentStep++;
					engineState = STATE_IDLE;
				}
			}
		} else if (engineState == STATE_WAITING) {
			if (now >= lastActionTime) {
				currentStep++;
				engineState = STATE_IDLE;
			}
		}
	}

private:
	void sendReport(uint8_t modifier, uint8_t keycode) {
		if (keycode != 0) {
			uint8_t keys[6] = { keycode };
			tud_hid_keyboard_report(0, modifier, keys);
		} else {
			tud_hid_keyboard_report(0, 0, NULL);
		}
	}
};

// ============================================================
// FLASH OKUYUCU
// ============================================================
std::string load_script_from_flash() {
	const char *flash_memory = (const char *)SEARCH_START_ADDR;
	size_t search_limit = 512 * 1024; // İlk 512KB'ı tara

	// Başlangıç
	const char *start_pos = NULL;
	for (size_t i = 0; i < search_limit; i++) {
		if (strncmp(flash_memory + i, SIGNATURE_START, strlen(SIGNATURE_START)) == 0) {
			start_pos = flash_memory + i;
			break;
		}
	}
	if (start_pos == NULL) {
		return "";
	}

	// Bitiş
	const char *script_content_start = start_pos + strlen(SIGNATURE_START);
	const char *end_pos = NULL;
	for (size_t i = 0; i < search_limit; i++) {
		if (strncmp(script_content_start + i, SIGNATURE_END, strlen(SIGNATURE_END)) == 0) {
			end_pos = script_content_start + i;
			break;
		}
	}
	if (end_pos == NULL) {
		return "";
	}

	size_t script_len = end_pos - script_content_start;
	return std::string(script_content_start, script_len);
}

// ============================================================
// SCRIPT PARSER
// ============================================================
class ScriptParser {
private:
	DuckyEngine *engine;

public:
	ScriptParser(DuckyEngine *targetEngine) { this->engine = targetEngine; }
	void parseLine(std::string line) {
		if (line.empty()) {
			return;
		}
		std::stringstream ss(line);
		std::string command;
		ss >> command;
		if (command == "REM") {
			return;
		} else if (command == "DELAY") {
			int ms;
			if (ss >> ms) {
				engine->addDelay(ms);
			}
		} else if (command == "STRING") {
			std::string text;
			std::getline(ss, text);
			if (text.length() > 0 && text[0] == ' ') {
				text = text.substr(1);
			}
			if (!text.empty() && text.back() == '\r') {
				text.pop_back();
			}
			engine->addString(text);
		} else if (command == "ENTER") {
			engine->addKeyPress(HID_KEY_ENTER);
		} else if (command == "GUI" || command == "WINDOWS") {
			std::string comboKey;
			if (ss >> comboKey && comboKey.length() == 1) {
				if (comboKey[0] == 'r' || comboKey[0] == 'R') {
					engine->addCombo(KEYBOARD_MODIFIER_LEFTGUI, 21);
				} else {
					HidCode hc = charToHid(comboKey[0]);
					engine->addCombo(KEYBOARD_MODIFIER_LEFTGUI, hc.code);
				}
			} else {
				engine->addKeyPress(HID_KEY_GUI_LEFT);
			}
		}
	}
	void parseScript(std::string fullScript) {
		std::stringstream ss(fullScript);
		std::string line;
		while (std::getline(ss, line)) {
			if (!line.empty() && line.back() == '\r') {
				line.pop_back();
			}
			parseLine(line);
		}
	}
};

// ============================================================
// MAIN
// ============================================================
int main() {
	stdio_init_all();
	tusb_init();
	if (cyw43_arch_init()) {
		return -1;
	}

	DuckyEngine ngine;
	ScriptParser parser(&ngine);

	std::string scriptContent = load_script_from_flash();

	if (scriptContent.length() > 0) {
		parser.parseScript(scriptContent);
	} else {
		// ngine.addDelay(2000);
		// ngine.addString("SCRIPT BULUNAMADI!\n");
		// ngine.addString("3x Scroll Lock ile disk acin.\n");
	}

	while (true) {
		tud_task();
		if (!maintenance_mode) {
			ngine.run();
		} else {
			// LED Yak/Söndür (Bakım Modu)
			static uint32_t led_timer = 0;
			static bool led_state = false;
			if (board_millis() - led_timer > 250) {
				led_timer = board_millis();
				led_state = !led_state;
				cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_state);
			}
		}
	}
	return 0;
}

// Callbacks (SCROLL LOCK)
extern "C" {
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t *buffer, uint16_t reqlen) {
	return 0;
}
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t const *buffer, uint16_t bufsize) {
	if (report_type == HID_REPORT_TYPE_OUTPUT) {
		bool scroll_on = buffer[0] & KEYBOARD_LED_NUMLOCK; // Scroll Lock
		uint32_t now = board_millis();
		if (now - last_trigger_time < 1000) {
			trigger_count++;
		} else {
			trigger_count = 1;
		}
		last_trigger_time = now;
		if (trigger_count >= 5) {
			maintenance_mode = !maintenance_mode;
			trigger_count = 0;
		}
	}
}
}